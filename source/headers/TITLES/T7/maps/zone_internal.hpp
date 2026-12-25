#pragma once

namespace t7_zones
{
bool kept_mod_fits(const char* zone);
inline constexpr size_t ARENA_WANTED = 1280ull * 1024 * 1024;
inline constexpr size_t ARENA_MINIMUM = 96ull * 1024 * 1024;
inline constexpr int STREAM_SETS = 48;
inline constexpr size_t ZONE_NAME_SIZE = 64;
inline constexpr size_t ZONE_PATH_SIZE = 288;

enum job_result_t : int
{
    JOB_NOT_PC,
    JOB_CONVERTED,
    JOB_FAILED,
};

enum session_state_t : int
{
    SESSION_IDLE,
    SESSION_PREPARED,
    SESSION_ACTIVE,
};

struct zoneload_job_t
{
    char           zone[ZONE_NAME_SIZE];
    char           path[ZONE_PATH_SIZE];
    volatile bool  done;
    bool           empty;
    int            result;
    char           error[PCWALK_ERROR_SIZE];
    uint32_t       lines;
    zb_output_t    output;
    uint8_t*       zone_data;
    bool           paged;
    bool           force_paged;
    uint8_t        header[PCWALK_HEADER_SIZE];
    port_stream_t* streams;
    uint32_t       stream_count;
    zb_result_t    build;
};

struct zoneload_session_t
{
    volatile int state;
    int          thread;
    char         zone[ZONE_NAME_SIZE];
    uint8_t      header[PCWALK_HEADER_SIZE];
    zb_output_t  output;
    const uint8_t* flat;
    uint64_t     size;
    uint64_t     pos;
    bool         overrun;
};

struct zoneload_streams_t
{
    char           zone[ZONE_NAME_SIZE];
    port_stream_t* items;
    uint32_t       count;
    uint64_t       stamp;
    uint32_t*      index;
    uint32_t       mask;
    uint32_t*      stale_index;
};

using pmem_alloc_t = uintptr_t (*)(size_t size, size_t align, uint32_t pool, int32_t stack);
inline constexpr size_t LEND_PAGE = 0x10000;
inline constexpr size_t LEND_KEEP_MIN = 96ull * 1024 * 1024;

extern zoneload_session_t g_session;
extern bool g_owned;
extern uintptr_t g_block;
extern size_t g_block_size;
extern uintptr_t g_cache_block;
extern size_t g_cache_size;
extern zoneload_job_t g_job;
extern zoneload_streams_t g_streams[STREAM_SETS];
extern heap_t g_record_pool;
extern bool g_record_pool_ready;
extern volatile bool g_lend_soon;
extern volatile bool g_level_new;
extern uint64_t* g_page_phys;
extern uint8_t* g_page_gpu;
extern uint64_t* g_page_sorted;
extern uint32_t g_page_capacity;

port_stream_t* records_alloc(uint32_t count);
void records_free(port_stream_t* records);
uint64_t elapsed_us(uint64_t since);
uint64_t whole_needed(uint64_t zone_size);
uint64_t paged_needed(uint64_t zone_size);
void block_lock();
void block_unlock();
void trial_lock();
void trial_unlock();
void return_block();
size_t usable_block_size();
void take_back_pages();
void lend_after_load(const char* zone);
bool borrow_memory();
void release_memory();
void* convert_thread(void* argument);
void store_streams(const char* zone, port_stream_t* items, uint32_t count);
}
