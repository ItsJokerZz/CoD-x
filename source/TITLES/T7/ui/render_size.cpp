#include "TITLES/T7/includes.hpp"

static constexpr char RENDER_DVAR[] = "r_sceneResolutionMultiplier";
static constexpr int PERCENT_NATIVE = 100;
static constexpr int PERCENT_MAX = 200;
static constexpr int SCENE_WIDTH = 1920;
static constexpr int SCENE_HEIGHT = 1080;
static constexpr int SCENE_WIDTH_ALIGN = 8;
static constexpr int SCENE_HEIGHT_ALIGN = 2;
static constexpr int OUTPUT_4K = 2160;
static constexpr int32_t UHD_MODE_1080P = 0;
static constexpr uint64_t POOL_PRO = 0x19710000;
static constexpr uint64_t POOL_PER_SCENE = 300ull * 1024 * 1024;
static constexpr uint64_t POOL_ALIGN = 2ull * 1024 * 1024;

static int g_percent = PERCENT_NATIVE;
static int g_limit = PERCENT_NATIVE;
static int g_most = PERCENT_NATIVE;

static void read_saved_percent(const console_args_t& args, void* user)
{
    if (args.argc >= 2 && str_equals_nocase(args.argv[0], RENDER_DVAR))
        *(int*)user = atoi(args.argv[1]);
}

static int saved_percent()
{
    char path[256];
    int32_t user = 0;
    int percent = 0;
    const bool opened = sceUserServiceGetInitialUser(&user) < 0 && sceUserServiceInitialize(nullptr) >= 0;
    const bool found = t7_user_file(0, T7_GRAPHICS_FILE, path, sizeof(path));

    if (opened)
        sceUserServiceTerminate();

    if (found)
        console_config_each(path, read_saved_percent, &percent);
    else
        log_warning("graphics", "the saved render resolution was not read, no user is signed in yet");

    return percent;
}

static int scaled(int size, int align)
{
    return (size * g_percent + 50 * align) / (100 * align) * align;
}

int t7_render_max()
{
    return g_most;
}

int t7_render_limit()
{
    return g_limit;
}

static size_t extra_bytes(int percent)
{
    const uint64_t native = (uint64_t)PERCENT_NATIVE * PERCENT_NATIVE;
    const uint64_t wanted = (uint64_t)percent * percent;

    if (percent <= PERCENT_NATIVE)
        return 0;

    return (size_t)((POOL_PER_SCENE * (wanted - native) / native + POOL_ALIGN - 1) & ~(POOL_ALIGN - 1));
}

size_t t7_render_fit(size_t spare)
{
    g_most = PERCENT_NATIVE;

    if (sceKernelIsNeoMode())
        while (g_most < PERCENT_MAX && extra_bytes(g_most + 1) <= spare)
            ++g_most;

    if (g_percent > g_most)
    {
        log_warning("graphics", "There is not enough memory for %d%% render resolution, it is set to %d%%. Extra memory in nexHEN allows more", g_percent, g_most);
        g_percent = g_most;
    }

    return extra_bytes(g_percent);
}

static uintptr_t size_buffer_pool(hook_context_t* context)
{
    uint64_t extra = extra_bytes(g_percent);

    if (context->r15 > POOL_PRO)
        extra = extra > POOL_PER_SCENE ? extra - POOL_PER_SCENE : 0;

    context->r15 += extra;
    return 0;
}

static uintptr_t size_scene(hook_context_t* context)
{
    if (g_percent <= PERCENT_NATIVE)
        return 0;

    const uintptr_t base = (uintptr_t)get_base_address();

    if (*(const uint16_t*)(base + t7_addr::drawing::outputHeight) == OUTPUT_4K)
    {
        const uintptr_t mode = *(const uintptr_t*)(base + t7_addr::drawing::r_uhdMode);

        if (mode && readable(mode, T7_DVAR_CURRENT + sizeof(int32_t)))
            *(volatile int32_t*)(mode + T7_DVAR_CURRENT) = UHD_MODE_1080P;
    }

    context->rcx = (uint32_t)scaled(SCENE_WIDTH, SCENE_WIDTH_ALIGN);
    context->rdx = (uint32_t)scaled(SCENE_HEIGHT, SCENE_HEIGHT_ALIGN);
    g_limit = g_percent;

    log_info("graphics", "Render resolution: %dx%d (%d%%), %u MB more for render buffers", (int)context->rcx, (int)context->rdx, g_percent,
        (unsigned)(extra_bytes(g_percent) >> 20));
    return 0;
}

void t7_render_reserve()
{
    if (!sceKernelIsNeoMode())
        return;

    const int percent = saved_percent();

    if (percent <= PERCENT_NATIVE)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();

    if (!hook_mid("PMem_Init_renderTargetPool", base + t7_addr::memory::PMem_Init_renderTargetPool, size_buffer_pool))
    {
        log_warning("graphics", "the render resolution cannot go above 100%%");
        return;
    }

    g_percent = percent < PERCENT_MAX ? percent : PERCENT_MAX;

    if (!hook_mid("R_Init_displaySize", base + t7_addr::drawing::R_Init_displaySize, size_scene))
    {
        g_percent = PERCENT_NATIVE;
        log_warning("graphics", "the render resolution cannot go above 100%%");
    }
}
