#include "SHARED/gsc/Titles.h"

static GscTitle g_registered[g_gscTitlesMax];
static int g_registered_count = 0;

static bool same_title(const GscTitle& title, Codename c, Platform p, Mode m)
{
    return title.title == c && title.platform == p && title.mode == m;
}

bool GscRegisterTitle(const GscTitle& title)
{
    if (title.title >= Codename::Count || !title.platform || (!title.rows && !title.values))
        return false;

    for (int i = 0; i < g_registered_count; ++i)
    {
        if (same_title(g_registered[i], title.title, title.platform, title.mode))
        {
            g_registered[i] = title;
            return true;
        }
    }

    if (g_registered_count >= g_gscTitlesMax)
        return false;

    g_registered[g_registered_count++] = title;
    return true;
}

const GscTitle* GscFindTitle(Codename c, Platform p, Mode m)
{
    for (int i = 0; i < g_registered_count; ++i)
    {
        if (same_title(g_registered[i], c, p, m))
            return &g_registered[i];
    }

    return nullptr;
}

const GscTitle* GscActiveTitle()
{
    return g_registered_count ? &g_registered[0] : nullptr;
}
