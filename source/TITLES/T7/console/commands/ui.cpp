#include "TITLES/T7/includes.hpp"

static constexpr size_t LUA_SIZE = 2048;

static constexpr char OPEN_MENU[] = "local name = \"%s\" local lui, under = rawget(_G, \"LUI\"), nil local open = rawget(_G, \"OpenOverlay\") "
                                    "for _, root in pairs(type(lui) == \"table\" and lui.roots or {}) do local child = root:getFirstChild() while child ~= nil do local title = child.menuName "
                                    "if title and title ~= \"main\" and title ~= \"Main\" and not child.occludedBy then under = child end child = child:getNextSibling() end end "
                                    "if type(lui) ~= \"table\" or type(lui.createMenu) ~= \"table\" or type(rawget(lui.createMenu, name)) ~= \"function\" then out(\"There is no menu called \" .. name .. \" right now.\") "
                                    "elseif type(open) ~= \"function\" or under == nil then out(\"There is no menu on the screen to open it from.\") "
                                    "else local ok, problem = pcall(open, under, name, 0) if not ok then out(problem) end end";

static char g_lua[LUA_SIZE] = {};
static volatile bool g_lua_ready = false;

static void queue_lua(const char* text)
{
    if (g_lua_ready)
    {
        log_warning("lua", "The previous lua line has not run yet.");
        return;
    }

    snprintf(g_lua, sizeof(g_lua), "local function out(x) Engine.SetDvar(\"codx_lua_log\", \">\" .. string.gsub(tostring(x), \"\\n\", \"\\n>\")) end %s", text);
    __sync_synchronize();
    g_lua_ready = true;
}

static bool lua_command(const console_args_t&, const char* text)
{
    if (*text)
        queue_lua(text);
    else
        log_info("lua", "usage: lua <code>, out(value) prints a value");

    return true;
}

static void lui_open_command(const console_args_t& args)
{
    const char* const name = console_arg(args, 1);

    if (args.argc != 2 || !name[0] || strpbrk(name, "\"\\"))
    {
        log_info("lui_open", "usage: lui_open <name>");
        return;
    }

    char code[LUA_SIZE];

    snprintf(code, sizeof(code), OPEN_MENU, name);
    queue_lua(code);
}

static void lui_restart_command(const console_args_t&)
{
    t7_lobby_host_t host;

    if (t7_lobby_in_level() || t7_lobby_guest(&host))
    {
        log_info("lui_restart", "The menus only restart outside of a match and someone else's lobby.");
        return;
    }

    t7_mod_menus_restart();
}

static void gobblegum_command(const console_args_t& args)
{
    char names[T7_BGB_PACK_SIZE][T7_BGB_NAME_MAX] = {};
    int32_t count = 0;

    for (int i = 2; i < args.argc && count < T7_BGB_PACK_SIZE; ++i)
        str_copy(names[count++], T7_BGB_NAME_MAX, args.argv[i]);

    t7_bgb_request((int32_t)atoi(console_arg(args, 1)), names, count);
}

void t7_ui_commands_frame()
{
    if (!g_lua_ready || (t7_lua_state() && !t7_lua_try_lock()))
        return;

    const bool locked = t7_lua_state() != 0;

    if (!t7_lua_run(g_lua))
        log_error("lua", "The line could not run.");

    if (locked)
        t7_lua_unlock();

    __sync_synchronize();
    g_lua_ready = false;
}

void t7_ui_commands_register()
{
    t7_command_line("lua", lua_command);
    t7_command("lui_open", lui_open_command);
    t7_command("lui_restart", lui_restart_command);
    t7_command_hidden("codx_bgb_refresh", gobblegum_command);
    t7_command_game("codx_bgb_refresh");
}
