#pragma once

namespace download
{
enum class kind_t : uint8_t
{
    Share,
    Web,
    Steam
};

struct file_t
{
    const char*  name;
    uint64_t     size;
    uint64_t     kept;
    uint8_t      sha1[SHA1_SIZE];
    bool         hashed;
    bool         folder;
    uint8_t*     parts;
    uint32_t     part_count;
    volatile int parts_left;
};

struct list_t
{
    kind_t        kind;
    char          base[DOWNLOAD_ADDRESS_SIZE];
    file_t*       files;
    int           file_count;
    char*         names;
    uint64_t      size;
    uint32_t      depot;
    uint8_t       key[STEAM_KEY];
    steam_hosts_t hosts;
    depot_list_t  chunks;
};

struct counters_t
{
    volatile uint64_t done;
    volatile uint64_t fetched;
    volatile uint64_t received;
    volatile uint64_t written;
};

inline constexpr int THREADS = 36;
inline constexpr uint64_t PART_SIZE = 4ull * 1024 * 1024;
inline constexpr uint64_t SPLIT_MIN = 3 * PART_SIZE;
inline constexpr char PARTS_EXTENSION[] = ".parts";
inline constexpr int FILES_MAX = 4096;

download_error find_list(http_t* http, download_item_t* item, list_t* list, net_stop_t stopped);
void list_free(list_t* list);
download_error fetch_all(list_t& list, const char* folder, counters_t* counters, net_stop_t stopped);
bool fetch_chunks(const list_t& list, const char* folder, counters_t* counters);
bool fetch_ended();
void fetch_fail(download_error error);
void fetch_add(volatile uint64_t* counter, uint64_t amount);
void fetch_wait(int tried);
uint64_t file_reserve(int fd, uint64_t size, uint64_t end);
inline constexpr size_t STAGE_SIZE = 1024 * 1024;

uint8_t* stage_take();
void stage_drop();
bool file_write(int fd, const uint8_t* data, size_t size, uint64_t offset);
bool file_put(int fd, const uint8_t* data, size_t size, uint64_t offset);
bool file_get(int fd, uint8_t* out, size_t size, uint64_t offset);
uint64_t part_length(const file_t& file, uint32_t part);
bool parts_read(const char* path, file_t* file);
bool begin_thread(ScePthread* thread, void* (*entry)(void*), const char* name, int slot);
}
