#include "TITLES/S1/includes.hpp"

using game_call_t = void (*)();
using return_to_frontend_t = void (*)(const char* reason);
using set_active_menu_t = bool (*)(int client, int menu);
using stop_music_t = void (*)(int fade_ms);
using zone_loaded_t = bool (*)(const char* zone, int wait);

struct zone_info_t
{
    const char* name;
    int32_t alloc_flags;
    int32_t free_flags;
};

using load_zones_t = void (*)(zone_info_t* zones, uint32_t count, int32_t sync);

static constexpr int MODE_CORE = 1;
static constexpr int MODE_ZOMBIES = 5;
static constexpr int UIMENU_MAIN = 1;
static constexpr size_t VLOBBY_RUNNING = 1;
static constexpr char FRONTEND_REASON[] = "EXE_SERVERKILLED";
static constexpr int32_t ZONE_MODE_COMMON = 1;
static constexpr int32_t ZONE_LOAD_SYNC = 1;
static constexpr int32_t ZONE_FRONTEND_UI = 2;
static constexpr int32_t ZONE_FRONTEND_FREE = 350;
static constexpr size_t MODE_ZONES = 2;

static const char* const ZOMBIES_ZONES[MODE_ZONES] = { "code_post_gfx_zm_mp", "common_zm_mp" };
static const char* const CORE_ZONES[MODE_ZONES] = { "common_mp", nullptr };

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static constexpr size_t ZONE_ENTRY_SIZE = 248;
static constexpr size_t ZONE_ENTRY_NAME = 24;
static constexpr size_t ZONE_ENTRY_FLAGS = 88;
static constexpr size_t ZONE_NAME_SIZE = ZONE_ENTRY_FLAGS - ZONE_ENTRY_NAME;

static bool zone_loaded(const char* zone)
{
    return ((zone_loaded_t)(base() + s1_addr::vlobby::DB_IsZoneLoaded))(zone, 0);
}

static int32_t zone_count()
{
    return *(const int32_t*)(base() + s1_addr::mode::g_zoneCount);
}

static uintptr_t zone_entry(int32_t slot)
{
    const uint16_t handle = ((const uint16_t*)(base() + s1_addr::mode::g_zoneHandles))[slot];
    return base() + s1_addr::mode::g_zoneInfo + handle * ZONE_ENTRY_SIZE;
}

static bool zone_variant(const char* name, const char* zone)
{
    const size_t name_length = strnlen(name, ZONE_NAME_SIZE);
    const size_t zone_length = strlen(zone);

    if (name_length == zone_length)
        return !strncmp(name, zone, zone_length);

    return name_length > zone_length && name[name_length - zone_length - 1] == '_' && !strncmp(name + name_length - zone_length, zone, zone_length);
}

static int32_t mark_old_zones(const char* const* old)
{
    const int32_t flag = ZONE_FRONTEND_UI;
    int32_t marked = 0;

    for (int32_t slot = 0; slot < zone_count(); ++slot)
    {
        const uintptr_t entry = zone_entry(slot);
        const char* const name = (const char*)(entry + ZONE_ENTRY_NAME);

        for (size_t index = 0; index < MODE_ZONES; ++index)
        {
            if (!old[index] || !zone_variant(name, old[index]))
                continue;

            *(int32_t*)(entry + ZONE_ENTRY_FLAGS) = flag;
            marked = flag;
            break;
        }
    }

    return marked;
}

static constexpr int PMEM_POOLS = 5;
static constexpr int PMEM_STACKS = 2;
static constexpr size_t PMEM_STACK_SIZE = 2288;
static constexpr size_t PMEM_POOL_SIZE = PMEM_STACK_SIZE * PMEM_STACKS;
static constexpr size_t PMEM_FRAME_COUNT = 8;
static constexpr size_t PMEM_USED = 24;
static constexpr size_t PMEM_LIMIT = 40;
static constexpr uint64_t MEGABYTE = 1024 * 1024;

void s1_mode_log_memory(const char* when)
{
    printf("[mode] zone memory %s:\n", when);

    for (int pool = 0; pool < PMEM_POOLS; ++pool)
    {
        for (int stack = 0; stack < PMEM_STACKS; ++stack)
        {
            const uintptr_t info = base() + s1_addr::mode::g_physicalMemory + pool * PMEM_POOL_SIZE + stack * PMEM_STACK_SIZE;
            const uint32_t frames = *(const uint32_t*)(info + PMEM_FRAME_COUNT);
            const uint64_t used = *(const uint64_t*)(info + PMEM_USED);
            const uint64_t limit = *(const uint64_t*)(info + PMEM_LIMIT);

            if (!limit && !frames)
                continue;

            printf("[mode]   pool %d stack %d: %llu of %llu MB used\n", pool, stack, (unsigned long long)(used / MEGABYTE), (unsigned long long)(limit / MEGABYTE));
        }
    }
}

static void load_mode_zones(int mode)
{
    const char* const* const wanted = mode == MODE_ZOMBIES ? ZOMBIES_ZONES : CORE_ZONES;
    const char* const* const old = mode == MODE_ZOMBIES ? CORE_ZONES : ZOMBIES_ZONES;
    zone_info_t zones[MODE_ZONES] = {};
    uint32_t count = 0;

    for (size_t index = 0; index < MODE_ZONES; ++index)
    {
        if (!wanted[index])
            continue;

        if (zone_loaded(wanted[index]))
            continue;

        zones[count].name = wanted[index];
        zones[count].alloc_flags = ZONE_MODE_COMMON;
        ++count;
    }

    mark_old_zones(old);

    zone_info_t release = {};
    release.free_flags = ZONE_FRONTEND_FREE;

    ((load_zones_t)(base() + s1_addr::mode::DB_LoadXAssets))(&release, 1, ZONE_LOAD_SYNC);

    if (zones[0].name)
        ((load_zones_t)(base() + s1_addr::mode::DB_LoadXAssets))(zones, count, ZONE_LOAD_SYNC);

    for (uint32_t index = 0; index < count; ++index)
    {
        if (zones[index].name && !zone_loaded(zones[index].name))
            printf("[mode] %s is not loaded yet after the switch\n", zones[index].name);
    }
}


static constexpr uint8_t SKIP_MISSING_DEFAULT_ERROR[2] = { 0xEB, 0x34 };

static const char* mode_name(int mode)
{
    return mode == MODE_ZOMBIES ? "Exo Zombies" : "Multiplayer";
}

int s1_mode_current()
{
    return *(const int32_t*)(base() + s1_addr::vlobby::frontendMode);
}

bool s1_mode_switch(int mode)
{
    if (mode != MODE_CORE && mode != MODE_ZOMBIES)
    {
        printf("[mode] mode %d is not Multiplayer (%d) or Exo Zombies (%d), nothing switched\n", mode, MODE_CORE, MODE_ZOMBIES);
        return false;
    }

    const int from = s1_mode_current();

    if (from == mode)
        return false;

    const bool vlobby_running = ((const uint8_t*)(base() + s1_addr::vlobby::vlobbyFlags))[VLOBBY_RUNNING] != 0;

    printf("[mode] switching from %s to %s\n", mode_name(from), mode_name(mode));

    if (vlobby_running)
        ((game_call_t)(base() + s1_addr::vlobby::VirtualLobby_Kill))();

    *(int32_t*)(base() + s1_addr::vlobby::frontendMode) = mode;

    ((game_call_t)(base() + s1_addr::mode::Com_ApplyFrontendMode))();
    ((game_call_t)(base() + s1_addr::mode::Com_MarkModeSwitch))();

    const uintptr_t missing_default = base() + s1_addr::mode::DB_UnloadAsset_missingDefaultError;
    const bool blanking = patch_code(missing_default, SKIP_MISSING_DEFAULT_ERROR, sizeof(SKIP_MISSING_DEFAULT_ERROR));

    if (!blanking)
        printf("[mode] the missing default asset patch failed, the old zones may error while unloading\n");

    ((stop_music_t)(base() + s1_addr::mode::SND_StopMusic))(0);
    ((game_call_t)(base() + s1_addr::mode::CL_ShutdownMapAssets))();
    ((game_call_t)(base() + s1_addr::mode::R_Cinematic_StopAndSync))();
    ((game_call_t)(base() + s1_addr::mode::SND_ResetFrontend))();

    load_mode_zones(mode);
    s1_omnvars_mode_reload();

    if (blanking)
        patch_restore(missing_default);

    ((return_to_frontend_t)(base() + s1_addr::mode::Com_ReturnToFrontend))(FRONTEND_REASON);

    const bool opened = ((set_active_menu_t)(base() + s1_addr::mode::UI_SetActiveMenu))(0, UIMENU_MAIN);

    if (!opened)
        printf("[mode] %s loaded but the main menu did not open\n", mode_name(mode));

    return true;
}

static constexpr char SWITCH_DVAR[] = "codx_mode_switch";

using set_dvar_string_t = void (*)(const char* dvar, const char* value);

void s1_mode_frame()
{
    char request[8];

    if (!iw_dvar_text(iw_dvar_find(SWITCH_DVAR), IW_DVAR_CURRENT, request, sizeof(request)) || !request[0])
        return;

    ((set_dvar_string_t)(base() + s1_addr::console::Dvar_SetStringByName))(SWITCH_DVAR, "");

    s1_mode_switch(atoi(request));
}

static constexpr uint32_t ASSET_TYPES = 67;
static constexpr uint32_t ASSET_GROW_DIVISOR = 8;
static constexpr uint32_t ASSET_GROW_MIN = 4;
static constexpr size_t ASSET_ENTRY_ALIGN = 16;

static constexpr uint16_t ASSET_ENTRY_BYTES[ASSET_TYPES] = {
    96, 88, 128, 0, 40, 216, 56, 680, 824, 136, 160, 136, 136, 144, 2848, 104, 32, 24, 152, 152, 152, 16, 72, 0, 0, 0, 0, 0, 288, 0, 0, 48, 0, 40, 24, 216, 88, 16, 120, 3560, 24, 64, 16, 16, 0, 0, 0, 0, 24, 40, 24, 40, 24, 128, 2256, 288, 32, 72, 24, 64, 88, 48, 32, 96, 152, 64, 32,
};

using alloc_asset_entry_t = uintptr_t (*)(uint32_t type, uint16_t zone);

static void* DB_AllocXAssetEntry_s = nullptr;

static const char* asset_type_name(uint32_t type)
{
    const char* const* const names = (const char* const*)(base() + s1_addr::mode::g_assetTypeNames);
    return names[type] ? names[type] : "?";
}

static void grow_asset_pool(uint32_t type)
{
    uintptr_t* const pool = (uintptr_t*)(base() + s1_addr::mode::g_assetPools) + type;
    const uintptr_t size_at = base() + s1_addr::mode::g_assetPoolSizes + type * sizeof(uint32_t);
    const size_t stride = ASSET_ENTRY_BYTES[type];
    const uint32_t size = *(const uint32_t*)size_at;
    const uint32_t extra = size / ASSET_GROW_DIVISOR > ASSET_GROW_MIN ? size / ASSET_GROW_DIVISOR : ASSET_GROW_MIN;
    uint8_t* const block = (uint8_t*)codx_calloc(1, extra * stride + ASSET_ENTRY_ALIGN);

    if (!block)
    {
        printf("[mode] %s pool is full (%u) and %u more entries could not be allocated\n", asset_type_name(type), size, extra);
        return;
    }

    uint8_t* const first = (uint8_t*)(((uintptr_t)block + ASSET_ENTRY_ALIGN - 1) & ~(uintptr_t)(ASSET_ENTRY_ALIGN - 1));

    for (uint32_t index = 0; index < extra; ++index)
        *(uintptr_t*)(first + index * stride) = index + 1 < extra ? (uintptr_t)(first + (index + 1) * stride) : *(const uintptr_t*)*pool;

    *(uintptr_t*)*pool = (uintptr_t)first;

    const uint32_t grown = size + extra;
    patch_code(size_at, &grown, sizeof(grown));
}

static constexpr uint32_t ASSET_XMODEL = 7;
static constexpr uint32_t ASSET_MATERIAL = 8;
static constexpr uint32_t ASSET_IMAGE = 15;
static constexpr uint32_t ASSET_SOUND = 16;

static bool indexed_asset(uint32_t type)
{
    return type == ASSET_XMODEL || type == ASSET_MATERIAL || type == ASSET_IMAGE || type == ASSET_SOUND;
}

static uintptr_t DB_AllocXAssetEntry_d(uint32_t type, uint16_t zone)
{
    if (type < ASSET_TYPES && ASSET_ENTRY_BYTES[type] && !indexed_asset(type))
    {
        const uintptr_t pool = ((const uintptr_t*)(base() + s1_addr::mode::g_assetPools))[type];

        if (pool && !*(const uintptr_t*)pool)
            grow_asset_pool(type);
    }

    return ((alloc_asset_entry_t)DB_AllocXAssetEntry_s)(type, zone);
}

bool s1_mode_install()
{
    const bool grow = HOOK(DB_AllocXAssetEntry, base() + s1_addr::mode::DB_AllocXAssetEntry);

    if (!grow)
        printf("[mode] asset pools cannot grow, a full pool stops the game\n");

    return grow;
}
