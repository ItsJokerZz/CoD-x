#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/workshop/settings.hpp"

static bool map_command(const console_args_t& args, const char*)
{
    return t7_launch_lobby() && t7_launch_map(console_arg(args, 1), false);
}

static bool devmap_command(const console_args_t& args, const char*)
{
    return t7_launch_map(console_arg(args, 1), true);
}

static void usermaps_command(const console_args_t&)
{
    t7_usermaps_list();
}

static void modvar_command(const console_args_t& args)
{
    if (args.argc >= 3)
        t7_builtins_modvar(console_arg(args, 1), args.argv[2]);
}

static void download_command(const console_args_t&)
{
    t7_download_accept();
}

static void download_cancel_command(const console_args_t&)
{
    t7_download_cancel();
}

static bool download_path_value(char* out, size_t size)
{
    return str_copy(out, size, t7_download_path()) > 0;
}

static void download_path_command(const console_args_t& args)
{
    const char* const wanted = console_arg(args, 1);

    if (!wanted[0])
    {
        log_info("download", "download_path is \"%s\"", t7_download_path());
        return;
    }

    if (!t7_download_set_path(wanted))
    {
        log_info("download", "download_path takes /data, /mnt/usb0 to /mnt/usb7 or /mnt/ext0 to /mnt/ext7");
        return;
    }

    char drive[SANDBOX_PATH_SIZE];

    if (!download_drive(t7_download_path(), drive, sizeof(drive)))
        log_info("download", "%s is not connected right now", t7_download_path());
}

void t7_maps_commands_register()
{
    t7_command_line("map", map_command);
    t7_command_line("devmap", devmap_command);
    t7_command("usermaps", usermaps_command);
    t7_command("modvar", modvar_command);
    t7_command("download", download_command);
    t7_command("download_cancel", download_cancel_command);
    console_command_value("download_path", download_path_command, download_path_value, "/data");
    t7_workshop_settings_register();
}
