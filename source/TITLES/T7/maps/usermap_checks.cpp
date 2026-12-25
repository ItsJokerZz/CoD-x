#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr double BYTES_PER_MB = 1024.0 * 1024.0;
static constexpr size_t CHECK_STACK = 1024 * 1024;
static constexpr char ERROR_FILE[] = "codx/usermaps";
static constexpr int32_t ERR_DROP = 2;

static volatile bool g_check_running = false;
static uint8_t g_check_stack[CHECK_STACK] __attribute__((aligned(16 * 1024)));
static ScePthread g_check_thread;
static bool g_check_started = false;

static bool zone_walk(const usermap_t& map, char* reason, size_t size);

static bool trial_one(const usermap_t& map, const char* zone, const char* path, char* reason, size_t size)
{
    char why[sizeof(map.status)];

    if (t7_zoneload_trial(zone, path, why, sizeof(why)))
        return true;

    log_warning("maps", "%s can't load yet: %s can't be converted: %s", map.name, zone, why);
    snprintf(reason, size, "%s does not convert: %s", zone, why);
    return false;
}

static bool trial_convert(const usermap_t& map, char* reason, size_t size)
{
    reason[0] = 0;

    for (int i = 0; i < g_file_count; ++i)
    {
        char stem[96];

        if (!ends_nocase(g_files[i].name, FASTFILE_EXT))
            continue;

        stem_of(g_files[i].name, stem, sizeof(stem));

        if (is_localized_of(stem, map.name) && !trial_one(map, stem, g_files[i].path, reason, size))
            return false;
    }

    return trial_one(map, map.name, map.zone_path, reason, size);
}

bool t7_usermap::zone_ready(const usermap_t& map, char* reason, size_t size)
{
    if (map.check_state == CHECK_DONE)
    {
        str_copy(reason, size, map.status);
        return map.ready;
    }

    return zone_walk(map, reason, size);
}

static void* check_thread(void*)
{
    for (int i = 0; i < g_map_count; ++i)
    {
        usermap_t& map = g_maps[i];

        if (map.mod || map.deleted || map.check_state != CHECK_NONE)
            continue;

        map.check_state = CHECK_RUNNING;

        char reason[sizeof(map.status)];
        const bool ready = zone_walk(map, reason, sizeof(reason));

        str_copy(map.status, sizeof(map.status), reason);
        map.ready = ready;
        __sync_synchronize();
        map.check_state = CHECK_DONE;
        __sync_fetch_and_add(&g_generation, 1);
    }

    __sync_synchronize();
    g_check_running = false;
    return nullptr;
}

static bool g_check_failed = false;

void t7_usermap::start_checks()
{
    if (g_check_running || g_check_failed)
        return;

    bool waiting = false;

    for (int i = 0; i < g_map_count && !waiting; ++i)
        waiting = !g_maps[i].mod && !g_maps[i].deleted && g_maps[i].check_state == CHECK_NONE;

    if (!waiting)
        return;

    if (g_check_started)
    {
        scePthreadJoin(g_check_thread, nullptr);
        g_check_started = false;
    }

    g_check_running = true;

    if (!(g_check_started = thread_start_background(&g_check_thread, check_thread, "codx_usermap_check", g_check_stack, sizeof(g_check_stack))))
    {
        g_check_running = false;
        g_check_failed = true;

        for (int i = 0; i < g_map_count; ++i)
        {
            if (g_maps[i].mod || g_maps[i].deleted || g_maps[i].check_state != CHECK_NONE)
                continue;

            g_maps[i].ready = true;
            __sync_synchronize();
            g_maps[i].check_state = CHECK_DONE;
        }

        __sync_fetch_and_add(&g_generation, 1);
        log_warning("maps", "Couldn't check the PC maps, they are checked when they load");
    }
}

static constexpr uint64_t QUICK_CHECK_MAX = 64ull * 1024 * 1024;

static bool zone_walk(const usermap_t& map, char* reason, size_t size)
{
    if (!map.scan.ok || !map.zone_path[0])
    {
        str_copy(reason, size, map.scan.ok ? "its main zone file is missing" : map.scan.error);
        return false;
    }

    if (map.scan.platform == ZONE_PLATFORM_PS4)
    {
        reason[0] = 0;
        return true;
    }

    const uint64_t needed = t7_zoneload_needed(map.scan.zone_size);
    const uint64_t capacity = t7_zoneload_capacity();

    if (capacity && needed > capacity)
    {
        snprintf(reason, size, "its %.0f MB zone needs about %.0f MB to convert and the converter has %.0f MB",
            (double)map.scan.zone_size / BYTES_PER_MB, (double)needed / BYTES_PER_MB, (double)capacity / BYTES_PER_MB);
        log_warning("maps", "%s can't load yet: %s", map.name, reason);
        return false;
    }

    if (map.scan.zone_size > QUICK_CHECK_MAX)
    {
        reason[0] = 0;
        return true;
    }

    char error[ZONE_CHECK_ERROR_SIZE];
    const bool borrowed = t7_zoneload_borrow_block();
    const bool ready = t7_zone_check(map.zone_path, error, sizeof(error));

    if (borrowed)
        t7_zoneload_return_block();

    if (ready)
        return trial_convert(map, reason, size);

    log_warning("maps", "%s can't load yet: %s", map.name, error);
    str_copy(reason, size, error);

    return false;
}

void t7_usermap::stop_start(const usermap_t& map, const char* reason)
{
    log_warning("maps", "%s can't load yet: %s", map.name, reason);

    if (scePthreadGetthreadid() != g_main_thread)
    {
        notify("CoD-x: %s can't load yet: %s", map.name, reason);
        return;
    }

    ((com_error_t)((uintptr_t)get_base_address() + t7_addr::console::Com_Error))(ERROR_FILE, 0, ERR_DROP, "%s can't load yet: %s", map.title[0] ? map.title : map.name,
        reason);
}

static constexpr int LANGUAGE_COUNT = 23;
static constexpr size_t LANGUAGE_ENTRY = 32;
static constexpr size_t LANGUAGE_ZONE_PREFIX = 8;
static constexpr size_t LANGUAGE_SOUND_CODE = 16;
static constexpr char ZM_COMMON_SOUND_ALL[] = "all";

static uintptr_t language_entry()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t dvar = *(const uintptr_t*)(base + t7_addr::input::languageDvar);
    int32_t index = dvar ? ((int32_t (*)(uintptr_t))(base + t7_addr::input::Dvar_Int))(dvar) : 0;

    if (index < 0 || index >= LANGUAGE_COUNT)
        index = 0;

    return base + t7_addr::maps::languageTable + (uintptr_t)index * LANGUAGE_ENTRY;
}

const char* t7_usermaps_language()
{
    return *(const char* const*)language_entry();
}

void t7_usermap::game_language(const char** zone_prefix, const char** sound_code)
{
    const uintptr_t entry = language_entry();
    *zone_prefix = *(const char* const*)(entry + LANGUAGE_ZONE_PREFIX);
    *sound_code = *(const char* const*)(entry + LANGUAGE_SOUND_CODE);
}

static bool zone_file_found(const sandbox_path_t* roots, int count, const char* relative)
{
    char path[SANDBOX_PATH_SIZE + 96];

    for (int i = 0; i < count; ++i)
        if (snprintf(path, sizeof(path), "%s/%s", roots[i].path, relative) < (int)sizeof(path) && file_exists(path))
            return true;

    return false;
}

static bool zm_common_ready(char* missing, size_t size)
{
    static sandbox_path_t roots[MAP_ROOTS_MAX];
    const int count = zone_roots(roots, MAP_ROOTS_MAX, "");
    const char* prefix = "en_";
    const char* code = "en";

    game_language(&prefix, &code);

    char files[8][96];
    snprintf(files[0], sizeof(files[0]), "%s%s", ZM_COMMON_ZONE, FASTFILE_EXT);
    snprintf(files[1], sizeof(files[1]), "%s%s", ZM_COMMON_ZONE, XPAK_EXT);
    snprintf(files[2], sizeof(files[2]), "%s%s%s", prefix, ZM_COMMON_ZONE, FASTFILE_EXT);
    snprintf(files[3], sizeof(files[3]), "%s%s%s", prefix, ZM_COMMON_ZONE, XPAK_EXT);
    snprintf(files[4], sizeof(files[4]), "%s/%s/%s.%s%s", SOUND_SUBFOLDER, ZM_COMMON_SOUND_ALL, ZM_COMMON_ZONE, ZM_COMMON_SOUND_ALL, SOUND_LIST_EXT);
    snprintf(files[5], sizeof(files[5]), "%s/%s/%s.%s%s", SOUND_SUBFOLDER, ZM_COMMON_SOUND_ALL, ZM_COMMON_ZONE, ZM_COMMON_SOUND_ALL, SOUND_STREAM_EXT);
    snprintf(files[6], sizeof(files[6]), "%s/%s/%s.%s%s", SOUND_SUBFOLDER, code, ZM_COMMON_ZONE, code, SOUND_LIST_EXT);
    snprintf(files[7], sizeof(files[7]), "%s/%s/%s.%s%s", SOUND_SUBFOLDER, code, ZM_COMMON_ZONE, code, SOUND_STREAM_EXT);

    size_t used = 0;
    int last_group = -1;
    missing[0] = 0;

    for (int i = 0; i < 8; ++i)
    {
        if (zone_file_found(roots, count, files[i]) || used >= size)
            continue;

        const int group = i < 4 ? 0 : (i < 6 ? 1 : 2);
        const char* const gap = last_group >= 0 && group != last_group ? "\n" : "";

        used += (size_t)snprintf(missing + used, size - used, "%s\n../%s/%s", gap, ZONE_SUBFOLDER, files[i]);
        last_group = group;
    }

    return !missing[0];
}

bool t7_usermap::zm_common_stop(const usermap_t& map)
{
    if (strncasecmp(map.name, ZM_MAP_PREFIX, sizeof(ZM_MAP_PREFIX) - 1))
        return false;

    scan_zone_overrides();

    char missing[768];

    if (zm_common_ready(missing, sizeof(missing)))
        return false;

    const localize_entry_t* const text = localize_find("CODX_ZM_COMMON_MISSING");
    const char* const lead = text && text->value ? text->value : "Zombies custom maps need the zm_levelcommon files in the CoD-x zone folder. Missing:";

    log_error("maps", "%s can't load, these files are missing:%s", map.name, missing);

    if (scePthreadGetthreadid() != g_main_thread)
    {
        notify("CoD-x: %s%s", lead, missing);
        return false;
    }

    ((com_error_t)((uintptr_t)get_base_address() + t7_addr::console::Com_Error))(ERROR_FILE, 0, ERR_DROP, "%s%s", lead, missing);
    return true;
}
