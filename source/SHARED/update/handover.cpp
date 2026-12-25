#include "includes.hpp"

static constexpr size_t PATH_SIZE = 128;
static constexpr char TRIAL_FILE[] = "latest.txt";
static constexpr size_t TRIAL_MAX = 48;
static constexpr int TRIAL_STARTS = 2;
static constexpr uint64_t SETTLED_US = 15ull * 1000 * 1000;
static constexpr uint32_t HANDOVER_MAGIC = 0x4F484358;
static constexpr uintptr_t PAGE = 0x4000;
static constexpr int LEFT_NO = 1;
static constexpr int LEFT_YES = 2;

using unmap_t = int (*)(void*, size_t);

struct trial_t
{
    release_t release;
    int       starts;
};

struct handover_t
{
    uint32_t  magic;
    release_t from;
};

extern "C" uint8_t __codx_stay_end[] __attribute__((visibility("hidden")));
extern "C" uint8_t __end_of_text[] __attribute__((visibility("hidden")));
extern "C" uint8_t __codx_title_bss[] __attribute__((visibility("hidden")));
extern "C" uint8_t __end_of_data[] __attribute__((visibility("hidden")));

static volatile int g_left = LEFT_NO;
static bool g_leaving = false;
static bool g_unsettled = false;
static release_t g_from;

static bool settings_path(char* out, size_t size)
{
    return data_root_path(out, size, CONSOLE_CONFIG_FILE);
}

static void read_setting(const console_args_t& args, void* user)
{
    if (args.argc >= 2 && str_equals_nocase(console_arg(args, 0), UPDATE_SETTING))
        *(bool*)user = atoi(console_arg(args, 1)) != 0;
}

bool update_enabled()
{
    char path[PATH_SIZE];
    bool enabled = true;

    if (settings_path(path, sizeof(path)))
        console_config_each(path, read_setting, &enabled);

    return enabled;
}

bool update_enable(bool enabled)
{
    char path[PATH_SIZE];
    char line[64];

    snprintf(line, sizeof(line), "%s \"%d\"", UPDATE_SETTING, enabled ? 1 : 0);

    return settings_path(path, sizeof(path)) && console_config_set_in(path, UPDATE_SETTING, line);
}

static bool trial_path(char* out, size_t size)
{
    return data_root_path(out, size, TRIAL_FILE);
}

static bool trial_read(trial_t* out)
{
    char path[PATH_SIZE];
    size_t size = 0;

    *out = {};

    if (!trial_path(path, sizeof(path)))
        return false;

    char* const text = (char*)file_read_all(path, TRIAL_MAX, &size);

    if (!text)
        return false;

    char line[TRIAL_MAX + 1] = {};

    memcpy(line, text, size < TRIAL_MAX ? size : TRIAL_MAX);
    codx_free(text);

    char* const space = strchr(line, ' ');

    if (!space)
        return false;

    *space = 0;
    out->starts = atoi(space + 1);

    return release_parse(line, &out->release);
}

static bool trial_write(const trial_t& trial)
{
    char path[PATH_SIZE];
    char line[TRIAL_MAX];
    const int length = snprintf(line, sizeof(line), "%d.%02d.%d %d\n", trial.release.major, trial.release.minor, trial.release.build, trial.starts);

    return length > 0 && length < (int)sizeof(line) && trial_path(path, sizeof(path)) && file_write(path, line, (size_t)length);
}

bool update_refused(const release_t& release)
{
    trial_t trial;

    return trial_read(&trial) && trial.starts >= TRIAL_STARTS && trial.release.major == release.major && trial.release.minor == release.minor;
}

static bool hand_over()
{
    char path[PATH_SIZE];

    if (!data_root_path(path, sizeof(path), UPDATE_FILE) || !file_exists(path) || !update_enabled())
        return false;

    const release_t running = release_running();
    release_t saved = {};
    const bool known = release_in_file(path, &saved);
    const int order = known ? release_compare(saved, running) : -1;

    if (order < 0)
    {
        file_remove(path);
        log_info("update", "%s was removed, %s", path, known ? "the installed CoD-x is newer" : "it is not a CoD-x release");
        return false;
    }

    if (!order)
        return false;

    trial_t trial;

    if (!trial_read(&trial) || release_compare(trial.release, saved))
        trial = { saved, 0 };

    if (trial.starts >= TRIAL_STARTS)
    {
        file_remove(path);
        log_warning("update", "CoD-x v%d.%02d build %d was removed, the game did not get through its start with it", saved.major, saved.minor, saved.build);
        return false;
    }

    ++trial.starts;

    if (!trial_write(trial))
    {
        log_warning("update", "%s is not used, its first start could not be noted down", path);
        return false;
    }

    const handover_t handover = { HANDOVER_MAGIC, running };
    const int handle = sceKernelLoadStartModule(path, sizeof(handover), &handover, 0, nullptr, nullptr);

    if (handle <= 0)
    {
        log_warning("update", "%s could not be started (0x%08X), the installed CoD-x is used", path, (unsigned)handle);
        return false;
    }

    return true;
}

bool update_handover()
{
    log_hold_thread(true);
    g_leaving = hand_over();

    if (!g_leaving)
        log_hold_thread(false);

    return g_leaving;
}

void update_receive(size_t size, const void* args)
{
    handover_t handover;

    if (!args || size != sizeof(handover))
        return;

    memcpy(&handover, args, sizeof(handover));

    if (handover.magic != HANDOVER_MAGIC)
        return;

    g_from = handover.from;
    g_unsettled = true;
}

static void trial_passed()
{
    char path[PATH_SIZE];

    g_unsettled = false;

    if (trial_path(path, sizeof(path)))
        file_remove(path);
}

void update_took_over()
{
    if (!g_unsettled)
        return;

    log_info("update", "This is the downloaded CoD-x, it took over from v%d.%02d build %d", g_from.major, g_from.minor, g_from.build);

    if (g_game == game::Unsupported)
        trial_passed();
}

void update_settle()
{
    if (!g_unsettled || sceKernelGetProcessTime() < SETTLED_US)
        return;

    size_t free = 0;

    trial_passed();
    sceKernelAvailableFlexibleMemorySize(&free);
    log_info("update", "The start went well, %u KB of memory are free", (unsigned)(free / 1024));
}

UPDATE_STAYS bool update_left()
{
    return g_left != LEFT_NO;
}

UPDATE_STAYS int update_leave(int result)
{
    if (!g_leaving)
        return result;

    const unmap_t unmap = (unmap_t)import_target((uintptr_t)&sceKernelMunmap);

    if (!unmap)
        return result;

    const uintptr_t text = (uintptr_t)__codx_stay_end;
    const uintptr_t text_end = (uintptr_t)__end_of_text;
    const uintptr_t data = (uintptr_t)__codx_title_bss;
    const uintptr_t data_end = ((uintptr_t)__end_of_data + PAGE - 1) & ~(PAGE - 1);

    g_left = LEFT_YES;
    unmap((void*)text, ((text_end + PAGE - 1) & ~(PAGE - 1)) - text);
    unmap((void*)data, data_end - data);

    return result;
}
