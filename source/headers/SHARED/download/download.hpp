#pragma once

inline constexpr int DOWNLOAD_ITEMS_MAX = 8;
inline constexpr size_t DOWNLOAD_NAME_SIZE = 64;
inline constexpr size_t DOWNLOAD_ADDRESS_SIZE = 512;
inline constexpr size_t DOWNLOAD_PATH_SIZE = 512;
inline constexpr char DOWNLOAD_LIST_FILE[] = "codx.json";

enum class download_error : uint8_t
{
    None,
    Cancelled,
    NoSource,
    NoAnswer,
    NotThere,
    NoDrive,
    NoSpace,
    Full,
    BigFiles,
    Write,
    Damaged,
    Memory,
    Nothing
};

enum class download_state : uint8_t
{
    Idle,
    Looking,
    Asking,
    Running,
    Ended
};

struct download_kind_t
{
    const char* type;
    const char* leaf;
};

struct download_item_t
{
    char     name[DOWNLOAD_NAME_SIZE];
    char     title[128];
    char     folder[DOWNLOAD_NAME_SIZE];
    char     leaf[16];
    char     share[DOWNLOAD_ADDRESS_SIZE];
    char     web[DOWNLOAD_ADDRESS_SIZE];
    char     workshop[24];
    char     needs[DOWNLOAD_NAME_SIZE + 8];
    uint64_t size;
    bool     named_inside;

    const download_kind_t* kinds;
    int                    kind_count;
};

struct download_status_t
{
    download_state  state;
    download_error  error;
    download_item_t items[DOWNLOAD_ITEMS_MAX];
    int             item_count;
    int             item;
    uint64_t        size;
    uint64_t        done;
    uint64_t        fetched;
    uint64_t        received;
    uint64_t        written;
    uint64_t        needed;
    uint64_t        available;
    bool            available_known;
    char            drive[SANDBOX_PATH_SIZE];
};

using download_fill_t = download_error (*)(download_item_t* items, int* count, net_stop_t stopped);

bool download_start(const char* drive, const char* title_folder, download_fill_t fill);
void download_accept();
void download_cancel();
void download_pause();
bool download_kept(const char* title_folder, const char* leaf, const char* name, char* drive, size_t size);
void download_forget(const char* title_folder, const char* leaf, const char* name);
void download_status(download_status_t* out);
bool download_active();
bool download_finish();
bool download_safe_name(const char* name);
bool download_drive(const char* wanted, char* out, size_t size);
