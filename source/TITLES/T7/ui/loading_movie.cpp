#include "TITLES/T7/includes.hpp"

static constexpr size_t MAP_NAME_SPAN = 16;
static constexpr char HUD_MENU[] = "HUD";
static constexpr size_t MAP_ID_MAX = 64;

static uintptr_t g_base = 0;
static void* LUI_AddMenu_s = nullptr;

static bool plain_id(const char* text)
{
    for (size_t i = 0; text[i]; ++i)
    {
        const char c = text[i];

        if (i >= MAP_ID_MAX || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }

    return text[0] != 0;
}

static constexpr const char* INTRO_SUFFIXES[] = { "_loadingmovie", "_load" };
static constexpr char INTRO_EXTENSION[] = ".mkv";
static constexpr char INTRO_DVAR[] = "codx_intro_live";
static constexpr size_t CINEMATIC_PATH = 16;
static constexpr size_t CINEMATIC_PATH_SIZE = 512;
static void* Cinematic_FindFile_s = nullptr;
static uint32_t g_intro_presses = 0;

static constexpr size_t MOVIE_HEADER_READ = 64 * 1024;
static constexpr uint8_t EBML_PIXEL_WIDTH = 0xB0;
static constexpr uint8_t EBML_PIXEL_HEIGHT = 0xBA;
static constexpr uint8_t EBML_DURATION[] = { 0x44, 0x89 };
static constexpr uint8_t EBML_FLOAT = 0x84;
static constexpr uint8_t EBML_DOUBLE = 0x88;
static constexpr uint32_t DECODER_STOCK_WIDTH = 1920;
static constexpr uint32_t DECODER_STOCK_HEIGHT = 1088;
static constexpr uint32_t DECODER_MAX_WIDTH = 3840;
static constexpr uint32_t DECODER_MAX_HEIGHT = 2176;
static constexpr uint32_t DECODER_LEVEL_STOCK = 42;
static constexpr uint32_t DECODER_LEVEL_LARGE = 52;
static constexpr uint64_t MOVIE_FRAMES_KEPT = 24;
static constexpr uint64_t MOVIE_PAGE = 64 * 1024;
static constexpr double STILL_BITS_PER_PIXEL = 0.4;
static constexpr double STILL_MINIMUM_SECONDS = 60.0;

struct movie_info_t
{
    uint32_t width;
    uint32_t height;
    uint64_t bytes;
    double   seconds;
};

static uint8_t g_movie_header[MOVIE_HEADER_READ];
static char g_movie_rejected[MAP_ID_MAX + 1] = {};

static bool ebml_uint(const uint8_t* at, const uint8_t* end, uint32_t* value, size_t* used)
{
    if (at >= end || *at < 0x81 || *at > 0x84)
        return false;

    const size_t length = *at & 0x0F;

    if (at + 1 + length > end)
        return false;

    uint32_t result = 0;

    for (size_t i = 0; i < length; ++i)
        result = (result << 8) | at[1 + i];

    *value = result;
    *used = 1 + length;
    return true;
}

static double movie_seconds(const uint8_t* at, const uint8_t* end)
{
    for (; at + 11 < end; ++at)
    {
        if (at[0] != EBML_DURATION[0] || at[1] != EBML_DURATION[1] || (at[2] != EBML_FLOAT && at[2] != EBML_DOUBLE))
            continue;

        const size_t length = at[2] & 0x0F;
        uint64_t bits = 0;

        for (size_t i = 0; i < length; ++i)
            bits = (bits << 8) | at[3 + i];

        double milliseconds = 0.0;

        if (length == sizeof(float))
        {
            const uint32_t narrow = (uint32_t)bits;
            float value = 0.0f;

            memcpy(&value, &narrow, sizeof(value));
            milliseconds = value;
        }
        else
        {
            memcpy(&milliseconds, &bits, sizeof(milliseconds));
        }

        return milliseconds > 0.0 ? milliseconds / 1000.0 : 0.0;
    }

    return 0.0;
}

static bool movie_read(const char* path, movie_info_t* info)
{
    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return false;

    const ssize_t got = sceKernelRead(fd, g_movie_header, sizeof(g_movie_header));
    const off_t size = sceKernelLseek(fd, 0, SCE_KERNEL_SEEK_END);

    sceKernelClose(fd);

    if (got <= 0 || size <= 0)
        return false;

    const uint8_t* const end = g_movie_header + got;

    info->bytes = (uint64_t)size;
    info->seconds = movie_seconds(g_movie_header, end);

    for (const uint8_t* at = g_movie_header; at + 4 < end; ++at)
    {
        size_t used = 0;
        size_t used_height = 0;

        if (*at != EBML_PIXEL_WIDTH || !ebml_uint(at + 1, end, &info->width, &used))
            continue;

        const uint8_t* const next = at + 1 + used;

        if (next < end && *next == EBML_PIXEL_HEIGHT && ebml_uint(next + 1, end, &info->height, &used_height))
            return true;
    }

    return false;
}

static bool movie_large(const movie_info_t& info)
{
    return info.width > DECODER_STOCK_WIDTH || info.height > DECODER_STOCK_HEIGHT;
}

static const char* movie_unplayable(const movie_info_t& info)
{
    const double pixels = (double)info.width * info.height;

    if (!info.width || !info.height || info.width > DECODER_MAX_WIDTH || info.height > DECODER_MAX_HEIGHT)
        return "its size is more than the console's video decoder plays";

    if (movie_large(info))
    {
        const uint64_t needed = (uint64_t)(pixels * 1.5) * MOVIE_FRAMES_KEPT;
        const uint64_t free_bytes = *(const uint64_t*)(g_base + t7_addr::memory::pmemFreePages) * MOVIE_PAGE;

        if (free_bytes < needed)
            return "there is not enough free memory for its frames";
    }

    return nullptr;
}

static const char* movie_refused(const movie_info_t& info)
{
    const double pixels = (double)info.width * info.height;

    if (info.seconds >= STILL_MINIMUM_SECONDS && (double)info.bytes * 8.0 / info.seconds < pixels * STILL_BITS_PER_PIXEL)
        return "it is a still picture stored as a movie";

    return movie_unplayable(info);
}

static void movie_level(const char* path)
{
    const uintptr_t level = g_base + t7_addr::client::Cinematic_decoderLevel;
    movie_info_t info = {};
    const uint32_t wanted = path && movie_read(path, &info) && movie_large(info) ? DECODER_LEVEL_LARGE : DECODER_LEVEL_STOCK;

    if (*(const uint32_t*)level == wanted)
        return;

    if (!patch_value<uint32_t>(level, wanted))
        log_warning("movie", "could not set the video decoder's level to %u", wanted);
}

static bool intro_file(const char* map, char* name, size_t name_size, char* out, size_t size)
{
    for (const char* const suffix : INTRO_SUFFIXES)
    {
        char file[MAP_ID_MAX + 48];
        char path[CINEMATIC_PATH_SIZE];
        movie_info_t info = {};

        snprintf(file, sizeof(file), "video/%s%s%s", map, suffix, INTRO_EXTENSION);

        if (!t7_usermaps_picture(map, file, path, sizeof(path)))
            continue;

        const char* const why = movie_read(path, &info) ? movie_refused(info) : "its header could not be read";

        if (why)
        {
            if (strcmp(g_movie_rejected, map))
            {
                str_copy(g_movie_rejected, sizeof(g_movie_rejected), map);
                log_warning("movie", "%s%s is not played: %s", map, suffix, why);
            }

            continue;
        }

        if (name)
            snprintf(name, name_size, "%s%s", map, suffix);

        if (out)
            str_copy(out, size, path);

        return true;
    }

    return false;
}

static void* CinematicMp4_Update_s = nullptr;
static volatile uint64_t g_intro_deadline = 0;
static volatile uint64_t g_movie_updated = 0;
static constexpr size_t MP4_STATE = 2565928;
static constexpr size_t MP4_FRAME_ARG = 2565872;
static constexpr size_t MP4_START_MS = 2565912;
static constexpr int32_t MP4_PLAYING = 6;
static constexpr uint64_t MOVIE_PAUSE_US = 250 * 1000;
static constexpr uint64_t MOVIE_END_MARGIN_US = 5ull * 1000 * 1000;
static constexpr uint64_t MOVIE_UNKNOWN_LENGTH_US = 600ull * 1000 * 1000;

static void movie_clock_hold()
{
    const uint64_t now = sceKernelGetProcessTime();
    const uint64_t previous = g_movie_updated;

    g_movie_updated = now;

    if (!g_intro_deadline || !previous || now - previous < MOVIE_PAUSE_US || *(const int32_t*)(g_base + t7_addr::client::CinematicMp4_playerCount) <= 0)
        return;

    uint8_t* const player = *(uint8_t* const*)(g_base + t7_addr::client::CinematicMp4_players);

    if (!player || *(const int32_t*)(player + MP4_STATE) != MP4_PLAYING || *(const int32_t*)(player + MP4_FRAME_ARG) != -1)
        return;

    int32_t* const start = (int32_t*)(player + MP4_START_MS);

    if (*start == -1)
        return;

    const uint64_t held = now - previous;

    *start += (int32_t)(held / 1000);
    g_intro_deadline += held;
    log_warning("lua", "the intro movie was not drawn for %llu ms, it goes on from the same frame", (unsigned long long)(held / 1000));
}

static void intro_deadline_set(const char* path)
{
    movie_info_t info = {};
    const double seconds = movie_read(path, &info) ? info.seconds : 0.0;

    g_movie_updated = 0;
    g_intro_deadline = sceKernelGetProcessTime() + (seconds > 0.0 ? (uint64_t)(seconds * 1000000.0) + MOVIE_END_MARGIN_US : MOVIE_UNKNOWN_LENGTH_US);
}

static uint64_t CinematicMp4_Update_d(HOOK_ARGS)
{
    movie_clock_hold();

    return ((hook_passthrough_t)CinematicMp4_Update_s)(HOOK_FORWARD);
}

static bool map_video(const char* map, const char* name, char* out, size_t size)
{
    char file[MAP_ID_MAX + 48];
    const size_t length = strnlen(name, sizeof(file));
    const size_t extension = sizeof(INTRO_EXTENSION) - 1;
    const bool named = length > extension && length < sizeof(file) && !strcasecmp(name + length - extension, INTRO_EXTENSION);
    t7_mod_list_t mods;
    movie_info_t info = {};

    if (!length || snprintf(file, sizeof(file), "%s%s", name, named ? "" : INTRO_EXTENSION) >= (int)sizeof(file) || strchr(file, '/') || strchr(file, '\\'))
        return false;

    bool found = plain_id(map) && t7_usermaps_video(map, file, out, size);

    if (!found)
    {
        t7_mods_chosen(&mods);

        for (int i = mods.count - 1; i >= 0 && !found; --i)
            found = t7_usermaps_video(mods.names[i], file, out, size);
    }

    if (!found)
        return false;

    const char* const why = movie_read(out, &info) ? movie_unplayable(info) : "its header could not be read";

    if (why)
        log_warning("movie", "%s is not played: %s", file, why);
    else
        log_info("movie", "Playing %s", out);

    return !why;
}

static bool add_movie(uintptr_t cinematic, const char* path)
{
    char* const slot = (char*)(cinematic + CINEMATIC_PATH);
    const size_t used = strnlen(slot, CINEMATIC_PATH_SIZE);

    if (!used)
        str_copy(slot, CINEMATIC_PATH_SIZE, path);
    else if (used + 1 + strlen(path) < CINEMATIC_PATH_SIZE)
        snprintf(slot + used, CINEMATIC_PATH_SIZE - used, ";%s", path);
    else
        return false;

    movie_level(path);

    return true;
}

static bool loading_intro(const char* map, const char* name)
{
    const size_t length = strlen(map);

    if (!plain_id(map) || strncasecmp(name, map, length))
        return false;

    for (const char* const suffix : INTRO_SUFFIXES)
    {
        const size_t span = strlen(suffix);

        if (!strncasecmp(name + length, suffix, span) && (!name[length + span] || !strcasecmp(name + length + span, INTRO_EXTENSION)))
            return true;
    }

    return false;
}

static bool intro_wanted(const char* map, const char* name, char* path, size_t size)
{
    char wanted[MAP_ID_MAX + 32];

    if (!plain_id(map) || strncasecmp(name, map, strlen(map)) || !intro_file(map, wanted, sizeof(wanted), path, size))
        return false;

    const size_t length = strlen(wanted);

    return !strcasecmp(name, wanted) || (!strncasecmp(name, wanted, length) && !strcasecmp(name + length, INTRO_EXTENSION));
}

static uint64_t Cinematic_FindFile_d(HOOK_ARGS)
{
    const uint64_t found = ((hook_passthrough_t)Cinematic_FindFile_s)(HOOK_FORWARD);
    const uintptr_t cinematic = (uintptr_t)a1;
    const char* const name = (const char*)a2;
    const uintptr_t map_at = g_base + t7_addr::client::currentMap;
    const char* const map = readable(map_at, MAP_NAME_SPAN) ? (const char*)map_at : "";
    char path[CINEMATIC_PATH_SIZE];

    if ((uint8_t)found)
    {
        movie_level(nullptr);
        g_intro_deadline = 0;
    }

    if ((uint8_t)found || !cinematic || !name || !readable((uintptr_t)name, 1))
        return found;

    if (intro_wanted(map, name, path, sizeof(path)))
    {
        if (!add_movie(cinematic, path))
            return found;

        intro_deadline_set(path);

        return 1;
    }

    if (loading_intro(map, name) || !map_video(map, name, path, sizeof(path)) || !add_movie(cinematic, path))
        return found;

    g_intro_deadline = 0;

    return 1;
}

void t7_intro_skip_poll()
{
    const uint32_t presses = input_cross_presses();
    const uint64_t deadline = g_intro_deadline;
    const bool over = deadline && sceKernelGetProcessTime() > deadline;

    if (presses == g_intro_presses && !over)
        return;

    if (!t7_dvar_on(INTRO_DVAR, false))
    {
        g_intro_presses = presses;

        if (over)
            g_intro_deadline = 0;

        return;
    }

    if (!t7_lua_state() || !t7_lua_try_lock())
        return;

    g_intro_presses = presses;
    g_intro_deadline = 0;
    t7_lua_exec(over ? "local skip = rawget(_G, \"CoDxIntroSkip\") if type(skip) == \"function\" then skip(\"it ran past its length\") end"
                 : "local skip = rawget(_G, \"CoDxIntroSkip\") if type(skip) == \"function\" then skip(\"pad\") end", "@codx/intro_skip");
    t7_lua_unlock();
    t7_lua_drain_log();
}

static void run_loading()
{
    if (!t7_lua_state() || !t7_lua_try_lock())
        return;

    const uintptr_t map_at = g_base + t7_addr::client::currentMap;
    const char* const map = readable(map_at, MAP_NAME_SPAN) ? (const char*)map_at : "";
    char prelude[384];
    char movie[MAP_ID_MAX + 32] = "";

    if (plain_id(map) && t7_usermaps_known(map) && !t7_usermaps_stock(map))
        snprintf(prelude, sizeof(prelude), "rawset(_G, \"CoDxLoadingMap\", { id = \"%s\", image = \"codx_map_loading_%s\", stock = %s, intro = %s, movie = \"%s\" })", map, map,
            t7_usermaps_stock(map) ? "true" : "false", intro_file(map, movie, sizeof(movie), nullptr, 0) ? "true" : "false", movie);
    else
        snprintf(prelude, sizeof(prelude), "rawset(_G, \"CoDxLoadingMap\", nil)");

    t7_lua_exec(prelude, "@codx/loading_map");
    t7_lua_exec_cached(t7_lua_loading_source(), "@codx/loading.lua");
    t7_lua_unlock();
    t7_lua_drain_log();
}

static uint64_t LUI_AddMenu_d(HOOK_ARGS)
{
    if (a2 && readable(a2, sizeof(HUD_MENU)) && !memcmp((const char*)a2, HUD_MENU, sizeof(HUD_MENU)) && (uint32_t)a3 == 0)
    {
        t7_custom_menus_prepare(t7_lua_state());
        run_loading();
    }

    return ((hook_passthrough_t)LUI_AddMenu_s)(HOOK_FORWARD);
}

void t7_loading_movie_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(LUI_AddMenu, g_base + t7_addr::lua::LUI_AddMenu))
        log_error("movie", "the loading screen script does not run, the menu hook failed");

    if (!HOOK(CinematicMp4_Update, g_base + t7_addr::client::CinematicMp4_Update))
        log_warning("movie", "intro movies can speed up after a pause, the clock hook failed");

    if (!HOOK(Cinematic_FindFile, g_base + t7_addr::client::Cinematic_FindFile))
        log_warning("movie", "custom map intro movies are not found, the file hook failed");
}
