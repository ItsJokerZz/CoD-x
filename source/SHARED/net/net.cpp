#include "includes.hpp"

static constexpr int NET_POLL_BURST = 64;
static constexpr int NET_POOL_SIZE = 16 * 1024;
static constexpr int NET_RECEIVE_BUFFER = 0x10000;

struct net_binding_t
{
    char          command[NET_MAX_COMMAND];
    net_handler_t handler;
};

struct net_state_t
{
    volatile int  lock;
    volatile int  socket;
    int           pool;
    uint16_t      port;
    volatile bool trace;
    int           handler_count;
    net_binding_t handlers[NET_MAX_HANDLERS];
};

static net_state_t g_net = { 0, -1, -1, 0, false, 0, {} };

static bool command_valid(const char* command)
{
    if (!command || !command[0])
        return false;

    for (size_t i = 0; i < NET_MAX_COMMAND; ++i)
    {
        if (!command[i])
            return true;

        if (command[i] == ' ' || command[i] == '\n')
            return false;
    }

    return false;
}

static bool command_equals(const char* counted, size_t size, const char* name)
{
    size_t i = 0;

    for (; i < size; ++i)
        if (!name[i] || ascii_lower(counted[i]) != ascii_lower(name[i]))
            return false;

    return !name[i];
}

void net_sockaddr_make(const uint8_t ip[4], uint16_t port, SceNetSockaddrIn* out)
{
    memset(out, 0, sizeof(*out));

    out->sin_len = sizeof(*out);
    out->sin_family = SCE_NET_AF_INET;
    out->sin_port = sceNetHtons(port);

    memcpy(&out->sin_addr.s_addr, ip, 4);
}

bool net_sockaddr_read(const void* sockaddr, uint8_t ip[4], uint16_t* port)
{
    const SceNetSockaddrIn* const in = (const SceNetSockaddrIn*)sockaddr;

    if (!in || in->sin_family != SCE_NET_AF_INET)
        return false;

    memcpy(ip, &in->sin_addr.s_addr, 4);
    *port = sceNetNtohs(in->sin_port);

    return true;
}

bool net_sockaddr_is(const void* sockaddr, const uint8_t ip[4], uint16_t port)
{
    uint8_t from_ip[4];
    uint16_t from_port = 0;

    return net_sockaddr_read(sockaddr, from_ip, &from_port) && from_port == port && memcmp(from_ip, ip, sizeof(from_ip)) == 0;
}

static void to_sockaddr(const net_adr_t& adr, SceNetSockaddrIn* out)
{
    net_sockaddr_make(adr.ip, adr.port, out);
}

static void from_sockaddr(const SceNetSockaddrIn& in, net_adr_t* out)
{
    memcpy(out->ip, &in.sin_addr.s_addr, sizeof(out->ip));
    out->port = sceNetNtohs(in.sin_port);
}

static int acquire_pool()
{
    spin_lock(&g_net.lock);

    int created = 0;

    if (g_net.pool < 0)
    {
        created = sceNetPoolCreate("CoD-x", NET_POOL_SIZE, 0);

        if (created >= 0)
            g_net.pool = created;
    }

    const int pool = g_net.pool;

    spin_unlock(&g_net.lock);

    if (pool < 0)
        printf("[net] sceNetPoolCreate failed: 0x%08X\n", (unsigned)created);

    return pool;
}

static bool resolve_host(const char* host, SceNetInAddr* out)
{
    const int pool = acquire_pool();

    if (pool < 0)
        return false;

    const SceNetId resolver = sceNetResolverCreate("CoD-x", pool, 0);

    if (resolver < 0)
    {
        printf("[net] sceNetResolverCreate failed: 0x%08X\n", (unsigned)resolver);
        return false;
    }

    SceNetInAddr addr;
    memset(&addr, 0, sizeof(addr));

    const int result = sceNetResolverStartNtoa(resolver, host, &addr, 0, 3, 0);

    sceNetResolverDestroy(resolver);

    if (result < 0)
    {
        printf("[net] could not resolve %s: 0x%08X\n", host, (unsigned)result);
        return false;
    }

    *out = addr;
    return true;
}

static constexpr int SEND_FAILURES_SHOWN = 6;

static SceNetId open_socket(uint16_t bind_port, uint16_t* bound_port)
{
    const SceNetId s = sceNetSocket("CoD-x", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);

    if (s < 0)
    {
        printf("[net] sceNetSocket failed: 0x%08X\n", (unsigned)s);
        return -1;
    }

    const int non_blocking = 1;
    const int receive_buffer = NET_RECEIVE_BUFFER;
    const int broadcast = 1;

    if (sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &non_blocking, sizeof(non_blocking)) < 0)
    {
        printf("[net] can't make the socket non-blocking\n");
        sceNetSocketClose(s);
        return -1;
    }

    if (sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &receive_buffer, sizeof(receive_buffer)) < 0)
        printf("[net] can't enlarge the receive buffer\n");

    if (sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &broadcast, sizeof(broadcast)) < 0)
        printf("[net] can't enable broadcast\n");

    SceNetSockaddrIn local;
    memset(&local, 0, sizeof(local));

    local.sin_len = sizeof(local);
    local.sin_family = SCE_NET_AF_INET;
    local.sin_port = sceNetHtons(bind_port);

    const int bound = sceNetBind(s, (const SceNetSockaddr*)&local, sizeof(local));

    if (bound < 0)
    {
        printf("[net] sceNetBind(%u) failed: 0x%08X\n", (unsigned)bind_port, (unsigned)bound);
        sceNetSocketClose(s);
        return -1;
    }

    SceNetSockaddrIn name;
    SceNetSocklen_t name_size = sizeof(name);
    memset(&name, 0, sizeof(name));

    *bound_port = sceNetGetsockname(s, (SceNetSockaddr*)&name, &name_size) >= 0 ? sceNetNtohs(name.sin_port) : bind_port;

    return s;
}

bool net_local_address(net_adr_t* out)
{
    const SceNetId s = sceNetSocket("CoD-x-local", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);

    if (s < 0)
        return false;

    SceNetSockaddrIn remote;
    memset(&remote, 0, sizeof(remote));

    remote.sin_len = sizeof(remote);
    remote.sin_family = SCE_NET_AF_INET;
    remote.sin_port = sceNetHtons(9);
    remote.sin_addr.s_addr = sceNetHtonl(0xC0000201u);

    bool found = false;

    if (sceNetConnect(s, (const SceNetSockaddr*)&remote, sizeof(remote)) >= 0)
    {
        SceNetSockaddrIn name;
        SceNetSocklen_t name_size = sizeof(name);
        memset(&name, 0, sizeof(name));

        if (sceNetGetsockname(s, (SceNetSockaddr*)&name, &name_size) >= 0)
        {
            const uint32_t address = sceNetNtohl(name.sin_addr.s_addr);

            if (address)
            {
                out->ip[0] = (uint8_t)(address >> 24);
                out->ip[1] = (uint8_t)(address >> 16);
                out->ip[2] = (uint8_t)(address >> 8);
                out->ip[3] = (uint8_t)address;
                out->port = 0;
                found = true;
            }
        }
    }

    sceNetSocketClose(s);

    return found;
}

static net_handler_t find_handler(const char* command, size_t size)
{
    net_handler_t handler = nullptr;

    spin_lock(&g_net.lock);

    for (int i = 0; i < g_net.handler_count; ++i)
    {
        if (command_equals(command, size, g_net.handlers[i].command))
        {
            handler = g_net.handlers[i].handler;
            break;
        }
    }

    spin_unlock(&g_net.lock);

    return handler;
}

bool net_init(uint16_t bind_port)
{
    if (net_ready())
        return true;

    uint16_t port = 0;
    const SceNetId s = open_socket(bind_port, &port);

    if (s < 0)
        return false;

    spin_lock(&g_net.lock);

    const bool raced = g_net.socket >= 0;

    if (!raced)
    {
        g_net.socket = s;
        g_net.port = port;
    }

    spin_unlock(&g_net.lock);

    if (raced)
    {
        sceNetSocketClose(s);
        return true;
    }

    return true;
}

void net_shutdown()
{
    spin_lock(&g_net.lock);

    const SceNetId s = g_net.socket;
    const int pool = g_net.pool;

    g_net.socket = -1;
    g_net.pool = -1;
    g_net.port = 0;
    g_net.handler_count = 0;
    memset(g_net.handlers, 0, sizeof(g_net.handlers));

    spin_unlock(&g_net.lock);

    if (s >= 0)
        sceNetSocketClose(s);

    if (pool >= 0)
        sceNetPoolDestroy(pool);
}

bool net_ready()
{
    return g_net.socket >= 0;
}

uint16_t net_port()
{
    return g_net.port;
}

void net_trace(bool on)
{
    g_net.trace = on;
}

bool net_adr_parse(const char* text, net_adr_t* out, uint16_t default_port)
{
    if (!text || !out)
        return false;

    char host[256];
    uint16_t port = default_port;

    const char* colon = strrchr(text, ':');
    const size_t host_size = colon ? (size_t)(colon - text) : strlen(text);

    if (!host_size || host_size >= sizeof(host))
        return false;

    memcpy(host, text, host_size);
    host[host_size] = 0;

    if (colon)
    {
        int64_t parsed = 0;

        if (!parse_int(colon + 1, 1, 65535, &parsed))
            return false;

        port = (uint16_t)parsed;
    }

    if (!port)
        return false;

    SceNetInAddr addr;
    memset(&addr, 0, sizeof(addr));

    if (sceNetInetPton(SCE_NET_AF_INET, host, &addr) != 1 && !resolve_host(host, &addr))
        return false;

    memset(out, 0, sizeof(*out));
    memcpy(out->ip, &addr.s_addr, sizeof(out->ip));
    out->port = port;

    return true;
}

net_text_t net_adr_text(const net_adr_t& adr)
{
    net_text_t result;

    snprintf(result.text, sizeof(result.text), "%u.%u.%u.%u:%u", adr.ip[0], adr.ip[1], adr.ip[2], adr.ip[3], (unsigned)adr.port);

    return result;
}

bool net_adr_equal(const net_adr_t& a, const net_adr_t& b)
{
    return !memcmp(a.ip, b.ip, sizeof(a.ip)) && a.port == b.port;
}

bool net_adr_is_lan(const net_adr_t& adr)
{
    return adr.ip[0] == 10 || adr.ip[0] == 127 || (adr.ip[0] == 192 && adr.ip[1] == 168) || (adr.ip[0] == 172 && adr.ip[1] >= 16 && adr.ip[1] <= 31);
}

bool net_adr_normalize(const char* text, uint16_t default_port, char* out, size_t size)
{
    net_adr_t adr;

    if (!text || !net_adr_parse(text, &adr, default_port))
        return false;

    str_copy(out, size, net_adr_text(adr).text);

    return true;
}

bool net_on(const char* command, net_handler_t handler)
{
    if (!command_valid(command))
        return false;

    const size_t length = strlen(command);
    bool ok = true;

    spin_lock(&g_net.lock);

    int index = -1;

    for (int i = 0; i < g_net.handler_count; ++i)
    {
        if (command_equals(command, length, g_net.handlers[i].command))
        {
            index = i;
            break;
        }
    }

    if (!handler)
    {
        if (index >= 0)
        {
            for (int i = index; i + 1 < g_net.handler_count; ++i)
                g_net.handlers[i] = g_net.handlers[i + 1];

            memset(&g_net.handlers[--g_net.handler_count], 0, sizeof(net_binding_t));
        }
    }
    else if (index >= 0)
    {
        g_net.handlers[index].handler = handler;
    }
    else if (g_net.handler_count < (int)NET_MAX_HANDLERS)
    {
        net_binding_t& binding = g_net.handlers[g_net.handler_count++];

        str_copy(binding.command, sizeof(binding.command), command);
        binding.handler = handler;
    }
    else
    {
        ok = false;
    }

    spin_unlock(&g_net.lock);

    if (!ok)
        printf("[net] handler table full, dropped %s\n", command);

    return ok;
}

bool net_send(const net_adr_t& to, const void* data, size_t size)
{
    const SceNetId s = g_net.socket;

    if (s < 0 || !data || !size)
        return false;

    SceNetSockaddrIn dest;
    to_sockaddr(to, &dest);

    const int sent = sceNetSendto(s, data, size, 0, (const SceNetSockaddr*)&dest, sizeof(dest));

    if (sent < 0)
    {
        static int failures_shown = 0;

        if (failures_shown < SEND_FAILURES_SHOWN)
        {
            ++failures_shown;
            printf("[net] sendto %s failed: 0x%08X%s\n", net_adr_text(to).text, (unsigned)sent, failures_shown == SEND_FAILURES_SHOWN ? " (more send failures are not shown)" : "");
        }

        return false;
    }

    return (size_t)sent == size;
}

bool net_send_oob(const net_adr_t& to, const char* command, const char* text, char separator)
{
    char packet[NET_MAX_PACKET];
    const size_t size = net_oob_build(packet, sizeof(packet), command, separator, text, text ? strlen(text) : 0);

    if (!size)
    {
        printf("[net] can't build a %s packet\n", command ? command : "(null)");
        return false;
    }

    return net_send(to, packet, size);
}

int net_poll()
{
    const SceNetId s = g_net.socket;

    if (s < 0)
        return 0;

    char packet[NET_MAX_PACKET + 1];
    int dispatched = 0;

    for (int i = 0; i < NET_POLL_BURST; ++i)
    {
        SceNetSockaddrIn from;
        SceNetSocklen_t from_size = sizeof(from);
        memset(&from, 0, sizeof(from));

        const int received = sceNetRecvfrom(s, packet, NET_MAX_PACKET, 0, (SceNetSockaddr*)&from, &from_size);

        if (received < 0)
            break;

        if (!received)
            continue;

        if ((size_t)received >= NET_MAX_PACKET)
        {
            printf("[net] dropped a packet that may not fit in %u bytes\n", (unsigned)NET_MAX_PACKET);
            continue;
        }

        packet[received] = 0;

        net_oob_t oob;

        if (!net_oob_parse(packet, (size_t)received, &oob) || oob.command_size >= NET_MAX_COMMAND)
            continue;

        const net_handler_t handler = find_handler(oob.command, oob.command_size);

        if (!handler)
            continue;

        net_adr_t sender;
        from_sockaddr(from, &sender);

        handler(sender, oob.payload, oob.payload_size);
        ++dispatched;
    }

    return dispatched;
}
