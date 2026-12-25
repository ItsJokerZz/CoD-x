#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/ui/motd.hpp"

static constexpr char DAY_FILE[] = "motd_day";
static constexpr char SEEN_DVAR[] = "codx_motd_seen";
static constexpr uint32_t SECONDS_PER_DAY = 86400;
static constexpr size_t PATH_SIZE = 256;
static constexpr size_t DAY_TEXT = 16;

static bool g_checked = false;

static uint32_t today()
{
    return (uint32_t)(codx_clock_now() / SECONDS_PER_DAY);
}

bool motd_day_seen(const char* path)
{
    size_t size = 0;
    uint8_t* const data = file_read_all(path, DAY_TEXT, &size);

    if (!data)
        return false;

    char text[DAY_TEXT + 1] = {};

    memcpy(text, data, size < DAY_TEXT ? size : DAY_TEXT);
    codx_free(data);

    return (uint32_t)strtoul(text, nullptr, 10) == today();
}

void motd_day_save(const char* path)
{
    char text[DAY_TEXT];
    const int length = snprintf(text, sizeof(text), "%u", today());

    if (!file_write(path, text, (size_t)length))
        log_warning("motd", "the day the message was shown could not be saved");
}

void iw_motd_frame()
{
    char path[PATH_SIZE];
    char seen[8];

    if (g_checked)
    {
        if (!iw_dvar_text(iw_dvar_find(SEEN_DVAR), IW_DVAR_CURRENT, seen, sizeof(seen)) || strcmp(seen, "1"))
            return;

        iw_cbuf_add("set codx_motd_seen 0\n");

        if (iw_user_file(DAY_FILE, path, sizeof(path)))
            motd_day_save(path);

        return;
    }

    if (!iw_console_ready() || !iw_user_file(DAY_FILE, path, sizeof(path)))
        return;

    g_checked = true;
    iw_cbuf_add(motd_day_seen(path) ? "set codx_motd_due 0\n" : "set codx_motd_due 1\n");
}
