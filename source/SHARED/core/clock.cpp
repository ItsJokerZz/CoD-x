#include "includes.hpp"

static constexpr char CLOCK_LEAF[] = "clock";
static constexpr char CLOCK_SEAL[] = "clock";
static constexpr uint32_t CLOCK_OWNER = 0;
static constexpr uint32_t CLOCK_SAVE_SECONDS = 30;
static constexpr size_t CLOCK_TEXT = 32;
static constexpr size_t CLOCK_PATH = 260;
static constexpr uint64_t MICROSECONDS = 1000000ull;

static volatile int g_lock = 0;
static bool g_loaded = false;
static uint32_t g_seen = 0;
static uint32_t g_saved = 0;
static uint32_t g_base = 0;
static uint64_t g_started = 0;

static bool clock_path(char* out, size_t size)
{
    return snprintf(out, size, "%s/%s", DATA_ROOT, CLOCK_LEAF) < (int)size;
}

static void clock_load()
{
    char path[CLOCK_PATH];
    char text[CLOCK_TEXT] = {};
    uint8_t sealed[SEAL_OVERHEAD + CLOCK_TEXT];
    size_t sealed_size = 0;
    size_t size = 0;

    g_loaded = true;

    if (!clock_path(path, sizeof(path)) || !file_read(path, sealed, sizeof(sealed), &sealed_size) || !sealed_size)
        return;

    if (!seal_open(CLOCK_SEAL, CLOCK_OWNER, sealed, sealed_size, (uint8_t*)text, sizeof(text) - 1, &size))
    {
        printf("[clock] %s is not a valid sealed file, timers start from the console clock\n", path);
        return;
    }

    text[size] = 0;
    g_seen = (uint32_t)strtoul(text, nullptr, 10);
    g_saved = g_seen;
}

static void clock_save()
{
    char path[CLOCK_PATH];
    char text[CLOCK_TEXT];
    uint8_t sealed[SEAL_OVERHEAD + CLOCK_TEXT];

    const int length = snprintf(text, sizeof(text), "%u\n", g_seen);

    if (length <= 0 || !clock_path(path, sizeof(path)))
        return;

    if (!dir_exists(DATA_ROOT) && !dir_make_all(DATA_ROOT))
        return;

    const size_t packed = seal_pack(CLOCK_SEAL, CLOCK_OWNER, text, (size_t)length, sealed, sizeof(sealed));

    if (!packed)
        return;

    g_saved = g_seen;
    file_write_atomic(path, sealed, packed);
}

uint32_t codx_clock_now()
{
    spin_lock(&g_lock);

    if (!g_loaded)
        clock_load();

    const uint64_t ticks = sceKernelGetProcessTime();
    const uint32_t real = (uint32_t)time(nullptr);

    if (!g_started)
    {
        g_started = ticks ? ticks : 1;
        g_base = real > g_seen ? real : g_seen;
        printf("[clock] CoD-x last ran at %u and the console clock reads %u, timers count from %u\n", g_seen, real, g_base);
    }

    const uint32_t running = g_base + (uint32_t)((ticks - g_started) / MICROSECONDS);
    const uint32_t now = real > running ? real : running;

    if (now > g_seen)
        g_seen = now;

    if (g_seen >= g_saved + CLOCK_SAVE_SECONDS)
        clock_save();

    spin_unlock(&g_lock);

    return now;
}
