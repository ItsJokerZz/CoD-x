#include "includes.hpp"

static constexpr int BACKGROUND_PRIORITY = 750;
static constexpr size_t STACK_ALIGN = 0x4000;

struct sw_version_t
{
    uint64_t size;
    char     text[0x1C];
    uint32_t version;
    uint64_t reserved;
};

using sw_version_fn_t = int (*)(sw_version_t* version);

extern "C" int sceKernelGetSystemSwVersion(sw_version_t* version);
extern "C" int sysctlbyname(const char* name, void* old, size_t* old_size, const void* value, size_t value_size);

int run_thread(void* (*entry)(void*), const char* name)
{
    int ret;
    ScePthread thread;

    ret = scePthreadCreate(&thread, nullptr, entry, nullptr, name);
    if (ret != SCE_OK)
        return ret;

    ret = scePthreadJoin(thread, nullptr);
    if (ret != SCE_OK)
        return ret;

    return SCE_OK;
}

bool thread_start(ScePthread* thread, void* (*entry)(void*), const char* name, size_t stack, bool detached)
{
    ScePthreadAttr attr;

    if (scePthreadAttrInit(&attr) != SCE_OK)
        return false;

    void* own_stack = nullptr;

    if (stack && !detached && g_game_detected && g_game == game::T7)
        own_stack = arena_spare_alloc(stack + STACK_ALIGN);

    if (own_stack)
        scePthreadAttrSetstack(&attr, (void*)(((uintptr_t)own_stack + STACK_ALIGN - 1) & ~(uintptr_t)(STACK_ALIGN - 1)), stack);
    else if (stack)
        scePthreadAttrSetstacksize(&attr, stack);

    if (detached)
        scePthreadAttrSetdetachstate(&attr, SCE_PTHREAD_CREATE_DETACHED);

    const bool started = crash_thread_create(scePthreadCreate, thread, &attr, entry, nullptr, name) == SCE_OK;

    scePthreadAttrDestroy(&attr);

    if (!started && own_stack)
        arena_spare_free(own_stack);

    return started;
}

static volatile int g_background_failures = 0;

static int create_background(ScePthread* thread, void* (*entry)(void*), const char* name, void* stack, size_t stack_size)
{
    ScePthreadAttr attr;
    const int init = scePthreadAttrInit(&attr);

    if (init != SCE_OK)
        return init;

    if (stack && stack_size)
        scePthreadAttrSetstack(&attr, stack, stack_size);
    else if (stack_size)
        scePthreadAttrSetstacksize(&attr, stack_size);

    scePthreadAttrSetdetachstate(&attr, SCE_PTHREAD_CREATE_JOINABLE);

    const int result = crash_thread_create(scePthreadCreate, thread, &attr, entry, nullptr, name);

    scePthreadAttrDestroy(&attr);

    return result;
}

bool thread_start_background(ScePthread* thread, void* (*entry)(void*), const char* name, void* stack, size_t stack_size)
{
    const int created = create_background(thread, entry, name, stack, stack_size);

    if (created != SCE_OK)
    {
        if (__sync_fetch_and_add(&g_background_failures, 1) < 8)
            log_warning("threads", "%s could not start (0x%08x)", name, (uint32_t)created);

        return false;
    }

    scePthreadSetprio(*thread, BACKGROUND_PRIORITY);
    scePthreadSetaffinity(*thread, SCE_KERNEL_CPUMASK_7CPU_ALL);

    return true;
}

int ids_find(const uint32_t* ids, int count, uint32_t id)
{
    return sorted_find(count, id, [ids](int index) { return ids[index]; });
}

int ids_sort_unique(uint32_t* ids, int count)
{
    if (count <= 0)
        return 0;

    qsort(ids, (size_t)count, sizeof(uint32_t), compare_u32);

    int unique = 0;

    for (int i = 0; i < count; ++i)
        if (!unique || ids[unique - 1] != ids[i])
            ids[unique++] = ids[i];

    return unique;
}

const char* platform_text()
{
    static char text[48];

    if (text[0])
        return text;

    sw_version_t info = {};
    info.size = sizeof(info);

    const bool ps5 = is_ps5();
    const char* const console = ps5 ? "PS5" : "PS4";
    const sw_version_fn_t prospero = ps5 ? (sw_version_fn_t)find_kernel_symbol("sceKernelGetProsperoSystemSwVersion") : nullptr;
    const int result = prospero ? prospero(&info) : sceKernelGetSystemSwVersion(&info);

    uint32_t kernel = 0;
    size_t kernel_size = sizeof(kernel);

    if (ps5 && sysctlbyname("kern.sdk_version", &kernel, &kernel_size, nullptr, 0) == 0 && kernel)
        snprintf(text, sizeof(text), "%s firmware %x.%02x", console, kernel >> 24, (kernel >> 16) & 0xFF);
    else if (result == SCE_OK && prospero && info.text[0])
        snprintf(text, sizeof(text), "%s firmware %.*s", console, (int)strnlen(info.text, sizeof(info.text)), info.text);
    else if (result == SCE_OK && info.version)
        snprintf(text, sizeof(text), "%s firmware %x.%02x", console, info.version >> 24, (info.version >> 16) & 0xFF);
    else
        snprintf(text, sizeof(text), "%s", console);

    return text;
}

bool is_ps5()
{
    static int cached = -1;

    if (cached >= 0)
        return cached == 1;

    SceKernelStat st;
    char path[160];
    bool found = false;

    const char* word = sceKernelGetFsSandboxRandomWord();

    if (word && word[0])
    {
        snprintf(path, sizeof(path), "/%s/%s", word, PS5_MARKER);
        found = sceKernelStat(path, &st) == SCE_OK;
    }

    if (!found)
    {
        snprintf(path, sizeof(path), "/system/%s", PS5_MARKER);
        found = sceKernelStat(path, &st) == SCE_OK;
    }

    cached = found ? 1 : 0;
    return found;
}

void* find_kernel_symbol(const char* name)
{
    void* address = nullptr;

    if (sceKernelDlsym(KERNEL_MODULE, name, &address) != SCE_OK)
        return nullptr;

    return address;
}

void* find_kernel_import(const void* import)
{
    module_table_t table;

    modules_collect(&table);

    const module_range_t* const kernel = module_find(table, import_target((uintptr_t)&sceKernelUsleep));
    const uintptr_t target = import_target((uintptr_t)import);

    if (!kernel || target < kernel->text_start || target >= kernel->text_end)
        return nullptr;

    return (void*)target;
}

void* find_symbol_nth(const char* name, int index)
{
    int32_t handles[MODULES_MAX];
    size_t count = 0;
    int seen = 0;

    if (!name || sceKernelGetModuleList(handles, MODULES_MAX, &count) != SCE_OK)
        return nullptr;

    for (size_t i = 0; i < count && i < (size_t)MODULES_MAX; ++i)
    {
        void* address = nullptr;

        if (sceKernelDlsym(handles[i], name, &address) != SCE_OK || !address)
            continue;

        if (seen++ == index)
            return address;
    }

    return nullptr;
}

void notify(const char* format, ...)
{
    using send_t = int (*)(int device, void* request, size_t size, int block);
    static send_t send = nullptr;

    NotificationRequest request{};

    va_list args;
    va_start(args, format);
    vsnprintf(request.message, sizeof(request.message), format, args);
    va_end(args);

    request.type = NOTIFICATION_REQUEST;
    request.target_id = -1;
    request.use_icon_image_uri = 1;
    snprintf(request.icon_uri, sizeof(request.icon_uri), "%s", NOTIFICATION_ICON);

    if (!send)
        send = (send_t)find_kernel_symbol("sceKernelSendNotificationRequest");

    if (send)
        send(0, &request, sizeof(request), 0);
    else
        sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

int compare_u32(const void* a, const void* b)
{
    const uint32_t x = *(const uint32_t*)a;
    const uint32_t y = *(const uint32_t*)b;

    return x < y ? -1 : (x > y ? 1 : 0);
}

int compare_u64(const void* a, const void* b)
{
    const uint64_t x = *(const uint64_t*)a;
    const uint64_t y = *(const uint64_t*)b;

    return x < y ? -1 : (x > y ? 1 : 0);
}
