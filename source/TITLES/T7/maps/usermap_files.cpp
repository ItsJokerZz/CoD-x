#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr char CUSTOMS_USERMAPS_FOLDER[] = "BO3-Customs/usermaps";
static constexpr char CUSTOMS_MODS_FOLDER[] = "BO3-Customs/mods";
static constexpr char CUSTOMS_ZONE_FOLDER[] = "BO3-Customs/zone";
static constexpr int DRIVE_RANKS = 3;
static constexpr char PC_SOURCE_FOLDER[] = "";
static constexpr char PC_DLC_SOURCE_FOLDER[] = "dlc";
static constexpr char PC_SOURCE_FILE[] = "codx_pc_sources.xpak";
static constexpr int PC_SOURCES_MAX = 256;
static constexpr int FILE_CAPACITY = 4096;

usermap_t* t7_usermap::g_maps = nullptr;
int t7_usermap::g_map_count = 0;
int t7_usermap::g_map_capacity = 0;
usermap_file_t* t7_usermap::g_files = nullptr;
int t7_usermap::g_file_count = 0;

struct pc_source_t
{
    char     name[64];
    char     path[288];
    uint64_t bytes;
};

static pc_source_t g_pc_sources[PC_SOURCES_MAX] = {};
volatile int t7_usermap::g_pc_source_count = 0;
usermap_file_t* t7_usermap::g_pc_source_file = nullptr;
volatile int t7_usermap::g_pc_source_handle = -1;
static int g_file_capacity = 0;

bool t7_usermap::ends_nocase(const char* text, const char* suffix)
{
    const size_t length = strlen(text);
    const size_t tail = strlen(suffix);

    return length >= tail && !strcasecmp(text + length - tail, suffix);
}

void t7_usermap::stem_of(const char* name, char* out, size_t size)
{
    str_copy(out, size, name);

    char* const dot = strrchr(out, '.');

    if (dot)
        *dot = 0;
}

bool t7_usermap::numbers_only(const char* text)
{
    if (!text || !text[0])
        return false;

    for (const char* c = text; *c; ++c)
        if (*c < '0' || *c > '9')
            return false;

    return true;
}

const char* t7_usermap::base_name(const char* path)
{
    const char* const slash = strrchr(path, '/');
    const char* const back = strrchr(path, '\\');
    const char* const last = slash > back ? slash : back;

    return last ? last + 1 : path;
}

usermap_t* t7_usermap::add_map()
{
    if (!g_maps)
    {
        g_maps = (usermap_t*)codx_calloc((size_t)MAP_CAPACITY, sizeof(usermap_t));
        g_map_capacity = g_maps ? MAP_CAPACITY : 0;
    }

    if (g_map_count >= g_map_capacity)
    {
        log_warning("maps", "Too many PC maps and mods, only the first %d are used", MAP_CAPACITY);
        return nullptr;
    }

    return &g_maps[g_map_count++];
}

usermap_file_t* t7_usermap::file_named_early(const char* name)
{
    for (int i = 0; i < g_file_count; ++i)
        if (!strcasecmp(g_files[i].name, name))
            return &g_files[i];

    return nullptr;
}

usermap_file_t* t7_usermap::add_file(const char* dir, const char* name, const char* leaf)
{
    if (!g_files)
    {
        g_files = (usermap_file_t*)codx_calloc((size_t)FILE_CAPACITY, sizeof(usermap_file_t));
        g_file_capacity = g_files ? FILE_CAPACITY : 0;
    }

    if (g_file_count >= g_file_capacity)
        return nullptr;

    usermap_file_t* const file = &g_files[g_file_count];

    str_copy(file->name, sizeof(file->name), name);
    snprintf(file->path, sizeof(file->path), "%s/%s", dir, leaf ? leaf : name);
    file->owner = -1;
    __sync_synchronize();
    ++g_file_count;

    if (is_sound_file(name))
        forget_bank_ids();

    return file;
}

static bool add_pc_source(const char* name, bool is_dir, void* user)
{
    const char* const dir = (const char*)user;
    char stem[sizeof(g_pc_sources[0].name)];
    char path[sizeof(g_pc_sources[0].path)];
    uint64_t bytes = 0;

    if (is_dir || !ends_nocase(name, XPAK_EXT) || g_pc_source_count >= PC_SOURCES_MAX)
        return true;

    stem_of(name, stem, sizeof(stem));

    char zone[sizeof(g_pc_sources[0].path)];

    if (snprintf(zone, sizeof(zone), "%s/%s%s", dir, stem, FASTFILE_EXT) < (int)sizeof(zone) && file_exists(zone))
        return true;

    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path) || !file_size(path, &bytes))
        return true;

    for (int i = 0; i < g_pc_source_count; ++i)
        if (!strcmp(g_pc_sources[i].path, path))
            return true;

    pc_source_t& source = g_pc_sources[g_pc_source_count];

    str_copy(source.name, sizeof(source.name), stem);
    str_copy(source.path, sizeof(source.path), path);
    source.bytes = bytes;
    __sync_synchronize();
    g_pc_source_count = g_pc_source_count + 1;

    return true;
}

static void scan_pc_source_folder(const char* folder)
{
    static sandbox_path_t roots[MAP_ROOTS_MAX];
    const int count = zone_roots(roots, MAP_ROOTS_MAX, folder);

    for (int i = 0; i < count; ++i)
        dir_each(roots[i].path, add_pc_source, roots[i].path);
}

void t7_usermap::scan_pc_sources()
{
    scan_pc_source_folder(PC_SOURCE_FOLDER);
    scan_pc_source_folder(PC_DLC_SOURCE_FOLDER);

    int largest = -1;

    for (int i = 0; i < g_pc_source_count; ++i)
        if (largest < 0 || g_pc_sources[i].bytes > g_pc_sources[largest].bytes)
            largest = i;

    if (largest < 0)
        return;

    if (!g_pc_source_file)
        g_pc_source_file = add_file(SANDBOX_DATA_ROOT, PC_SOURCE_FILE);

    if (g_pc_source_file && !g_pc_source_file->opened)
        str_copy(g_pc_source_file->path, sizeof(g_pc_source_file->path), g_pc_sources[largest].path);
}

int t7_usermaps_pc_sources()
{
    return g_pc_source_count;
}

const char* t7_usermaps_pc_source(int index, const char** path)
{
    if (index < 0 || index >= g_pc_source_count)
        return nullptr;

    if (path)
        *path = g_pc_sources[index].path;

    return g_pc_sources[index].name;
}

int t7_usermaps_pc_sources_handle()
{
    return g_pc_source_handle;
}

static void add_map_root(sandbox_path_t* out, int max, int* count, const char* root, const char* leaf)
{
    char path[SANDBOX_PATH_SIZE];
    const int length = snprintf(path, sizeof(path), "%s/%s", root, leaf);

    if (*count < max && length > 0 && (size_t)length < sizeof(path) && dir_exists(path))
        str_copy(out[(*count)++].path, sizeof(out[0].path), path);
}

static int drive_rank(const char* root)
{
    if (!sandbox_is_external(root))
        return 0;

    return sandbox_is_usb(root) ? 2 : 1;
}

static void add_roots_ranked(const sandbox_path_t* roots, int root_count, sandbox_path_t* out, int max, int* count, const char* folder)
{
    for (int rank = 0; rank < DRIVE_RANKS; ++rank)
        for (int i = 0; i < root_count; ++i)
            if (drive_rank(roots[i].path) == rank)
                add_map_root(out, max, count, roots[i].path, folder);
}

int t7_usermap::map_roots(sandbox_path_t* out, int max)
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = sandbox_roots(roots, SANDBOX_ROOT_COUNT);
    const char* const tag = game_tag(g_game);
    char own[SANDBOX_PATH_SIZE];
    int count = 0;

    snprintf(own, sizeof(own), "%s/%s/%s", SANDBOX_CODX_FOLDER, tag ? tag : "", USERMAPS_FOLDER);

    if (tag)
        add_roots_ranked(roots, root_count, out, max, &count, own);

    add_roots_ranked(roots, root_count, out, max, &count, CUSTOMS_USERMAPS_FOLDER);

    return count;
}

int t7_usermap::mod_roots(sandbox_path_t* out, int max)
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = sandbox_roots(roots, SANDBOX_ROOT_COUNT);
    const char* const tag = game_tag(g_game);
    char own[SANDBOX_PATH_SIZE];
    int count = 0;

    snprintf(own, sizeof(own), "%s/%s/%s", SANDBOX_CODX_FOLDER, tag ? tag : "", MODS_FOLDER);

    if (tag)
        add_roots_ranked(roots, root_count, out, max, &count, own);

    add_roots_ranked(roots, root_count, out, max, &count, CUSTOMS_MODS_FOLDER);

    return count;
}

int t7_usermap::zone_roots(sandbox_path_t* out, int max, const char* sub)
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = sandbox_roots(roots, SANDBOX_ROOT_COUNT);
    const char* const tag = game_tag(g_game);
    char customs[SANDBOX_PATH_SIZE];
    char own[SANDBOX_PATH_SIZE];
    int count = 0;

    snprintf(customs, sizeof(customs), "%s%s%s", CUSTOMS_ZONE_FOLDER, sub[0] ? "/" : "", sub);
    snprintf(own, sizeof(own), "%s/%s/%s%s%s", SANDBOX_CODX_FOLDER, tag ? tag : "", ZONE_SUBFOLDER, sub[0] ? "/" : "", sub);

    if (tag)
        add_roots_ranked(roots, root_count, out, max, &count, own);

    add_roots_ranked(roots, root_count, out, max, &count, customs);

    return count;
}

int t7_usermap::g_preferred = -1;

usermap_file_t* t7_usermap::file_named(const char* name)
{
    usermap_file_t* found = nullptr;

    for (int i = 0; i < g_file_count; ++i)
    {
        if (strcasecmp(g_files[i].name, name))
            continue;

        if (g_preferred >= 0 && g_files[i].owner == g_preferred)
            return &g_files[i];

        if (!found)
            found = &g_files[i];
    }

    return found;
}

const char* t7_usermaps_file_path(const char* name)
{
    const usermap_file_t* const file = name ? file_named(name) : nullptr;

    return file ? file->path : nullptr;
}

static constexpr uint32_t BANK_MAGIC = 0x23585532u;
static constexpr uint32_t BANK_ENTRY_SIZE = 36;
static constexpr size_t BANK_HEADER_SIZE = 0x40;
static constexpr size_t BANK_HEADER_ENTRY_SIZE = 8;
static constexpr size_t BANK_HEADER_COUNT = 0x14;
static constexpr size_t BANK_HEADER_TABLE = 0x28;
static constexpr uint32_t BANK_ENTRIES_MAX = 1u << 20;

static uint32_t* g_bank_ids = nullptr;
static uint32_t g_bank_id_count = 0;
static volatile bool g_bank_ids_ready = false;

void t7_usermap::forget_bank_ids()
{
    g_bank_ids_ready = false;
}

static bool bank_read(int fd, uint64_t offset, void* out, size_t size)
{
    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(fd, (uint8_t*)out + done, size - done, (off_t)(offset + done));

        if (got <= 0)
            return false;

        done += (size_t)got;
    }

    return true;
}

static void add_bank_ids(const usermap_file_t& file)
{
    const int fd = sceKernelOpen(file.path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
    {
        log_warning("maps", "Couldn't open sound bank %s (0x%08x)", file.name, (unsigned)fd);
        return;
    }

    uint8_t header[BANK_HEADER_SIZE] = {};
    uint8_t* entries = nullptr;
    uint32_t count = 0;
    const char* problem = nullptr;
    const bool read = bank_read(fd, 0, header, sizeof(header));

    if (!read)
        problem = "its header could not be read";
    else if (*(const uint32_t*)header != BANK_MAGIC || *(const uint32_t*)(header + BANK_HEADER_ENTRY_SIZE) != BANK_ENTRY_SIZE)
        problem = "its header is not a sound bank header CoD-x knows";

    if (!problem)
    {
        count = *(const uint32_t*)(header + BANK_HEADER_COUNT);

        if (count && count <= BANK_ENTRIES_MAX)
        {
            entries = (uint8_t*)arena_spare_alloc((size_t)count * BANK_ENTRY_SIZE);
            uint32_t* const grown = (uint32_t*)arena_spare_realloc(g_bank_ids, sizeof(uint32_t) * (g_bank_id_count + count));

            if (grown)
                g_bank_ids = grown;

            if (!entries || !grown)
                problem = "no memory for its entry table";
            else if (!bank_read(fd, *(const uint64_t*)(header + BANK_HEADER_TABLE), entries, (size_t)count * BANK_ENTRY_SIZE))
                problem = "its entry table could not be read";

            if (problem)
                count = 0;

            for (uint32_t i = 0; i < count; ++i)
                g_bank_ids[g_bank_id_count++] = *(const uint32_t*)(entries + (size_t)i * BANK_ENTRY_SIZE);
        }
        else
        {
            problem = count ? "it lists too many entries" : nullptr;
            count = 0;
        }
    }

    arena_spare_free(entries);
    sceKernelClose(fd);

    if (problem)
        log_warning("maps", "Couldn't use sound bank %s: %s", file.name, problem);
}

uint32_t t7_usermaps_bank_ids(const uint32_t** ids)
{
    if (!g_bank_ids_ready)
    {
        g_bank_ids_ready = true;
        __sync_synchronize();
        g_bank_id_count = 0;

        for (int i = 0; i < g_file_count; ++i)
            if (is_sound_file(g_files[i].name))
                add_bank_ids(g_files[i]);

        if (g_bank_id_count)
            qsort(g_bank_ids, g_bank_id_count, sizeof(uint32_t), compare_u32);
    }

    *ids = g_bank_ids;
    return g_bank_id_count;
}

usermap_file_t* t7_usermap::zone_file_named(const char* zone)
{
    char name[128];

    snprintf(name, sizeof(name), "%s%s", zone, FASTFILE_EXT);

    return file_named(name);
}

usermap_t* t7_usermap::map_named(const char* name)
{
    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].id, name))
            return &g_maps[i];

    if (g_preferred >= 0 && g_preferred < g_map_count && !g_maps[g_preferred].mod && !g_maps[g_preferred].deleted && !strcasecmp(g_maps[g_preferred].name, name))
        return &g_maps[g_preferred];

    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].name, name))
            return &g_maps[i];

    return nullptr;
}

usermap_t* t7_usermap::map_named_or_folder(const char* name)
{
    usermap_t* const map = map_named(name);

    if (map)
        return map;

    for (int i = 0; i < g_map_count; ++i)
        if (!g_maps[i].mod && !g_maps[i].deleted && (!strcmp(g_maps[i].folder, name) || (g_maps[i].ugc[0] && !strcmp(g_maps[i].ugc, name))))
            return &g_maps[i];

    return nullptr;
}

int32_t t7_usermap::map_mode(const char* name)
{
    for (int32_t mode = 0; mode < MODE_COUNT; ++mode)
        if (str_starts_with_nocase(name, MAP_PREFIXES[mode]))
            return mode;

    return -1;
}

void t7_usermap::forget_map(usermap_t* map)
{
    char prefix[320];

    map->deleted = true;

    const int length = snprintf(prefix, sizeof(prefix), "%s/%s/", map->root, map->folder);

    if (length <= 0 || length >= (int)sizeof(prefix))
        return;

    for (int i = 0; i < g_file_count; ++i)
        if (!strncmp(g_files[i].path, prefix, (size_t)length))
            g_files[i].name[0] = 0;
}
