#include "TITLES/T7/includes.hpp"
#include "SHARED/ui/motd.hpp"

static constexpr char MOTD_DAY_FILE[] = "motd_day";
static constexpr char MOTD_SEEN_DVAR[] = "codx_motd_seen";
static constexpr char MOTD_DUE_DVAR[] = "codx_motd_due";
static constexpr size_t MOTD_PATH = 256;

static bool g_motd_checked = false;

void t7_motd_day_frame()
{
    char path[MOTD_PATH];

    if (g_motd_checked)
    {
        const char* const seen = t7_dvar_text(MOTD_SEEN_DVAR);

        if (!seen || strcmp(seen, "1"))
            return;

        t7_dvar_set(MOTD_SEEN_DVAR, "0");

        if (t7_user_file(0, MOTD_DAY_FILE, path, sizeof(path)))
            motd_day_save(path);

        return;
    }

    if (!t7_user_file(0, MOTD_DAY_FILE, path, sizeof(path)))
        return;

    g_motd_checked = true;
    t7_dvar_set(MOTD_SEEN_DVAR, "0");
    t7_dvar_set(MOTD_DUE_DVAR, motd_day_seen(path) ? "0" : "1");
}
