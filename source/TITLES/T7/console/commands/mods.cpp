#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/mods.hpp"

static constexpr char MODS_PREFIX[] = "mods/";

static bool wanted_mod(const console_args_t& args, char* out, size_t size)
{
    if (args.argc < 2 || !console_join(args, 1, out, size))
        return false;

    const size_t prefix = sizeof(MODS_PREFIX) - 1;

    if (!strncasecmp(out, MODS_PREFIX, prefix))
        memmove(out, out + prefix, strlen(out + prefix) + 1);

    return out[0] != 0;
}

static void loadmod_command(const console_args_t& args)
{
    char name[T7_MOD_NAME];

    if (!wanted_mod(args, name, sizeof(name)))
    {
        log_info("loadmod", "usage: loadmod mods/<folder>");
        return;
    }

    const char* const path = t7_gsc_mod_path(name);

    if (!path)
    {
        log_error("loadmod", "There is no mod called %s.", name);
        return;
    }

    const char* const slash = strrchr(path, '/');
    t7_mod_list_t chosen;

    str_copy(name, sizeof(name), slash ? slash + 1 : path);
    t7_mods_chosen(&chosen);

    if (t7_mods_has(chosen, name))
    {
        log_info("loadmod", "%s is already loaded.", name);
        return;
    }

    if (!t7_mods_add(&chosen, name))
    {
        log_error("loadmod", "%s can't be loaded, up to %d mods load at once.", name, T7_MODS_MAX);
        return;
    }

    t7_mods_choose(chosen);
    log_info("loadmod", "Loading %s.", name);
}

static void unloadmod_command(const console_args_t& args)
{
    char name[T7_MOD_NAME];
    t7_mod_list_t chosen;

    t7_mods_chosen(&chosen);

    if (!chosen.count)
    {
        log_info("unloadmod", "No mod is loaded.");
        return;
    }

    if (!wanted_mod(args, name, sizeof(name)))
    {
        chosen.count = 0;
        t7_mods_choose(chosen);
        log_info("unloadmod", "Every mod is unloaded.");
        return;
    }

    if (!t7_mods_remove(&chosen, name))
    {
        log_error("unloadmod", "%s is not loaded.", name);
        return;
    }

    t7_mods_choose(chosen);
    log_info("unloadmod", "%s is unloaded.", name);
}

void t7_mods_commands_register()
{
    t7_command("loadmod", loadmod_command);
    t7_command("unloadmod", unloadmod_command);
}
