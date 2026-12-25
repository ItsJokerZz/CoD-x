#pragma once

namespace t7_stream
{
inline constexpr uintptr_t IMAGE_PART_COUNT = 160;
inline constexpr int IMAGE_PARTS = 4;
inline constexpr uintptr_t PART_SIZE = 40;
inline constexpr uintptr_t PART_KEY = 8;
inline constexpr uintptr_t MESH_KEY = 72;
inline constexpr uintptr_t ITEM_KEY = 8;
inline constexpr uintptr_t ITEM_HANDLE = 56;
inline constexpr int SLOT_COUNT = 64;
inline constexpr uintptr_t SLOT_SIZE = 120;
inline constexpr uintptr_t SLOT_REFS = 116;
inline constexpr uint32_t KIND_IMAGE = 0;
inline constexpr uint32_t KIND_MESH = 1;
inline constexpr int KINDS = 3;
inline constexpr int DLC_FOLDERS = 7;
inline constexpr char DLC_ZONE_FOLDER[] = "/app0/dlc%02d/zone";
inline constexpr size_t NAME_SIZE = 64;
inline constexpr size_t PATH_SIZE = 288;
inline constexpr size_t WINDOW = 1024 * 1024;
inline constexpr uint64_t FNV_BASIS = 1469598103934665603ull;
inline constexpr int TIER_STEM = 1;
inline constexpr int TIER_NAME = 2;
inline constexpr int TIER_FULL = 3;
inline const char* const SHAPE_FIELDS[] = { "format", "width", "height", "levels" };
inline constexpr size_t SHAPE_FIELD_COUNT = sizeof(SHAPE_FIELDS) / sizeof(SHAPE_FIELDS[0]);

struct wanted_t
{
    uint64_t pc_key;
    uint64_t full;
    uint64_t name_only;
    uint64_t stem;
    int64_t  size;
    int64_t  stored;
    uint64_t best;
    int      tier;
    bool     size_ok;
    uint64_t shape;
    bool     from_source;
};

struct field_t
{
    const char* text;
    size_t      length;
};

struct record_t
{
    field_t type;
    field_t name;
    field_t model;
    field_t shape[SHAPE_FIELD_COUNT];
    int64_t size;
};

struct match_t
{
    uint64_t key;
    uint64_t name_only;
    uint64_t full;
    uint64_t stem;
    uint64_t shape;
    int64_t  size;
};

struct match_xpak_t
{
    char     path[PATH_SIZE];
    uint32_t first;
    uint32_t count;
};

struct stem_t
{
    uint64_t stem;
    uint32_t index;
};

struct scan_t
{
    wanted_t* wanted;
    uint32_t  count;
    stem_t*   stems;
    uint32_t  stem_count;
};

inline constexpr int SOURCES_MAX = 256;
inline constexpr char SOURCE_SLOT[] = "codx_pc_sources";
inline constexpr int EXTRA_MAX = 64;
inline constexpr int LISTED_MAX = 64;

struct extra_t
{
    char zone[NAME_SIZE];
    bool computed;
    int  count;
    char names[EXTRA_MAX][NAME_SIZE];
    int  listed_count;
    char listed[LISTED_MAX][NAME_SIZE];
};

struct fit_t
{
    uint32_t  kind;
    uintptr_t item;
    int64_t   size;
};

inline constexpr int DEFER_FREE = 0;
inline constexpr int DEFER_PENDING = 1;
inline constexpr int DEFER_DONE = 2;

extern match_t* g_matches;
extern match_xpak_t* g_match_xpaks;
extern uint32_t g_match_xpak_count;
extern volatile bool g_matches_ready;
extern void* Zip_Inflate_s;
extern uintptr_t g_inflate_return;
extern volatile bool g_active;
extern volatile int g_source_count;
extern volatile bool g_level_loading;

void collapse_slashes(char* path);
bool slot_leaf(int slot, char* out, size_t size);
const char* folder_for(const char* leaf);
uint64_t fnv(uint64_t hash, const void* data, size_t size);
uint64_t identity(const record_t* r, uint64_t key, bool with_model);
uint64_t stem_identity(const record_t* r, uint64_t key);
uint64_t shape_of(const record_t* r);
void parse_record(const char* text, size_t length, record_t* out);
bool read_fd(void* context, uint64_t offset, void* buffer, size_t size);
void load_sources();
int source_named(const char* leaf);
void open_sources(bool* open);
int source_of(uint64_t key, const bool* open);
int usable_source(uint64_t key, int* fds);
int free_slots();
bool install_virtual_reads();
bool next_name(const char* text, size_t length, size_t* at, field_t* out);
bool scan_xpak(const char* asked, scan_t* scan, uint8_t* buffer, bool scratch);
bool scan_matches(const char* asked, scan_t* scan);
uint64_t find_pair(uint64_t pc);
void prepare_keys();
bool xpak_is_open(const char* leaf);
void compute_extras(extra_t* e);
extra_t* extras_for(const char* zone);
bool stream_fits(const port_stream_t* stream, void* context);
bool run_copy(const uint8_t* dest, size_t item_size, uint8_t* out, size_t need);
uintptr_t DecodeCopy_mid(hook_context_t* context);
uint64_t Zip_Inflate_d(HOOK_ARGS);
int defer_state(uint64_t id);
void defer_forget(uint64_t id);
bool defer_start(const port_stream_t* stream, uint64_t id, const uint8_t* dest, int64_t size);

inline uintptr_t base_address()
{
    return (uintptr_t)get_base_address();
}

inline uint64_t q(uintptr_t at)
{
    return *(const uint64_t*)at;
}

inline uint32_t d(uintptr_t at)
{
    return *(const uint32_t*)at;
}
}
