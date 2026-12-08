#include "includes.hpp"

static constexpr int GEOIP_CACHE = 1024;
static constexpr int GEOIP_BATCH = 100;
static constexpr size_t GEOIP_STACK = 64 * 1024;
static constexpr size_t GEOIP_REPLY = 32 * 1024;
static constexpr unsigned GEOIP_IDLE_US = 1000 * 1000;
static constexpr unsigned GEOIP_SPACING_US = 5 * 1000 * 1000;
static constexpr unsigned GEOIP_BACKOFF_US = 60 * 1000 * 1000;
static constexpr int GEOIP_TIMEOUT_US = 5 * 1000 * 1000;
static constexpr char GEOIP_HOST[] = "ip-api.com";
static constexpr uint16_t GEOIP_PORT = 80;

enum class geoip_state : uint8_t
{
    Pending,
    Asking,
    Found,
    Failed
};

struct geoip_entry_t
{
    uint8_t     ip[4];
    geoip_state state;
    float       latitude;
    float       longitude;
};

static geoip_entry_t g_cache[GEOIP_CACHE];
static int g_count = 0;
static volatile int g_lock = 0;
static volatile uint32_t g_revision = 0;
static volatile bool g_started = false;
static ScePthread g_thread;
static char g_reply[GEOIP_REPLY];

static bool is_public(const uint8_t ip[4])
{
    if (ip[0] == 0 || ip[0] == 10 || ip[0] == 127 || ip[0] >= 224)
        return false;

    if (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31)
        return false;

    if (ip[0] == 192 && ip[1] == 168)
        return false;

    if (ip[0] == 169 && ip[1] == 254)
        return false;

    return !(ip[0] == 100 && ip[1] >= 64 && ip[1] <= 127);
}

static geoip_entry_t* find_locked(const uint8_t ip[4])
{
    for (int i = 0; i < g_count; ++i)
        if (!memcmp(g_cache[i].ip, ip, 4))
            return &g_cache[i];

    return nullptr;
}

static bool http_post(const char* path, const char* body, char* reply, size_t reply_size)
{
    net_adr_t server;

    if (!net_adr_parse(GEOIP_HOST, &server, GEOIP_PORT))
        return false;

    const SceNetId s = sceNetSocket("CoD-x geoip", SCE_NET_AF_INET, SCE_NET_SOCK_STREAM, 0);

    if (s < 0)
        return false;

    const int timeout = GEOIP_TIMEOUT_US;
    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &timeout, sizeof(timeout));
    sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_SNDTIMEO, &timeout, sizeof(timeout));

    SceNetSockaddrIn remote;
    net_sockaddr_make(server.ip, server.port, &remote);

    bool ok = false;

    if (sceNetConnect(s, (const SceNetSockaddr*)&remote, sizeof(remote)) >= 0)
    {
        char head[256];
        const size_t body_size = strlen(body);
        const int head_size = snprintf(head, sizeof(head), "POST %s HTTP/1.0\r\nHost: %s\r\nContent-Type: application/json\r\nContent-Length: %u\r\nConnection: close\r\n\r\n", path, GEOIP_HOST, (unsigned)body_size);

        ok = head_size > 0 && sceNetSend(s, head, (size_t)head_size, 0) == head_size && sceNetSend(s, body, body_size, 0) == (int)body_size;

        size_t used = 0;

        while (ok && used + 1 < reply_size)
        {
            const int got = sceNetRecv(s, reply + used, reply_size - 1 - used, 0);

            if (got <= 0)
                break;

            used += (size_t)got;
        }

        reply[used] = 0;
        ok = ok && used && !strncmp(reply, "HTTP/1.", 7) && strstr(reply, " 200 ");
    }

    sceNetSocketClose(s);

    return ok;
}

static const char* field(const char* object, const char* end, const char* name)
{
    const char* found = strstr(object, name);

    return found && found < end ? found + strlen(name) : nullptr;
}

static int apply_reply(const char* reply)
{
    const char* body = strstr(reply, "\r\n\r\n");
    int found = 0;

    for (const char* object = body ? strchr(body, '{') : nullptr; object; object = strchr(object + 1, '{'))
    {
        const char* end = strchr(object, '}');

        if (!end)
            break;

        const char* query = field(object, end, "\"query\":\"");
        const char* status = field(object, end, "\"status\":\"");
        net_adr_t adr;
        char text[24];
        size_t length = 0;

        while (query && query[length] && query[length] != '"' && length + 1 < sizeof(text))
        {
            text[length] = query[length];
            ++length;
        }

        text[length] = 0;

        if (!query || !net_adr_parse(text, &adr, 1))
            continue;

        const char* lat = field(object, end, "\"lat\":");
        const char* lon = field(object, end, "\"lon\":");
        const bool success = status && !strncmp(status, "success", 7) && lat && lon;

        spin_lock(&g_lock);

        if (geoip_entry_t* entry = find_locked(adr.ip))
        {
            entry->state = success ? geoip_state::Found : geoip_state::Failed;

            if (success)
            {
                entry->latitude = strtof(lat, nullptr);
                entry->longitude = strtof(lon, nullptr);
                ++found;
            }
        }

        spin_unlock(&g_lock);
    }

    return found;
}

static void* geoip_thread(void*)
{
    char body[GEOIP_BATCH * 18 + 8];

    for (;;)
    {
        size_t used = 0;
        int asked = 0;

        body[used++] = '[';

        spin_lock(&g_lock);

        for (int i = 0; i < g_count && asked < GEOIP_BATCH; ++i)
        {
            if (g_cache[i].state != geoip_state::Pending)
                continue;

            const uint8_t* ip = g_cache[i].ip;
            used += (size_t)snprintf(body + used, sizeof(body) - used, "%s\"%u.%u.%u.%u\"", asked ? "," : "", ip[0], ip[1], ip[2], ip[3]);
            g_cache[i].state = geoip_state::Asking;
            ++asked;
        }

        spin_unlock(&g_lock);

        if (!asked)
        {
            sceKernelUsleep(GEOIP_IDLE_US);
            continue;
        }

        body[used++] = ']';
        body[used] = 0;

        const bool ok = http_post("/batch?fields=status,lat,lon,query", body, g_reply, sizeof(g_reply));
        const int found = ok ? apply_reply(g_reply) : 0;

        spin_lock(&g_lock);

        for (int i = 0; i < g_count; ++i)
            if (g_cache[i].state == geoip_state::Asking)
                g_cache[i].state = ok ? geoip_state::Failed : geoip_state::Pending;

        g_revision = g_revision + 1;
        spin_unlock(&g_lock);

        if (ok)
            printf("[geoip] %d of %d server location(s) found\n", found, asked);
        else
            printf("[geoip] %s did not answer, trying again in a minute\n", GEOIP_HOST);

        sceKernelUsleep(ok ? GEOIP_SPACING_US : GEOIP_BACKOFF_US);
    }

    return nullptr;
}

bool geoip_find(const uint8_t ip[4], float* latitude, float* longitude)
{
    if (!ip || !is_public(ip))
        return false;

    bool found = false;
    bool start = false;

    spin_lock(&g_lock);

    if (geoip_entry_t* entry = find_locked(ip))
    {
        found = entry->state == geoip_state::Found;

        if (found)
        {
            *latitude = entry->latitude;
            *longitude = entry->longitude;
        }
    }
    else if (g_count < GEOIP_CACHE)
    {
        geoip_entry_t& entry = g_cache[g_count++];
        memcpy(entry.ip, ip, 4);
        entry.state = geoip_state::Pending;
        start = !g_started;
        g_started = true;
    }

    spin_unlock(&g_lock);

    if (start && !thread_start(&g_thread, geoip_thread, "CoD-x GeoIP", GEOIP_STACK, true))
        printf("[geoip] the lookup thread could not start, the server map stays empty\n");

    return found;
}

uint32_t geoip_revision()
{
    return g_revision;
}
