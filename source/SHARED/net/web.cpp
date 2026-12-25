#include "includes.hpp"

static constexpr size_t REQUEST_MAX = 8192;
static constexpr size_t HEAD_MAX = 512;
static constexpr size_t TARGET_MAX = 1024;
static constexpr size_t PATH_MAX_LENGTH = 48;
static constexpr size_t STACK_SIZE = 192 * 1024;
static constexpr unsigned ACCEPT_POLL_US = 20 * 1000;
static constexpr int TIMEOUT_US = 1000 * 1000;
static constexpr uint64_t STALL_US = 3 * 1000 * 1000;
static constexpr int BACKLOG = 4;
static constexpr unsigned SEND_RETRY_US = 5 * 1000;
static constexpr char TEXT_TYPE[] = "text/plain; charset=utf-8";
static constexpr time_t WAKE_GAP_SECONDS = 10;
static constexpr unsigned REOPEN_RETRY_US = 1000 * 1000;

struct route_t
{
    char          path[PATH_MAX_LENGTH];
    const char*   type;
    const char*   text;
    web_handler_t handler;
};

static route_t g_routes[WEB_ROUTES_MAX];
static int g_route_count = 0;
static volatile int g_route_lock = 0;
static SceNetId g_listen = -1;
static uint16_t g_port = 0;
static uint16_t g_first_port = 0;
static int g_attempts = 0;
static ScePthread g_thread;
static bool g_running = false;
static volatile int g_stop = 0;
static char g_request[REQUEST_MAX + 1];
static char g_reply_data[WEB_REPLY_MAX];

static const char* status_text(int status)
{
    switch (status)
    {
    case 200:
        return "OK";
    case 400:
        return "Bad Request";
    case 403:
        return "Forbidden";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 503:
        return "Service Unavailable";
    default:
        return "Error";
    }
}

static bool add_route(const char* path, const char* type, const char* text, web_handler_t handler)
{
    if (!path || !path[0] || strlen(path) >= PATH_MAX_LENGTH)
        return false;

    bool ok = true;

    spin_lock(&g_route_lock);

    int index = -1;

    for (int i = 0; i < g_route_count; ++i)
    {
        if (!strcmp(g_routes[i].path, path))
        {
            index = i;
            break;
        }
    }

    if (index < 0 && g_route_count < WEB_ROUTES_MAX)
        index = g_route_count++;

    if (index >= 0)
    {
        str_copy(g_routes[index].path, sizeof(g_routes[index].path), path);
        g_routes[index].type = type;
        g_routes[index].text = text;
        g_routes[index].handler = handler;
    }
    else
    {
        ok = false;
    }

    spin_unlock(&g_route_lock);

    return ok;
}

bool web_route(const char* path, const char* type, const char* text)
{
    return text && type && add_route(path, type, text, nullptr);
}

bool web_handle(const char* path, web_handler_t handler)
{
    return handler && add_route(path, TEXT_TYPE, nullptr, handler);
}

static bool find_route(const char* path, route_t* out)
{
    bool found = false;

    spin_lock(&g_route_lock);

    for (int i = 0; i < g_route_count; ++i)
    {
        if (!strcmp(g_routes[i].path, path))
        {
            *out = g_routes[i];
            found = true;
            break;
        }
    }

    spin_unlock(&g_route_lock);

    return found;
}

static bool private_peer(const uint8_t* ip)
{
    return ip[0] == 10 || ip[0] == 127 || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) || (ip[0] == 169 && ip[1] == 254);
}

static bool header_value(const char* headers, const char* name, char* out, size_t size)
{
    const size_t length = strlen(name);

    for (const char* line = strstr(headers, "\r\n"); line;)
    {
        line += 2;

        if (line[0] == '\r')
            return false;

        if (str_starts_with_nocase(line, name))
        {
            const char* value = line + length;

            while (*value == ' ' || *value == '\t')
                ++value;

            size_t used = 0;

            while (value[used] && value[used] != '\r' && value[used] != '\n' && used + 1 < size)
            {
                out[used] = value[used];
                ++used;
            }

            out[used] = 0;

            return true;
        }

        line = strstr(line, "\r\n");
    }

    return false;
}

static bool host_acceptable(const char* host)
{
    if (str_starts_with_nocase(host, "localhost"))
        return true;

    if (!host[0])
        return false;

    for (const char* at = host; *at; ++at)
        if (!((*at >= '0' && *at <= '9') || *at == '.' || *at == ':'))
            return false;

    return true;
}

static bool send_all(SceNetId client, const void* data, size_t size)
{
    const char* bytes = (const char*)data;
    uint64_t moved = sceKernelGetProcessTime();

    for (size_t done = 0; done < size;)
    {
        const int sent = sceNetSend(client, bytes + done, size - done, 0);

        if (sent > 0)
        {
            done += (size_t)sent;
            moved = sceKernelGetProcessTime();
            continue;
        }

        if (sent == 0 || sceKernelGetProcessTime() - moved > STALL_US || g_stop)
            return false;

        sceKernelUsleep(SEND_RETRY_US);
    }

    return true;
}

static void send_response(SceNetId client, int status, const char* type, const char* data, size_t size)
{
    char head[HEAD_MAX];
    const int length = snprintf(head, sizeof(head), "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n", status, status_text(status), type, (unsigned)size);

    if (length > 0 && (size_t)length < sizeof(head) && send_all(client, head, (size_t)length) && size)
        send_all(client, data, size);
}

static void send_error(SceNetId client, int status)
{
    const char* text = status_text(status);

    send_response(client, status, TEXT_TYPE, text, strlen(text));
}

static void serve(SceNetId client, const uint8_t* ip)
{
    if (!private_peer(ip))
    {
        send_error(client, 403);
        return;
    }

    size_t used = 0;
    size_t head_size = 0;
    size_t content_length = 0;
    char value[64];

    const uint64_t opened = sceKernelGetProcessTime();

    while (used < REQUEST_MAX && sceKernelGetProcessTime() - opened < STALL_US)
    {
        const int got = sceNetRecv(client, g_request + used, REQUEST_MAX - used, 0);

        if (got <= 0)
            break;

        used += (size_t)got;
        g_request[used] = 0;

        if (!head_size)
        {
            const char* end = strstr(g_request, "\r\n\r\n");

            if (end)
            {
                head_size = (size_t)(end - g_request) + 4;

                if (header_value(g_request, "content-length:", value, sizeof(value)))
                    content_length = (size_t)atoi(value);
            }
        }

        if (head_size && used >= head_size + content_length)
            break;
    }

    if (!head_size || head_size + content_length > REQUEST_MAX)
    {
        send_error(client, 400);
        return;
    }

    if (!header_value(g_request, "host:", value, sizeof(value)) || !host_acceptable(value))
    {
        send_error(client, 403);
        return;
    }

    char method[8];
    char target[TARGET_MAX];

    const char* line = g_request;
    size_t method_length = 0;

    while (line[method_length] && line[method_length] != ' ' && method_length + 1 < sizeof(method))
    {
        method[method_length] = line[method_length];
        ++method_length;
    }

    method[method_length] = 0;

    if (line[method_length] != ' ')
    {
        send_error(client, 400);
        return;
    }

    const char* start = line + method_length + 1;
    size_t target_length = 0;

    while (start[target_length] && start[target_length] != ' ' && start[target_length] != '\r' && target_length + 1 < sizeof(target))
    {
        target[target_length] = start[target_length];
        ++target_length;
    }

    target[target_length] = 0;

    char* query = strchr(target, '?');

    if (query)
        *query++ = 0;

    const bool get = !strcmp(method, "GET");
    const bool post = !strcmp(method, "POST");

    if (!get && !post)
    {
        send_error(client, 405);
        return;
    }

    route_t route;

    if (!find_route(target, &route))
    {
        send_error(client, 404);
        return;
    }

    if (route.text)
    {
        if (!get)
            send_error(client, 405);
        else
            send_response(client, 200, route.type, route.text, strlen(route.text));

        return;
    }

    web_request_t request;

    request.method = method;
    request.path = target;
    request.query = query ? query : "";
    request.body = g_request + head_size;
    request.body_size = used > head_size ? (used - head_size < content_length ? used - head_size : content_length) : 0;
    request.marked = header_value(g_request, "x-cod-x:", value, sizeof(value));

    web_reply_t reply;

    reply.status = 200;
    reply.type = TEXT_TYPE;
    reply.data = g_reply_data;
    reply.size = 0;
    reply.capacity = sizeof(g_reply_data);

    route.handler(request, &reply);

    send_response(client, reply.status, reply.type, reply.data, reply.size);
}

static SceNetId open_listener(uint16_t preferred, uint16_t first_port, int attempts, uint16_t* bound)
{
    const SceNetId s = sceNetSocket("CoD-x web", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);

    if (s < 0)
    {
        log_warning("web", "sceNetSocket failed: 0x%08X", (unsigned)s);
        return -1;
    }

    const int enable = 1;

    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_REUSEADDR, &enable, sizeof(enable));
    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &enable, sizeof(enable));

    *bound = 0;

    for (int i = -1; i < attempts && !*bound; ++i)
    {
        const uint16_t port = i < 0 ? preferred : (uint16_t)(first_port + i);

        if (!port)
            continue;

        SceNetSockaddrIn local;
        memset(&local, 0, sizeof(local));

        local.sin_len = sizeof(local);
        local.sin_family = SCE_NET_AF_INET;
        local.sin_port = sceNetHtons(port);

        if (sceNetBind(s, (const SceNetSockaddr*)&local, sizeof(local)) >= 0)
            *bound = port;
    }

    if (!*bound || sceNetListen(s, BACKLOG) < 0)
    {
        sceNetSocketClose(s);
        *bound = 0;
        return -1;
    }

    return s;
}

static void reopen_listener()
{
    if (g_listen >= 0)
        sceNetSocketClose(g_listen);

    g_listen = -1;

    while (!g_stop)
    {
        uint16_t bound = 0;
        const SceNetId s = open_listener(g_port, g_first_port, g_attempts, &bound);

        if (s >= 0)
        {
            g_listen = s;
            g_port = bound;
            return;
        }

        sceKernelUsleep(REOPEN_RETRY_US);
    }
}

static void* web_thread(void*)
{
    time_t last = time(nullptr);

    while (!g_stop)
    {
        const time_t now = time(nullptr);
        const bool woke = now - last > WAKE_GAP_SECONDS;

        last = now;

        if (woke)
        {
            reopen_listener();
            last = time(nullptr);
            continue;
        }

        SceNetSockaddrIn peer;
        SceNetSocklen_t peer_size = sizeof(peer);

        memset(&peer, 0, sizeof(peer));

        const SceNetId client = sceNetAccept(g_listen, (SceNetSockaddr*)&peer, &peer_size);

        if (client < 0)
        {
            if (client != SCE_NET_ERROR_EWOULDBLOCK && client != SCE_NET_ERROR_EINTR)
            {
                reopen_listener();
                last = time(nullptr);
                continue;
            }

            sceKernelUsleep(ACCEPT_POLL_US);
            continue;
        }

        const int blocking = 0;
        const int timeout = TIMEOUT_US;
        uint8_t ip[4];

        sceNetSetsockopt(client, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &blocking, sizeof(blocking));
        sceNetSetsockopt(client, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &timeout, sizeof(timeout));
        sceNetSetsockopt(client, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &timeout, sizeof(timeout));
        memcpy(ip, &peer.sin_addr.s_addr, sizeof(ip));

        serve(client, ip);

        sceNetSocketClose(client);
        last = time(nullptr);
    }

    return nullptr;
}

static bool local_address(char* out, size_t size)
{
    static const uint8_t ROUTE_IP[4] = { 1, 1, 1, 1 };
    static constexpr uint16_t ROUTE_PORT = 53;

    const SceNetId s = sceNetSocket("CoD-x web address", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);

    if (s < 0)
        return false;

    SceNetSockaddrIn route;
    SceNetSockaddrIn self;
    SceNetSocklen_t length = sizeof(self);

    net_sockaddr_make(ROUTE_IP, ROUTE_PORT, &route);
    memset(&self, 0, sizeof(self));

    const bool found = sceNetConnect(s, (const SceNetSockaddr*)&route, sizeof(route)) >= 0 &&
        sceNetGetsockname(s, (SceNetSockaddr*)&self, &length) >= 0 && self.sin_addr.s_addr != 0;

    sceNetSocketClose(s);

    if (!found)
        return false;

    const uint8_t* const ip = (const uint8_t*)&self.sin_addr.s_addr;

    snprintf(out, size, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    return true;
}

bool web_start(uint16_t first_port, int attempts)
{
    if (g_running)
        return true;

    uint16_t bound = 0;
    const SceNetId s = open_listener(0, first_port, attempts, &bound);

    if (s < 0)
    {
        log_warning("web", "no port from %u was free for the console page", (unsigned)first_port);
        return false;
    }

    g_first_port = first_port;
    g_attempts = attempts;
    g_listen = s;
    g_port = bound;
    g_stop = 0;
    g_running = thread_start(&g_thread, web_thread, "CoD-x Web", STACK_SIZE, false);

    if (!g_running)
    {
        log_warning("web", "could not start the web thread");
        sceNetSocketClose(s);
        g_listen = -1;
        g_port = 0;
        return false;
    }

    char address[16];

    if (local_address(address, sizeof(address)))
        log_info("web", "Web console: http://%s:%u/", address, (unsigned)bound);
    else
        log_info("web", "Web console: port %u", (unsigned)bound);

    return true;
}

void web_stop()
{
    if (!g_running)
        return;

    g_stop = 1;
    scePthreadJoin(g_thread, nullptr);
    g_running = false;

    if (g_listen >= 0)
        sceNetSocketClose(g_listen);

    g_listen = -1;
    g_port = 0;
}

bool web_reply_append(web_reply_t* reply, const char* data, size_t size)
{
    if (!reply || (!data && size) || reply->size + size > reply->capacity)
        return false;

    if (size)
        memcpy(reply->data + reply->size, data, size);

    reply->size += size;

    return true;
}

bool web_reply_printf(web_reply_t* reply, const char* format, ...)
{
    if (!reply || reply->size >= reply->capacity)
        return false;

    va_list args;
    va_start(args, format);
    const int length = vsnprintf(reply->data + reply->size, reply->capacity - reply->size, format, args);
    va_end(args);

    if (length < 0 || (size_t)length >= reply->capacity - reply->size)
        return false;

    reply->size += (size_t)length;

    return true;
}

bool web_query_get(const char* query, const char* key, char* out, size_t size)
{
    if (!query || !key || !out || !size)
        return false;

    const size_t key_length = strlen(key);

    for (const char* at = query; *at;)
    {
        const char* end = strchr(at, '&');
        const size_t span = end ? (size_t)(end - at) : strlen(at);

        if (span > key_length && !strncmp(at, key, key_length) && at[key_length] == '=')
        {
            size_t used = 0;

            for (size_t i = key_length + 1; i < span && used + 1 < size; ++i)
            {
                char c = at[i];

                if (c == '+')
                {
                    c = ' ';
                }
                else if (c == '%' && i + 2 < span && hex_digit(at[i + 1]) >= 0 && hex_digit(at[i + 2]) >= 0)
                {
                    c = (char)(hex_digit(at[i + 1]) * 16 + hex_digit(at[i + 2]));
                    i += 2;
                }

                out[used++] = c;
            }

            out[used] = 0;

            return true;
        }

        if (!end)
            break;

        at = end + 1;
    }

    return false;
}
