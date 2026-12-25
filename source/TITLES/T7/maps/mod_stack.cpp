#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr int32_t SOUND_ASSET = 10;
static constexpr int32_t KEY_VALUE_ASSET = 55;
static constexpr size_t BANK_ZONE = 8;
static constexpr int32_t BG_CACHE_ASSET = 85;
static constexpr int CLAIMS_STEP = 256;
static constexpr int NAMES_STEP = 256;
static constexpr const char* SCRIPT_ENDS[] = { ".gsc", ".csc" };

struct claim_t
{
    char base[SCRIPT_PATH_SIZE];
    int  owner;
};

static claim_t* g_claims = nullptr;
static int g_claim_count = 0;
static int g_claim_room = 0;
static const char** g_names = nullptr;
static int g_name_count = 0;
static int g_name_room = 0;
static volatile int g_lock = 0;

template <typename T>
static bool make_room(T*& items, int& room, int count, int step)
{
    if (count < room)
        return true;

    T* const grown = (T*)pool_realloc((void*)items, sizeof(T) * (size_t)(room + step));

    if (!grown)
        return false;

    items = grown;
    room += step;

    return true;
}

static const char* keep_name(const char* name)
{
    for (int i = 0; i < g_name_count; ++i)
        if (!strcmp(g_names[i], name))
            return g_names[i];

    if (!make_room(g_names, g_name_room, g_name_count, NAMES_STEP))
        return nullptr;

    const size_t size = strlen(name) + 1;
    char* const kept = (char*)pool_alloc(size);

    if (!kept)
        return nullptr;

    memcpy(kept, name, size);
    g_names[g_name_count++] = kept;

    return kept;
}

static bool script_base(const char* name, char* out, size_t size)
{
    for (const char* const end : SCRIPT_ENDS)
        if (ends_nocase(name, end))
        {
            str_copy(out, size, name);
            out[strlen(out) - strlen(end)] = 0;
            return true;
        }

    return false;
}

static int claim(const char* base, int index)
{
    for (int i = 0; i < g_claim_count; ++i)
        if (!strcasecmp(g_claims[i].base, base))
            return g_claims[i].owner;

    if (make_room(g_claims, g_claim_room, g_claim_count, CLAIMS_STEP))
    {
        str_copy(g_claims[g_claim_count].base, sizeof(g_claims[0].base), base);
        g_claims[g_claim_count++].owner = index;
    }

    return index;
}

void t7_usermap::forget_claims()
{
    spin_lock(&g_lock);
    g_claim_count = 0;
    spin_unlock(&g_lock);
}

static bool serves_bank(const char* zone)
{
    const size_t length = strlen(zone);

    for (int i = 0; i < g_file_count; ++i)
        if (g_files[i].mod && is_sound_file(g_files[i].name) && !strncasecmp(g_files[i].name, zone, length) && g_files[i].name[length] == '.')
            return true;

    return false;
}

static void own_bank(int index, uint64_t header)
{
    if (!index || !readable(header, BANK_ZONE + sizeof(uint64_t)))
        return;

    const char** const name = (const char**)header;
    const char** const zone = (const char**)(header + BANK_ZONE);
    char served[ZONE_HEADER_NAME_SIZE];
    char renamed[ZONE_HEADER_NAME_SIZE];

    if (!*zone || !readable((uintptr_t)*zone, 1) || !stacked_name(index, *zone, served, sizeof(served)) || !serves_bank(served))
        return;

    snprintf(renamed, sizeof(renamed), "m%d_%s", index + 1, *name);
    spin_lock(&g_lock);

    const char* const kept_name = keep_name(renamed);
    const char* const kept_zone = keep_name(served);

    spin_unlock(&g_lock);

    if (!kept_name || !kept_zone)
        return;

    *name = kept_name;
    *zone = kept_zone;
}

bool t7_usermap::own_asset(const char* zone, int32_t type, uint64_t header)
{
    if (active_mods() < 2 || (type != SCRIPT_ASSET_TYPE && type != KEY_VALUE_ASSET && type != BG_CACHE_ASSET && type != SOUND_ASSET))
        return false;

    char plain[ZONE_HEADER_NAME_SIZE];
    const int index = mod_of_zone(zone, plain, sizeof(plain));

    if (index < 0 || !header || !readable(header, sizeof(uint64_t)))
        return false;

    const char** const name = (const char**)header;

    if (!*name || !readable((uintptr_t)*name, 1))
        return false;

    if (type == SOUND_ASSET)
    {
        own_bank(index, header);
        return false;
    }

    if (type != SCRIPT_ASSET_TYPE)
    {
        if (index && !strcasecmp(*name, plain))
        {
            spin_lock(&g_lock);

            if (const char* const kept = keep_name(zone))
                *name = kept;

            spin_unlock(&g_lock);
        }

        return false;
    }

    char base[SCRIPT_PATH_SIZE];

    if (!script_base(*name, base, sizeof(base)))
        return false;

    char hidden[SCRIPT_PATH_SIZE + 8];
    bool taken = false;

    spin_lock(&g_lock);

    if (claim(base, index) < index)
    {
        snprintf(hidden, sizeof(hidden), "m%d_%s", index + 1, *name);

        if (const char* const kept = keep_name(hidden))
        {
            *name = kept;
            taken = true;
        }
    }

    spin_unlock(&g_lock);

    if (taken)
        log_info("maps", "%s of the mod %s is hidden, an earlier mod has it too", hidden, active_mod_name(index));

    return taken;
}
