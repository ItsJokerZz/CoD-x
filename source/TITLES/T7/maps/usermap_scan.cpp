#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

struct refresh_scan_t
{
    const char* root;
    int         added;
};

struct folder_scan_t
{
    char       dir[288];
    char       map[64];
    usermap_t* owner;
};

static constexpr char PC_ZONE_TAG[] = "-pc";
static constexpr const char* MOD_ZONES[] = { "core_mod", "mp_mod", "zm_mod", "cp_mod" };

int t7_usermap::g_override_count = 0;
int t7_usermap::g_override_sounds = 0;

static bool is_map_stem(const char* stem)
{
    for (const char* prefix : MAP_PREFIXES)
        if (str_starts_with_nocase(stem, prefix))
            return true;

    return false;
}

bool t7_usermap::is_localized_of(const char* stem, const char* map)
{
    const size_t length = strlen(stem);

    return length > LANGUAGE_PREFIX && stem[2] == '_' && !strcasecmp(stem + LANGUAGE_PREFIX, map);
}

static bool is_patch_zone_of(const char* stem, const char* map)
{
    const size_t length = strlen(map);

    if (!strncasecmp(stem, map, length) && !strcasecmp(stem + length, PATCH_ZONE_SUFFIX))
        return true;

    return strlen(stem) > LANGUAGE_PREFIX && stem[2] == '_' && !strncasecmp(stem + LANGUAGE_PREFIX, map, length) &&
           !strcasecmp(stem + LANGUAGE_PREFIX + length, PATCH_ZONE_SUFFIX);
}

static bool find_map_name(const char* name, bool is_dir, void* user)
{
    folder_scan_t* const scan = (folder_scan_t*)user;
    char stem[96];

    if (is_dir || !ends_nocase(name, FASTFILE_EXT))
        return true;

    stem_of(name, stem, sizeof(stem));

    for (const char* zone : MOD_ZONES)
        if (!strcasecmp(stem, zone))
            return true;

    if (is_map_stem(stem) && (!scan->map[0] || strlen(stem) < strlen(scan->map)))
        str_copy(scan->map, sizeof(scan->map), stem);

    return true;
}

static void own_file(usermap_file_t* file, const usermap_t* map)
{
    if (file && map)
        file->owner = (int)(map - g_maps);
}

static bool register_map_file(const char* name, bool is_dir, void* user)
{
    folder_scan_t* const scan = (folder_scan_t*)user;
    usermap_t* const map = scan->owner;
    char stem[96];

    if (is_dir)
        return true;

    stem_of(name, stem, sizeof(stem));

    if (ends_nocase(name, FASTFILE_EXT))
    {
        if (!strcasecmp(stem, map->name))
        {
            snprintf(map->zone_path, sizeof(map->zone_path), "%s/%s", scan->dir, name);
            own_file(add_file(scan->dir, name), map);
        }
        else if (is_localized_of(stem, map->name) || is_patch_zone_of(stem, map->name))
            own_file(add_file(scan->dir, name), map);
    }
    else if (ends_nocase(name, PATCH_EXT) && !strcasecmp(stem, map->name))
        own_file(add_file(scan->dir, name), map);
    else if (ends_nocase(name, XPAK_EXT) && (str_starts_with_nocase(stem, map->name) || (strlen(stem) > LANGUAGE_PREFIX && stem[2] == '_' && str_starts_with_nocase(stem + LANGUAGE_PREFIX, map->name))))
        own_file(add_file(scan->dir, name), map);

    return true;
}

struct sound_scan_t
{
    char       dir[288];
    usermap_t* owner;
};

bool t7_usermap::is_sound_file(const char* name)
{
    return ends_nocase(name, SOUND_LIST_EXT) || ends_nocase(name, SOUND_STREAM_EXT);
}

static bool add_sound_file(const char* name, bool is_dir, void* user)
{
    sound_scan_t* const scan = (sound_scan_t*)user;

    if (is_dir || !is_sound_file(name) || (!scan->owner && file_named_early(name)))
        return true;

    if (!scan->owner)
        ++g_override_sounds;

    usermap_file_t* const added = add_file(scan->dir, name);

    if (added && scan->owner)
        added->owner = (int)(scan->owner - g_maps);

    return true;
}

static bool add_sound_language(const char* name, bool is_dir, void* user)
{
    const sound_scan_t* const scan = (const sound_scan_t*)user;

    if (!is_dir)
        return true;

    sound_scan_t language;

    snprintf(language.dir, sizeof(language.dir), "%s/%s", scan->dir, name);
    language.owner = scan->owner;
    dir_each(language.dir, add_sound_file, &language);

    return true;
}

static bool official_zone_installed(const char* name);

static bool pc_copy_of_console_zone(const char* dir, const char* name, char* served, size_t size)
{
    const size_t length = strlen(name);
    const size_t ext = sizeof(FASTFILE_EXT) - 1;
    char stem[96];
    char path[320];

    if (!ends_nocase(name, FASTFILE_EXT) || length <= ext || length - ext >= sizeof(stem))
        return false;

    snprintf(stem, sizeof(stem), "%.*s", (int)(length - ext), name);

    if (!official_zone_installed(stem) || snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path) || t7_zone_file_ported(path))
        return false;

    return snprintf(served, size, "%s%s%s", stem, PC_ZONE_TAG, FASTFILE_EXT) < (int)size;
}

static bool add_zone_override(const char* name, bool is_dir, void* user)
{
    const char* const dir = (const char*)user;

    if (is_dir || !(ends_nocase(name, FASTFILE_EXT) || ends_nocase(name, PATCH_EXT) || ends_nocase(name, XPAK_EXT)))
        return true;

    char served[128];
    const bool pc_copy = pc_copy_of_console_zone(dir, name, served, sizeof(served));
    const char* const listed = pc_copy ? served : name;

    if (file_named_early(listed))
        return true;

    usermap_file_t* const file = add_file(dir, listed);

    if (!file)
        return true;

    if (pc_copy)
        snprintf(file->path, sizeof(file->path), "%s/%s", dir, name);

    file->replaces_stock = !pc_copy;
    ++g_override_count;

    return true;
}

static constexpr int OFFICIAL_DLC_FOLDERS = 7;
static const char* const DLC_IN_BASE_ZONE[] = { "zm_castle" };

static bool dlc_in_base_zone(const char* name)
{
    for (const char* dlc : DLC_IN_BASE_ZONE)
        if (!strcasecmp(dlc, name))
            return true;

    return false;
}

static bool official_base_zone_installed(const char* name)
{
    char path[256];

    return snprintf(path, sizeof(path), "/app0/zone/%s.ff", name) < (int)sizeof(path) && file_exists(path);
}

bool t7_usermap::standard_map(const char* name)
{
    return !dlc_in_base_zone(name) && official_base_zone_installed(name);
}

static bool official_zone_installed(const char* name)
{
    char path[256];

    if (official_base_zone_installed(name))
        return true;

    for (int dlc = 0; dlc < OFFICIAL_DLC_FOLDERS; ++dlc)
        if (snprintf(path, sizeof(path), "/app0/dlc%02d/zone/%s.ff", dlc, name) < (int)sizeof(path) && file_exists(path))
            return true;

    return false;
}

static constexpr int RENAME_TRIES = 99;

static bool rename_to_map(const char* root, const char* folder, const char* map, char* renamed, size_t size)
{
    char from[288];
    char to[288];

    snprintf(from, sizeof(from), "%s/%s", root, folder);

    for (int n = 1; n <= RENAME_TRIES; ++n)
    {
        if (n == 1)
            snprintf(renamed, size, "%s", map);
        else
            snprintf(renamed, size, "%s (%d)", map, n);

        snprintf(to, sizeof(to), "%s/%s", root, renamed);

        if (dir_exists(to) || file_exists(to))
            continue;

        const int result = sceKernelRename(from, to);

        if (result == SCE_OK)
        {
            log_info("maps", "Renamed %s/%s to %s", root, folder, renamed);
            return true;
        }

        log_warning("maps", "Couldn't rename %s/%s to %s (0x%08x)", root, folder, renamed, (uint32_t)result);
        return false;
    }

    return false;
}

static bool add_usermap(const char* root, const char* folder)
{
    folder_scan_t scan;
    char zone_dir[288];
    char renamed[64];

    memset(&scan, 0, sizeof(scan));
    snprintf(scan.dir, sizeof(scan.dir), "%s/%s", root, folder);
    snprintf(zone_dir, sizeof(zone_dir), "%s/%s", scan.dir, ZONE_SUBFOLDER);

    dir_each(scan.dir, find_map_name, &scan);
    dir_each(zone_dir, find_map_name, &scan);

    if (!scan.map[0])
        return false;

    if (numbers_only(folder) && rename_to_map(root, folder, scan.map, renamed, sizeof(renamed)))
    {
        folder = renamed;
        snprintf(scan.dir, sizeof(scan.dir), "%s/%s", root, folder);
        snprintf(zone_dir, sizeof(zone_dir), "%s/%s", scan.dir, ZONE_SUBFOLDER);
    }

    int first_index = -1;

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& other = g_maps[i];

        if (!other.mod && !other.deleted && !strcmp(other.name, scan.map))
        {
            if (!strcmp(other.folder, folder) && !strcmp(other.root, root))
                return true;

            if (first_index < 0)
                first_index = i;
        }
    }

    usermap_t* const map = add_map();

    if (!map)
        return true;

    usermap_t* const first = first_index >= 0 ? &g_maps[first_index] : nullptr;

    str_copy(map->name, sizeof(map->name), scan.map);
    str_copy(map->id, sizeof(map->id), scan.map);
    str_copy(map->folder, sizeof(map->folder), folder);
    str_copy(map->root, sizeof(map->root), root);
    scan.owner = map;

    dir_each(scan.dir, register_map_file, &scan);

    folder_scan_t zone_scan = scan;

    str_copy(zone_scan.dir, sizeof(zone_scan.dir), zone_dir);
    dir_each(zone_scan.dir, register_map_file, &zone_scan);

    sound_scan_t sounds;

    snprintf(sounds.dir, sizeof(sounds.dir), "%s/%s", scan.dir, SOUND_SUBFOLDER);
    sounds.owner = map;
    dir_each(sounds.dir, add_sound_language, &sounds);
    read_workshop(map, scan.dir);
    map->ported = t7_zone_file_ported(map->zone_path);
    map->usb = sandbox_is_usb(root);

    if (first && map->ported != first->ported)
    {
        usermap_t* const kept = map->ported ? map : first;
        usermap_t* const dropped = kept == map ? first : map;

        forget_map(dropped);
        dropped->duplicate = true;
        return true;
    }

    if (first)
    {
        uint64_t mine = 0;
        uint64_t theirs = 0;
        const bool same_ugc = map->ugc[0] && first->ugc[0] && !strcmp(map->ugc, first->ugc);
        const bool same_size = map->zone_path[0] && first->zone_path[0] && file_size(map->zone_path, &mine) && file_size(first->zone_path, &theirs) && mine && mine == theirs;

        if (same_ugc || same_size)
        {
            map->deleted = true;
            map->duplicate = true;
            return true;
        }

        str_copy(map->id, sizeof(map->id), map->ugc[0] ? map->ugc : folder);

        for (int i = 0; i < g_map_count; ++i)
        {
            if (&g_maps[i] != map && !g_maps[i].deleted && !strcasecmp(g_maps[i].id, map->id))
            {
                snprintf(map->id, sizeof(map->id), "%s_%d", scan.map, (int)(map - g_maps));
                break;
            }
        }

        int listed = 0;

        for (int i = 0; i < g_map_count; ++i)
            if (!g_maps[i].mod && !g_maps[i].deleted && !strcmp(g_maps[i].name, scan.map))
                ++listed;

        char numbered[sizeof(map->title)];

        snprintf(numbered, sizeof(numbered), "%s (%d)", map->title, listed);
        str_copy(map->title, sizeof(map->title), numbered);

        for (size_t i = 0; i + 1 < sizeof(map->title_caps); ++i)
        {
            map->title_caps[i] = (char)toupper((unsigned char)map->title[i]);

            if (!map->title[i])
                break;
        }
    }

    return true;
}

static void add_mod(const char* root, const char* folder)
{
    char dirs[2][288];

    snprintf(dirs[0], sizeof(dirs[0]), "%s/%s", root, folder);
    snprintf(dirs[1], sizeof(dirs[1]), "%s/%s/%s", root, folder, ZONE_SUBFOLDER);

    const int start = g_map_count;

    for (const char* zone : MOD_ZONES)
    {
        for (const auto& dir : dirs)
        {
            char path[320];

            snprintf(path, sizeof(path), "%s/%s%s", dir, zone, FASTFILE_EXT);

            if (!file_exists(path))
                continue;

            bool known = false;

            for (int i = 0; i < g_map_count && !known; ++i)
                known = g_maps[i].mod && !strcmp(g_maps[i].root, root) && !strcmp(g_maps[i].folder, folder) && !strcmp(g_maps[i].name, zone);

            if (known)
                break;

            usermap_t* const map = add_map();

            if (!map)
                return;

            str_copy(map->name, sizeof(map->name), zone);
            str_copy(map->id, sizeof(map->id), folder);
            str_copy(map->folder, sizeof(map->folder), folder);
            str_copy(map->root, sizeof(map->root), root);
            str_copy(map->zone_path, sizeof(map->zone_path), path);
            map->mod = true;
            read_workshop(map, dirs[0]);

            if (!strcmp(map->title, map->name))
                str_copy(map->title, sizeof(map->title), folder);

            map->ported = t7_zone_file_ported(map->zone_path);
            map->usb = sandbox_is_usb(root);
            break;
        }
    }

    if (g_map_count == start)
        return;

    bool ported = false;

    for (int i = start; i < g_map_count; ++i)
        ported = ported || g_maps[i].ported;

    for (int i = 0; i < start; ++i)
    {
        const usermap_t& other = g_maps[i];

        if (!other.mod || other.deleted || !strcasecmp(other.root, root) || strcasecmp(other.folder, folder))
            continue;

        bool other_ported = false;

        for (int j = 0; j < start; ++j)
            if (g_maps[j].mod && !g_maps[j].deleted && !strcmp(g_maps[j].root, other.root) && !strcmp(g_maps[j].folder, other.folder))
                other_ported = other_ported || g_maps[j].ported;

        const bool replace = ported && !other_ported;
        const char* const dropped_root = replace ? other.root : root;
        char dropped_folder[sizeof(other.folder)];

        str_copy(dropped_folder, sizeof(dropped_folder), replace ? other.folder : folder);

        for (int j = 0; j < g_map_count; ++j)
            if (g_maps[j].mod && !g_maps[j].deleted && !strcmp(g_maps[j].root, dropped_root) && !strcmp(g_maps[j].folder, dropped_folder))
                g_maps[j].deleted = true;

        return;
    }
}

static bool known_folder(const char* root, const char* folder);

static void report_no_map(const char* root, const char* folder)
{
    log_info("maps", "%s/%s has no zm_, mp_ or cp_ map in it", root, folder);
}

bool t7_usermap::each_map_folder(const char* name, bool is_dir, void* user)
{
    const char* const root = (const char*)user;

    if (is_dir && !known_folder(root, name) && !add_usermap(root, name))
        report_no_map(root, name);

    return true;
}

bool t7_usermap::each_mod_folder(const char* name, bool is_dir, void* user)
{
    const char* const root = (const char*)user;

    if (!is_dir)
        return true;

    add_mod(root, name);

    if (!known_folder(root, name))
        add_usermap(root, name);

    return true;
}

void t7_usermap::scan_zone(usermap_t& map)
{
    t7_zone_scan(map.zone_path, &map.scan);

    if (!map.scan.ok)
        log_warning("maps", "%s can't be read: %s", map.name, map.scan.error);
}

static bool known_folder(const char* root, const char* folder)
{
    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && (!g_maps[i].deleted || g_maps[i].duplicate) && !strcmp(g_maps[i].root, root) && !strcmp(g_maps[i].folder, folder))
            return true;

    return false;
}

static bool each_new_map_folder(const char* name, bool is_dir, void* user)
{
    refresh_scan_t* const scan = (refresh_scan_t*)user;

    if (!is_dir || known_folder(scan->root, name))
        return true;

    const int before = g_map_count;

    if (!add_usermap(scan->root, name))
        report_no_map(scan->root, name);

    for (int i = before; i < g_map_count; ++i)
    {
        scan_zone(g_maps[i]);
        add_row(i);
        ++scan->added;
    }

    return true;
}

void t7_usermap::add_mod_folder(const char* root, const char* folder)
{
    const int before = g_map_count;

    each_mod_folder(folder, true, (void*)root);

    for (int i = before; i < g_map_count; ++i)
    {
        scan_zone(g_maps[i]);
        add_row(i);
    }
}

void t7_usermap::scan_zone_overrides()
{
    static sandbox_path_t found_zone_roots[MAP_ROOTS_MAX];
    const int zone_root_count = zone_roots(found_zone_roots, MAP_ROOTS_MAX, "");

    for (int i = 0; i < zone_root_count; ++i)
    {
        const int files_before = g_override_count;
        const int sounds_before = g_override_sounds;
        const char* const dir = found_zone_roots[i].path;
        sound_scan_t sounds = {};

        dir_each(dir, add_zone_override, (void*)dir);
        snprintf(sounds.dir, sizeof(sounds.dir), "%s/%s", dir, SOUND_SUBFOLDER);
        dir_each(sounds.dir, add_sound_language, &sounds);

        if (g_override_count != files_before || g_override_sounds != sounds_before)
            log_info("maps", "Using %d zone files and %d sound files from %s", g_override_count - files_before, g_override_sounds - sounds_before, dir);
    }
}

void t7_usermap::refresh_maps()
{
    char maps_root[256];
    refresh_scan_t scan = { maps_root, 0 };
    int removed = 0;

    for (int i = 0; i < g_map_count; ++i)
    {
        usermap_t& map = g_maps[i];

        if (!map.mod && !map.deleted && map.zone_path[0] && !file_exists(map.zone_path))
        {
            forget_map(&map);
            ++removed;
        }
    }

    sandbox_path_t roots[MAP_ROOTS_MAX];
    const int root_count = map_roots(roots, MAP_ROOTS_MAX);

    for (int i = 0; i < root_count; ++i)
    {
        str_copy(maps_root, sizeof(maps_root), roots[i].path);
        dir_each(maps_root, each_new_map_folder, &scan);
    }

    scan_pc_sources();
    scan_zone_overrides();

    if (scan.added || removed)
        log_info("maps", "%d PC maps added, %d removed", scan.added, removed);

    ++g_generation;
}
