#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/fastfiles.hpp"

using open_zone_t = int (*)(int flag, const char* name);

static constexpr size_t ZONE_NAME = 128;
static constexpr uintptr_t LOOKUP_SIZE = 0x1000;
static constexpr char ZONE_EXTENSION[] = ".ff";
static constexpr size_t ZONE_EXTENSION_LENGTH = sizeof(ZONE_EXTENSION) - 1;

static void* DB_OpenZoneFile_s = nullptr;
static void* DB_LoadXFile_s = nullptr;
static void* DB_UnloadXZone_s = nullptr;
static void* DB_CreateDefaultEntry_s = nullptr;
static void* Cmd_Exec_f_s = nullptr;
static char g_zone[ZONE_NAME] = {};

const char* iw_fastfile_current()
{
    return g_zone;
}

static void zone_loading(const char* name, size_t length)
{
    char zone[ZONE_NAME];

    if (!length || length >= sizeof(zone))
        return;

    memcpy(zone, name, length);
    zone[length] = 0;

    if (!strcmp(zone, g_zone))
        return;

    str_copy(g_zone, sizeof(g_zone), zone);
    output_zone_loading(zone);
}

static int DB_OpenZoneFile_d(int flag, const char* name)
{
    const size_t length = name ? strlen(name) : 0;

    if (length > ZONE_EXTENSION_LENGTH && !strcmp(name + length - ZONE_EXTENSION_LENGTH, ZONE_EXTENSION))
        zone_loading(name, length - ZONE_EXTENSION_LENGTH);

    return ((open_zone_t)DB_OpenZoneFile_s)(flag, name);
}

static uintptr_t zone_name_loaded(hook_context_t* context)
{
    const char* const name = (const char*)context->rbx;

    if (name)
        zone_loading(name, strnlen(name, ZONE_NAME));

    return 0;
}

static uint64_t DB_LoadXFile_d(HOOK_ARGS)
{
    char name[ZONE_NAME] = {};

    str_copy(name, sizeof(name), (const char*)a2 + g_iw->zone_name);

    const uint64_t start = sceKernelGetProcessTime();
    const uint64_t result = ((hook_passthrough_t)DB_LoadXFile_s)(HOOK_FORWARD);

    if (name[0])
        output_zone_loaded(name, (int)((sceKernelGetProcessTime() - start) / 1000));

    return result;
}

static uint64_t DB_UnloadXZone_d(HOOK_ARGS)
{
    char name[ZONE_NAME] = {};

    str_copy(name, sizeof(name), (const char*)a1 + g_iw->zone_name);

    const uint64_t result = ((hook_passthrough_t)DB_UnloadXZone_s)(HOOK_FORWARD);

    if (name[0])
        output_zone_unloaded(name);

    return result;
}

static uint64_t DB_CreateDefaultEntry_d(HOOK_ARGS)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const char* const* const types = (const char* const*)(base + g_iw->g_assetTypeNames);

    if ((uintptr_t)__builtin_return_address(0) - (base + g_iw->DB_FindXAssetHeader) < LOOKUP_SIZE)
        output_asset_missing(types[(uint32_t)a1], (const char*)a2);

    return ((hook_passthrough_t)DB_CreateDefaultEntry_s)(HOOK_FORWARD);
}

static uint64_t Cmd_Exec_f_d(HOOK_ARGS)
{
    const uintptr_t args = (uintptr_t)get_base_address() + g_iw->cmd_args;
    const char* const file = iw_command_arg(args, 1);

    if (file && !iw_command_arg(args, 2))
        output_exec_fastfile(file);

    return ((hook_passthrough_t)Cmd_Exec_f_s)(HOOK_FORWARD);
}

bool iw_fastfiles_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    const bool opens = g_iw->DB_OpenZoneFile ? HOOK(DB_OpenZoneFile, base + g_iw->DB_OpenZoneFile) : hook_mid("DB_LoadXFile_zoneName", base + g_iw->DB_LoadXFile_zoneName, zone_name_loaded);
    const bool loads = HOOK(DB_LoadXFile, base + g_iw->DB_LoadXFile);
    const bool unloads = HOOK(DB_UnloadXZone, base + g_iw->DB_UnloadXZone);
    const bool missing = HOOK(DB_CreateDefaultEntry, base + g_iw->DB_CreateDefaultEntry);
    const bool configs = HOOK(Cmd_Exec_f, base + g_iw->Cmd_Exec_f);

    if (!opens || !loads || !unloads)
        log_warning("game", "fast files are not listed, the zone loader could not be hooked");

    return opens && loads && unloads && missing && configs;
}
