#include "TITLES/T7/includes.hpp"
#include "SHARED/memory/arena.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr char FRONTEND_MAP[] = "core_frontend";
static constexpr char VIDEO_SUBFOLDER[] = "video";
static constexpr const char* MODE_NAMES[] = { "Zombies", "Multiplayer", "Campaign" };
static constexpr uint8_t OP_NOP = 0x90;
static constexpr size_t SIGNATURE_FAIL_SIZE = 10;
static constexpr int REQUEST_CHECK_FRAMES = 15;
static constexpr uint8_t CONTENT_GATE_BASE_JUMP = 0x2C;
static constexpr size_t CONTENT_GATE_JUMP_AT = 3;

static void* GetGDTMapsTable_s = nullptr;
static int g_request_frames = 0;
int t7_usermap::g_generation = 1;
volatile int t7_usermap::g_main_thread = 0;
static void* SV_SpawnServer_s = nullptr;
static void* Com_LoadLevelFastFiles_s = nullptr;

struct wanted_file_t
{
    const char* name;
    char*       found;
    size_t      size;
};

static const usermap_t* map_or_mod(const char* name)
{
    const usermap_t* map = name ? map_named(name) : nullptr;

    for (int i = 0; name && !map && i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].id, name))
            map = &g_maps[i];

    return map;
}

static bool match_file(const char* name, bool is_dir, void* user)
{
    const wanted_file_t* const wanted = (const wanted_file_t*)user;

    if (is_dir || strcasecmp(name, wanted->name))
        return true;

    str_copy(wanted->found, wanted->size, name);

    return false;
}

bool t7_usermaps_video(const char* name, const char* file, char* out, size_t size)
{
    const usermap_t* const map = file ? map_or_mod(name) : nullptr;
    char folder[288];
    char found[128] = "";
    wanted_file_t wanted = { file, found, sizeof(found) };

    out[0] = 0;

    if (!map || !map->root[0] || snprintf(folder, sizeof(folder), "%s/%s/%s", map->root, map->folder, VIDEO_SUBFOLDER) >= (int)sizeof(folder))
        return false;

    dir_each(folder, match_file, &wanted);

    return found[0] && snprintf(out, size, "%s/%s", folder, found) < (int)size;
}

bool t7_usermaps_picture(const char* name, const char* file, char* out, size_t size)
{
    const usermap_t* const map = file ? map_or_mod(name) : nullptr;
    char leaf[288];

    out[0] = 0;

    return map && map->root[0] && snprintf(leaf, sizeof(leaf), "%s/%s/%s", map->root, map->folder, file) < (int)sizeof(leaf) && str_copy(out, size, leaf) && file_exists(out);
}

bool t7_usermaps_known(const char* name)
{
    return name && map_named(name) != nullptr;
}

int t7_usermaps_state(const char* name, char* reason, size_t size)
{
    const usermap_t* const map = map_named(name);

    if (reason && size)
        reason[0] = 0;

    if (!map || map->mod || map->deleted)
        return T7_USERMAP_UNKNOWN;

    if (map->check_state != CHECK_DONE)
        return T7_USERMAP_CHECKING;

    if (!map->ready)
    {
        if (reason && size)
            str_copy(reason, size, map->status);

        return T7_USERMAP_BROKEN;
    }

    return T7_USERMAP_READY;
}

static constexpr size_t MAP_NAME_BUFFER = 64;
static constexpr uintptr_t STACK_REACH = 1024 * 1024;
static constexpr char MAPNAME_DVAR[] = "mapname";

static void set_mapname(const char* name)
{
    const uintptr_t dvar = t7_dvar_find(MAPNAME_DVAR);

    if (!dvar)
        return;

    uint32_t* const flags = (uint32_t*)(dvar + T7_DVAR_FLAGS);
    const uint32_t saved = *flags;

    *flags = saved & ~T7_DVAR_PROTECTED;
    t7_dvar_set_string(dvar, name);
    *flags = saved;
}

bool t7_usermaps_available(const char* name)
{
    usermap_t* const map = map_named_or_folder(name);

    if (!map)
        return false;

    g_preferred = (int)(map - g_maps);

    if (map->check_state == CHECK_DONE && !map->ready)
    {
        if (!map->refused_noted)
        {
            map->refused_noted = true;
            log_warning("maps", "%s can't load yet: %s", map->name, map->status);
        }

        return false;
    }

    if (strcasecmp(name, map->name))
    {
        const size_t length = strlen(map->name);
        const uintptr_t here = (uintptr_t)&length;
        const uintptr_t at = (uintptr_t)name;
        const bool on_stack = at > here ? at - here < STACK_REACH : here - at < STACK_REACH;

        if (on_stack && length < MAP_NAME_BUFFER && writable(at, length + 1))
        {
            memcpy((char*)at, map->name, length + 1);
            set_mapname(map->name);
        }
    }

    return true;
}

static const char* mode_name(int32_t mode)
{
    return mode >= 0 && mode < MODE_COUNT ? MODE_NAMES[mode] : "no";
}

static void list_maps()
{
    if (!g_map_count)
    {
        log_info("maps", "No PC maps or mods found, put them in /data/CoD-x/T7/%s/<map> or /data/CoD-x/T7/%s/<mod>", USERMAPS_FOLDER, MODS_FOLDER);
        return;
    }

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& map = g_maps[i];

        if (!map.scan.ok)
            log_error("maps", "%s (%s/%s): %s", map.name, map.mod ? MODS_FOLDER : USERMAPS_FOLDER, map.folder, map.scan.error);
        else if (map.mod)
            log_info("maps", "%s (%s/%s): %s fastfile, %u assets", map.name, MODS_FOLDER, map.folder, map.scan.platform == ZONE_PLATFORM_PC ? "PC" : "PS4", map.scan.asset_count);
        else
            log_info("maps", "%s (%s/%s): %s fastfile, %u assets, %s map", map.name, USERMAPS_FOLDER, map.folder, map.scan.platform == ZONE_PLATFORM_PC ? "PC" : "PS4",
                map.scan.asset_count, mode_name(map_mode(map.name)));
    }
}

static bool g_hosting_level = false;

static usermap_t* real_name_for(uint64_t* argument)
{
    const char* const name = (const char*)*argument;
    usermap_t* const map = name && readable((uintptr_t)name, 1) ? map_named(name) : nullptr;

    if (map && strcasecmp(name, map->name))
    {
        g_preferred = (int)(map - g_maps);
        set_mapname(map->name);
        *argument = (uint64_t)map->name;
    }

    return map;
}

static void show_usermap(const usermap_t* map)
{
    t7_output_usermap(map && !map->stock ? map->folder : "");
}

static uint64_t Com_LoadLevelFastFiles_d(HOOK_ARGS)
{
    usermap_t* const map = real_name_for(&a1);

    show_usermap(map);

    if (map)
    {
        if (!g_hosting_level && zm_common_stop(*map))
            return 0;

        if (map->console_copy == 1)
            log_info("maps", "%s is the game's own map, using the installed copy", map->name);
        else
            log_info("maps", "%s is served from %s/%s (%s fastfile)", map->name, map->root, map->folder, map->ported ? "PS4" : "PC");
    }

    g_hosting_level = false;
    t7_zoneload_level_start((const char*)a1);

    return ((hook_passthrough_t)Com_LoadLevelFastFiles_s)(HOOK_FORWARD);
}

static uint64_t SV_SpawnServer_d(HOOK_ARGS)
{
    const char* const server = (const char*)a2;
    usermap_t* const map = real_name_for(&a2);

    g_custom_level = map != nullptr || t7_usermaps_mod_chosen();
    g_unresolved_reports = 0;
    forget_checked_scripts();

    const bool named = server && readable((uintptr_t)server, 1);

    show_usermap(map);

    if (named && strcasecmp((const char*)a2, FRONTEND_MAP))
        output_map_starting((const char*)a2);

    if (!named || strcasecmp((const char*)a2, g_script_table_map))
        forget_scripts();

    if (map)
    {
        char reason[ZONE_CHECK_ERROR_SIZE];

        if (zm_common_stop(*map))
            return 0;

        if (!zone_ready(*map, reason, sizeof(reason)))
            stop_start(*map, reason);

        g_hosting_level = true;
    }

    return ((hook_passthrough_t)SV_SpawnServer_s)(HOOK_FORWARD);
}

const char* t7_usermaps_workshop_id(const char* name)
{
    if (!name || !name[0])
        return nullptr;

    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && !g_maps[i].stock && !strcasecmp(g_maps[i].name, name) && numbers_only(g_maps[i].folder))
            return g_maps[i].folder;

    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && !g_maps[i].stock && !strcasecmp(g_maps[i].name, name) && numbers_only(g_maps[i].ugc))
            return g_maps[i].ugc;

    return nullptr;
}

bool t7_usermaps_stock(const char* name)
{
    const usermap_t* const map = name ? map_named(name) : nullptr;

    return map && map->stock;
}

void t7_usermaps_frame()
{
    g_main_thread = scePthreadGetthreadid();
    save_last_map();

    if (g_maps && ++g_request_frames >= REQUEST_CHECK_FRAMES)
    {
        g_request_frames = 0;
        serve_requests();
    }
}

void t7_usermaps_republish()
{
    __sync_fetch_and_add(&g_generation, 1);
}

void t7_usermaps_list()
{
    list_maps();
}

bool t7_usermaps_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool guarded = HOOK(SV_SpawnServer, base + t7_addr::maps::SV_SpawnServer);
    sandbox_path_t roots[MAP_ROOTS_MAX];
    const int root_count = map_roots(roots, MAP_ROOTS_MAX);

    g_roots_seen = root_count;
    g_roots_checked = sceKernelGetProcessTime();

    for (int i = 0; i < root_count; ++i)
        dir_each(roots[i].path, each_map_folder, roots[i].path);

    sandbox_path_t found_mod_roots[MAP_ROOTS_MAX];
    const int mod_count = mod_roots(found_mod_roots, MAP_ROOTS_MAX);

    for (int i = 0; i < mod_count; ++i)
        dir_each(found_mod_roots[i].path, each_mod_folder, found_mod_roots[i].path);

    scan_pc_sources();
    scan_zone_overrides();

    if (!guarded)
        log_error("maps", "Couldn't hook the map start");

    int maps = 0;
    int mods = 0;

    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].deleted)
            ++(g_maps[i].mod ? mods : maps);

    log_info("maps", "Found %d PC maps, %d mod zones and %d PC xpaks", maps, mods, g_pc_source_count);

    if (!g_maps)
    {
        g_maps = (usermap_t*)codx_calloc((size_t)MAP_CAPACITY, sizeof(usermap_t));
        g_map_capacity = g_maps ? MAP_CAPACITY : 0;
    }

    for (int i = 0; i < g_map_count; ++i)
        scan_zone(g_maps[i]);

    const bool signatures = patch_fill(base + t7_addr::assets::DB_LoadXFile_headerSignatureFail, OP_NOP, SIGNATURE_FAIL_SIZE) &&
                            patch_fill(base + t7_addr::assets::DB_LoadXFile_patchSignatureFail, OP_NOP, SIGNATURE_FAIL_SIZE);
    const bool opens = HOOK(FS_FileOpen, base + t7_addr::assets::FS_FileOpen);
    const bool headers = HOOK(DB_ValidateXFileHeader, base + t7_addr::assets::DB_ValidateXFileHeader);
    const bool links = HOOK(DB_LinkXAssetEntry, base + t7_addr::assets::DB_LinkXAssetEntry);
    const bool core = HOOK(DB_LoadXAssets, base + t7_addr::assets::DB_LoadXAssets);
    const bool priority = HOOK(DB_FastFilePriority, base + t7_addr::assets::DB_FastFilePriority) &&
                          HOOK(DB_GetPatchZones, base + t7_addr::assets::DB_GetPatchZones) &&
                          HOOK(Com_IsCommonFastFileLoaded, base + t7_addr::assets::Com_IsCommonFastFileLoaded);
    const bool sounds = patch_call(base + t7_addr::assets::soundBankFailedErrorCall, (uintptr_t)&sound_bank_failed);
    const bool code_images = HOOK(R_SetCodeImageTexture, base + t7_addr::drawing::R_SetCodeImageTexture);

    t7_zoneload_install();
    t7_streamhook_install();
    build_rows();

    const bool level = HOOK(Com_LoadLevelFastFiles, base + t7_addr::maps::Com_LoadLevelFastFiles);
    const bool scripts = HOOK(Scr_LinkScript, base + t7_addr::maps::Scr_LinkScript);
    const bool natives = HOOK(Lua_IsMapValid, base + t7_addr::maps::Lua_IsMapValid) && HOOK(Lua_GetDLCBitForMap, base + t7_addr::maps::Lua_GetDLCBitForMap);
    const bool gate = patch_code(base + t7_addr::maps::mapContentGate + CONTENT_GATE_JUMP_AT, &CONTENT_GATE_BASE_JUMP, sizeof(CONTENT_GATE_BASE_JUMP));
    const bool listed = HOOK(GetGDTMapsTable, base + t7_addr::maps::GetGDTMapsTable);

    if (!signatures || !opens || !headers || !core || !level)
        log_error("maps", "Couldn't hook the game's zone loading, PC maps can't load");

    if (!priority)
        log_warning("maps", "Mods can't replace the game's own files, hooking the zone order failed");

    if (!links || !sounds || !code_images || !scripts)
        log_warning("maps", "Some map fixes are off, PC maps may look or sound wrong");

    if (!natives || !gate || !listed)
        log_warning("maps", "Couldn't hook the map list, PC maps may be missing from the menus");

    return true;
}
