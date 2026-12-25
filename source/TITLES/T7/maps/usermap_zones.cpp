#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/zonebuild.hpp"
#include "TITLES/T7/console/command_shared.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

using name_handler_t = const char* (*)(const uint64_t* header);

struct asset_watch_t
{
    volatile bool active;
    bool          quiet;
    int           thread;
    int           linked;
    uint32_t      counts[ZONE_TYPE_SLOTS];
    char          zone[96];
    char          last_type[48];
    char          last_name[128];
};

static constexpr uint64_t FS_OPEN_EXACT_PATH = 8;
static constexpr char SOUND_PATH_MARK[] = "zone/snd/";
static constexpr size_t ENTRY_SIZE = 16;
static constexpr size_t ENTRY_HEADER = 8;

static char g_script_map[96] = {};

static constexpr char PC_SCRIPT_ZONE[] = "zm_patch-pc";
static constexpr size_t REPORT_LINE = 900;

void* t7_usermap::FS_FileOpen_s = nullptr;
void* t7_usermap::DB_ValidateXFileHeader_s = nullptr;
void* t7_usermap::DB_LinkXAssetEntry_s = nullptr;
static asset_watch_t g_watch;
static volatile int g_loader_thread = 0;

static void append(char* line, size_t size, size_t* used, int type, uint32_t count)
{
    if (*used >= size)
        return;

    const int wrote = *used ? snprintf(line + *used, size - *used, ", %s %u", t7_zone_type_name(type), count) : snprintf(line, size, "%s %u", t7_zone_type_name(type), count);

    if (wrote > 0)
        *used += (size_t)wrote;
}

static const char* zone_relative(const char* path)
{
    const char* folder = (const char*)((uintptr_t)get_base_address() + t7_addr::assets::zoneFolder);
    const size_t length = strnlen(folder, 260);

    if (!length || length >= 260)
        return nullptr;

    const auto slash = [](char c) { return c == '/' || c == '\\'; };

    while (*folder)
    {
        if (slash(*folder))
        {
            if (!slash(*path))
                return nullptr;

            while (slash(*folder))
                ++folder;

            while (slash(*path))
                ++path;

            continue;
        }

        if (*folder++ != *path++)
            return nullptr;
    }

    if (!slash(*path))
        return nullptr;

    while (slash(*path))
        ++path;

    return path;
}

static void watch_summary(char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (int type = 0; type < ZONE_TYPE_SLOTS; ++type)
        if (g_watch.counts[type])
            append(out, size, &used, type, g_watch.counts[type]);
}

static void watch_stop()
{
    if (!g_watch.active || scePthreadGetthreadid() != g_watch.thread)
        return;

    g_watch.active = false;
    t7_lui_zone_scripts_report();
}

static bool is_pc_zone(const char* zone);
static bool is_pc_map_or_patch_zone(const char* zone);
static void map_of_zone(const char* zone, char* out, size_t size);

static void watch_start(const char* file_name)
{
    watch_stop();

    memset(&g_watch, 0, sizeof(g_watch));
    stem_of(file_name, g_watch.zone, sizeof(g_watch.zone));
    str_copy(g_watch.last_type, sizeof(g_watch.last_type), "none");
    g_watch.thread = scePthreadGetthreadid();
    __sync_synchronize();
    g_watch.active = true;
}

static void asset_name(int32_t type, const uint64_t* header, char* out, size_t size)
{
    str_copy(out, size, "?");

    if (type < 0 || type >= ZONE_TYPE_COUNT || !*header || !readable((uintptr_t)*header, sizeof(uint64_t)))
        return;

    const uintptr_t slot = (uintptr_t)get_base_address() + t7_addr::assets::DB_XAssetGetNameHandler + (uintptr_t)type * sizeof(uintptr_t);
    const name_handler_t handler = (name_handler_t)*(const uintptr_t*)slot;

    if (handler)
        read_text(out, size, (uintptr_t)handler(header));
}

static void note_asset(uintptr_t entry)
{
    ++g_watch.linked;

    if (!readable(entry, ENTRY_SIZE))
    {
        str_copy(g_watch.last_type, sizeof(g_watch.last_type), "unreadable entry");
        g_watch.last_name[0] = 0;
    }
    else
    {
        const int32_t type = *(const int32_t*)entry;

        if (type >= 0 && type < ZONE_TYPE_SLOTS)
            ++g_watch.counts[type];

        str_copy(g_watch.last_type, sizeof(g_watch.last_type), t7_zone_type_name(type));
        asset_name(type, (const uint64_t*)(entry + ENTRY_HEADER), g_watch.last_name, sizeof(g_watch.last_name));
    }
}

static constexpr int32_t TECHSET_ASSET = 8;
static constexpr size_t ASSET_NAME_SIZE = 128;

static char g_loading_zone[ZONE_HEADER_NAME_SIZE] = "";

static void learn_techset(uintptr_t entry)
{
    if (!entry || !readable(entry, ENTRY_SIZE) || *(const int32_t*)entry != TECHSET_ASSET)
        return;

    char name[ASSET_NAME_SIZE];

    asset_name(TECHSET_ASSET, (const uint64_t*)(entry + ENTRY_HEADER), name, sizeof(name));
    zb_game_techset_seen(name, g_loading_zone);
}

void* t7_usermap::R_SetCodeImageTexture_s = nullptr;

static constexpr uint32_t CODE_IMAGE_COUNT = 99;
static constexpr size_t CONTEXT_CODE_IMAGE_SET = 6016;
static constexpr size_t CONTEXT_CODE_IMAGE_SET_STRIDE = 6;
static constexpr size_t CONTEXT_CODE_IMAGES = 4432;
static constexpr size_t CONTEXT_CODE_IMAGES_ALT = 5224;
static constexpr size_t IMAGE_LOW_MIP_FLAG = 164;
static constexpr size_t IMAGE_TEXTURE = 168;
static constexpr size_t IMAGE_LOW_MIP_TEXTURE = 200;
static constexpr uint64_t IMAGE_POINTER_MIN = 0x10000;
static constexpr uint64_t IMAGE_POINTER_END = 0x0000800000000000ull;

static bool code_image_set(uint64_t image)
{
    return image >= IMAGE_POINTER_MIN && image < IMAGE_POINTER_END;
}

uint64_t t7_usermap::R_SetCodeImageTexture_d(HOOK_ARGS)
{
    const uint32_t index = (uint32_t)a4;

    const bool unset = a1 && index < CODE_IMAGE_COUNT && !*(const uint8_t*)(a1 + CONTEXT_CODE_IMAGE_SET + CONTEXT_CODE_IMAGE_SET_STRIDE * (uint64_t)index) &&
                       !code_image_set(*(const uint64_t*)(a1 + CONTEXT_CODE_IMAGES + 8 * (uint64_t)index)) &&
                       !code_image_set(*(const uint64_t*)(a1 + CONTEXT_CODE_IMAGES_ALT + 8 * (uint64_t)index));

    if (unset)
    {
        const uintptr_t base = (uintptr_t)get_base_address();
        uint64_t image = *(const uint64_t*)(base + t7_addr::drawing::rgClearImage);

        if (!image)
            image = *(const uint64_t*)(base + t7_addr::drawing::rgBlackImage);

        if (image)
        {
            const uint64_t texture = image + (*(const uint8_t*)(image + IMAGE_LOW_MIP_FLAG) ? IMAGE_LOW_MIP_TEXTURE : IMAGE_TEXTURE);

            return ((hook_passthrough_t)(base + t7_addr::drawing::R_SetTexture))(a1, a2, a3, texture, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
        }
    }

    return ((hook_passthrough_t)R_SetCodeImageTexture_s)(HOOK_FORWARD);
}

static constexpr int32_t GFX_WORLD_ASSET = 16;
static constexpr int32_t RAWFILE_ASSET = 47;
static constexpr size_t GFX_WORLD_UMBRA_PRIME_DEPTH = 0xD9;

static void clear_umbra_prime_depth(uintptr_t entry)
{
    if (!entry || !readable(entry, ENTRY_SIZE) || *(const int32_t*)entry != GFX_WORLD_ASSET)
        return;

    const uint64_t* const header = (const uint64_t*)(entry + ENTRY_HEADER);
    char name[ASSET_NAME_SIZE];
    char map_name[ZONE_HEADER_NAME_SIZE];

    asset_name(GFX_WORLD_ASSET, header, name, sizeof(name));
    stem_of(base_name(name), map_name, sizeof(map_name));

    const usermap_t* const map = map_named(map_name);

    if (!map || map->console_copy == 1 || !readable(*header, GFX_WORLD_UMBRA_PRIME_DEPTH + 1))
        return;

    uint8_t* const prime_depth = (uint8_t*)*header + GFX_WORLD_UMBRA_PRIME_DEPTH;

    if (*prime_depth)
        *prime_depth = 0;
}

uint64_t t7_usermap::DB_LinkXAssetEntry_d(HOOK_ARGS)
{
    if (g_watch.active && a1 && scePthreadGetthreadid() == g_watch.thread)
        note_asset((uintptr_t)a1);

    if (a1)
        t7_asset_room(*(const int32_t*)a1, *(const uintptr_t*)(a1 + ENTRY_HEADER));

    learn_techset((uintptr_t)a1);
    clear_umbra_prime_depth((uintptr_t)a1);

    if (g_watch.active && a1 && scePthreadGetthreadid() == g_watch.thread && readable((uintptr_t)a1, ENTRY_SIZE) && *(const int32_t*)a1 == RAWFILE_ASSET)
    {
        lua_file_t* const file = *(lua_file_t* const*)(a1 + ENTRY_HEADER);

        t7_lui_outlive_zone(file);
        note_menu_file(g_watch.zone, file);
    }

    const bool hidden = g_watch.active && a1 && scePthreadGetthreadid() == g_watch.thread && readable((uintptr_t)a1, ENTRY_SIZE) &&
                        own_asset(g_watch.zone, *(const int32_t*)a1, *(const uint64_t*)(a1 + ENTRY_HEADER));
    const bool map_script = !hidden && g_watch.active && a1 && scePthreadGetthreadid() == g_watch.thread && readable((uintptr_t)a1, ENTRY_HEADER + sizeof(uint64_t)) &&
                            *(const int32_t*)a1 == SCRIPT_ASSET_TYPE &&
                            (is_pc_map_or_patch_zone(g_watch.zone) || !strcasecmp(g_watch.zone, PC_SCRIPT_ZONE));
    const uint64_t header = map_script ? *(const uint64_t*)(a1 + ENTRY_HEADER) : 0;
    const bool script = g_custom_level && a1 && *(const int32_t*)a1 == SCRIPT_ASSET_TYPE;

    if (script)
        g_script_linker = scePthreadGetthreadid();

    const uint64_t result = ((hook_passthrough_t)DB_LinkXAssetEntry_s)(HOOK_FORWARD);

    if (script)
        g_script_linker = 0;

    if (header && readable(header, SCRIPT_TREE_SIZE))
    {
        char name[SCRIPT_PATH_SIZE];
        char owner[ZONE_HEADER_NAME_SIZE];

        asset_name(SCRIPT_ASSET_TYPE, &header, name, sizeof(name));

        if (g_script_map[0])
            str_copy(owner, sizeof(owner), g_script_map);
        else
            map_of_zone(g_watch.zone, owner, sizeof(owner));

        remember_script(owner, name, (const void*)header, mod_zone_name(g_watch.zone));
        t7_detours_note(name, (uintptr_t)header);
    }

    return result;
}

static bool is_pc_zone(const char* zone)
{
    for (int i = 0; i < g_map_count; ++i)
        if (!strcasecmp(g_maps[i].name, zone))
            return true;

    return false;
}

static void map_of_zone(const char* zone, char* out, size_t size)
{
    const size_t length = strlen(zone);
    const size_t suffix = sizeof(PATCH_ZONE_SUFFIX) - 1;

    str_copy(out, size, zone);

    if (length > suffix && length < size && !strcasecmp(zone + length - suffix, PATCH_ZONE_SUFFIX))
        out[length - suffix] = 0;
}

static bool is_pc_map_or_patch_zone(const char* zone)
{
    if (mod_zone_name(zone))
        return true;

    const size_t length = strlen(zone);
    const size_t suffix = sizeof(PATCH_ZONE_SUFFIX) - 1;
    const size_t stem = length > suffix && !strcasecmp(zone + length - suffix, PATCH_ZONE_SUFFIX) ? length - suffix : length;

    for (int i = 0; i < g_map_count; ++i)
        if (strlen(g_maps[i].name) == stem && !strncasecmp(g_maps[i].name, zone, stem))
            return true;

    return false;
}

void t7_usermap::sound_bank_failed(const char* file, int32_t line, int32_t code, const char* format, const char* bank, const char* zone, const char* game_language, const char* sound_language)
{
    if (zone && readable((uintptr_t)zone, 1) && (is_pc_zone(zone) || zone_file_named(zone)))
    {
        log_warning("maps", "%s: sound bank %s (%s) didn't load, some sounds will be missing", zone, bank ? bank : "?", sound_language ? sound_language : "?");
        return;
    }

    ((com_error_t)((uintptr_t)get_base_address() + t7_addr::console::Com_Error))(file, line, code, format, bank, zone, game_language, sound_language);
}

void t7_usermaps_crash_note(crash_writer_t* writer)
{
    if (!g_watch.active)
        return;

    char summary[REPORT_LINE];

    watch_summary(summary, sizeof(summary));
    crash_line(writer, "# PC zone %s was loading: %d asset(s) linked (%s), the last one %s '%s'", g_watch.zone, g_watch.linked, summary[0] ? summary : "none", g_watch.last_type,
        g_watch.last_name);
}

static constexpr char PC_CORE_ZONE[] = "core_common-pc";
static constexpr size_t ZONE_INFO_SIZE = 40;
static constexpr int ZONE_LIST_MAX = 64;

void* t7_usermap::DB_LoadXAssets_s = nullptr;
static uint8_t g_zone_list[ZONE_LIST_MAX * ZONE_INFO_SIZE];

static constexpr char ZM_PATCH_PC[] = "zm_patch-pc";
static constexpr int ZONE_EXTRAS_MAX = 2;
static constexpr int CALL_ZONES_MAX = 10;
static constexpr size_t ZONE_INFO_FREE = 12;
static constexpr uint32_t LOAD_WITHOUT_FREE = 0x40000000;
static constexpr size_t ZONE_INFO_FLAGS = 8;
static constexpr uint32_t LEVEL_ZONE_FLAG = 0x100;

static bool zone_listed(const uint8_t* list, int count, const char* zone)
{
    for (int i = 0; i < count; ++i)
    {
        const char* const name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)i);

        if (name && readable((uintptr_t)name, 1) && !strcasecmp(name, zone))
            return true;
    }

    return false;
}

static void zone_info(int slot, const uint8_t* like, const char* zone, uint32_t mark)
{
    uint8_t* const info = g_zone_list + ZONE_INFO_SIZE * (size_t)slot;

    memcpy(info, like, ZONE_INFO_SIZE);
    *(const char**)info = zone;
    *(uint32_t*)(info + ZONE_INFO_FLAGS) |= mark;
}

static uint64_t load_with_mods(HOOK_ARGS)
{
    const uint8_t* const list = (const uint8_t*)a1;
    const int count = (int)(uint32_t)a2;

    if (!list || count <= 0 || count + ZONE_EXTRAS_MAX + CALL_ZONES_MAX > ZONE_LIST_MAX)
        return ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);

    if (swapping_menu_mods() && menus_restart_call(list, count))
    {
        const uint64_t loaded = ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);

        menu_mods_swapped();
        swap_menu_mods();

        return loaded;
    }

    int map = -1;

    for (int i = 0; i < count && map < 0; ++i)
    {
        const char* const name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)i);

        if (name && readable((uintptr_t)name, 1) && is_pc_zone(name))
        {
            const usermap_t* const owner = map_named(name);

            if (!owner || owner->console_copy != 1)
                map = i;
        }
    }

    int level = -1;

    for (int i = 0; i < count && level < 0; ++i)
    {
        const char* const name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)i);

        if (name && readable((uintptr_t)name, 1) && *(const uint32_t*)(list + ZONE_INFO_SIZE * (size_t)i + ZONE_INFO_FLAGS) == LEVEL_ZONE_FLAG)
            level = i;
    }

    const char* const level_name = level >= 0 ? *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)level) : nullptr;
    const bool frontend = zone_listed(list, count, t7_cmd::FRONTEND_MAP);
    static mod_zone_t mods[MOD_ZONES_MAX];
    int menu_mode = -1;

    for (int i = 0; i < count && menu_mode < 0; ++i)
    {
        const char* const name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)i);

        if (name && readable((uintptr_t)name, 1))
            menu_mode = menu_mode_of(name);
    }

    const bool menus = !level_name && (frontend || (menu_mode >= 0 && !t7_lobby_in_level() && !t7_join_loading_map()));

    if (level_name)
        mark_menu_zones();

    bool mod_changed = false;
    bool mod_pc = false;
    const int mod_count = level_name ? mod_level_zones(level_name, -1, mods, MOD_ZONES_MAX, &mod_changed, &mod_pc) : 0;

    if (level_name && (mod_changed || (map < 0 && !mod_count)))
        forget_scripts();

    if (map < 0 && !mod_count)
    {
        if (level_name)
            g_script_map[0] = 0;

        t7_zoneload_release_borrowed();

        const uint64_t loaded = ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);

        if (menus && !swapping_menu_mods() && t7_usermaps_mod_chosen() && (menu_mode >= 0 || !menu_mods_there()))
        {
            load_menu_mods(menu_mode >= 0 ? menu_mode : menu_mode_there());
            outdate_menus();
        }

        return loaded;
    }

    const int target = map >= 0 ? map : level;
    const char* const map_name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)target);
    const char* extras[ZONE_EXTRAS_MAX];
    int extra_count = 0;

    if ((map >= 0 || mod_pc) && zone_file_named(PC_CORE_ZONE) && !zone_listed(list, count, PC_CORE_ZONE))
        extras[extra_count++] = PC_CORE_ZONE;

    const usermap_t* const owner = map_named(map_name);
    const bool official_map = owner && owner->stock;

    if (map >= 0 && str_starts_with_nocase(map_name, ZM_MAP_PREFIX) && !official_map && zone_file_named(ZM_COMMON_ZONE) && !zone_listed(list, count, ZM_COMMON_ZONE))
        extras[extra_count++] = ZM_COMMON_ZONE;

    if (map >= 0 && official_map && str_starts_with_nocase(map_name, ZM_MAP_PREFIX) && zone_file_named(ZM_PATCH_PC) && !zone_listed(list, count, ZM_PATCH_PC))
        extras[extra_count++] = ZM_PATCH_PC;

    str_copy(g_script_map, sizeof(g_script_map), map_name);

    const char* listed[ZONE_LIST_MAX + MOD_ZONES_MAX];
    int listed_count = 0;

    for (int i = 0; i < count; ++i)
    {
        const char* const name = *(const char* const*)(list + ZONE_INFO_SIZE * (size_t)i);

        if (name && readable((uintptr_t)name, 1))
            listed[listed_count++] = name;
    }

    for (int i = 0; i < extra_count; ++i)
        listed[listed_count++] = extras[i];

    const int room = CALL_ZONES_MAX - count - extra_count;
    const int now = room <= 0 ? 0 : mod_count < room ? mod_count : room;

    for (int i = 0; i < mod_count; ++i)
        listed[listed_count++] = mods[i].name;

    if (mod_changed)
        t7_zoneload_keep_streams_of(listed, listed_count);

    if (mod_count)
        g_custom_level = true;

    if (mod_count && (map < 0 || now < mod_count))
        t7_zoneload_level_last(mods[mod_count - 1].name);

    t7_zoneload_keep_streams_of(listed, listed_count);

    if (!extra_count && !mod_count)
        return ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);

    uint8_t level_info[ZONE_INFO_SIZE];

    memcpy(level_info, list + ZONE_INFO_SIZE * (size_t)target, sizeof(level_info));

    int filled = 0;

    for (int i = 0; i < extra_count; ++i)
        zone_info(filled++, level_info, extras[i], 0);

    for (int i = 0; i < now; ++i)
        zone_info(filled++, level_info, mods[i].name, mods[i].mark);

    memcpy(g_zone_list + ZONE_INFO_SIZE * (size_t)filled, list, ZONE_INFO_SIZE * (size_t)count);

    a1 = (uint64_t)g_zone_list;
    a2 = (uint64_t)(count + filled);

    const uint64_t result = ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);

    *(uint32_t*)(level_info + ZONE_INFO_FREE) = LOAD_WITHOUT_FREE;

    for (int from = now; from < mod_count; from += CALL_ZONES_MAX)
    {
        const int more = mod_count - from < CALL_ZONES_MAX ? mod_count - from : CALL_ZONES_MAX;

        for (int i = 0; i < more; ++i)
            zone_info(i, level_info, mods[from + i].name, mods[from + i].mark);

        a2 = (uint64_t)more;
        ((hook_passthrough_t)DB_LoadXAssets_s)(HOOK_FORWARD);
    }

    return result;
}

uint64_t t7_usermap::DB_LoadXAssets_d(HOOK_ARGS)
{
    const uint64_t loaded = load_with_mods(HOOK_FORWARD);

    forget_tables();

    return loaded;
}

static constexpr char DATABASE_THREAD[] = "Database";
static constexpr size_t THREAD_NAME_SIZE = 32;

static bool on_loader_thread()
{
    if (g_loader_thread && scePthreadGetthreadid() == g_loader_thread)
        return true;

    char name[THREAD_NAME_SIZE] = {};

    return scePthreadGetname(scePthreadSelf(), name) == SCE_OK && !strcmp(name, DATABASE_THREAD);
}

int t7_usermaps_loading_mod()
{
    return on_loader_thread() ? mod_of_zone(g_loading_zone, nullptr, 0) : -1;
}

static constexpr char PC_ZONE_SUFFIX[] = "-pc.ff";

static usermap_file_t* language_companion(const char* name)
{
    const size_t length = strlen(name);
    const size_t suffix = sizeof(PC_ZONE_SUFFIX) - 1;

    if (length <= LANGUAGE_PREFIX || name[2] != '_')
        return nullptr;

    char stem[ZONE_HEADER_NAME_SIZE];

    stem_of(name + LANGUAGE_PREFIX, stem, sizeof(stem));

    const bool mod = mod_zone_name(stem) && ends_nocase(name, FASTFILE_EXT);

    if (!mod && (length <= LANGUAGE_PREFIX + suffix || strcasecmp(name + length - suffix, PC_ZONE_SUFFIX) != 0))
        return nullptr;

    for (int i = 0; i < g_file_count; ++i)
    {
        const char* const other = g_files[i].name;

        if (strlen(other) == length && other[2] == '_' && !strcasecmp(other + LANGUAGE_PREFIX, name + LANGUAGE_PREFIX))
        {
            log_warning("maps", "%s is missing, using %s instead", name, other);
            return &g_files[i];
        }
    }

    usermap_file_t* const base = file_named(name + LANGUAGE_PREFIX);

    return mod && base && base->owner >= 0 && g_maps[base->owner].ported ? nullptr : base;
}

static usermap_file_t* file_by_map_id(const char* name)
{
    char stem[ZONE_HEADER_NAME_SIZE];
    char real[ZONE_HEADER_NAME_SIZE + sizeof(FASTFILE_EXT)];

    if (!ends_nocase(name, FASTFILE_EXT))
        return nullptr;

    stem_of(name, stem, sizeof(stem));

    usermap_t* const map = map_named(stem);

    if (!map || !strcasecmp(stem, map->name) || snprintf(real, sizeof(real), "%s%s", map->name, FASTFILE_EXT) >= (int)sizeof(real))
        return nullptr;

    g_preferred = (int)(map - g_maps);

    return file_named(real);
}

uint64_t t7_usermap::FS_FileOpen_d(HOOK_ARGS)
{
    const char* const path = (const char*)a1;

    if (path && g_file_count)
    {
        const char* const relative = zone_relative(path);
        usermap_file_t* file = relative ? file_named(base_name(relative)) : nullptr;

        bool companion = false;

        if (relative && !file)
            file = file_by_map_id(base_name(relative));

        if (relative && !file)
        {
            file = language_companion(base_name(relative));
            companion = file != nullptr && ends_nocase(relative, FASTFILE_EXT) && !str_starts_with_nocase(file->name, base_name(relative)) && !(file->mod && file->name[2] == '_');
        }

        if (!relative && strstr(path, SOUND_PATH_MARK) && is_sound_file(path))
            file = file_named(base_name(path));

        if (file && file->owner >= 0 && file->owner < g_map_count && g_maps[file->owner].console_copy == 1)
            file = nullptr;

        if (relative && ends_nocase(relative, PATCH_EXT))
        {
            char zone[96];
            char served[104];

            stem_of(base_name(relative), zone, sizeof(zone));
            snprintf(served, sizeof(served), "%s%s", zone, FASTFILE_EXT);

            const usermap_file_t* const fastfile = file_named(served);

            if (fastfile && fastfile->owner >= 0 && fastfile->owner < g_map_count && !g_maps[fastfile->owner].ported && g_maps[fastfile->owner].console_copy != 1)
                return ~0ull;
        }

        if (relative && ends_nocase(relative, FASTFILE_EXT) && on_loader_thread())
        {
            stem_of(base_name(relative), g_loading_zone, sizeof(g_loading_zone));

            if (file)
            {
                char zone[ZONE_HEADER_NAME_SIZE];

                stem_of(companion ? base_name(relative) : file->name, zone, sizeof(zone));

                if (companion ? !t7_zoneload_prepare_empty(zone, file->path) : !t7_zoneload_prepare(zone, file->path))
                {
                    if (!file->replaces_stock)
                        return ~0ull;

                    log_warning("maps", "%s couldn't be converted, loading the game's own copy", file->name);
                    watch_stop();
                    return ((hook_passthrough_t)FS_FileOpen_s)(HOOK_FORWARD);
                }

                watch_start(file->name);
            }
            else
            {
                watch_stop();
            }
        }

        if (file)
        {
            file->opened = true;
            a1 = (uint64_t)file->path;
            a2 |= FS_OPEN_EXACT_PATH;

            if (file == g_pc_source_file)
            {
                const int handle = (int)((hook_passthrough_t)FS_FileOpen_s)(HOOK_FORWARD);

                g_pc_source_handle = handle;
                return (uint64_t)(int64_t)handle;
            }
        }
    }

    return ((hook_passthrough_t)FS_FileOpen_s)(HOOK_FORWARD);
}

static void adopt_header(uint8_t* header)
{
    char zone[ZONE_HEADER_NAME_SIZE + 1];

    memcpy(zone, header + ZONE_HEADER_NAME, ZONE_HEADER_NAME_SIZE);
    zone[ZONE_HEADER_NAME_SIZE] = 0;

    if (!zone_file_named(zone))
        return;

    header[ZONE_HEADER_PLATFORM] = ZONE_PLATFORM_PS4;
    memcpy(header + ZONE_HEADER_CHECKSUM, (const void*)((uintptr_t)get_base_address() + t7_addr::assets::archiveChecksum), ZONE_HEADER_CHECKSUM_SIZE);
}

uint64_t t7_usermap::DB_ValidateXFileHeader_d(HOOK_ARGS)
{
    uint8_t* const header = (uint8_t*)a1;

    g_loader_thread = scePthreadGetthreadid();

    if (header && (a4 & 0xFF) == 0 && t7_zone_header_magic(header) && !t7_zoneload_header(header) && header[ZONE_HEADER_PLATFORM] == ZONE_PLATFORM_PC)
        adopt_header(header);

    return ((hook_passthrough_t)DB_ValidateXFileHeader_s)(HOOK_FORWARD);
}
