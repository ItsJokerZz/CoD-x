#include "includes.hpp"

static constexpr char RELEASE_ADDRESS[] = "https://api.github.com/repos/ItsJokerZz/CoD-x/releases/latest";
static constexpr char ASSET_NAME[] = "CoD-x.sprx";
static constexpr char DIGEST_KIND[] = "sha256:";
static constexpr size_t ANSWER_MAX = 512 * 1024;
static constexpr int64_t ASSET_MAX = 64ll * 1024 * 1024;
static constexpr size_t PART_SIZE = 64 * 1024;
static constexpr size_t STACK_SIZE = 128 * 1024;
static constexpr size_t PATH_SIZE = 128;
static constexpr size_t KEY_SIZE = 32;
static constexpr int STATUS_OK = 200;

struct asset_t
{
    char    address[HTTP_URL_SIZE];
    uint8_t digest[SHA256_SIZE];
    int64_t size;
};

struct found_t
{
    release_t release;
    asset_t   asset;
    bool      usable;
};

static ScePthread g_thread;
static bool g_running = false;
static volatile bool g_stop = false;

static bool stopped()
{
    return g_stop;
}

static bool read_digest(const char* text, uint8_t out[SHA256_SIZE])
{
    const size_t kind = sizeof(DIGEST_KIND) - 1;

    if (strncmp(text, DIGEST_KIND, kind) || strlen(text) != kind + 2 * SHA256_SIZE)
        return false;

    for (size_t i = 0; i < SHA256_SIZE; ++i)
    {
        const int high = hex_digit(text[kind + 2 * i]);
        const int low = hex_digit(text[kind + 2 * i + 1]);

        if (high < 0 || low < 0)
            return false;

        out[i] = (uint8_t)(high << 4 | low);
    }

    return true;
}

static bool read_asset(json_t* json, asset_t* out)
{
    char key[KEY_SIZE];
    char name[64] = "";
    char digest[96] = "";
    asset_t asset = {};

    if (!json_object(json))
        return false;

    while (json_member(json, key, sizeof(key)))
    {
        bool read = false;

        if (!strcmp(key, "name"))
            read = json_string(json, name, sizeof(name));
        else if (!strcmp(key, "digest"))
            read = json_string(json, digest, sizeof(digest));
        else if (!strcmp(key, "browser_download_url"))
            read = json_string(json, asset.address, sizeof(asset.address));
        else if (!strcmp(key, "size"))
            read = json_integer(json, &asset.size);

        if (!read && !json_skip(json))
            return false;
    }

    if (strcmp(name, ASSET_NAME) || !read_digest(digest, asset.digest) || asset.size <= 0 || asset.size > ASSET_MAX || !str_starts_with_nocase(asset.address, "https://"))
        return false;

    *out = asset;

    return true;
}

static bool read_release(const char* text, size_t size, found_t* out)
{
    json_t json;
    char key[KEY_SIZE];
    bool named = false;

    json_init(&json, text, size);

    if (!json_object(&json))
        return false;

    while (json_member(&json, key, sizeof(key)))
    {
        if (!strcmp(key, "tag_name"))
        {
            char tag[32] = "";

            named = json_string(&json, tag, sizeof(tag)) && release_parse(tag, &out->release);

            if (named)
                continue;

            return false;
        }

        if (!strcmp(key, "assets") && json_array(&json))
        {
            while (json_item(&json))
            {
                const json_t before = json;

                if (!out->usable && read_asset(&json, &out->asset))
                {
                    out->usable = true;
                    continue;
                }

                json = before;

                if (!json_skip(&json))
                    return false;
            }

            continue;
        }

        if (!json_skip(&json))
            return false;
    }

    return named;
}

static bool ask_release(found_t* out)
{
    http_t* const http = http_create(stopped, true);

    if (!http)
        return false;

    const int status = http_get(http, RELEASE_ADDRESS);
    size_t size = 0;
    uint8_t* const answer = status == STATUS_OK ? http_body(http, ANSWER_MAX, &size) : nullptr;
    const bool read = answer && read_release((const char*)answer, size, out);

    codx_free(answer);
    http_free(http);

    if (!read && !g_stop)
        log_warning("update", "GitHub did not say which CoD-x is the latest (%d)", status);

    return read;
}

static bool same_version(const release_t& a, const release_t& b)
{
    return a.major == b.major && a.minor == b.minor;
}

static bool newer_version(const release_t& a, const release_t& b)
{
    return a.major != b.major ? a.major > b.major : a.minor > b.minor;
}

static bool fetch_to(const asset_t& asset, const char* path)
{
    http_t* const http = http_create(stopped);
    uint8_t* const part = (uint8_t*)codx_malloc(PART_SIZE);
    uint8_t digest[SHA256_SIZE];
    sha256_t hash;
    int64_t left = asset.size;
    bool good = http && part && http_get(http, asset.address) == STATUS_OK && file_write(path, "", 0);

    sha256_begin(&hash);

    while (good && left && !g_stop)
    {
        const int got = http_read(http, part, left < (int64_t)PART_SIZE ? (size_t)left : PART_SIZE);

        good = got > 0 && file_append(path, part, (size_t)got);

        if (!good)
            break;

        sha256_add(&hash, part, (size_t)got);
        left -= got;
    }

    codx_free(part);
    http_free(http);
    sha256_end(&hash, digest);

    return good && !left && !memcmp(digest, asset.digest, sizeof(digest));
}

static bool store(const found_t& found, const char* path)
{
    char fresh[PATH_SIZE];
    release_t inside = {};

    if (snprintf(fresh, sizeof(fresh), "%s.tmp", path) >= (int)sizeof(fresh))
        return false;

    const bool fetched = fetch_to(found.asset, fresh);
    const bool right = fetched && release_in_file(fresh, &inside) && same_version(inside, found.release);

    if (right && sceKernelRename(fresh, path) == SCE_OK)
        return true;

    file_remove(fresh);

    if (!g_stop)
        log_warning("update", "CoD-x v%d.%02d %s", found.release.major, found.release.minor, !fetched ? "could not be downloaded whole" : right ? "could not be saved" : "is not the version GitHub says it is");

    return false;
}

static void* check(void*)
{
    const release_t running = release_running();
    found_t* const found = (found_t*)codx_calloc(1, sizeof(found_t));
    char path[PATH_SIZE];
    release_t saved = {};

    if (!found)
        return nullptr;

    if (!ask_release(found) || !data_root_path(path, sizeof(path), UPDATE_FILE))
    {
        codx_free(found);
        return nullptr;
    }

    const release_t latest = found->release;

    if (!newer_version(latest, running))
    {
        log_info("update", "v%d.%02d is the latest release, nothing to update", latest.major, latest.minor);
    }
    else if (!update_enabled() || !found->usable || update_refused(latest))
    {
        log_info("update", "v%d.%02d is out, %s", latest.major, latest.minor, !found->usable ? "it has no file that can be checked" : update_enabled() ? "it is not downloaded again, the game did not start with it" : "auto_update is off");
        notify("CoD-x v%d.%02d is out\nGet it from GitHub", latest.major, latest.minor);
    }
    else if ((release_in_file(path, &saved) && !newer_version(latest, saved)) || store(*found, path))
    {
        log_info("update", "v%d.%02d is downloaded, it is used from the next start of a game", latest.major, latest.minor);
        notify("CoD-x v%d.%02d is downloaded\nRestart the game to use it", latest.major, latest.minor);
    }

    codx_free(found);

    return nullptr;
}

void update_check_start()
{
    if (g_running)
        return;

    g_stop = false;
    g_running = thread_start(&g_thread, check, "CoD-x Update", STACK_SIZE, false);

    if (!g_running)
        log_warning("update", "the check for a new version could not start");
}

void update_check_stop()
{
    if (!g_running)
        return;

    g_stop = true;
    scePthreadJoin(g_thread, nullptr);
    g_running = false;
}
