#include "includes.hpp"

struct game_probe
{
    game        game;
    const char* name;
    const char* tag;
    uintptr_t   offset;
};

static const game_probe g_probes[] =
{
    { game::IW6, "IW6 (Ghosts)",                   "IW6", 0x8251D7 },
    { game::H1,  "H1 (Modern Warfare Remastered)", "H1",  0xB991AB },
    { game::T7,  "T7 (Black Ops III)",             "T7",  0x1312346 },
};

const char* game_tag(game game)
{
    for (const game_probe& probe : g_probes)
        if (probe.game == game)
            return probe.tag;

    return nullptr;
}

game detect_current_game()
{
    g_game = game::Unsupported;

    const uint64_t base = get_base_address();

    if (!base)
    {
        g_game_detected = true;
        printf("executable not found, game not detected\n");

        return g_game;
    }

    for (const game_probe& probe : g_probes)
    {
        const uintptr_t at = base + probe.offset;

        if (has_text(at, "Multiplayer") || has_text(at, "multiProgress"))
        {
            g_game = probe.game;
            g_game_detected = true;

            printf("%s detected\n", probe.name);
            notify("CoD-x loaded!\n%s detected", probe.name);

            return g_game;
        }
    }

    g_game_detected = true;
    printf("unsupported game\n");
    notify("CoD-x: unsupported game");

    return g_game;
}
