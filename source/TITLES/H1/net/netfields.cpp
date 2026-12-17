#include "TITLES/H1/includes.hpp"

static constexpr size_t PLAYER_FIELD_COUNT = sizeof(h1_pc_player_fields) / sizeof(h1_pc_player_fields[0]);
static constexpr size_t PLAYER_TABLE_SIZE = (PLAYER_FIELD_COUNT + 1) * sizeof(h1_netfield_t);
static constexpr size_t PLAYER_MAP_SIZE = 0x4000;
static constexpr size_t LEA_DISPLACEMENT = 3;
static constexpr size_t LEA_SIZE = 7;
static constexpr uint8_t PLAYER_COUNT_CONSOLE[] = { 0xF0, 0xEF, 0xEF, 0xEF };
static constexpr uint8_t PLAYER_COUNT_PC[] = { PLAYER_FIELD_COUNT + 1, PLAYER_FIELD_COUNT, PLAYER_FIELD_COUNT, PLAYER_FIELD_COUNT };
static constexpr uint8_t CLIENT_COUNT_CONSOLE = 98;
static constexpr uint8_t CLIENT_COUNT_PC = 92;
static constexpr uint8_t BUTTON_BITS_CONSOLE = 28;
static constexpr uint8_t BUTTON_BITS_PC = 29;
static constexpr uint8_t BUTTON_MASK_CONSOLE = 0x0F;
static constexpr uint8_t BUTTON_MASK_PC = 0x1F;
static constexpr uint8_t FRAGMENT_CONSOLE = 0xDF;
static constexpr uint8_t FRAGMENT_PC = 0xDE;
static constexpr uint8_t CHECKSUM_CHECK = 0x74;
static constexpr uint8_t CONSTANT_TEXT_CHECK = 0x77;
static constexpr uint8_t JUMP_SHORT = 0xEB;
static constexpr uint8_t TRANSIENT_PARTY_CHECK = 0x74;
static constexpr size_t HUFFMAN_ENCODE_SIZE = sizeof(h1_pc_huffman_encode);
static constexpr size_t HUFFMAN_DECODE_SIZE = sizeof(h1_pc_huffman_decode);
static constexpr size_t SNAPSHOT_SERVER_TIME = 18988;
static constexpr int BASELINES = 128;
static constexpr unsigned GLASS_QUEUE = 1536;
static constexpr size_t SPLIT_GUARD_SIZE = 65536;
static constexpr int REPORTS = 8;

struct entity_table_t
{
    uintptr_t            address;
    const h1_netfield_t* pc;
    size_t               size;
};

static const entity_table_t ENTITY_TABLES[] = {
    { h1_addr::net::entityStateFields[0], h1_pc_entity_fields_1, sizeof(h1_pc_entity_fields_1) },
    { h1_addr::net::entityStateFields[1], h1_pc_entity_fields_2, sizeof(h1_pc_entity_fields_2) },
    { h1_addr::net::entityStateFields[2], h1_pc_entity_fields_9, sizeof(h1_pc_entity_fields_9) },
    { h1_addr::net::entityStateFields[3], h1_pc_entity_fields_18, sizeof(h1_pc_entity_fields_18) },
};

static constexpr size_t ENTITY_TABLE_COUNT = sizeof(ENTITY_TABLES) / sizeof(ENTITY_TABLES[0]);

struct extra_baseline_t
{
    uint32_t time;
    bool     valid;
    uint8_t  bytes[H1_PLAYER_EXTRA_SIZE];
};

using player_delta_t = int64_t (*)(int client, h1_msg_t* msg, uint32_t time, void* from, void* to, int stats);
using glass_delta_t = int64_t (*)(h1_msg_t* msg, int index, double unused);

static uintptr_t g_base = 0;
static bool g_pc = false;
static h1_netfield_t* g_player_table = nullptr;
static uint8_t g_console_entities[ENTITY_TABLE_COUNT][512];
static uint8_t g_console_clients[sizeof(h1_pc_client_fields)];
static uint8_t g_console_encode[HUFFMAN_ENCODE_SIZE];
static uint8_t g_console_decode[HUFFMAN_DECODE_SIZE];
static bool g_console_saved = false;
static void* MSG_ReadDeltaPlayerstate_s = nullptr;
static void* MSG_ReadDeltaGlass_s = nullptr;
alignas(128) static uint8_t g_from[H1_PLAYER_STATE_SIZE + H1_PLAYER_EXTRA_SIZE];
alignas(128) static uint8_t g_to[sizeof(g_from)];
static extra_baseline_t g_baselines[BASELINES];
static unsigned g_baseline_next = 0;
static uint8_t g_split_guard[SPLIT_GUARD_SIZE];
static unsigned g_delta_reports = 0;
static unsigned g_glass_reports = 0;

static void null_baseline(uint8_t* out)
{
    memset(out, 0, sizeof(g_from));

    const uint16_t entities[] = { 2047, 2047, 2047, 2047, 2046, 2047, 2047, 2047 };
    const uint16_t none = 2047;
    const uint16_t gravity = 800;
    const uint32_t one = 0x3F800000;
    const uint32_t physical[] = { 0x41B00000, 0x41EA6873, 0x40000000, 0x40800000, 0x41B00000, 0x41EA6873, 0x41EA6873, 0x41EA6873 };
    const uint32_t lean = 0x40C00000;
    const uint32_t sprint = 0x3FE66666;

    memcpy(out + 26, entities, sizeof(entities));

    for (size_t offset : { 42u, 44u, 50u })
        memcpy(out + offset, &none, sizeof(none));

    out[14] = 15;
    memcpy(out + 52, &gravity, sizeof(gravity));

    for (size_t offset : { 460u, 476u, 480u, 948u, 7668u })
        memcpy(out + offset, &one, sizeof(one));

    memcpy(out + 7708, physical, sizeof(physical));
    memcpy(out + 7688, &lean, sizeof(lean));
    memcpy(out + 7692, &sprint, sizeof(sprint));

    for (size_t i = 0; i < 36; ++i)
        memcpy(out + 7744 + i * 36, &none, sizeof(none));
}

static int64_t MSG_ReadDeltaPlayerstate_d(int client, h1_msg_t* msg, uint32_t time, void* from, void* to, int stats)
{
    const player_delta_t original = (player_delta_t)MSG_ReadDeltaPlayerstate_s;

    if (!g_pc || client != 0 || !msg)
        return original(client, msg, time, from, to, stats);

    const int size = msg->cur_size;

    if (!msg->split_data && !msg->split_size)
        msg->split_data = g_split_guard;

    if (!to)
        return original(client, msg, time, from, to, stats);

    null_baseline(g_from);

    if (from)
    {
        memcpy(g_from, from, H1_PLAYER_STATE_SIZE);

        const uint32_t base_time = *(const uint32_t*)((const uint8_t*)from + SNAPSHOT_SERVER_TIME);
        bool found = false;

        for (const extra_baseline_t& baseline : g_baselines)
        {
            if (baseline.valid && baseline.time == base_time)
            {
                memcpy(g_from + H1_PLAYER_STATE_SIZE, baseline.bytes, H1_PLAYER_EXTRA_SIZE);
                found = true;
                break;
            }
        }

        if (!found)
        {
            msg->overflowed = 1;

            if (g_delta_reports++ < REPORTS)
                printf("[netfields] no PC baseline for snapshot time %u, waiting for a full one\n", base_time);

            return 0;
        }
    }

    memcpy(g_to, g_from, sizeof(g_to));

    const int64_t result = original(client, msg, time, g_from, g_to, stats);

    if (msg->bit > (int64_t)size * 8 || msg->read_count > size)
        msg->overflowed = 1;

    if (!msg->overflowed)
    {
        memcpy(to, g_to, H1_PLAYER_STATE_SIZE);

        extra_baseline_t& baseline = g_baselines[g_baseline_next++ % BASELINES];

        baseline.time = time;
        baseline.valid = true;
        memcpy(baseline.bytes, g_to + H1_PLAYER_STATE_SIZE, H1_PLAYER_EXTRA_SIZE);
    }
    else if (g_delta_reports++ < REPORTS)
        printf("[netfields] player state read past the snapshot (time %u, %d bytes, read %d)\n", time, size, msg->read_count);

    return result;
}

static int64_t MSG_ReadDeltaGlass_d(h1_msg_t* msg, int index, double unused)
{
    const glass_delta_t original = (glass_delta_t)MSG_ReadDeltaGlass_s;

    if (!g_pc || !msg)
        return original(msg, index, unused);

    uint32_t* const pending = (uint32_t*)(g_base + h1_addr::net::glassPending);
    const uint32_t count = *(const uint32_t*)(g_base + h1_addr::net::glassPieceCount);
    const uintptr_t pieces = *(const uintptr_t*)(g_base + h1_addr::net::glassPieces);
    const bool queued = (unsigned)index < GLASS_QUEUE;
    const unsigned slot = queued ? (unsigned)index : 0;
    const uint32_t saved = pending[slot];

    if (!msg->split_data && !msg->split_size)
        msg->split_data = g_split_guard;

    const int64_t result = original(msg, (int)slot, unused);
    const bool known = queued && pieces && (unsigned)index < count;

    if (!queued)
        pending[slot] = saved;
    else if (!known)
        pending[slot] = 0;
    else if (msg->overflowed)
        pending[slot] = saved;

    if (!known && g_glass_reports++ < REPORTS / 2)
        printf("[netfields] glass piece %d is not on this map, skipped\n", index);

    return result;
}

static bool patch_byte(uintptr_t address, uint8_t value)
{
    return patch_code(g_base + address, &value, 1);
}

static bool player_table(bool pc)
{
    bool ok = true;
    const uintptr_t table = pc ? (uintptr_t)g_player_table : g_base + h1_addr::net::playerStateFields;

    for (uintptr_t site : h1_addr::net::MSG_ReadDeltaPlayerstate_fieldRefs)
    {
        const uintptr_t at = g_base + site;
        const int64_t relative = (int64_t)table - (int64_t)(at + LEA_SIZE);

        if (relative < INT32_MIN || relative > INT32_MAX)
            return false;

        const int32_t displacement = (int32_t)relative;

        ok = patch_code(at + LEA_DISPLACEMENT, &displacement, sizeof(displacement)) && ok;
    }

    for (size_t i = 0; i < sizeof(PLAYER_COUNT_PC); ++i)
        ok = patch_byte(h1_addr::net::MSG_ReadDeltaPlayerstate_fieldCounts[i], pc ? PLAYER_COUNT_PC[i] : PLAYER_COUNT_CONSOLE[i]) && ok;

    return ok;
}

static void save_console()
{
    if (g_console_saved)
        return;

    for (size_t i = 0; i < ENTITY_TABLE_COUNT; ++i)
        memcpy(g_console_entities[i], (const void*)(g_base + ENTITY_TABLES[i].address), ENTITY_TABLES[i].size);

    memcpy(g_console_clients, (const void*)(g_base + h1_addr::net::clientStateFields), sizeof(g_console_clients));
    memcpy(g_console_encode, (const void*)(g_base + h1_addr::net::msgHuffmanEncode), sizeof(g_console_encode));
    memcpy(g_console_decode, (const void*)(g_base + h1_addr::net::msgHuffmanDecode), sizeof(g_console_decode));
    g_console_saved = true;
}

bool h1_netfields_pc(bool pc)
{
    if (pc == g_pc)
        return true;

    if (pc && !g_player_table)
    {
        printf("[netfields] no room near the game for the PC player state table, not joining PC servers\n");
        return false;
    }

    save_console();

    bool ok = player_table(pc);

    for (size_t i = 0; i < ENTITY_TABLE_COUNT; ++i)
        memcpy((void*)(g_base + ENTITY_TABLES[i].address), pc ? (const void*)ENTITY_TABLES[i].pc : (const void*)g_console_entities[i], ENTITY_TABLES[i].size);

    memcpy((void*)(g_base + h1_addr::net::clientStateFields), pc ? (const void*)h1_pc_client_fields : (const void*)g_console_clients, sizeof(g_console_clients));

    ok = patch_byte(h1_addr::net::MSG_ReadDeltaClient_fieldCount, pc ? CLIENT_COUNT_PC : CLIENT_COUNT_CONSOLE) && ok;
    ok = patch_code(g_base + h1_addr::net::msgHuffmanEncode, pc ? (const void*)h1_pc_huffman_encode : (const void*)g_console_encode, HUFFMAN_ENCODE_SIZE) && ok;
    ok = patch_code(g_base + h1_addr::net::msgHuffmanDecode, pc ? (const void*)h1_pc_huffman_decode : (const void*)g_console_decode, HUFFMAN_DECODE_SIZE) && ok;
    ok = patch_byte(h1_addr::net::MSG_WriteDeltaUsercmd_buttonBits, pc ? BUTTON_BITS_PC : BUTTON_BITS_CONSOLE) && ok;
    ok = patch_byte(h1_addr::net::MSG_WriteDeltaUsercmd_buttonMask, pc ? BUTTON_MASK_PC : BUTTON_MASK_CONSOLE) && ok;
    ok = patch_byte(h1_addr::net::MSG_WriteDeltaUsercmd_buttonBits2, pc ? BUTTON_BITS_PC : BUTTON_BITS_CONSOLE) && ok;
    ok = patch_byte(h1_addr::net::CL_ParseServerMessage_checksumJz, pc ? JUMP_SHORT : CHECKSUM_CHECK) && ok;
    ok = patch_byte(h1_addr::net::CL_ParseServerMessage_constantTextJa, pc ? JUMP_SHORT : CONSTANT_TEXT_CHECK) && ok;
    ok = patch_byte(h1_addr::net::CL_ConnectionlessPacket_transientPartyJz, pc ? JUMP_SHORT : TRANSIENT_PARTY_CHECK) && ok;

    for (uintptr_t site : h1_addr::net::Netchan_fragmentSizes)
        ok = patch_byte(site, pc ? FRAGMENT_PC : FRAGMENT_CONSOLE) && ok;

    memset(g_baselines, 0, sizeof(g_baselines));
    g_baseline_next = 0;
    g_delta_reports = 0;
    g_glass_reports = 0;
    g_pc = pc;

    if (!ok)
        printf("[netfields] some PC server patches could not be %s\n", pc ? "applied" : "undone");

    return ok;
}

bool h1_netfields_install()
{
    g_base = (uintptr_t)get_base_address();

    void* const page = map_near(g_base + h1_addr::net::MSG_ReadDeltaPlayerstate, PLAYER_MAP_SIZE, PROT_READ | PROT_WRITE);

    if (page)
    {
        g_player_table = (h1_netfield_t*)page;
        memset(page, 0, PLAYER_TABLE_SIZE);
        memcpy(page, h1_pc_player_fields, sizeof(h1_pc_player_fields));
    }

    const bool player = HOOK(MSG_ReadDeltaPlayerstate, g_base + h1_addr::net::MSG_ReadDeltaPlayerstate);
    const bool glass = HOOK(MSG_ReadDeltaGlass, g_base + h1_addr::net::MSG_ReadDeltaGlass);

    if (!page || !player || !glass)
        printf("[netfields] PC snapshots: table %s, player state %s, glass %s\n", page ? "on" : "FAILED", player ? "on" : "FAILED", glass ? "on" : "FAILED");

    return page && player && glass;
}
