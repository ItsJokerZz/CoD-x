#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using complete_t = void (*)(uint64_t controller, uint64_t operation, uint64_t result, uint64_t slot);
using suffix_t = const char* (*)(uint32_t type, uint32_t instance);

static constexpr size_t BACKEND_START = 24;
static constexpr size_t BACKEND_BUSY = 32;
static constexpr size_t BACKEND_AVAILABLE = 40;

static constexpr size_t SLOT_DESCRIPTOR = 0;
static constexpr size_t SLOT_INSTANCE = 8;
static constexpr size_t SLOT_BUFFER = 16;

static constexpr size_t DESC_TYPE = 0;
static constexpr size_t DESC_NAME = 8;
static constexpr size_t DESC_SIZE = 24;
static constexpr size_t DESC_INSTANCES = 28;
static constexpr size_t DESC_SUFFIX = 64;

static constexpr size_t PLATFORM_USER_SIGNIN = 48;
static constexpr int CONTROLLERS_MAX = LOCAL_PLAYERS;
static constexpr uint32_t BATCH_MAX = 64;
static constexpr size_t FILE_NAME_MAX = 96;
static constexpr size_t PATH_MAX_LENGTH = 300;

static constexpr uint32_t RESULT_OK = 0;
static constexpr uint32_t RESULT_ERROR = 1;
static constexpr uint32_t RESULT_NOT_FOUND = 3;

struct batch_t
{
    uint64_t slots[BATCH_MAX];
    uint32_t count;
    uint32_t pad;
};

static uintptr_t g_base = 0;
static batch_t g_batch = {};
static uint32_t g_controller = 0;
static int32_t g_operation = 0;
static volatile bool g_pending = false;
static volatile bool g_completing = false;
static volatile int g_lock = 0;

static void* Storage_Pump_s = nullptr;

static constexpr char CAMPAIGN_STATS[] = "stats_cp";
static constexpr char NIGHTMARE_STATS[] = "stats_cp_nightmare";
static constexpr char STATS_PREFIX[] = "stats";

enum shared_kind_t
{
    SHARED_NONE = -1,
    SHARED_CAMPAIGN = 0,
    SHARED_NIGHTMARE = 1,
    SHARED_KINDS = 2
};

struct shared_buffer_t
{
    uint8_t* buffer;
    uint32_t size;
};

static shared_buffer_t g_shared[CONTROLLERS_MAX][SHARED_KINDS] = {};

static bool file_name(uintptr_t slot, char* out, size_t size)
{
    const uintptr_t desc = *(const uintptr_t*)(slot + SLOT_DESCRIPTOR);
    const char* name = desc ? *(const char* const*)(desc + DESC_NAME) : nullptr;

    if (!name || !name[0])
        return false;

    int length;

    if (*(const int32_t*)(desc + DESC_INSTANCES) >= 2)
    {
        const suffix_t suffix = *(const suffix_t*)(desc + DESC_SUFFIX);
        const uint32_t instance = *(const uint32_t*)(slot + SLOT_INSTANCE);
        const char* text = suffix ? suffix(*(const uint32_t*)(desc + DESC_TYPE), instance) : nullptr;

        length = text ? snprintf(out, size, "%s_%s", name, text) : snprintf(out, size, "%s_%u", name, instance);
    }
    else
    {
        length = snprintf(out, size, "%s", name);
    }

    if (length <= 0 || (size_t)length >= size)
        return false;

    file_name_sanitize(out);

    return true;
}

static bool file_path(uint32_t controller, uintptr_t slot, char* directory, size_t directory_size, char* path, size_t path_size)
{
    char name[FILE_NAME_MAX];

    if (!file_name(slot, name, sizeof(name)))
        return false;

    if (!t7_user_file((int)controller, name, path, path_size))
        return false;

    const char* const slash = strrchr(path, '/');

    if (!slash || (size_t)(slash - path) >= directory_size)
        return false;

    memcpy(directory, path, (size_t)(slash - path));
    directory[slash - path] = 0;

    return true;
}

static int shared_kind(uintptr_t slot)
{
    char name[FILE_NAME_MAX];

    if (!file_name(slot, name, sizeof(name)))
        return SHARED_NONE;

    if (!strcmp(name, CAMPAIGN_STATS))
        return SHARED_CAMPAIGN;

    if (!strcmp(name, NIGHTMARE_STATS))
        return SHARED_NIGHTMARE;

    return SHARED_NONE;
}

static void remember_shared(uint32_t controller, uintptr_t slot, int kind)
{
    if (kind == SHARED_NONE || controller >= (uint32_t)CONTROLLERS_MAX)
        return;

    const uintptr_t desc = *(const uintptr_t*)(slot + SLOT_DESCRIPTOR);

    g_shared[controller][kind].buffer = *(uint8_t* const*)(slot + SLOT_BUFFER);
    g_shared[controller][kind].size = desc ? *(const uint32_t*)(desc + DESC_SIZE) : 0;
}

static void mirror_shared(uint32_t controller, int kind, const char* directory)
{
    if (kind == SHARED_NONE || controller >= (uint32_t)CONTROLLERS_MAX)
        return;

    const shared_buffer_t& from = g_shared[controller][kind];
    const int other_kind = kind == SHARED_CAMPAIGN ? SHARED_NIGHTMARE : SHARED_CAMPAIGN;
    shared_buffer_t& to = g_shared[controller][other_kind];

    if (!from.buffer || !from.size)
        return;

    if (to.buffer && to.size == from.size && to.buffer != from.buffer)
        memcpy(to.buffer, from.buffer, from.size);

    char path[PATH_MAX_LENGTH];

    if (snprintf(path, sizeof(path), "%s/%s", directory, other_kind == SHARED_CAMPAIGN ? CAMPAIGN_STATS : NIGHTMARE_STATS) >= (int)sizeof(path))
        return;

    file_backup_session(path);

    file_write_atomic(path, from.buffer, from.size);
}

static uint32_t read_slot(uint32_t controller, uintptr_t slot)
{
    const uintptr_t desc = *(const uintptr_t*)(slot + SLOT_DESCRIPTOR);
    uint8_t* buffer = *(uint8_t* const*)(slot + SLOT_BUFFER);
    const uint32_t size = desc ? *(const uint32_t*)(desc + DESC_SIZE) : 0;
    char directory[PATH_MAX_LENGTH];
    char path[PATH_MAX_LENGTH];

    if (!buffer || !size || !file_path(controller, slot, directory, sizeof(directory), path, sizeof(path)))
        return RESULT_ERROR;

    const int kind = shared_kind(slot);
    remember_shared(controller, slot, kind);

    if (kind == SHARED_NIGHTMARE)
    {
        char campaign[PATH_MAX_LENGTH];

        if (snprintf(campaign, sizeof(campaign), "%s/%s", directory, CAMPAIGN_STATS) < (int)sizeof(campaign) && file_exists(campaign))
        {
            snprintf(path, sizeof(path), "%s", campaign);
        }
    }

    size_t got = 0;

    if (!file_read(path, buffer, size, &got) || !got)
        return RESULT_NOT_FOUND;

    if (got < size)
        memset(buffer + got, 0, size - got);

    log_strict("storage", "loaded %s (%zu of %u bytes)", path, got, size);

    return RESULT_OK;
}

static uint32_t write_slot(uint32_t controller, uintptr_t slot)
{
    const uintptr_t desc = *(const uintptr_t*)(slot + SLOT_DESCRIPTOR);
    const uint8_t* buffer = *(uint8_t* const*)(slot + SLOT_BUFFER);
    const uint32_t size = desc ? *(const uint32_t*)(desc + DESC_SIZE) : 0;
    char directory[PATH_MAX_LENGTH];
    char path[PATH_MAX_LENGTH];

    if (!buffer || !size || !file_path(controller, slot, directory, sizeof(directory), path, sizeof(path)))
        return RESULT_ERROR;

    char name[FILE_NAME_MAX];

    if (t7_cmd::cheated_now() && file_name(slot, name, sizeof(name)) && !strncmp(name, STATS_PREFIX, sizeof(STATS_PREFIX) - 1))
    {
        log_warning("storage", "Stats are not saved, cheats were used in this match.");
        return RESULT_OK;
    }

    dir_make_all(directory);
    file_backup_session(path);

    if (!file_write_atomic(path, buffer, size))
    {
        log_error("storage", "Couldn't write %s.", path);
        return RESULT_ERROR;
    }

    log_strict("storage", "saved %s (%u bytes)", path, size);

    const int kind = shared_kind(slot);
    remember_shared(controller, slot, kind);
    mirror_shared(controller, kind, directory);

    return RESULT_OK;
}

static bool storage_start(uint32_t controller, int32_t operation, batch_t batch)
{
    if (controller >= CONTROLLERS_MAX || (operation != 0 && operation != 1) || !batch.count || batch.count > BATCH_MAX)
        return false;

    spin_lock(&g_lock);

    const bool taken = !g_pending && !g_completing;

    if (taken)
    {
        g_batch = batch;
        g_controller = controller;
        g_operation = operation;
        g_pending = true;
    }

    spin_unlock(&g_lock);

    return taken;
}

static bool storage_busy()
{
    return g_pending || g_completing;
}

static bool storage_available(int32_t controller)
{
    if (controller < 0 || controller >= CONTROLLERS_MAX)
        return false;

    const uintptr_t user = *(const uintptr_t*)(g_base + t7_addr::account::platformUsers + (uintptr_t)controller * sizeof(uintptr_t));

    if (!user)
        return false;

    return *(const int32_t*)(user + PLATFORM_USER_SIGNIN) > 0;
}

static void finish()
{
    if (!g_pending)
        return;

    spin_lock(&g_lock);

    if (!g_pending || g_completing)
    {
        spin_unlock(&g_lock);
        return;
    }

    const batch_t batch = g_batch;
    const uint32_t controller = g_controller;
    const int32_t operation = g_operation;

    g_pending = false;
    g_completing = true;
    spin_unlock(&g_lock);

    const complete_t complete = (complete_t)(g_base + t7_addr::storage::Storage_Complete);

    for (uint32_t i = 0; i < batch.count; ++i)
    {
        const uintptr_t slot = (uintptr_t)batch.slots[i];

        if (!slot)
            continue;

        const uint32_t result = operation == 0 ? read_slot(controller, slot) : write_slot(controller, slot);

        complete(controller, (uint64_t)operation, result, slot);
    }

    g_completing = false;
}

static uint64_t Storage_Pump_d(uint64_t controller, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    finish();
    t7_loot_pump((uint32_t)controller);

    return ((hook_passthrough_t)Storage_Pump_s)(controller, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

bool t7_storage_install()
{
    g_base = (uintptr_t)get_base_address();

    char directory[PATH_MAX_LENGTH];

    if (!data_path(directory, sizeof(directory), "storage") || !dir_make_all(directory))
    {
        log_error("storage", "Stats are not saved, the storage folder could not be made.");
        return false;
    }

    if (!HOOK(Storage_Pump, g_base + t7_addr::storage::Storage_Pump))
    {
        log_error("storage", "Stats are not saved, a hook failed.");
        return false;
    }

    const uintptr_t entry = g_base + t7_addr::storage::Storage_dwuserBackend;
    const uintptr_t start = (uintptr_t)&storage_start;
    const uintptr_t busy = (uintptr_t)&storage_busy;
    const uintptr_t available = (uintptr_t)&storage_available;

    const bool replaced = patch_data(entry + BACKEND_START, &start, sizeof(start)) && patch_data(entry + BACKEND_BUSY, &busy, sizeof(busy)) && patch_data(entry + BACKEND_AVAILABLE, &available, sizeof(available));

    if (!replaced)
        log_error("storage", "Stats are not saved, a patch failed.");

    return replaced;
}
