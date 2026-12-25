#include "TITLES/T7/includes.hpp"

static constexpr size_t ACTIVE_STRIDE = 1669696;
static constexpr size_t ACTIVE_RECORDS = 32;
static constexpr size_t ACTIVE_RECORD_COUNT = 40;
static constexpr size_t ACTIVE_RECORD_LIMIT = 44;
static constexpr size_t RECORD_SIZE = 84;
static constexpr int32_t RECORDS_STOCK = 16;
static constexpr int32_t RECORDS_MAX = 1024;
static constexpr uint64_t ALLOC_SIZE_ONLY = 1;
static constexpr size_t SNAPSHOT_SIZE = 46544;
static constexpr size_t PLAYER_STATE_SIZE = SNAPSHOT_SIZE - 0x20;
static constexpr size_t CG_STRIDE = 3418304;
static constexpr size_t CG_PLAYER_STATE = 0x11A8D0;
static constexpr size_t NET_FIELD_SIZE = 24;
static constexpr size_t NET_FIELD_OFFSET = 8;
static constexpr size_t NET_FIELD_BYTES = 12;
static constexpr size_t NET_FIELD_BITS = 16;
static constexpr int PLAYER_STATE_FIELDS = 507;
static constexpr int OBJECTIVE_FIELDS = 25;
static constexpr size_t OBJECTIVES = 0xC00;
static constexpr size_t OBJECTIVE_STRIDE = 0xC0;
static constexpr int OBJECTIVE_COUNT = 128;
static constexpr size_t CAMERAS = 2512;
static constexpr size_t CAMERA_STRIDE = 48;
static constexpr size_t CAMERA_COUNT = 5;
static constexpr size_t BG_CACHE_STRIDE = 4587008;
static constexpr size_t BG_CACHE_CLIENT = 1;
static constexpr size_t BG_CACHE_XCAMS = 0x41500;
static constexpr size_t XCAM_ENTRY = 16;
static constexpr int32_t XCAM_COUNT = 256;
static constexpr size_t XCAM_CURRENT = 28;
static constexpr size_t XCAM_LAST_FRAME = 80;

struct field_t
{
    const char* name;
    uint32_t offset;
    uint32_t bytes;
    int32_t bits;
};

static void* MSG_ReadDeltaPlayerstate_s = nullptr;
static void* XCamFromPlayerState_s = nullptr;
static void* AllocClientBuffers_s = nullptr;
static uintptr_t g_base = 0;
alignas(64) static uint8_t g_records[LOCAL_PLAYERS][(size_t)RECORDS_MAX * RECORD_SIZE];

static bool field_of(uintptr_t table, int index, field_t* field)
{
    const uintptr_t entry = table + (size_t)index * NET_FIELD_SIZE;

    field->name = *(const char* const*)entry;
    field->offset = *(const uint32_t*)(entry + NET_FIELD_OFFSET);
    field->bytes = *(const uint32_t*)(entry + NET_FIELD_BYTES);
    field->bits = *(const int32_t*)(entry + NET_FIELD_BITS);

    return field->name && field->bits > 0 && field->bits < 32 && (field->bytes == 1 || field->bytes == 2 || field->bytes == 4);
}

static uint32_t value_of(const uint8_t* base, size_t offset, uint32_t bytes)
{
    if (bytes == 1)
        return base[offset];

    if (bytes == 2)
    {
        uint16_t value;
        memcpy(&value, base + offset, sizeof(value));
        return value;
    }

    uint32_t value;
    memcpy(&value, base + offset, sizeof(value));
    return value;
}

static void clear_field(uint8_t* state, size_t offset, const field_t& field)
{
    if (value_of(state, offset, field.bytes) >> field.bits)
        memset(state + offset, 0, field.bytes);
}

static void clear_bad_fields(uint8_t* state)
{
    const uintptr_t state_fields = g_base + t7_addr::client::playerStateFields;

    for (int i = 0; i < PLAYER_STATE_FIELDS; ++i)
    {
        field_t field;

        if (!field_of(state_fields, i, &field) || field.offset + field.bytes > PLAYER_STATE_SIZE)
            continue;

        if (field.offset >= CAMERAS && field.offset < CAMERAS + CAMERA_COUNT * CAMERA_STRIDE)
            clear_field(state, field.offset, field);
    }

    const uintptr_t objective_fields = g_base + t7_addr::client::objectiveFields;

    for (int objective = 0; objective < OBJECTIVE_COUNT; ++objective)
    {
        for (int i = 0; i < OBJECTIVE_FIELDS; ++i)
        {
            field_t field;

            if (!field_of(objective_fields, i, &field))
                continue;

            const size_t offset = OBJECTIVES + (size_t)objective * OBJECTIVE_STRIDE + field.offset;

            if (offset + field.bytes <= PLAYER_STATE_SIZE)
                clear_field(state, offset, field);
        }
    }
}

static uint64_t MSG_ReadDeltaPlayerstate_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)MSG_ReadDeltaPlayerstate_s)(HOOK_FORWARD);
    const uintptr_t site = (uintptr_t)__builtin_return_address(0);

    if (site != g_base + t7_addr::client::MSG_ReadDeltaPlayerstate_deltaReturn && site != g_base + t7_addr::client::MSG_ReadDeltaPlayerstate_fullReturn)
        return result;

    const int32_t client = (int32_t)a1;

    if (client < 0 || client >= LOCAL_PLAYERS || !a5)
        return result;

    clear_bad_fields((uint8_t*)a5);

    return result;
}

void t7_snapshot_clean_view(int32_t local_client)
{
    if (!g_base || local_client < 0 || local_client >= LOCAL_PLAYERS || local_client >= *(const int32_t*)(g_base + t7_addr::client::maxLocalClients))
        return;

    const uintptr_t clients = *(const uintptr_t*)(g_base + t7_addr::client::cgArray);

    if (!clients)
        return;

    clear_bad_fields((uint8_t*)(clients + (size_t)local_client * CG_STRIDE + CG_PLAYER_STATE));
}

static bool xcam_known(int32_t index)
{
    if (index == 0)
        return true;

    if (index < 0 || index >= XCAM_COUNT)
        return false;

    const uintptr_t entry = g_base + t7_addr::bgcache::bgCache + BG_CACHE_STRIDE * BG_CACHE_CLIENT + BG_CACHE_XCAMS + (size_t)index * XCAM_ENTRY;

    return *(const uintptr_t*)entry != 0;
}

static uint64_t XCamFromPlayerState_d(HOOK_ARGS)
{
    int32_t* const from = (int32_t*)a3;

    if (from && !xcam_known(from[0]))
        from[0] = 0;

    if (a2)
    {
        int32_t* const current = (int32_t*)(a2 + XCAM_CURRENT);
        int32_t* const last = (int32_t*)(a2 + XCAM_LAST_FRAME);

        if (!xcam_known(*current))
            *current = 0;

        if (!xcam_known(*last))
            *last = 0;
    }

    return ((hook_passthrough_t)XCamFromPlayerState_s)(HOOK_FORWARD);
}

void t7_snapshot_fix_records()
{
    if (!g_base)
        return;

    const uintptr_t actives = *(const uintptr_t*)(g_base + t7_addr::client::clientActives);
    const int32_t clients = *(const int32_t*)(g_base + t7_addr::client::maxLocalClients);

    if (!actives || clients <= 0)
        return;

    for (int32_t client = 0; client < clients; ++client)
    {
        const uintptr_t active = actives + (size_t)client * ACTIVE_STRIDE;
        uint8_t** const list = (uint8_t**)(active + ACTIVE_RECORDS);
        int32_t* const count = (int32_t*)(active + ACTIVE_RECORD_COUNT);
        int32_t* const limit = (int32_t*)(active + ACTIVE_RECORD_LIMIT);

        if (*count <= RECORDS_STOCK || (client < LOCAL_PLAYERS && *list == g_records[client]))
            continue;

        if (client < LOCAL_PLAYERS)
        {
            const int32_t kept = *count < RECORDS_MAX ? *count : RECORDS_MAX;

            memset(g_records[client], 0, sizeof(g_records[client]));
            *list = g_records[client];
            *count = kept;
            *limit = kept;
        }
        else
        {
            *count = RECORDS_STOCK;
            *limit = RECORDS_STOCK;
        }
    }
}

static uint64_t AllocClientBuffers_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)AllocClientBuffers_s)(HOOK_FORWARD);

    if (!(a4 & ALLOC_SIZE_ONLY))
        t7_snapshot_fix_records();

    return result;
}

bool t7_snapshot_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool decode = HOOK(MSG_ReadDeltaPlayerstate, g_base + t7_addr::client::MSG_ReadDeltaPlayerstate);
    const bool camera = HOOK(XCamFromPlayerState, g_base + t7_addr::client::XCamFromPlayerState);
    const bool records = HOOK(AllocClientBuffers, g_base + t7_addr::client::AllocClientBuffers);

    t7_snapshot_fix_records();

    return decode && camera && records;
}
