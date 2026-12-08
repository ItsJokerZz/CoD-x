#include "includes.hpp"
#include <mouse.h>

static constexpr int32_t LOGGED_OUT = (int32_t)0x803B0101;
static constexpr uint32_t BUTTON_MASK = 0x1F;
static constexpr uint64_t RETRY_US = 2000000;
static constexpr int OPEN_LOGS_MAX = 6;
static constexpr int RECORDS_MAX = 16;
static constexpr int PORTS_MAX = 4;
static constexpr char MOUSE_MODULE[] = "libSceMouse.sprx";

struct mouse_port_t
{
    bool     used;
    bool     open;
    bool     connected;
    int32_t  user;
    int32_t  handle;
    uint64_t retry_at;
};

static bool g_ready = false;
static mouse_port_t g_ports[PORTS_MAX] = {};
static int g_open_logs = 0;

bool mouse_start()
{
    if (g_ready)
        return true;

    const int loaded = sceSysmoduleLoadModule(SCE_SYSMODULE_MOUSE);

    if (loaded != 0 && !module_loaded(MOUSE_MODULE))
    {
        printf("[mouse] the mouse library did not load (0x%08X)\n", (uint32_t)loaded);
        return false;
    }

    const int init = sceMouseInit();

    if (init != 0)
    {
        printf("[mouse] the mouse library did not start (0x%08X)\n", (uint32_t)init);
        return false;
    }

    g_ready = true;

    return true;
}

static mouse_port_t* port_for(int32_t user)
{
    mouse_port_t* unused = nullptr;

    for (mouse_port_t& port : g_ports)
    {
        if (port.used && port.user == user)
            return &port;

        if (!unused && !port.used)
            unused = &port;
    }

    if (unused)
    {
        memset(unused, 0, sizeof(*unused));
        unused->used = true;
        unused->user = user;
    }

    return unused;
}

static void release_port(mouse_port_t& port)
{
    if (port.open)
        sceMouseClose(port.handle);

    memset(&port, 0, sizeof(port));
}

static bool open_handle(mouse_port_t& port)
{
    const uint64_t now = sceKernelGetProcessTime();

    if (now < port.retry_at)
        return false;

    port.retry_at = now + RETRY_US;

    SceMouseOpenParam param;

    memset(&param, 0, sizeof(param));
    param.behaviorFlag = SCE_MOUSE_OPEN_PARAM_MERGED;

    const int handle = sceMouseOpen(port.user, SCE_MOUSE_PORT_TYPE_STANDARD, 0, &param);

    if (handle < 0)
    {
        if (g_open_logs < OPEN_LOGS_MAX)
        {
            ++g_open_logs;
            printf("[mouse] sceMouseOpen for user 0x%08X answered 0x%08X\n", (uint32_t)port.user, (uint32_t)handle);
        }

        return false;
    }

    port.handle = handle;
    port.open = true;

    return true;
}

int mouse_poll(int32_t user, mouse_record_t* out, int max)
{
    if (!g_ready || !out || max <= 0 || user == SCE_USER_SERVICE_USER_ID_INVALID)
        return 0;

    mouse_port_t* const port = port_for(user);

    if (!port || (!port->open && !open_handle(*port)))
        return 0;

    SceMouseData data[RECORDS_MAX];
    const int count = sceMouseRead(port->handle, data, RECORDS_MAX);

    if (count == LOGGED_OUT)
    {
        release_port(*port);
        out[0] = {};

        return 1;
    }

    if (count <= 0)
        return 0;

    int written = 0;

    for (int i = 0; i < count && written < max; ++i)
    {
        const SceMouseData& record = data[i];
        mouse_record_t mapped = {};

        if (record.connected != port->connected)
        {
            port->connected = record.connected;
            printf("[mouse] mouse %s for user 0x%08X\n", record.connected ? "connected" : "removed", (uint32_t)user);

            if (record.connected)
                notify("CoD-x: mouse connected");
        }

        if (record.connected && (record.buttons & SCE_MOUSE_BUTTON_INTERCEPTED) == 0)
        {
            mapped.dx = record.xAxis;
            mapped.dy = record.yAxis;
            mapped.wheel = record.wheel;
            mapped.buttons = record.buttons & BUTTON_MASK;
        }

        out[written++] = mapped;
    }

    return written;
}

bool mouse_connected()
{
    for (const mouse_port_t& port : g_ports)
        if (port.used && port.connected)
            return true;

    return false;
}

void mouse_stop()
{
    for (mouse_port_t& port : g_ports)
        if (port.used)
            release_port(port);
}
