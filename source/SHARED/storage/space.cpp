#include "includes.hpp"
#include <sys/signal.h>

extern "C" int getpid();

using set_action_t = int (*)(int, const struct sigaction*, struct sigaction*);

static constexpr uint64_t CALL_STATFS = 396;
static constexpr uint8_t WRAPPER_TAIL[] = { 0x49, 0x89, 0xCA, 0x0F, 0x05 };
static constexpr size_t WRAPPER_TAIL_AT = 7;
static constexpr int REMOVE_PASSES = 3;
static constexpr size_t REMOVE_PATH = 512;

struct file_system_t
{
    uint32_t version;
    uint32_t type;
    uint64_t flags;
    uint64_t block;
    uint64_t io_size;
    uint64_t blocks;
    uint64_t unused;
    int64_t  available;
    uint8_t  other[224];
    char     kind[16];
    char     from[88];
    char     on[88];
    uint8_t  spare[256];
};

static_assert(offsetof(file_system_t, kind) == 280);

__attribute__((naked, noinline)) static int64_t kernel_call(uint64_t, uint64_t, uint64_t, uintptr_t)
{
    __asm__ volatile("movq %rdx, %rax\n\tjmpq *%rcx");
}

static uintptr_t kernel_entry()
{
    static uintptr_t entry = 0;
    static bool tried = false;

    if (tried)
        return entry;

    const uintptr_t wrapper = (uintptr_t)find_kernel_import((const void*)&getpid);

    if (!is_ps5() && wrapper && readable(wrapper + WRAPPER_TAIL_AT, sizeof(WRAPPER_TAIL)) && !memcmp((const void*)(wrapper + WRAPPER_TAIL_AT), WRAPPER_TAIL, sizeof(WRAPPER_TAIL)))
        entry = wrapper + WRAPPER_TAIL_AT;
    else
        log_info("space", "free space can't be read on this console");

    tried = true;

    return entry;
}

static bool file_system(const char* path, file_system_t* out)
{
    const uintptr_t entry = kernel_entry();
    const set_action_t set_action = (set_action_t)find_kernel_import((const void*)&sigaction);
    struct sigaction ignored;
    struct sigaction before;

    memset(out, 0, sizeof(*out));
    memset(&ignored, 0, sizeof(ignored));
    ignored.sa_handler = SIG_IGN;

    if (!entry || !set_action || set_action(SIGSYS, &ignored, &before) != 0)
        return false;

    const int result = (int)kernel_call((uint64_t)path, (uint64_t)out, CALL_STATFS, entry);

    set_action(SIGSYS, &before, nullptr);

    return !result && out->block;
}

static bool note_entry(const char*, bool, void* user)
{
    *(bool*)user = true;

    return false;
}

static bool connected(const char* path, const char* parent)
{
    SceKernelStat here;
    SceKernelStat above;
    bool filled = false;

    dir_each(path, note_entry, &filled);

    return filled || (sceKernelStat(path, &here) == SCE_OK && sceKernelStat(parent, &above) == SCE_OK && here.st_dev != above.st_dev);
}

bool drive_space(const char* path, drive_space_t* out)
{
    file_system_t here;
    file_system_t above;
    char parent[SANDBOX_PATH_SIZE];

    memset(out, 0, sizeof(*out));
    str_copy(parent, sizeof(parent), path);

    char* const slash = strrchr(parent, '/');

    if (slash)
        slash[slash == parent ? 1 : 0] = 0;

    if (!file_system(path, &here))
    {
        out->mounted = !sandbox_is_external(path) || connected(path, parent);
        return false;
    }

    out->available = here.available > 0 ? (uint64_t)here.available * here.block : 0;
    out->small_files = str_contains_nocase(here.kind, "msdos") || str_contains_nocase(here.kind, "fat32");
    out->mounted = !sandbox_is_external(path) || !file_system(parent, &above) || strcmp(here.on, above.on) || strcmp(here.from, above.from);

    return true;
}

struct remove_walk_t
{
    const char* dir;
    int         failures;
};

static bool remove_entry(const char* name, bool is_dir, void* user)
{
    remove_walk_t* const walk = (remove_walk_t*)user;
    char path[REMOVE_PATH];

    if (snprintf(path, sizeof(path), "%s/%s", walk->dir, name) >= (int)sizeof(path))
        ++walk->failures;
    else if (is_dir)
        walk->failures += remove_folder(path);
    else if (!file_remove(path))
        ++walk->failures;

    return true;
}

int remove_folder(const char* path)
{
    remove_walk_t walk = { path, 0 };

    for (int pass = 0; pass < REMOVE_PASSES; ++pass)
    {
        walk.failures = 0;
        dir_each(path, remove_entry, &walk);

        if (sceKernelRmdir(path) == SCE_OK || !dir_exists(path))
            return 0;
    }

    return walk.failures ? walk.failures : 1;
}
