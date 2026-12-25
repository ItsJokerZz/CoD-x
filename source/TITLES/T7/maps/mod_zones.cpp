#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr const char* MODE_MOD_ZONES[] = { "zm_mod", "mp_mod", "cp_mod" };
static constexpr const char* ALL_MOD_ZONES[] = { "core_mod", "zm_mod", "mp_mod", "cp_mod" };
static constexpr uint32_t SESSION_MODE_MASK = 0xF;
static constexpr uint32_t LOCALIZED_ZONE = 0x8000000;
static constexpr uint64_t MOD_PRIORITY = 1150;
static constexpr uint64_t MOD_SCRIPT_PRIORITY = 1210;
static constexpr uint64_t MAP_SCRIPT_PRIORITY = 1200;
static constexpr uint32_t RANK_SHIFT = 29;
static constexpr uint32_t RANK_MAX = 3;
static constexpr int ZONE_RECORDS_MAX = 64;
static constexpr int ZONE_RECORDS_KEPT = 12;
static constexpr size_t ZONE_RECORD_SIZE = 176;
static constexpr size_t ZONE_RECORD_FLAGS = 4;
static constexpr uint32_t LEVEL_ZONES = 0x100;
static constexpr char FRONTEND_LEVEL[] = "core_frontend";
static constexpr char PC_LIBRARY[] = "T7Overcharged";

struct mod_files_t
{
    char  dir[288];
    int   owners[MOD_ZONE_COUNT];
    int   first;
    int   files;
    int   index;
    bool* library;
};

struct active_mod_t
{
    char path[SANDBOX_PATH_SIZE + 64];
    int  owners[MOD_ZONE_COUNT];
    char zones[MOD_ZONE_COUNT][16];
    bool library;
};

volatile int32_t t7_usermap::g_script_linker = 0;
void* t7_usermap::DB_FastFilePriority_s = nullptr;
static active_mod_t g_active[T7_MODS_MAX];
static int g_active_count = 0;
static t7_mod_list_t g_menu_mods = {};
static bool g_menus_loaded = true;
static volatile uint32_t g_failed = 0;

uint64_t t7_usermap::DB_FastFilePriority_d(HOOK_ARGS)
{
    const uint32_t flags = (uint32_t)a1;
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const bool script = g_script_linker && g_script_linker == scePthreadGetthreadid() && caller > game_offset(t7_addr::assets::DB_LinkXAssetEntry) &&
                        caller < game_offset(t7_addr::assets::DB_LinkXAssetEntry_end);

    if (flags & MOD_ZONE_MARK)
    {
        const uint64_t priority = (script ? MOD_SCRIPT_PRIORITY : MOD_PRIORITY) + 2 * (RANK_MAX - ((flags >> RANK_SHIFT) & RANK_MAX)) + 1;

        return flags & LOCALIZED_ZONE ? priority - 1 : priority;
    }

    if (script && flags == LEVEL_ZONES)
        return MAP_SCRIPT_PRIORITY;

    return ((hook_passthrough_t)DB_FastFilePriority_s)(HOOK_FORWARD);
}

static int mod_zone_kind(const char* zone)
{
    for (int i = 0; i < MOD_ZONE_COUNT; ++i)
        if (!strcasecmp(zone, ALL_MOD_ZONES[i]))
            return i;

    return -1;
}

static const char* after_number(const char* name, int* index)
{
    *index = 0;

    if ((name[0] != 'm' && name[0] != 'M') || name[1] < '1' || name[1] > '9')
        return name;

    const char* at = name + 1;
    int number = 0;

    while (*at >= '0' && *at <= '9' && at < name + 3)
        number = number * 10 + (*at++ - '0');

    if (*at != '_' || number < 2 || number > T7_MODS_MAX)
        return name;

    *index = number - 1;

    return at + 1;
}

bool t7_usermap::mod_zone_name(const char* zone)
{
    int index = 0;

    return zone && mod_zone_kind(after_number(zone, &index)) >= 0;
}

static bool has_language(const char* name)
{
    if (strlen(name) <= LANGUAGE_PREFIX || name[2] != '_')
        return false;

    char stem[96];

    stem_of(name + LANGUAGE_PREFIX, stem, sizeof(stem));

    return mod_zone_kind(stem) >= 0;
}

int t7_usermap::mod_of_zone(const char* zone, char* plain, size_t size)
{
    int index = 0;
    const char* inner = after_number(zone, &index);
    bool language = false;

    if (mod_zone_kind(inner) < 0 && strlen(zone) > LANGUAGE_PREFIX && zone[2] == '_')
    {
        language = true;
        inner = after_number(zone + LANGUAGE_PREFIX, &index);
    }

    if (mod_zone_kind(inner) < 0 || index >= g_active_count)
        return -1;

    if (plain)
        snprintf(plain, size, "%.*s%s", language ? (int)LANGUAGE_PREFIX : 0, zone, inner);

    return index;
}

bool t7_usermap::stacked_name(int index, const char* name, char* out, size_t size)
{
    if (index <= 0)
        return str_copy(out, size, name);

    if (has_language(name))
        return snprintf(out, size, "%.*sm%d_%s", (int)LANGUAGE_PREFIX, name, index + 1, name + LANGUAGE_PREFIX) < (int)size;

    return snprintf(out, size, "m%d_%s", index + 1, name) < (int)size;
}

int t7_usermap::active_mods()
{
    return g_active_count;
}

const char* t7_usermap::active_mod_name(int index)
{
    return index >= 0 && index < g_active_count ? base_name(g_active[index].path) : "";
}

static int file_zone_kind(const char* name)
{
    char stem[96];

    stem_of(name, stem, sizeof(stem));

    const int kind = mod_zone_kind(stem);

    return kind >= 0 || strlen(stem) <= LANGUAGE_PREFIX || stem[2] != '_' ? kind : mod_zone_kind(stem + LANGUAGE_PREFIX);
}

static void take_file(const char* dir, const char* leaf, const char* name, int owner)
{
    usermap_file_t* file = nullptr;

    for (int i = 0; i < g_file_count; ++i)
        if (g_files[i].mod && !strcasecmp(g_files[i].name, name))
            return;

    for (int i = 0; i < g_file_count && !file; ++i)
        if (g_files[i].mod && !g_files[i].name[0])
            file = &g_files[i];

    if (!file)
    {
        file = add_file(dir, name, leaf);

        if (file)
        {
            file->owner = owner;
            file->mod = true;
        }

        return;
    }

    snprintf(file->path, sizeof(file->path), "%s/%s", dir, leaf);
    file->owner = owner;
    file->opened = false;
    __sync_synchronize();
    str_copy(file->name, sizeof(file->name), name);

    if (is_sound_file(name))
        forget_bank_ids();
}

static bool each_zone_file(const char* name, bool is_dir, void* user)
{
    mod_files_t* const mod = (mod_files_t*)user;

    if (!is_dir && str_starts_with_nocase(name, PC_LIBRARY))
        *mod->library = true;

    if (is_dir || !(ends_nocase(name, FASTFILE_EXT) || ends_nocase(name, PATCH_EXT) || ends_nocase(name, XPAK_EXT)))
        return true;

    const int kind = file_zone_kind(name);

    if (kind < 0 || mod->owners[kind] < 0)
        return true;

    char served[96];

    if (stacked_name(mod->index, name, served, sizeof(served)))
    {
        take_file(mod->dir, name, served, mod->owners[kind]);
        ++mod->files;
    }

    return true;
}

static bool each_sound_file(const char* name, bool is_dir, void* user)
{
    mod_files_t* const mod = (mod_files_t*)user;

    if (is_dir || !is_sound_file(name))
        return true;

    char served[96];

    if (stacked_name(mod->index, name, served, sizeof(served)))
    {
        take_file(mod->dir, name, served, mod->first);
        ++mod->files;
    }

    return true;
}

static bool each_sound_language(const char* name, bool is_dir, void* user)
{
    mod_files_t* const mod = (mod_files_t*)user;

    if (!is_dir)
        return true;

    mod_files_t language = *mod;

    if (snprintf(language.dir, sizeof(language.dir), "%s/%s", mod->dir, name) >= (int)sizeof(language.dir))
        return true;

    dir_each(language.dir, each_sound_file, &language);
    mod->files = language.files;

    return true;
}

static bool drop_files()
{
    bool dropped = false;
    bool sounds = false;

    for (int i = 0; i < g_file_count; ++i)
    {
        usermap_file_t& file = g_files[i];

        if (!file.mod || !file.name[0])
            continue;

        sounds = sounds || is_sound_file(file.name);
        file.name[0] = 0;
        dropped = true;
    }

    if (sounds)
        forget_bank_ids();

    return dropped;
}

static const usermap_t* mod_in(const char* folder)
{
    for (int i = 0; i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].folder, folder))
            return &g_maps[i];

    return nullptr;
}

const char* t7_usermaps_mod_path(const char* folder)
{
    static char path[SANDBOX_PATH_SIZE + 64];

    for (int i = 0; folder && folder[0] && i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].folder, folder))
        {
            snprintf(path, sizeof(path), "%s/%s", g_maps[i].root, g_maps[i].folder);
            return path;
        }

    return nullptr;
}

bool t7_usermaps_mod_loaded()
{
    return g_active_count != 0;
}

const char* t7_usermaps_active_mod()
{
    for (int i = 0; i < g_active_count; ++i)
        if (g_active[i].library)
            return active_mod_name(i);

    return active_mod_name(0);
}

static void find_zones(const usermap_t& mod, int* owners)
{
    for (int k = 0; k < MOD_ZONE_COUNT; ++k)
        owners[k] = -1;

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& zone = g_maps[i];
        const int kind = zone.mod && !zone.deleted && !strcmp(zone.root, mod.root) && !strcmp(zone.folder, mod.folder) ? mod_zone_kind(zone.name) : -1;

        if (kind >= 0)
            owners[kind] = i;
    }
}

static void register_files(const usermap_t& mod, active_mod_t& active, int index)
{
    char zone_dir[sizeof(active.path) + 8];
    mod_files_t files = {};

    snprintf(zone_dir, sizeof(zone_dir), "%s/%s", active.path, ZONE_SUBFOLDER);
    memcpy(files.owners, active.owners, sizeof(files.owners));
    files.first = (int)(&mod - g_maps);
    files.index = index;
    files.library = &active.library;

    for (const char* dir : { (const char*)active.path, (const char*)zone_dir })
    {
        str_copy(files.dir, sizeof(files.dir), dir);
        dir_each(files.dir, each_zone_file, &files);
        snprintf(files.dir, sizeof(files.dir), "%s/%s", dir, SOUND_SUBFOLDER);
        dir_each(files.dir, each_sound_language, &files);
    }

    log_info("maps", "Mod %d is %s (%d files)", index + 1, active.path, files.files);
}

static bool set_active(const t7_mod_list_t& chosen)
{
    static active_mod_t wanted[T7_MODS_MAX];
    const usermap_t* mods[T7_MODS_MAX];
    int count = 0;

    for (int i = 0; i < chosen.count; ++i)
    {
        const usermap_t* const mod = mod_in(chosen.names[i]);

        if (!mod)
            continue;

        active_mod_t& active = wanted[count];

        memset(&active, 0, sizeof(active));
        snprintf(active.path, sizeof(active.path), "%s/%s", mod->root, mod->folder);
        find_zones(*mod, active.owners);

        for (int k = 0; k < MOD_ZONE_COUNT; ++k)
            stacked_name(count, ALL_MOD_ZONES[k], active.zones[k], sizeof(active.zones[k]));

        mods[count++] = mod;
    }

    bool same = count == g_active_count;

    for (int i = 0; i < count && same; ++i)
        same = !strcmp(wanted[i].path, g_active[i].path) && !memcmp(wanted[i].owners, g_active[i].owners, sizeof(wanted[i].owners));

    if (same)
        return false;

    drop_files();
    memcpy(g_active, wanted, sizeof(g_active));
    __sync_synchronize();
    g_active_count = count;

    for (int i = 0; i < count; ++i)
        register_files(*mods[i], g_active[i], i);

    return true;
}

static int records_free()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int count = *(const int32_t*)(base + t7_addr::assets::g_zoneCount);
    int kept = 0;

    for (int i = 0; i < count && i < ZONE_RECORDS_MAX; ++i)
        if (!(*(const uint32_t*)(base + t7_addr::assets::g_zones + ZONE_RECORD_SIZE * (size_t)i + ZONE_RECORD_FLAGS) & (LEVEL_ZONES | MOD_ZONE_MARK)))
            ++kept;

    return ZONE_RECORDS_MAX - ZONE_RECORDS_KEPT - kept;
}

static bool frontend(const char* level)
{
    return level && !strcasecmp(level, FRONTEND_LEVEL);
}

static void menu_mods(const t7_mod_list_t& chosen, t7_mod_list_t* out)
{
    out->count = 0;

    for (int i = 0; i < chosen.count; ++i)
    {
        const usermap_t* const mod = mod_in(chosen.names[i]);
        int owners[MOD_ZONE_COUNT];

        if (!mod)
            continue;

        find_zones(*mod, owners);

        for (int k = 0; k < MOD_ZONE_COUNT; ++k)
            if (owners[k] >= 0)
            {
                t7_mods_add(out, mod->folder);
                break;
            }
    }
}

bool t7_usermap::menu_mods_loaded()
{
    return g_menus_loaded && g_menu_mods.count != 0;
}

bool t7_usermaps_mod_chosen()
{
    t7_mod_list_t chosen;

    t7_mods_chosen(&chosen);

    for (int i = 0; i < chosen.count; ++i)
        if (mod_in(chosen.names[i]))
            return true;

    return false;
}

void t7_usermaps_menus_wanted(t7_mod_list_t* out)
{
    t7_mod_list_t chosen;

    t7_mods_chosen(&chosen);
    menu_mods(chosen, out);
}

bool t7_usermaps_menus_current()
{
    t7_mod_list_t wanted;

    t7_usermaps_menus_wanted(&wanted);

    return !g_menus_loaded || t7_mods_same(wanted, g_menu_mods);
}

static constexpr const char* MODE_COMMONS[] = { "zm_common", "mp_common", "cp_common" };

int t7_usermap::menu_mode_of(const char* zone)
{
    for (int i = 0; zone && i < (int)(sizeof(MODE_COMMONS) / sizeof(MODE_COMMONS[0])); ++i)
        if (!strcasecmp(zone, MODE_COMMONS[i]))
            return i;

    return -1;
}

bool t7_usermaps_mod_failed(const char* zone)
{
    const int index = mod_of_zone(zone, nullptr, 0);

    if (index < 0 || index >= T7_MODS_MAX)
        return false;

    __sync_fetch_and_or(&g_failed, 1u << index);

    return true;
}

bool t7_usermap::drop_failed_mods()
{
    const uint32_t failed = __sync_lock_test_and_set(&g_failed, 0);

    if (!failed)
        return false;

    t7_mod_list_t chosen;
    bool dropped = false;

    t7_mods_chosen(&chosen);

    for (int i = 0; i < g_active_count; ++i)
    {
        if (!(failed & (1u << i)) || !t7_mods_remove(&chosen, active_mod_name(i)))
            continue;

        notify("CoD-x: %s did not load and is turned off", active_mod_name(i));
        dropped = true;
    }

    if (dropped)
        t7_mods_choose(chosen);

    return dropped;
}

int t7_usermap::mod_level_zones(const char* level, int menu_mode, mod_zone_t* out, int max, bool* changed, bool* pc)
{
    const uint32_t session = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::client::sessionModes) & SESSION_MODE_MASK;
    const bool menus = frontend(level);
    const uint32_t mode = menus ? (uint32_t)menu_mode : session;
    t7_mod_list_t chosen = {};
    int records = records_free();
    int count = 0;

    *pc = false;

    if (menus)
        t7_download_menus_load();

    g_failed = 0;

    t7_mods_chosen(&chosen);
    *changed = set_active(chosen);
    forget_menu_files();
    forget_claims();
    outdate_menu_scripts();
    g_menus_loaded = menus;
    g_menu_mods.count = 0;

    if (menus)
        menu_mods(chosen, &g_menu_mods);

    const char* const wanted[MOD_LEVEL_ZONES] = { ALL_MOD_ZONES[0], mode < MODE_COUNT ? MODE_MOD_ZONES[mode] : nullptr };

    for (int i = 0; i < g_active_count; ++i)
    {
        for (const char* zone : wanted)
        {
            const int kind = zone ? mod_zone_kind(zone) : -1;

            if (kind < 0 || g_active[i].owners[kind] < 0 || !zone_file_named(g_active[i].zones[kind]))
                continue;

            if (records < MOD_LEVEL_ZONES || count >= max)
            {
                log_warning("maps", "The game has no room for %s from the mod %s", zone, active_mod_name(i));
                continue;
            }

            records -= MOD_LEVEL_ZONES;
            *pc = *pc || !g_maps[g_active[i].owners[kind]].ported;
            out[count].name = g_active[i].zones[kind];
            out[count].mark = MOD_ZONE_MARK | (((uint32_t)i < RANK_MAX ? (uint32_t)i : RANK_MAX) << RANK_SHIFT);
            ++count;
            log_info("maps", "%s loads with %s from the mod %s", zone, level, active_mod_name(i));
        }
    }

    return count;
}
