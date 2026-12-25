#include "includes.hpp"

static constexpr int CLIENTS_MAX = 12;
static constexpr int BACKLOG = 8;
static constexpr size_t REQUEST_MAX = 2048;
static constexpr size_t BUFFER_SIZE = 256 * 1024;
static constexpr int SEND_BUFFER = 512 * 1024;
static constexpr size_t STACK_SIZE = 96 * 1024;
static constexpr size_t STACK_ALIGN = 16 * 1024;
static constexpr unsigned IDLE_WAIT_US = 50 * 1000;
static constexpr unsigned BUSY_WAIT_US = 1000;
static constexpr uint64_t STALL_US = 60ull * 1000 * 1000;
static constexpr uint64_t REOPEN_US = 5ull * 1000 * 1000;
static constexpr time_t WAKE_GAP_SECONDS = 5;

struct client_t
{
    SceNetId           socket;
    bool               used;
    bool               sending;
    bool               keep;
    bool               waiting;
    char               request[REQUEST_MAX];
    size_t             request_size;
    fileshare_answer_t answer;
    char               head[256];
    size_t             head_size;
    size_t             head_at;
    int                fd;
    uint64_t           from;
    uint64_t           offset;
    uint64_t           left;
    uint64_t           moved;
};

struct share_t
{
    uint16_t         port;
    SceNetId         listen;
    fileshare_find_t find;
    client_t*        clients;
    uint8_t*         buffer;
    ScePthread       thread;
};

static share_t g_share = { 0, -1, nullptr, nullptr, nullptr, {} };

static void release(client_t* client)
{
    if (client->fd >= 0)
        sceKernelClose(client->fd);

    codx_free(client->answer.text);
    client->answer.text = nullptr;
    client->fd = -1;
}

static void drop(client_t* client)
{
    release(client);
    sceNetSocketClose(client->socket);
    memset(client, 0, sizeof(*client));
    client->fd = -1;
}

static bool open_listener()
{
    const SceNetId s = sceNetSocket("CoD-x share", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);
    const int on = 1;

    if (s < 0)
        return false;

    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_REUSEADDR, &on, sizeof(on));
    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof(on));

    SceNetSockaddrIn local;

    memset(&local, 0, sizeof(local));
    local.sin_len = sizeof(local);
    local.sin_family = SCE_NET_AF_INET;
    local.sin_port = sceNetHtons(g_share.port);

    if (sceNetBind(s, (const SceNetSockaddr*)&local, sizeof(local)) < 0 || sceNetListen(s, BACKLOG) < 0)
    {
        sceNetSocketClose(s);
        return false;
    }

    g_share.listen = s;

    return true;
}

static bool accept_one()
{
    SceNetSockaddrIn peer;
    SceNetSocklen_t size = sizeof(peer);

    memset(&peer, 0, sizeof(peer));

    const SceNetId s = sceNetAccept(g_share.listen, (SceNetSockaddr*)&peer, &size);

    if (s < 0)
    {
        if (s != SCE_NET_ERROR_EWOULDBLOCK && s != SCE_NET_ERROR_EINTR)
        {
            sceNetSocketClose(g_share.listen);
            g_share.listen = -1;
        }

        return false;
    }

    net_adr_t from = {};

    memcpy(from.ip, &peer.sin_addr.s_addr, sizeof(from.ip));

    client_t* client = nullptr;

    for (int i = 0; i < CLIENTS_MAX && !client; ++i)
        if (!g_share.clients[i].used)
            client = &g_share.clients[i];

    if (!client || (!net_adr_is_lan(from) && from.ip[0] != 127))
    {
        sceNetSocketClose(s);
        return true;
    }

    const int on = 1;

    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof(on));
    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDBUF, &SEND_BUFFER, sizeof(SEND_BUFFER));
    memset(client, 0, sizeof(*client));
    client->socket = s;
    client->fd = -1;
    client->used = true;
    client->moved = sceKernelGetProcessTime();

    return true;
}

static bool percent_decode(const char* text, size_t size, char* out, size_t out_size)
{
    size_t at = 0;

    for (size_t i = 0; i < size; ++i)
    {
        char c = text[i];

        if (c == '?')
            break;

        if (c == '%')
        {
            const int high = i + 2 < size ? hex_digit(text[i + 1]) : -1;
            const int low = high >= 0 ? hex_digit(text[i + 2]) : -1;

            if (low < 0)
                return false;

            c = (char)(high << 4 | low);
            i += 2;
        }

        if ((uint8_t)c < ' ' || at + 1 >= out_size)
            return false;

        out[at++] = c;
    }

    out[at] = 0;

    return true;
}

static void begin_answer(client_t* client, int status, uint64_t total)
{
    const char* const text = status == 200 ? "OK" : status == 206 ? "Partial Content" : status == 416 ? "Range Not Satisfiable" : "Not Found";
    char range[96] = "";

    if (status == 206)
        snprintf(range, sizeof(range), "Content-Range: bytes %llu-%llu/%llu\r\n", (unsigned long long)client->from, (unsigned long long)(total - 1), (unsigned long long)total);

    client->left = status < 300 ? total - client->from : 0;
    client->offset = client->from;
    client->head_size = (size_t)snprintf(client->head, sizeof(client->head), "HTTP/1.1 %d %s\r\nContent-Type: application/octet-stream\r\nContent-Length: %llu\r\nAccept-Ranges: bytes\r\n%sConnection: %s\r\n\r\n", status, text, (unsigned long long)client->left, range, client->keep ? "keep-alive" : "close");
    client->head_at = 0;
    client->sending = true;
    client->waiting = false;
    client->moved = sceKernelGetProcessTime();
}

static void answer(client_t* client)
{
    char url[FILESHARE_PATH_SIZE];
    const char* const start = client->request + 4;
    const size_t size = strcspn(start, " \r\n");

    memset(&client->answer, 0, sizeof(client->answer));

    if (strncmp(client->request, "GET /", 5) || !percent_decode(start, size, url, sizeof(url)) || !g_share.find(url, &client->answer))
    {
        client->from = 0;
        begin_answer(client, 404, 0);
        return;
    }

    if (client->answer.wait)
    {
        client->waiting = true;
        client->moved = sceKernelGetProcessTime();
        return;
    }

    uint64_t total = client->answer.text_size;

    if (!client->answer.text)
    {
        client->fd = file_size(client->answer.path, &total) ? sceKernelOpen(client->answer.path, SCE_KERNEL_O_RDONLY, 0) : -1;

        if (client->fd < 0)
        {
            client->from = 0;
            begin_answer(client, 404, 0);
            return;
        }
    }

    if (client->from && client->from >= total)
        begin_answer(client, 416, 0);
    else
        begin_answer(client, client->from ? 206 : 200, total);
}

static bool read_request(client_t* client)
{
    const int got = sceNetRecv(client->socket, client->request + client->request_size, sizeof(client->request) - 1 - client->request_size, 0);

    if (got == SCE_NET_ERROR_EWOULDBLOCK || got == SCE_NET_ERROR_EINTR)
        return false;

    if (got <= 0)
    {
        drop(client);
        return true;
    }

    client->request_size += (size_t)got;
    client->request[client->request_size] = 0;
    client->moved = sceKernelGetProcessTime();

    if (!strstr(client->request, "\r\n\r\n"))
    {
        if (client->request_size + 1 >= sizeof(client->request))
            drop(client);

        return true;
    }

    client->keep = strstr(client->request, " HTTP/1.1\r\n") != nullptr;
    client->from = 0;

    for (const char* line = strstr(client->request, "\r\n"); line && line[2]; line = strstr(line + 2, "\r\n"))
    {
        if (str_starts_with_nocase(line + 2, "Range: bytes="))
            client->from = strtoull(line + 2 + 13, nullptr, 10);
        else if (str_starts_with_nocase(line + 2, "Connection: close"))
            client->keep = false;
    }

    answer(client);

    return true;
}

static bool send_some(client_t* client)
{
    const void* data = client->head + client->head_at;
    size_t size = client->head_size - client->head_at;

    if (!size && client->left)
    {
        size = client->left < BUFFER_SIZE ? (size_t)client->left : BUFFER_SIZE;

        if (client->answer.text)
        {
            data = client->answer.text + client->offset;
        }
        else
        {
            const ssize_t got = sceKernelPread(client->fd, g_share.buffer, size, (off_t)client->offset);

            if (got <= 0)
            {
                drop(client);
                return true;
            }

            data = g_share.buffer;
            size = (size_t)got;
        }
    }

    if (size)
    {
        const int sent = sceNetSend(client->socket, data, size, 0);

        if (sent == SCE_NET_ERROR_EWOULDBLOCK || sent == SCE_NET_ERROR_EINTR)
            return false;

        if (sent <= 0)
        {
            drop(client);
            return true;
        }

        client->moved = sceKernelGetProcessTime();

        if (client->head_at < client->head_size)
        {
            client->head_at += (size_t)sent;
        }
        else
        {
            client->offset += (uint64_t)sent;
            client->left -= (uint64_t)sent;
        }
    }

    if (client->head_at < client->head_size || client->left)
        return true;

    release(client);
    client->sending = false;
    client->request_size = 0;

    if (!client->keep)
        drop(client);

    return true;
}

static void* share_thread(void*)
{
    uint64_t reopened = 0;
    time_t last = time(nullptr);

    for (;;)
    {
        const uint64_t now = sceKernelGetProcessTime();
        const time_t clock = time(nullptr);
        bool moved = false;
        bool busy = false;

        if (clock - last > WAKE_GAP_SECONDS && g_share.listen >= 0)
        {
            sceNetSocketClose(g_share.listen);
            g_share.listen = -1;
        }

        last = clock;

        if (g_share.listen < 0 && time_since(now, reopened) > REOPEN_US)
        {
            reopened = now;
            open_listener();
        }

        if (g_share.listen >= 0)
            moved = accept_one();

        for (int i = 0; i < CLIENTS_MAX; ++i)
        {
            client_t* const client = &g_share.clients[i];

            if (!client->used)
                continue;

            if (client->waiting)
            {
                answer(client);
                moved = !client->waiting || moved;
            }
            else if (client->sending)
            {
                moved = send_some(client) || moved;
            }
            else
            {
                moved = read_request(client) || moved;
            }

            if (client->used && time_since(now, client->moved) > STALL_US)
                drop(client);

            busy = busy || client->used;
        }

        if (!moved)
            sceKernelUsleep(busy ? BUSY_WAIT_US : IDLE_WAIT_US);
    }

    return nullptr;
}

bool fileshare_start(uint16_t port, fileshare_find_t find)
{
    if (g_share.clients)
        return true;

    g_share.port = port;
    g_share.find = find;
    g_share.buffer = (uint8_t*)codx_malloc(BUFFER_SIZE);
    g_share.clients = (client_t*)codx_calloc(CLIENTS_MAX, sizeof(client_t));

    uint8_t* const stack = (uint8_t*)codx_malloc(STACK_SIZE + STACK_ALIGN);
    void* const stack_start = (void*)(((uintptr_t)stack + STACK_ALIGN - 1) & ~(uintptr_t)(STACK_ALIGN - 1));

    if (g_share.buffer && g_share.clients && stack && open_listener() && thread_start_background(&g_share.thread, share_thread, "codx_share", stack_start, STACK_SIZE))
        return true;

    log_warning("share", "maps can't be shared on this network, port %u could not be opened", port);

    if (g_share.listen >= 0)
        sceNetSocketClose(g_share.listen);

    codx_free(stack);
    codx_free(g_share.clients);
    codx_free(g_share.buffer);
    g_share.listen = -1;
    g_share.clients = nullptr;
    g_share.buffer = nullptr;

    return false;
}
