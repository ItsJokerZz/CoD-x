#include "TITLES/S1/includes.hpp"

using com_error_t = void (*)(int code, const char* format, ...);

static constexpr size_t ERROR_TEXT = 1024;

static void* Com_Error_s = nullptr;

static constexpr int WEAPON_CONFIGSTRINGS = 0xF6A;
static constexpr int WEAPON_SLOTS = 700;
static constexpr int WEAPON_INDEX_MASK = 0x3FF;
static constexpr int WEAPON_LOG_LIMIT = 12;
static constexpr char WEAPON_MISMATCH[] = "Weapon index mismatch";

using get_config_string_t = const char* (*)(int index);
using weapon_index_t = uint32_t (*)(const char* name, int create);

static void log_weapon_mismatch()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int logged = 0;
    int listed = 0;

    for (int i = 1; i < WEAPON_SLOTS && logged < WEAPON_LOG_LIMIT; ++i)
    {
        const char* name = ((get_config_string_t)(base + s1_addr::mode::CL_GetConfigString))(WEAPON_CONFIGSTRINGS + i);

        if (!name || !name[0])
            continue;

        ++listed;

        const int index = (int)(((weapon_index_t)(base + s1_addr::mode::BG_GetWeaponIndexForName))(name, 0) & WEAPON_INDEX_MASK);

        if (index != i)
        {
            printf("[game] weapon slot %d from the server is %s, this console has it at %d\n", i, name, index);
            ++logged;
        }
    }

    printf("[game] %d weapon slot(s) listed by the server, %d mismatch(es) logged\n", listed, logged);
}

using open_zone_t = int (*)(int flag, const char* name);

static void* DB_OpenZoneFile_s = nullptr;

static constexpr size_t LANGUAGE_PREFIX = 4;
static const char* const OPTIONAL_ZONE_ENDS[] = { "_path.ff", "_load.ff" };
static constexpr char OPTIONAL_ZONE_START[] = "patch_";

static bool optional_zone(const char* name, size_t length)
{
    if (length > LANGUAGE_PREFIX && name[LANGUAGE_PREFIX - 1] == '_' && strncmp(name, "mp_", 3))
    {
        name += LANGUAGE_PREFIX;
        length -= LANGUAGE_PREFIX;
    }

    if (!strncmp(name, OPTIONAL_ZONE_START, sizeof(OPTIONAL_ZONE_START) - 1))
        return true;

    for (const char* end : OPTIONAL_ZONE_ENDS)
    {
        const size_t size = strlen(end);

        if (length > size && !strcmp(name + length - size, end))
            return true;
    }

    return false;
}

static int DB_OpenZoneFile_d(int flag, const char* name)
{
    const int handle = ((open_zone_t)DB_OpenZoneFile_s)(flag, name);

    const size_t length = name ? strlen(name) : 0;

    if (handle == -1 && length > 3 && !strcmp(name + length - 3, ".ff") && !optional_zone(name, length))
        printf("[game] zone file %s could not be opened\n", name);

    return handle;
}

static void Com_Error_d(int code, const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Com_Error code %d: %s (from +0x%llX)\n", code, text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));

    if (!strncmp(text, WEAPON_MISMATCH, sizeof(WEAPON_MISMATCH) - 1))
        log_weapon_mismatch();
    log_flush();
    ((com_error_t)Com_Error_s)(code, "%s", text);
}

using sys_error_t = void (*)(const char* format, ...);

static void* Sys_Error_s = nullptr;

static void Sys_Error_d(const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Sys_Error: %s (from +0x%llX)\n", text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    s1_mode_log_memory("at the fatal error");
    log_flush();
    ((sys_error_t)Sys_Error_s)("%s", text);
}

bool s1_errors_install()
{
    if (!HOOK(Sys_Error, (uintptr_t)get_base_address() + s1_addr::online::Sys_Error))
        printf("[game] Sys_Error could not be hooked, fatal errors are not logged\n");

    if (!HOOK(DB_OpenZoneFile, (uintptr_t)get_base_address() + s1_addr::mode::DB_OpenZoneFile))
        printf("[game] DB_OpenZoneFile could not be hooked, missing zone files are not named\n");

    const bool hooked = HOOK(Com_Error, (uintptr_t)get_base_address() + s1_addr::console::Com_Error);

    if (!hooked)
        printf("[game] Com_Error could not be hooked, game errors are not logged\n");

    return hooked;
}
