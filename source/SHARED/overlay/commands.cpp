#include "includes.hpp"

static bool parse_flag(const console_args_t& args, bool current)
{
    const char* value = console_arg(args, 1);

    if (!value[0])
        return !current;

    return strcmp(value, "0") && strcmp(value, "off") && strcmp(value, "false");
}

static bool overlay_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", overlay_visible() ? 1 : 0) > 0;
}

static bool overlay_log_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", overlay_log_visible() ? 1 : 0) > 0;
}

static void overlay_command(const console_args_t& args)
{
    const bool next = parse_flag(args, overlay_visible());

    overlay_set_visible(next);
    printf("[overlay] prompt %s\n", next ? "on" : "off");
}

static void overlay_log_command(const console_args_t& args)
{
    const bool next = parse_flag(args, overlay_log_visible());

    overlay_set_log_visible(next);
    printf("[overlay] log panel %s\n", next ? "on" : "off");
}

static const char* const CHANNEL_NAMES[OVERLAY_CHANNELS] = {
    "dontfilter", "error", "gamenotify", "boldgame", "subtitle", "obituary", "logfile_only", "console_only", "gfx", "sound", "files", "devgui", "profile",
    "ui", "client", "server", "system", "playerweap", "ai", "anim", "physics", "fx", "leaderboards", "parserscript", "script", "coopinfo",
};

static void print_line(const char* text)
{
    printf("[con] %s\n", text);
    overlay_add_line(text);
}

static void list_channels(bool visible_only)
{
    char line[LINES_LEN];

    for (int i = 0; i < OVERLAY_CHANNELS; ++i)
    {
        if (visible_only && !overlay_channel_visible(i))
            continue;

        snprintf(line, sizeof(line), "%2i: %s%s", i, CHANNEL_NAMES[i], visible_only || overlay_channel_visible(i) ? "" : " (hidden)");
        print_line(line);
    }
}

static void channel_list_command(const console_args_t&)
{
    list_channels(false);
}

static void visible_channel_list_command(const console_args_t&)
{
    list_channels(true);
}

static void set_channels(const console_args_t& args, bool visible, const char* verb)
{
    const char* const name = console_arg(args, 1);
    char line[LINES_LEN];

    if (!name[0])
    {
        snprintf(line, sizeof(line), "USAGE: %s <channel name, or * for all>", verb);
        print_line(line);
        return;
    }

    bool found = false;

    for (int i = 0; i < OVERLAY_CHANNELS; ++i)
    {
        if (strcmp(name, "*") && strcasecmp(name, CHANNEL_NAMES[i]))
            continue;

        overlay_set_channel_visible(i, visible);
        found = true;
    }

    if (!found)
    {
        snprintf(line, sizeof(line), "Unknown channel \"%s\", see con_channellist", name);
        print_line(line);
    }
}

static void show_channel_command(const console_args_t& args)
{
    set_channels(args, true, "con_showchannel");
}

static void hide_channel_command(const console_args_t& args)
{
    set_channels(args, false, "con_hidechannel");
}

void overlay_commands_register()
{
    console_command("con_channellist", channel_list_command);
    console_command("con_visiblechannellist", visible_channel_list_command);
    console_command("con_showchannel", show_channel_command);
    console_command("con_hidechannel", hide_channel_command);
    console_command_value("overlay", overlay_command, overlay_value, "0");
    console_command_value("overlaylog", overlay_log_command, overlay_log_value, "0");
}
