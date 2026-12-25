#include "TITLES/T7/includes.hpp"

static constexpr int32_t SESSION_MODE_SHIFT = 28;
static constexpr int32_t SESSION_MODE_COUNT = 3;
static constexpr size_t NOTE_TEXT = 300;

static const char* const SESSION_MODE_NAMES[SESSION_MODE_COUNT] = { "Zombies", "Multiplayer", "Campaign" };

static uintptr_t g_base = 0;

static bool read_int(uintptr_t at, int32_t* value)
{
    if (!readable(at, sizeof(int32_t)))
        return false;

    *value = *(const int32_t*)at;
    return true;
}

static bool menu_list(char* out, size_t size)
{
    const uintptr_t slot = g_base + t7_addr::process::ui_currMenuNameList;

    if (!readable(slot, sizeof(uintptr_t)))
        return false;

    const uintptr_t dvar = *(const uintptr_t*)slot;

    if (!dvar || !readable(dvar, T7_DVAR_SIZE) || *(const int32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_STRING)
        return false;

    return read_text(out, size, *(const uintptr_t*)(dvar + T7_DVAR_CURRENT));
}

static void notes(crash_writer_t* writer, const crash_snapshot_t&)
{
    char text[NOTE_TEXT];
    int32_t value = 0;

    if (read_text(text, sizeof(text), g_base + t7_addr::process::sysErrorText))
        crash_line(writer, "# Sys_Error: %s", text);

    if (read_int(g_base + t7_addr::console::sessionModeState, &value))
    {
        const int32_t mode = (int32_t)((uint32_t)value << SESSION_MODE_SHIFT) >> SESSION_MODE_SHIFT;

        crash_line(writer, "# session mode: %s", mode >= 0 && mode < SESSION_MODE_COUNT ? SESSION_MODE_NAMES[mode] : "none");
    }

    if (read_int(g_base + t7_addr::process::ffotdVersion, &value))
        crash_line(writer, "# ffotd: %d", value);

    if (menu_list(text, sizeof(text)))
        crash_line(writer, "# menus: %s", text);

    t7_usermaps_crash_note(writer);
}

void t7_crash_install()
{
    g_base = (uintptr_t)get_base_address();

    crash_set_notes(notes);
    crash_stall_thread((const ScePthread*)(g_base + t7_addr::process::backendThread), "render backend");
    crash_stall_thread((const ScePthread*)(g_base + t7_addr::process::streamThread), "stream");
}
