#include "includes.hpp"
#include "SHARED/console/output.hpp"

static constexpr char OWN_PREFIX[] = "codx_";
static constexpr char NO_NAME[] = "none";
static constexpr size_t CONFIGSTRING_SHOWN = 160;
static const char* const SILENT_TYPES[] = { "xanim", "xmodel", "sound", "localize" };

static void print_line(const char* format, ...) __attribute__((format(printf, 1, 2)));

static void print_line(const char* format, ...)
{
    char line[LINES_LEN];
    va_list args;

    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);

    log_console(line);
}

void output_zone_loading(const char* name)
{
    print_line("Loading fastfile %s", name);
}

void output_zone_loading(const char* name, int priority)
{
    print_line("FastFileLoad: Setting %s to XZONE_LOADING.", name);
    print_line("FastFileLoad: %s, FastFilePriority: %d", name, priority);
    print_line("Loading fastfile '%s'", name);
}

void output_zone_loaded(const char* name, int milliseconds)
{
    if (g_game == game::T7)
        print_line("FastFileLoad: Setting %s to XZONE_LOADED in %dms.", name, milliseconds);
    else
        print_line("Loaded fastfile %s in %dms", name, milliseconds);
}

void output_zone_failed(const char* name)
{
    log_error("zone", "ERROR: Could not find zone '%s'", name);
}

void output_zone_unloaded(const char* name)
{
    if (g_game == game::T7)
        print_line("Unloaded fastfile '%s'", name);
    else
        print_line("Unloaded fastfile %s", name);
}

void output_zone_unloading(const char* name)
{
    print_line("Unloading assets from fastfile '%s' and creating default assets stubs", name);
}

void output_xpaks_added(const char* zone, int milliseconds)
{
    print_line("Added XPaks for %s, %dms", zone, milliseconds);
}

void output_xpak_added(const char* name, uint32_t items)
{
    print_line("Added xpak file: %s (%u items)", name, items);
}

void output_xpak_empty(const char* path)
{
    print_line("xpak is empty: %s", path);
}

void output_xpak_removed(const char* name)
{
    print_line("Removed xpak file: %s", name);
}

void output_common_loading()
{
    print_line("CommonFastfileLoad: CURRENT mode fastfile STARTING LOAD.");
}

void output_asset_waited(const char* type, const char* name, int milliseconds)
{
    print_line("Waited %d msec for asset '%s' of type '%s'.", milliseconds, name, type);
}

void output_asset_missing_waited(const char* name, int milliseconds)
{
    print_line("^1Error: Waited %d msec for missing asset \"%s\".", milliseconds, name);
}

void output_asset_redundant(const char* type, const char* name, const char* zone, const char* loading)
{
    print_line("Redundant %s asset '%s' found in zone '%s' while loading zone '%s'", type, name, zone, loading);
}

void output_sounds_loading(const char* zone)
{
    print_line("Loading sounds for '%s'", zone);
}

void output_sounds_loaded(const char* zone, int milliseconds)
{
    print_line("Loaded sounds for '%s' %dms", zone, milliseconds);
}

void output_bank_adding(const char* name, int priority, bool patch)
{
    print_line("SOUND Adding Bank %s %d %s", name, priority, patch ? "patch" : "normal");
}

void output_bank_removing(int slot, const char* name, bool patch)
{
    print_line("SOUND Removing Bank %d %s %s", slot, name, patch ? "patch" : "");
}

void output_bank_state(const char* name, bool patch, int before, int after)
{
    print_line("SOUND load state for %s%s changed from %d to %d", name, patch ? " patch" : "", before, after);
}

void output_bank_entries(const char* path, uint32_t count)
{
    print_line("SOUND entry alloc %s %u", path, count);
}

void output_bank_entries_failed(const char* path)
{
    print_line("^1Error: SOUND ERROR: unable to allocate sound bank entries for %s", path);
}

void output_bank_loaded(const char* path, uint64_t entries, uint64_t data)
{
    print_line("SOUND loaded alloc %s %016llX %016llX", path, (unsigned long long)entries, (unsigned long long)data);
}

void output_weapon_unknown(const char* function, const char* name)
{
    print_line("^1Error: %s unknown weapon '%s'", function, name);
}

void output_dvar_invalid(const char* name, const char* value, const char* domain)
{
    print_line("^1Error: '%s' is not a valid value for dvar '%s'", value, name);
    print_line("  %s", domain);
}

void output_game_starting(const char* date)
{
    print_line("------- Game Initialization -------");
    print_line("gamename: Call of Duty\xC2\xAE");
    print_line("gamedate: %s", date);
    print_line("Not logging game server log.");
}

void output_game_started()
{
    print_line("-----------------------------------");
}

void output_game_shutdown(int free_scripts)
{
    print_line("==== ShutdownGame (%d) ====", free_scripts);
}

void output_gametype(const char* name, const char* script)
{
    print_line("Setting up gametype %s (running script %s)", name, script);
}

void output_category(const char* name)
{
    print_line("Setting up rules for the '%s' category", name);
}

void output_playlist_config(const char* config, const char* playlist)
{
    print_line("Executing playlist config %s for playlist %s", config, playlist);
}

void output_playlist_invalid(int line, int playlist)
{
    print_line("^1Error: line %d: Invalid line in playlist %d", line, playlist);
}

void output_configstring(int index, const char* text)
{
    char shown[CONFIGSTRING_SHOWN];
    size_t used = 0;

    for (; text[used] && used + 1 < sizeof(shown); ++used)
        shown[used] = (uint8_t)text[used] < ' ' || (uint8_t)text[used] > '~' ? '?' : text[used];

    shown[used] = 0;
    print_line("Client: Registering configstring index %d with data %s", index, shown);
}

static bool missing_shown(const char* type, const char* name)
{
    for (const char* const silent : SILENT_TYPES)
        if (!strcmp(type, silent))
            return false;

    if (!strncmp(name, OWN_PREFIX, sizeof(OWN_PREFIX) - 1))
        return false;

    return strcmp(type, "rawfile") || !strstr(name, ".cfg");
}

void output_asset_missing(const char* type, const char* name)
{
    if (!type || !name || !missing_shown(type, name))
        return;

    print_line("^1Error: Could not find %s \"%s\".", type, name);
}

void output_exec_fastfile(const char* file)
{
    const char* const slash = strrchr(file, '/');

    print_line("execing %s%s from fastfile", file, strchr(slash ? slash : file, '.') ? "" : ".cfg");
}

void output_exec(const char* file)
{
    print_line("execing %s from disk", file);
}

void output_exec_failed(const char* file)
{
    const console_reply_t reply;

    log_warning("config", "couldn't exec %s", file);
}

void output_unknown_command(const char* name)
{
    print_line("Unknown command \"%s\"", name);
}

void output_script_loading(const char* name)
{
    const console_reply_t reply;

    log_info("gsc", "Loading custom gsc '%s.gsc'", name);
}

void output_script_loaded(const char* name, const char* function)
{
    print_line("Loaded '%s::%s'", name, function);
}

void output_script_running(const char* name, const char* function)
{
    print_line("Executing '%s::%s'", name, function);
}

void output_script_error(const char* name, const char* error)
{
    log_console("^1*********** script compile error *************");
    log_error("gsc", "failed to compile '%s': %s", name, error);
    log_console("^1**********************************************");
}

void output_mod_loading(const char* path)
{
    const console_reply_t reply;

    log_info("mods", "Loading mod %s", path);
}

void output_mod_unloading(const char* path)
{
    const console_reply_t reply;

    log_info("mods", "Unloading mod %s", path);
}

static const char* name_or_none(const char* name)
{
    return name && name[0] ? name : NO_NAME;
}

void output_mod_changing(const char* name)
{
    print_line("Mod Change Queued: %s", name_or_none(name));
}

void output_mod_starting(const char* name)
{
    print_line("ModLoad start: %s", name_or_none(name));
}

void output_mod_reset(const char* name)
{
    print_line("ModLoad reset: %s", name_or_none(name));
}

void output_mod_done(const char* name)
{
    print_line("ModLoad done: %s", name_or_none(name));
}

void output_search_paths(const char* language, const char* const* paths, int count)
{
    print_line("----- FS_Startup -----");
    print_line("Current language: %s", language);
    print_line("Current search path:");

    for (int i = 0; i < count; ++i)
        print_line("%s", paths[i]);

    print_line("----------------------");
}

void output_usermap(const char* name)
{
    print_line("AddUsermap: %s", name_or_none(name));
}

void output_map_starting(const char* map)
{
    const console_reply_t reply;

    log_info("server", "Starting map: %s", map);
}

void output_map_restarting(const char* map)
{
    const console_reply_t reply;

    log_info("server", "Restarting map: %s", map);
}

void output_connecting(const char* address)
{
    const console_reply_t reply;

    log_info("connect", "Connecting to %s", address);
}

void output_connect_failed()
{
    const console_reply_t reply;

    log_info("connect", "Cannot connect to server.");
}

void output_server_started()
{
    const console_reply_t reply;

    log_console("==================================");
    log_info("server", "Server started!");
    log_console("==================================");
}

void output_server_shutdown()
{
    const console_reply_t reply;

    log_info("server", "----- Server Shutdown -----");
}
