#include "TITLES/T7/includes.hpp"

static constexpr int32_t RAWFILE_TYPE = 47;
static constexpr int32_t STRINGTABLE_TYPE = 48;
static constexpr int32_t LOCALIZE_TYPE = 22;
static constexpr int32_t SCRIPT_TYPE = 54;
static constexpr size_t FILE_MAX = 192;
static constexpr int MISSING_KEPT = 48;
static constexpr char OPTIONAL_DVAR[] = "codx_lua_optional";
static constexpr char OPTIONAL_TEXT[] = "return \"codx_module_missing\"\n";
static const lua_file_t g_optional_file = { "codx/missing.lua", sizeof(OPTIONAL_TEXT) - 1, 0, OPTIONAL_TEXT };

static void* DB_FindXAssetHeader_s = nullptr;
static char g_last_file[FILE_MAX];

static bool raw_file_missing(uint64_t result)
{
    if (!result || !readable(result, sizeof(lua_file_t)))
        return true;

    const lua_file_t* const file = (const lua_file_t*)result;

    return !file->buffer || file->length <= 0;
}

static void note_missing_file(const char* text, size_t length)
{
    static volatile int lock = 0;
    static char seen[MISSING_KEPT][FILE_MAX];
    static int count = 0;

    spin_lock(&lock);

    bool known = false;

    for (int i = 0; i < count && !known; ++i)
        known = !strcmp(seen[i], text);

    const bool fresh = !known && count < MISSING_KEPT;

    if (fresh)
    {
        memcpy(seen[count], text, length);
        seen[count][length] = 0;
        ++count;
    }

    spin_unlock(&lock);

    if (fresh)
        log_warning("lua", "could not find %s", text);
}

static bool file_optional(const char* name)
{
    const uintptr_t dvar = t7_dvar_find(OPTIONAL_DVAR);
    const char* const wanted = dvar ? t7_dvar_string(dvar) : nullptr;

    return wanted && wanted[0] && !strcasecmp(wanted, name);
}

static uint64_t find_asset(HOOK_ARGS)
{
    if ((int32_t)a1 == STRINGTABLE_TYPE && a2 && readable(a2, 8))
    {
        const uint64_t found = ((hook_passthrough_t)DB_FindXAssetHeader_s)(HOOK_FORWARD);
        const uint64_t table = (uint64_t)t7_loot_table_fallback((const char*)a2, (uintptr_t)found);

        if (table != found)
            t7_output_asset_served((const char*)a2);

        return table;
    }

    if ((int32_t)a1 == SCRIPT_TYPE && a2)
    {
        if (const uint64_t custom = t7_gsc_find((const char*)a2))
            return custom;

        if (const uint64_t script = t7_usermaps_script_override((const char*)a2))
            return t7_usermaps_menu_script((const char*)a2, script);

        return t7_usermaps_menu_script((const char*)a2, ((hook_passthrough_t)DB_FindXAssetHeader_s)(HOOK_FORWARD));
    }

    const char* lua_name = nullptr;
    size_t lua_length = 0;

    if ((int32_t)a1 == RAWFILE_TYPE && a2 && readable(a2, 16))
    {
        const char* const text = (const char*)a2;
        size_t length = 0;

        while (length < FILE_MAX - 1 && text[length])
            ++length;

        if (length > 4 && !memcmp(text + length - 4, ".lua", 4))
        {
            memcpy(g_last_file, text, length);
            g_last_file[length] = 0;

            lua_name = text;
            lua_length = length;

            if (const lua_file_t* const mine = lua_file_find(text))
                return (uint64_t)mine;

            const lua_file_t* const pc = t7_lui_pc_replacement(text);

            if (pc && !t7_usermaps_mod_ships(pc->name))
                return (uint64_t)pc;
        }
    }

    const uint64_t result = ((hook_passthrough_t)DB_FindXAssetHeader_s)(HOOK_FORWARD);

    if (lua_name && !raw_file_missing(result))
        t7_lui_keep(lua_name, (const lua_file_t*)result);

    if (lua_name && raw_file_missing(result))
    {
        const lua_file_t* const copy = t7_lui_pc_copy(lua_name);
        const lua_file_t* const served = copy ? copy : t7_lui_kept(lua_name);

        if (served)
        {
            t7_output_asset_served(lua_name);
            return (uint64_t)served;
        }

        if (file_optional(lua_name))
        {
            t7_output_asset_served(lua_name);
            return (uint64_t)&g_optional_file;
        }

        note_missing_file(lua_name, lua_length);
    }

    if ((int32_t)a1 == LOCALIZE_TYPE && a2 && (result == 0 || *(const uint64_t*)result == 0 || t7_localize_forced((const char*)a2)))
    {
        if (const void* const entry = t7_localize_find((const char*)a2))
            return (uint64_t)entry;

        if (const void* const entry = t7_usermaps_name_text((const char*)a2))
            return (uint64_t)entry;
    }

    return result;
}

static uint64_t DB_FindXAssetHeader_d(HOOK_ARGS)
{
    const uint64_t found = find_asset(HOOK_FORWARD);

    t7_output_asset_done((int32_t)a1, (const char*)a2);

    return found;
}

const char* t7_lua_last_file()
{
    return g_last_file[0] ? g_last_file : "none";
}

void t7_lua_files_install()
{
    if (!HOOK(DB_FindXAssetHeader, (uintptr_t)get_base_address() + t7_addr::assets::DB_FindXAssetHeader))
        log_error("lua", "CoD-x's menus and text are not served, the asset lookup hook failed");
}
