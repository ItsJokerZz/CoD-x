#include "TITLES/T7/includes.hpp"

#include "SHARED/console/output.hpp"

static constexpr size_t ZONE_ENTRY_SIZE = 80;
static constexpr uintptr_t ZONE_FLAGS = 64;
static constexpr uintptr_t ENTRY_HEADER = 8;
static constexpr uintptr_t ENTRY_ZONE = 16;
static constexpr int32_t ASSET_TYPES = 107;
static constexpr uint32_t ZONE_FALLBACK = 0x800000;
static constexpr uint32_t ZONE_PRIMARY = 0x80;
static constexpr uint32_t ZONE_REPLACES = 0x2010;
static constexpr uintptr_t XPAK_SLOT_SIZE = 120;
static constexpr uintptr_t XPAK_ITEMS = 88;
static constexpr uintptr_t XPAK_REFS = 116;

static constexpr uintptr_t WAIT_NAME = 0x48;
static constexpr int WAITS_MAX = 8;
static constexpr int MISSING_WAIT = 100;

struct asset_wait_t
{
    ScePthread thread;
    const char* name;
    uint64_t start;
    bool missing;
    bool reported;
};

using fastfile_priority_t = int (*)(uint32_t flags);
using asset_name_t = const char* (*)(const uint64_t* header);

static void* DB_TryLoadXFileInternal_s = nullptr;
static void* DB_UnloadXZone_s = nullptr;
static void* Cmd_Exec_f_s = nullptr;

static char g_loading[LINES_LEN] = {};
static asset_wait_t g_waits[WAITS_MAX] = {};
static volatile int g_waiting = 0;
static uint64_t g_xpaks_start = 0;
static uint64_t g_sounds_start = 0;

static int milliseconds_since(uint64_t start)
{
    return (int)((sceKernelGetProcessTime() - start) / 1000);
}

static uintptr_t zone_entry(uint8_t zone)
{
    return game_offset(t7_addr::assets::g_zoneNames) + ZONE_ENTRY_SIZE * zone;
}

static uintptr_t xpak_slot(int slot)
{
    return game_offset(t7_addr::stream::xpakSlots) + XPAK_SLOT_SIZE * (uintptr_t)slot;
}

void t7_output_xpaks_note(t7_xpaks_t* before)
{
    for (int i = 0; i < T7_XPAK_SLOTS; ++i)
    {
        const uintptr_t slot = xpak_slot(i);

        before->names[i][0] = 0;

        if (*(const int32_t*)(slot + XPAK_REFS) > 0)
            str_copy(before->names[i], sizeof(before->names[i]), (const char*)slot);
    }
}

void t7_output_xpaks_report(const t7_xpaks_t& before, const char* name, const char* folder)
{
    bool open = false;

    for (int i = 0; i < T7_XPAK_SLOTS; ++i)
    {
        const uintptr_t slot = xpak_slot(i);
        const bool used = *(const int32_t*)(slot + XPAK_REFS) > 0;

        if (before.names[i][0] && !used)
            output_xpak_removed(before.names[i]);

        if (!before.names[i][0] && used)
            output_xpak_added((const char*)slot, *(const uint32_t*)(slot + XPAK_ITEMS));

        open = open || (used && name && !strcasecmp((const char*)slot, name));
    }

    if (open || !name || !folder)
        return;

    char path[LINES_LEN];
    SceKernelStat info;

    if (snprintf(path, sizeof(path), "%s/%s.xpak", folder, name) >= (int)sizeof(path) || sceKernelStat(path, &info) != SCE_OK)
        return;

    while (char* const twice = strstr(path, "//"))
        memmove(twice, twice + 1, strlen(twice));

    output_xpak_empty(path);
}

static uintptr_t xpaks_start_mid(hook_context_t* context)
{
    (void)context;
    g_xpaks_start = sceKernelGetProcessTime();

    return 0;
}

static uintptr_t xpaks_end_mid(hook_context_t* context)
{
    (void)context;
    output_xpaks_added(g_loading, milliseconds_since(g_xpaks_start));

    return 0;
}

static uintptr_t sounds_start_mid(hook_context_t* context)
{
    (void)context;
    g_sounds_start = sceKernelGetProcessTime();
    output_sounds_loading(g_loading);

    return 0;
}

static asset_wait_t* wait_of(ScePthread thread, const char* name)
{
    for (asset_wait_t& wait : g_waits)
        if (wait.thread == thread && wait.name == name)
            return &wait;

    return nullptr;
}

static asset_wait_t* wait_take(const char* name)
{
    const ScePthread self = scePthreadSelf();

    if (!name)
        return nullptr;

    if (asset_wait_t* const known = wait_of(self, name))
        return known;

    for (asset_wait_t& wait : g_waits)
    {
        if (wait.thread || !__sync_bool_compare_and_swap(&wait.thread, (ScePthread)nullptr, self))
            continue;

        wait.name = name;
        wait.start = sceKernelGetProcessTime();
        wait.missing = false;
        wait.reported = false;
        __sync_fetch_and_add(&g_waiting, 1);

        return &wait;
    }

    return nullptr;
}

static bool wait_end(const char* name, asset_wait_t* ended)
{
    if (!g_waiting || !name)
        return false;

    asset_wait_t* const wait = wait_of(scePthreadSelf(), name);

    if (!wait)
        return false;

    *ended = *wait;
    wait->name = nullptr;
    __sync_synchronize();
    wait->thread = nullptr;
    __sync_fetch_and_sub(&g_waiting, 1);

    return true;
}

static uintptr_t asset_waiting_mid(hook_context_t* context)
{
    wait_take(*(const char* const*)(context->rbp - WAIT_NAME));

    return 0;
}

static uintptr_t asset_missing_mid(hook_context_t* context)
{
    if (!g_waiting)
        return 0;

    if (asset_wait_t* const wait = wait_of(scePthreadSelf(), *(const char* const*)(context->rbp - WAIT_NAME)))
        wait->missing = true;

    return 0;
}

static uintptr_t asset_report_mid(hook_context_t* context)
{
    if (asset_wait_t* const wait = wait_take(*(const char* const*)(context->rbp - WAIT_NAME)))
        wait->reported = true;

    return 0;
}

void t7_output_asset_served(const char* name)
{
    asset_wait_t ended;

    wait_end(name, &ended);
}

void t7_output_asset_done(int32_t type, const char* name)
{
    asset_wait_t ended;

    if (!wait_end(name, &ended) || type < 0 || type >= ASSET_TYPES)
        return;

    const int waited = milliseconds_since(ended.start);
    const char* const type_name = ((const char* const*)game_offset(t7_addr::assets::g_assetNames))[type];

    if (ended.reported)
    {
        if (waited > MISSING_WAIT)
            output_asset_missing_waited(name, waited);

        output_asset_missing(type_name, name);
    }
    else if (!ended.missing && waited > 0)
        output_asset_waited(type_name, name, waited);
}

static uintptr_t common_loading_mid(hook_context_t* context)
{
    (void)context;
    output_common_loading();

    return 0;
}

static uintptr_t redundant_mid(hook_context_t* context)
{
    const uintptr_t old_zone = zone_entry(*(const uint8_t*)(context->rbx + ENTRY_ZONE));
    const uintptr_t new_zone = zone_entry(*(const uint8_t*)(context->r12 + ENTRY_ZONE));
    const uint32_t old_flags = *(const uint32_t*)(old_zone + ZONE_FLAGS);
    const uint32_t new_flags = *(const uint32_t*)(new_zone + ZONE_FLAGS);
    const int32_t type = *(const int32_t*)context->r12;

    if (((old_flags & ZONE_FALLBACK) && (new_flags & ZONE_PRIMARY)) || ((new_flags & ZONE_FALLBACK) && (old_flags & ZONE_PRIMARY)) ||
        ((old_flags | new_flags) & ZONE_REPLACES) || type < 0 || type >= ASSET_TYPES)
        return 0;

    const asset_name_t name_of = ((const asset_name_t*)game_offset(t7_addr::assets::DB_XAssetGetNameHandler))[type];
    const char* const name = name_of ? name_of((const uint64_t*)(context->r12 + ENTRY_HEADER)) : nullptr;

    if (name)
        output_asset_redundant(((const char* const*)game_offset(t7_addr::assets::g_assetNames))[type], name + (name[0] == ','), (const char*)old_zone,
                               (const char*)new_zone);

    return 0;
}

static uint64_t DB_TryLoadXFileInternal_d(HOOK_ARGS)
{
    char name[LINES_LEN] = {};

    str_copy(name, sizeof(name), (const char*)a1);
    str_copy(g_loading, sizeof(g_loading), name);
    g_sounds_start = 0;
    output_zone_loading(name, ((fastfile_priority_t)game_offset(t7_addr::assets::DB_FastFilePriority))((uint32_t)a2));

    const uint64_t start = sceKernelGetProcessTime();
    const uint64_t loaded = ((hook_passthrough_t)DB_TryLoadXFileInternal_s)(HOOK_FORWARD);

    if (g_sounds_start)
        output_sounds_loaded(name, milliseconds_since(g_sounds_start));

    if ((uint32_t)loaded)
        output_zone_loaded(name, milliseconds_since(start));

    return loaded;
}

static uint64_t DB_UnloadXZone_d(HOOK_ARGS)
{
    char name[LINES_LEN] = {};
    t7_xpaks_t before;

    str_copy(name, sizeof(name), (const char*)game_offset(t7_addr::assets::g_zoneNames) + ZONE_ENTRY_SIZE * (uint16_t)a1);
    output_zone_unloading(name);
    t7_output_xpaks_note(&before);

    const uint64_t result = ((hook_passthrough_t)DB_UnloadXZone_s)(HOOK_FORWARD);

    t7_output_xpaks_report(before, nullptr, nullptr);
    output_zone_unloaded(name);

    return result;
}

static uint64_t Cmd_Exec_f_d(HOOK_ARGS)
{
    t7_game_args_t args;

    if (t7_game_args(&args) && args.count == 2)
        output_exec_fastfile(args.values[1]);

    return ((hook_passthrough_t)Cmd_Exec_f_s)(HOOK_FORWARD);
}

struct raw_file_t
{
    const char* name;
    int32_t     length;
    int32_t     padding;
    const char* buffer;
};

static uintptr_t exec_found_mid(hook_context_t* context)
{
    static const raw_file_t EMPTY = { "", 0, 0, "" };

    if (!context->rax)
        context->rax = (uint64_t)&EMPTY;

    return 0;
}

bool t7_output_install()
{
    const bool loads = HOOK(DB_TryLoadXFileInternal, game_offset(t7_addr::assets::DB_TryLoadXFileInternal));
    const bool unloads = HOOK(DB_UnloadXZone, game_offset(t7_addr::assets::DB_UnloadXZone));
    const bool missing = hook_mid("DB_FindXAssetHeader_missing", game_offset(t7_addr::assets::DB_FindXAssetHeader_missing), asset_missing_mid) &&
                         hook_mid("DB_FindXAssetHeader_report", game_offset(t7_addr::assets::DB_FindXAssetHeader_report), asset_report_mid);
    const bool configs = HOOK(Cmd_Exec_f, game_offset(t7_addr::console::Cmd_Exec_f)) &&
                         hook_mid("Cmd_Exec_f_found", game_offset(t7_addr::console::Cmd_Exec_f_found), exec_found_mid);
    const bool xpaks = hook_mid("DB_LoadXFile_xpaksStart", game_offset(t7_addr::assets::DB_LoadXFile_xpaksStart), xpaks_start_mid) &&
                       hook_mid("DB_LoadXFile_xpaksEnd", game_offset(t7_addr::assets::DB_LoadXFile_xpaksEnd), xpaks_end_mid);
    const bool sounds = hook_mid("DB_LoadXFile_soundsStart", game_offset(t7_addr::assets::DB_LoadXFile_soundsStart), sounds_start_mid);
    const bool redundant = hook_mid("DB_LinkXAssetEntry_redundant", game_offset(t7_addr::assets::DB_LinkXAssetEntry_redundant), redundant_mid);
    const bool common = hook_mid("Com_LoadCommonFastFile_start", game_offset(t7_addr::assets::Com_LoadCommonFastFile_start), common_loading_mid);
    const bool waits = hook_mid("DB_FindXAssetHeader_waiting", game_offset(t7_addr::assets::DB_FindXAssetHeader_waiting), asset_waiting_mid);
    const bool game = t7_output_game_install();
    const bool banks = t7_output_sound_install();

    return loads && unloads && missing && configs && xpaks && sounds && redundant && common && waits && game && banks;
}
