#include "TITLES/IW6/includes.hpp"

static constexpr int ARENA_MAX = 64;
static constexpr size_t ARENA_STRIDE = 4508;
static constexpr size_t ARENA_MAPNAME = 13876;
static constexpr size_t ARENA_LONGNAME = 13844;
static constexpr size_t ARENA_MAPIMAGE = 13924;

bool iw6_browser_map_info(const char* map, const char** longname, const char** image)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int* const count = (const int*)(base + iw6_addr::arena::ui_numArenas);

    if (*count <= 0)
        ((void (*)())(base + iw6_addr::arena::UI_LoadArenas))();

    const int arenas = *count < ARENA_MAX ? *count : ARENA_MAX;

    for (int i = 0; i < arenas; ++i)
    {
        const char* const entry = (const char*)(base + iw6_addr::arena::ui_arenaInfos + ARENA_STRIDE * (size_t)i);

        if (!str_equals_nocase(entry + ARENA_MAPNAME, map))
            continue;

        *longname = entry + ARENA_LONGNAME;
        *image = entry + ARENA_MAPIMAGE;
        return true;
    }

    return false;
}
