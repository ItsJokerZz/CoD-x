#include "includes.hpp"

struct build_marker_t
{
    uint32_t offset;
    game     id;
};

struct title_string_t
{
    const char* text;
    game        id;
};

struct game_info_t
{
    const char* tag;
    const char* label;
    const char* version;
};

static const build_marker_t g_build_markers[] =
{
    { 0x8251D7, game::IW6 }, { 0x80AFC1, game::S1 }, { 0xB991AB, game::H1 }, { 0x1312346, game::T7 }
};

static const title_string_t g_title_strings[] =
{
    { "IW6 MP", game::IW6 }, { "S1 MP", game::S1 }, { "H1 MP", game::H1 }, { "codbo3", game::T7 }
};

static constexpr char SINGLE_PLAYER_EXECUTABLE[] = "default.elf";

static game_info_t game_info(game id)
{
    switch (id)
    {
    case game::IW6: return { "IW6", "GHO (IW6)", "1.21" };
    case game::S1:  return { "S1",  "AW (S1)",   "1.24" };
    case game::H1:  return { "H1",  "MWR (H1)",  "1.15" };
    case game::T7:  return { "T7",  "BO3 (T7)",  "1.33" };
    default:        return { nullptr, nullptr, nullptr };
    }
}

const char* game_tag(game game)
{
    return game_info(game).tag;
}

static game detect_by_marker(uintptr_t base)
{
    for (const build_marker_t& marker : g_build_markers)
    {
        const uintptr_t at = base + marker.offset;

        if (has_text(at, "Multiplayer") || has_text(at, "multiProgress") || has_text(at, "ui_multiplayer"))
            return marker.id;
    }

    return game::Unsupported;
}

static game detect_by_title_string()
{
    for (const title_string_t& title : g_title_strings)
        if (scan_string(title.text))
            return title.id;

    return game::Unsupported;
}

static void report_unsupported()
{
    const game_info_t info = game_info(detect_by_title_string());

    if (!info.label)
    {
        printf("unsupported game, no supported title was found in the running executable, %s\n", platform_text());
        notify("CoD-x: this game is not supported");
        return;
    }

    printf("%s found but not on version %s, the game needs updating, %s\n", info.label, info.version, platform_text());
    notify("CoD-x: %s is out of date\nUpdate the game to version %s", info.label, info.version);
}

game detect_current_game()
{
    g_game = game::Unsupported;

    const uint64_t base = get_base_address();

    if (!base)
    {
        g_game_detected = true;
        printf("executable not found, game not detected, %s\n", platform_text());

        return g_game;
    }

    const game detected = detect_by_marker((uintptr_t)base);

    if (detected != game::Unsupported)
    {
        const game_info_t info = game_info(detected);

        g_game = detected;
        g_game_detected = true;

        printf("%s detected, %s\n", info.label, platform_text());
        notify("CoD-x loaded!\n%s detected", info.label);

        return g_game;
    }

    g_game_detected = true;

    if (module_loaded(SINGLE_PLAYER_EXECUTABLE))
    {
        printf("%s is running (single player or the first load), CoD-x stays off until a supported mode starts, %s\n", SINGLE_PLAYER_EXECUTABLE, platform_text());

        return g_game;
    }

    report_unsupported();

    return g_game;
}
