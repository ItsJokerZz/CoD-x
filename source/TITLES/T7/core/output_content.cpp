#include "TITLES/T7/includes.hpp"

#include "SHARED/console/output.hpp"
#include "TITLES/T7/gsc/scripts.hpp"

static constexpr char GAME_FOLDER[] = "/app0";
static constexpr size_t NAME_SIZE = 64;
static constexpr size_t PATH_SIZE = SANDBOX_PATH_SIZE;
static constexpr int CHECK_FRAMES = 15;
static constexpr int PATHS_MAX = T7_MODS_MAX + 1;

static char g_mod[T7_MODS_TEXT] = {};
static char g_usermap[NAME_SIZE] = {};
static int g_frames = 0;

static void show_mod_change(const char* chosen)
{
    static char folders[T7_MODS_MAX][PATH_SIZE];
    const char* paths[PATHS_MAX];
    t7_mod_list_t list;
    int count = 0;

    t7_mods_parse(chosen, &list);

    output_mod_changing(chosen);

    if (chosen[0])
        output_mod_starting(chosen);
    else
        output_mod_reset(g_mod);

    for (int i = 0; i < list.count; ++i)
    {
        const char* const folder = t7_gsc_mod_path(list.names[i]);

        if (folder && str_copy(folders[count], sizeof(folders[count]), folder))
        {
            paths[count] = folders[count];
            ++count;
        }
    }

    paths[count++] = GAME_FOLDER;
    output_search_paths(t7_usermaps_language(), paths, count);
    output_mod_done(chosen);
}

void t7_output_mod_frame()
{
    if (++g_frames < CHECK_FRAMES)
        return;

    g_frames = 0;

    char chosen[T7_MODS_TEXT];

    if (!t7_dvar_read(T7_MODS_DVAR, chosen, sizeof(chosen)) || !strcasecmp(chosen, g_mod))
        return;

    show_mod_change(chosen);
    str_copy(g_mod, sizeof(g_mod), chosen);
}

void t7_output_usermap(const char* folder)
{
    if (!strcasecmp(folder, g_usermap))
        return;

    str_copy(g_usermap, sizeof(g_usermap), folder);
    output_usermap(folder);
}
