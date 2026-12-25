#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/config.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/ui/graphics.hpp"
#include "SHARED/ui/render_scale.hpp"
#include <vector>

static constexpr int SCALE_MIN = 25;
static constexpr int SCALE_NATIVE = 100;
static constexpr int SCALE_MAX = 200;
static constexpr int RENDER_WIDTH = 1920;
static constexpr int RENDER_HEIGHT = 1080;
static constexpr int RENDER_ALIGN = 8;
static constexpr int STEPS_MAX = 3;
static constexpr int NO_STEP = -1;
static constexpr int LUMINANCE_WIDTH = 160;
static constexpr int LUMINANCE_HEIGHT = 90;
static constexpr uint32_t GPU_IDLE_US = 50000;

struct render_block_t
{
    uintptr_t address;
    size_t    size;
    size_t    used;
};

using pmem_alloc_t = uintptr_t (*)(uint64_t size, uint64_t align, uint32_t type, uint32_t source);

static const iw_render_size_t* g_title = nullptr;
static std::vector<render_block_t> g_steps[STEPS_MAX];
static ScePthread g_step_thread = nullptr;
static size_t g_next = 0;
static size_t g_missed = 0;
static int g_step = NO_STEP;
static int g_percent = SCALE_NATIVE;
static int g_limit = SCALE_NATIVE;
static int g_chosen = SCALE_NATIVE;
static int g_refused = 0;
static bool g_live = false;
static bool g_replay = false;
static void* PMem_AllocFromSource_NoDebug_s = nullptr;

extern "C" int sceKernelIsNeoMode();

static int32_t scaled(int full, int percent)
{
    const int size = (full * percent / 100 + RENDER_ALIGN / 2) / RENDER_ALIGN * RENDER_ALIGN;
    return size < RENDER_ALIGN ? RENDER_ALIGN : size;
}

static int allowed(int percent)
{
    const int most = sceKernelIsNeoMode() ? SCALE_MAX : SCALE_NATIVE;

    if (percent < SCALE_MIN)
        return SCALE_MIN;

    return percent > most ? most : percent;
}

static uintptr_t align_up(uintptr_t value, size_t align)
{
    return align > 1 ? (value + align - 1) / align * align : value;
}

static uintptr_t cleared(uintptr_t address, size_t size)
{
    if (size && writable(address, size))
        memset((void*)address, 0, size);

    return address;
}

static uintptr_t reuse_block(size_t size, size_t align)
{
    std::vector<render_block_t>& blocks = g_steps[g_step];

    if (g_next < blocks.size())
    {
        render_block_t& block = blocks[g_next++];
        const bool same = block.used == size;

        if (size <= block.size && align_up(block.address, align) == block.address)
        {
            block.used = size;
            return same ? block.address : cleared(block.address, size);
        }

        block.used = 0;
    }

    for (int step = 0; step <= g_step; ++step)
    {
        const size_t count = step == g_step ? g_next : g_steps[step].size();

        for (size_t i = 0; i < count; ++i)
        {
            render_block_t& block = g_steps[step][i];
            const uintptr_t start = align_up(block.address + block.used, align);

            if (start + size > block.address + block.size)
                continue;

            block.used = start + size - block.address;
            return cleared(start, size);
        }
    }

    ++g_missed;
    return 0;
}

static uintptr_t PMem_AllocFromSource_NoDebug_d(uint64_t size, uint64_t align, uint32_t type, uint32_t source)
{
    const pmem_alloc_t allocate = (pmem_alloc_t)PMem_AllocFromSource_NoDebug_s;

    if (g_step == NO_STEP || scePthreadSelf() != g_step_thread)
        return allocate(size, align, type, source);

    if (g_replay)
    {
        const uintptr_t reused = reuse_block(size, align);
        return reused ? reused : allocate(size, align, type, source);
    }

    const uintptr_t address = allocate(size, align, type, source);

    if (address)
        g_steps[g_step].push_back({ address, size, size });

    return address;
}

void iw_render_step_begin(int step)
{
    if (!g_live || step >= STEPS_MAX)
        return;

    if (!g_replay)
        g_steps[step].clear();

    g_next = 0;
    g_step_thread = scePthreadSelf();
    g_step = step;
}

void iw_render_step_end()
{
    g_step = NO_STEP;
}

static void write_size(uintptr_t sizes, int32_t width, int32_t height, bool aspect)
{
    int32_t* const size = (int32_t*)sizes;

    size[0] = width;
    size[1] = height;

    if (aspect)
        g_title->set_aspect(sizes, (float)width, (float)height);
}

static void set_size(int percent)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int32_t* const client = (const int32_t*)(base + g_title->client_size);
    const int32_t* const size = (const int32_t*)(base + g_title->size);
    const bool client_ready = client[0] == size[0] && client[1] == size[1];
    const int32_t width = scaled(RENDER_WIDTH, percent);
    const int32_t height = scaled(RENDER_HEIGHT, percent);

    write_size(base + g_title->mode_size, width, height, false);
    write_size(base + g_title->size, width, height, true);

    if (client_ready)
        write_size(base + g_title->client_size, width, height, true);
}

static int luminance_passes(int width, int height)
{
    int passes = 0;

    for (; width > LUMINANCE_WIDTH || height > LUMINANCE_HEIGHT; ++passes)
    {
        width /= 2;
        height /= 2;
    }

    return passes;
}

static void read_saved_scale(const console_args_t& args, void* user)
{
    if (args.argc >= 2 && str_equals_nocase(args.argv[0], IW_RENDER_SCALE_DVAR))
        *(int*)user = atoi(args.argv[1]);
}

static uintptr_t R_SetRenderSize_d(hook_context_t*)
{
    char path[256];
    int percent = 0;
    const bool opened = !iw_user_ready() && sceUserServiceInitialize(nullptr) >= 0;
    const bool found = iw_graphics_path(path, sizeof(path));

    if (opened)
        sceUserServiceTerminate();

    if (found)
        console_config_each(path, read_saved_scale, &percent);
    else
        log_warning("graphics", "the saved render resolution was not read, no user is signed in yet");

    if (percent <= 0)
        return 0;

    percent = allowed(percent);

    if (g_live && percent < SCALE_NATIVE)
        percent = SCALE_NATIVE;

    g_percent = g_limit = g_chosen = percent;
    set_size(percent);

    log_info("graphics", "Render resolution: %dx%d (%d%%)", scaled(RENDER_WIDTH, percent), scaled(RENDER_HEIGHT, percent), percent);
    return 0;
}

static void change_size(int percent)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool held = g_title->hold();

    sceKernelUsleep(GPU_IDLE_US);
    set_size(percent);
    *(volatile uint32_t*)(base + g_title->shared_depth) = 0;

    g_missed = 0;
    g_replay = true;
    g_title->rebuild();
    g_replay = false;

    if (g_title->luminance_passes)
        *(volatile int32_t*)(base + g_title->luminance_passes) = luminance_passes(scaled(RENDER_WIDTH, percent), scaled(RENDER_HEIGHT, percent));

    if (held)
        g_title->release();

    g_percent = percent;
    log_info("graphics", "Render resolution: %dx%d (%d%%)", scaled(RENDER_WIDTH, percent), scaled(RENDER_HEIGHT, percent), percent);

    if (g_missed)
        log_warning("graphics", "%u render buffers did not fit in the memory they had", (unsigned)g_missed);
}

static bool recorded()
{
    for (int step = 0; step < g_title->steps; ++step)
        if (g_steps[step].empty())
            return false;

    return true;
}

void iw_render_scale_frame()
{
    if (!g_live || !recorded())
        return;

    const uintptr_t dvar = iw_dvar_find(IW_RENDER_SCALE_DVAR);
    char value[IW_GRAPHICS_VALUE];

    if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)) || atoi(value) <= 0)
        return;

    int percent = allowed(atoi(value));

    if (percent > g_limit)
    {
        if (g_refused != percent)
            log_info("graphics", "Render resolution: %d%% needs vid_restart", percent);

        g_refused = percent;
        percent = g_limit;
    }
    else
    {
        g_refused = 0;
    }

    const bool settled = percent == g_chosen;
    g_chosen = percent;

    if (!settled || percent == g_percent || *(const volatile int32_t*)((uintptr_t)get_base_address() + g_title->remote_updates))
        return;

    change_size(percent);
}

bool iw_render_scale_install(const iw_render_size_t* title)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    g_title = title;

    if (!hook_mid("R_SetRenderSize", base + title->R_SetRenderSize, R_SetRenderSize_d))
    {
        log_warning("graphics", "the render resolution cannot be changed");
        return false;
    }

    g_live = title->steps <= STEPS_MAX && HOOK(PMem_AllocFromSource_NoDebug, base + g_iw->PMem_AllocFromSource_NoDebug) && title->install();

    if (!g_live)
        log_warning("graphics", "the render resolution only changes with vid_restart");

    return true;
}
