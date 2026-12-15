#include "TITLES/S1/includes.hpp"

static constexpr int NETFIELD_SLOTS = 28;
static constexpr size_t NETFIELD_SLOT_STRIDE = 16;
static constexpr size_t TABLES_SIZE = NETFIELD_SLOTS * NETFIELD_SLOT_STRIDE;
static constexpr int SECOND_TABLE_SLOT = 21;
static constexpr size_t LEA_SIZE = 7;
static constexpr size_t LEA_DISPLACEMENT = 3;
static constexpr size_t PLAYERSTATE_SIZE = 20352;
static constexpr size_t PLAYERSTATE_SCRATCH = PLAYERSTATE_SIZE + 64;
static constexpr size_t CLIENTSTATE_SIZE = 308;
static constexpr size_t CLIENTSTATE_SCRATCH = CLIENTSTATE_SIZE + 16;
static constexpr size_t ENTITYSTATE_SIZE = 256;
static constexpr size_t ENTITY_TYPE = 12;
static constexpr uint8_t ENTITY_TYPE_EVENTS = 20;
static constexpr int USERCMD_BUTTON_BITS = 29;
static constexpr int USERCMD_BUTTON_BITS_PC = 30;
static constexpr uint32_t PC_EVENT_GAP_START = 64;
static constexpr uint32_t PC_EVENT_GAP_SIZE = 4;
static constexpr uint32_t CONSOLE_EVENT_COUNT = 203;
static constexpr uint32_t EVENT_NONE = 0;
static constexpr int OMNVAR_ROWS = 330;
static constexpr size_t OMNVAR_SIZE = 64;
static constexpr size_t OMNVAR_VALUE_SIZE = 8;
static constexpr int OMNVAR_PLAYER_COUNT = 0;
static constexpr int OMNVAR_PLAYER_BITS = 1;
static constexpr int OMNVAR_GAME_COUNT = 2;
static constexpr int OMNVAR_GAME_BITS = 3;
static constexpr uint8_t FRAGMENT_STOCK = 0xDF;
static constexpr uint8_t FRAGMENT_PC = 0xDE;
static constexpr size_t CLIENT_STATS_RECEIVED = 250160;
static constexpr size_t CLIENT_EXTRA_STATS_RECEIVED = 262456;

static const uintptr_t TABLE_SITES[] = {
    s1_addr::serve::MSG_WriteDeltaStruct_tables, s1_addr::serve::MSG_WriteDeltaClient_tables,
    s1_addr::serve::MSG_WriteDeltaArchived_tables, s1_addr::serve::MSG_WriteDeltaPlayerstate_tables1,
    s1_addr::serve::MSG_WriteDeltaPlayerstate_tables2, s1_addr::serve::MSG_WriteDeltaHudElems_tables,
};

static const uintptr_t FRAGMENT_SITES[] = {
    s1_addr::net::Netchan_fragmentSize1, s1_addr::net::Netchan_fragmentSize2, s1_addr::net::Netchan_fragmentSize3,
    s1_addr::net::Netchan_fragmentSize4, s1_addr::net::Netchan_fragmentSize5, s1_addr::net::Netchan_fragmentSize6,
};

using scope_call_t = uint64_t (*)(uint64_t a1, uint64_t a2, uint64_t a3);
using huff_put_t = int32_t (*)(const void* table, uint32_t byte, uint8_t* out, int32_t bit);
using huff_get_t = uint8_t (*)(const void* table, const uint8_t* in, int32_t* bit);
using compress_t = int32_t (*)(int64_t a1, const uint8_t* in, uint8_t* out, int32_t count);
using decompress_t = bool (*)(const uint8_t* in, uint8_t* out, int32_t size, int32_t capacity, int32_t* written);
using read_key_t = uint32_t (*)(int64_t msg, int32_t key, uint32_t old, int32_t bits);
using ps_write_t = int64_t (*)(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to);
using client_write_t = int64_t (*)(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to, int64_t a6);
using entity_write_t = uint8_t (*)(int64_t context, int64_t msg, int32_t time, int32_t a4, int32_t a5, const uint8_t* from, const uint8_t* to, int32_t a8);
using omnvar_write_t = int64_t (*)(int64_t msg, int32_t time, uint32_t count, uint32_t bits, const uint8_t* from, const uint8_t* to, uint32_t base);
using event_write_t = int64_t (*)(int64_t context, int64_t msg, const uint8_t* from, const uint8_t* to, const uint16_t* field);
using write_bit_t = void (*)(int64_t msg);
using write_bits_t = void (*)(int64_t msg, uint32_t value, uint32_t bits);
using write_byte_t = void (*)(int64_t msg, uint32_t value);

struct scope_t
{
    const uint8_t* client;
    bool           pc;
};

static uintptr_t g_base = 0;
alignas(16) static uint8_t g_tables[TABLES_SIZE];
alignas(16) static uint8_t g_tables_stock[TABLES_SIZE];
alignas(16) static uint8_t g_tables_pc[TABLES_SIZE];
alignas(16) static uint8_t g_ps_from[PLAYERSTATE_SCRATCH];
alignas(16) static uint8_t g_ps_to[PLAYERSTATE_SCRATCH];
alignas(16) static uint8_t g_cs_from[CLIENTSTATE_SCRATCH];
alignas(16) static uint8_t g_cs_to[CLIENTSTATE_SCRATCH];
alignas(16) static uint8_t g_es_from[ENTITYSTATE_SIZE];
alignas(16) static uint8_t g_es_to[ENTITYSTATE_SIZE];
alignas(16) static uint8_t g_omnvar_defs[OMNVAR_ROWS * OMNVAR_SIZE];
alignas(16) static uint8_t g_omnvar_from[OMNVAR_ROWS * OMNVAR_VALUE_SIZE];
alignas(16) static uint8_t g_omnvar_to[OMNVAR_ROWS * OMNVAR_VALUE_SIZE];
static int16_t g_omnvar_console[OMNVAR_ROWS];
static int32_t g_omnvar_counts[4] = {};
static int g_omnvar_rows = 0;
static bool g_omnvar_mapped = false;
static scope_t g_scope = {};
static ScePthread g_thread = 0;
static bool g_tables_are_pc = false;

static void* SV_ExecuteClientMessage_s = nullptr;
static void* SV_SendClientGameState_s = nullptr;
static void* SV_DropClient_s = nullptr;
static void* SV_BeginClientMessage_s = nullptr;
static void* SV_WriteSnapshotToClient_s = nullptr;
static void* SV_EndClientMessage_s = nullptr;
static void* SV_SendMessageToClient_s = nullptr;
static void* MSG_WriteDeltaPlayerstate_s = nullptr;
static void* MSG_WriteDeltaClient_s = nullptr;
static void* MSG_WriteDeltaEntity_s = nullptr;
static void* MSG_WriteDeltaOmnvars_s = nullptr;
static void* MSG_WriteEventField_s = nullptr;
static void* MSG_ReadDeltaKey_s = nullptr;
static void* MSG_HuffmanCompress_s = nullptr;
static void* MSG_HuffmanDecompress_s = nullptr;

static bool in_pc_scope()
{
    return g_scope.pc && scePthreadSelf() == g_thread;
}

static void use_tables(bool pc)
{
    if (pc == g_tables_are_pc)
        return;

    memcpy(g_tables, pc ? g_tables_pc : g_tables_stock, sizeof(g_tables));

    const uint8_t fragment = pc ? FRAGMENT_PC : FRAGMENT_STOCK;

    for (uintptr_t site : FRAGMENT_SITES)
        *(volatile uint8_t*)(g_base + site) = fragment;

    g_tables_are_pc = pc;
}

static scope_t enter(const void* client)
{
    const scope_t previous = g_scope;
    const bool pc = client && s1_host_pc_client(client);

    g_thread = scePthreadSelf();
    g_scope.client = (const uint8_t*)client;
    g_scope.pc = pc;
    use_tables(pc);

    return previous;
}

static void leave(const scope_t& previous)
{
    g_scope = previous;
    use_tables(previous.pc);
}

static void map_omnvars()
{
    g_omnvar_rows = s1_omnvars_pc_table(g_omnvar_defs, OMNVAR_ROWS, g_omnvar_counts);

    const uint8_t* const console = (const uint8_t*)(g_base + s1_addr::net::omnvarDefs);
    const int32_t* const counts = (const int32_t*)(g_base + s1_addr::net::omnvarPlayerCount);
    int console_rows = counts[OMNVAR_PLAYER_COUNT] + counts[OMNVAR_GAME_COUNT];

    if (console_rows < 0 || console_rows > OMNVAR_ROWS)
        console_rows = 0;

    for (int i = 0; i < g_omnvar_rows; ++i)
    {
        const char* const name = *(const char* const*)(g_omnvar_defs + (size_t)i * OMNVAR_SIZE);

        g_omnvar_console[i] = -1;

        for (int j = 0; name && j < console_rows; ++j)
        {
            const char* const other = *(const char* const*)(console + (size_t)j * OMNVAR_SIZE);

            if (other && !strcmp(name, other))
            {
                g_omnvar_console[i] = (int16_t)j;
                break;
            }
        }
    }

    g_omnvar_mapped = true;
}

static uint64_t SV_ExecuteClientMessage_d(uint64_t client, uint64_t msg, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_ExecuteClientMessage_s)(client, msg, a3);
    leave(previous);
    return result;
}

static uint64_t SV_SendClientGameState_d(uint64_t client, uint64_t a2, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);

    if (g_scope.pc)
    {
        map_omnvars();

        using blocks_t = uint64_t (*)();
        uint8_t* const player = (uint8_t*)client;
        *(uint64_t*)(player + CLIENT_STATS_RECEIVED) |= ((blocks_t)(g_base + s1_addr::serve::LiveStorage_GetStatsBlocksNeeded))();
        *(uint32_t*)(player + CLIENT_EXTRA_STATS_RECEIVED) |= (uint32_t)((blocks_t)(g_base + s1_addr::serve::LiveStorage_GetExtraStatsBlocksNeeded))();
    }

    const uint64_t result = ((scope_call_t)SV_SendClientGameState_s)(client, a2, a3);
    leave(previous);
    return result;
}

static uint64_t SV_DropClient_d(uint64_t client, uint64_t reason, uint64_t a3)
{
    if (client && s1_host_pc_client((const void*)client))
        printf("[serve] a PC player was dropped: %s\n", reason ? (const char*)reason : "no reason given");

    return ((scope_call_t)SV_DropClient_s)(client, reason, a3);
}

static uint64_t SV_BeginClientMessage_d(uint64_t client, uint64_t msg, uint64_t buffer)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_BeginClientMessage_s)(client, msg, buffer);
    leave(previous);
    return result;
}

static uint64_t SV_WriteSnapshotToClient_d(uint64_t client, uint64_t msg, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_WriteSnapshotToClient_s)(client, msg, a3);
    leave(previous);
    return result;
}

static uint64_t SV_EndClientMessage_d(uint64_t client, uint64_t msg, uint64_t buffer)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_EndClientMessage_s)(client, msg, buffer);
    leave(previous);
    return result;
}

static uint64_t SV_SendMessageToClient_d(uint64_t msg, uint64_t client, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_SendMessageToClient_s)(msg, client, a3);
    leave(previous);
    return result;
}

static uint32_t event_to_pc(uint32_t event)
{
    if (event < PC_EVENT_GAP_START)
        return event;

    if (event < PC_EVENT_GAP_START + PC_EVENT_GAP_SIZE || event >= CONSOLE_EVENT_COUNT)
        return EVENT_NONE;

    return event - PC_EVENT_GAP_SIZE;
}

static void entity_type_to_pc(uint8_t* state)
{
    const uint8_t type = state[ENTITY_TYPE];

    if (type >= ENTITY_TYPE_EVENTS)
        state[ENTITY_TYPE] = (uint8_t)(ENTITY_TYPE_EVENTS + event_to_pc(type - ENTITY_TYPE_EVENTS));
}

static int64_t MSG_WriteDeltaPlayerstate_d(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to)
{
    if (!in_pc_scope() || !to)
        return ((ps_write_t)MSG_WriteDeltaPlayerstate_s)(context, msg, time, from, to);

    memset(g_ps_to + PLAYERSTATE_SIZE, 0, sizeof(g_ps_to) - PLAYERSTATE_SIZE);
    memcpy(g_ps_to, to, PLAYERSTATE_SIZE);

    if (from)
    {
        memset(g_ps_from + PLAYERSTATE_SIZE, 0, sizeof(g_ps_from) - PLAYERSTATE_SIZE);
        memcpy(g_ps_from, from, PLAYERSTATE_SIZE);
    }

    return ((ps_write_t)MSG_WriteDeltaPlayerstate_s)(context, msg, time, from ? g_ps_from : nullptr, g_ps_to);
}

static int64_t MSG_WriteDeltaClient_d(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to, int64_t a6)
{
    if (!in_pc_scope())
        return ((client_write_t)MSG_WriteDeltaClient_s)(context, msg, time, from, to, a6);

    if (from)
    {
        memset(g_cs_from + CLIENTSTATE_SIZE, 0, sizeof(g_cs_from) - CLIENTSTATE_SIZE);
        memcpy(g_cs_from, from, CLIENTSTATE_SIZE);
    }

    if (to)
    {
        memset(g_cs_to + CLIENTSTATE_SIZE, 0, sizeof(g_cs_to) - CLIENTSTATE_SIZE);
        memcpy(g_cs_to, to, CLIENTSTATE_SIZE);
    }

    return ((client_write_t)MSG_WriteDeltaClient_s)(context, msg, time, from ? g_cs_from : nullptr, to ? g_cs_to : nullptr, a6);
}

static uint8_t MSG_WriteDeltaEntity_d(int64_t context, int64_t msg, int32_t time, int32_t a4, int32_t a5, const uint8_t* from, const uint8_t* to, int32_t a8)
{
    if (!in_pc_scope() || !from)
        return ((entity_write_t)MSG_WriteDeltaEntity_s)(context, msg, time, a4, a5, from, to, a8);

    memcpy(g_es_from, from, ENTITYSTATE_SIZE);
    entity_type_to_pc(g_es_from);

    if (to)
    {
        memcpy(g_es_to, to, ENTITYSTATE_SIZE);
        entity_type_to_pc(g_es_to);
    }

    return ((entity_write_t)MSG_WriteDeltaEntity_s)(context, msg, time, a4, a5, g_es_from, to ? g_es_to : nullptr, a8);
}

static int64_t MSG_WriteDeltaOmnvars_d(int64_t msg, int32_t time, uint32_t count, uint32_t bits, const uint8_t* from, const uint8_t* to, uint32_t base)
{
    if (!in_pc_scope() || !from || !to)
        return ((omnvar_write_t)MSG_WriteDeltaOmnvars_s)(msg, time, count, bits, from, to, base);

    if (!g_omnvar_mapped)
        map_omnvars();

    const bool player = base != 0;
    const uint32_t pc_base = player ? (uint32_t)g_omnvar_counts[OMNVAR_GAME_COUNT] : 0;
    const uint32_t pc_count = (uint32_t)g_omnvar_counts[player ? OMNVAR_PLAYER_COUNT : OMNVAR_GAME_COUNT];
    const uint32_t pc_bits = (uint32_t)g_omnvar_counts[player ? OMNVAR_PLAYER_BITS : OMNVAR_GAME_BITS];

    if (pc_base + pc_count > (uint32_t)g_omnvar_rows)
        return ((omnvar_write_t)MSG_WriteDeltaOmnvars_s)(msg, time, count, bits, from, to, base);

    for (uint32_t i = 0; i < pc_count; ++i)
    {
        const int32_t console = g_omnvar_console[pc_base + i];
        const int32_t local = console - (int32_t)base;
        uint8_t* const out_from = g_omnvar_from + (size_t)i * OMNVAR_VALUE_SIZE;
        uint8_t* const out_to = g_omnvar_to + (size_t)i * OMNVAR_VALUE_SIZE;

        if (console >= 0 && local >= 0 && local < (int32_t)count)
        {
            memcpy(out_from, from + (size_t)local * OMNVAR_VALUE_SIZE, OMNVAR_VALUE_SIZE);
            memcpy(out_to, to + (size_t)local * OMNVAR_VALUE_SIZE, OMNVAR_VALUE_SIZE);
        }
        else
        {
            memset(out_from, 0, OMNVAR_VALUE_SIZE);
            memset(out_to, 0, OMNVAR_VALUE_SIZE);
        }
    }

    uintptr_t* const defs = (uintptr_t*)(g_base + s1_addr::serve::snapshotOmnvarDefs);
    const uintptr_t console_defs = *defs;

    *defs = (uintptr_t)g_omnvar_defs;
    const int64_t result = ((omnvar_write_t)MSG_WriteDeltaOmnvars_s)(msg, time, pc_count, pc_bits, g_omnvar_from, g_omnvar_to, pc_base);
    *defs = console_defs;

    return result;
}

static int64_t MSG_WriteEventField_d(int64_t context, int64_t msg, const uint8_t* from, const uint8_t* to, const uint16_t* field)
{
    if (!in_pc_scope() || !from || !to || !field)
        return ((event_write_t)MSG_WriteEventField_s)(context, msg, from, to, field);

    const uint16_t offset = *field;
    uint32_t to_event = 0;
    uint32_t from_event = 0;
    uint32_t to_parm = 0;
    uint32_t from_parm = 0;

    memcpy(&to_event, to + offset, sizeof(to_event));
    memcpy(&from_event, from + offset, sizeof(from_event));
    memcpy(&to_parm, to + offset + sizeof(to_event), sizeof(to_parm));
    memcpy(&from_parm, from + offset + sizeof(from_event), sizeof(from_parm));

    const uint32_t* const parm_bits = (const uint32_t*)(g_base + s1_addr::net::eventParmBits);
    const uint32_t bits = to_event < CONSOLE_EVENT_COUNT ? parm_bits[to_event] : 0;
    const uint32_t mask = bits <= 31 ? ~(0xFFFFFFFFu << bits) : 0xFFFFFFFFu;
    const uint32_t pc_to = event_to_pc(to_event);
    const uint32_t pc_from = event_to_pc(from_event);

    const write_bit_t zero = (write_bit_t)(g_base + s1_addr::net::MSG_WriteBit0);
    const write_bit_t one = (write_bit_t)(g_base + s1_addr::net::MSG_WriteBit1);
    const write_bits_t write_bits = (write_bits_t)(g_base + s1_addr::net::MSG_WriteBits);
    const write_byte_t write_byte = (write_byte_t)(g_base + s1_addr::net::MSG_WriteByte);

    if (from_event == to_event || pc_from == pc_to)
    {
        zero(msg);

        if (bits)
            write_bits(msg, to_parm, bits);

        return 0;
    }

    one(msg);
    write_byte(msg, pc_to);

    if (!bits)
        return 0;

    if ((from_parm ^ to_parm) & mask)
    {
        one(msg);
        write_bits(msg, to_parm, bits);
    }
    else
        zero(msg);

    return 0;
}

static uint32_t MSG_ReadDeltaKey_d(int64_t msg, int32_t key, uint32_t old, int32_t bits)
{
    if (bits == USERCMD_BUTTON_BITS && (uintptr_t)__builtin_return_address(0) == g_base + s1_addr::serve::MSG_ReadDeltaUsercmdKey_buttonsReturn && in_pc_scope())
        bits = USERCMD_BUTTON_BITS_PC;

    return ((read_key_t)MSG_ReadDeltaKey_s)(msg, key, old, bits);
}

static int32_t MSG_HuffmanCompress_d(int64_t a1, const uint8_t* in, uint8_t* out, int32_t count)
{
    if (!in_pc_scope())
        return ((compress_t)MSG_HuffmanCompress_s)(a1, in, out, count);

    const huff_put_t put = (huff_put_t)(g_base + s1_addr::serve::Huff_offsetTransmit);
    const uint8_t* const table = s1_wire_pc_huffman_encode();
    int32_t bit = 0;

    for (int32_t i = 0; i < count; ++i)
        bit = put(table, in[i], out, bit);

    return count ? (bit + 7) >> 3 : 0;
}

static bool MSG_HuffmanDecompress_d(const uint8_t* in, uint8_t* out, int32_t size, int32_t capacity, int32_t* written)
{
    if (!in_pc_scope())
        return ((decompress_t)MSG_HuffmanDecompress_s)(in, out, size, capacity, written);

    *written = 0;

    if (size > capacity)
        return false;

    const int32_t bits = size * 8;

    if (bits <= 0)
        return true;

    const huff_get_t get = (huff_get_t)(g_base + s1_addr::serve::Huff_offsetReceive);
    const uint8_t* const table = s1_wire_pc_huffman_decode();
    int32_t bit = 0;
    int32_t count = 0;

    while (count < capacity)
    {
        out[count++] = get(table, in, &bit);

        if (bit >= bits)
        {
            *written = count;
            return true;
        }
    }

    return false;
}

static bool point_cell(uintptr_t cell, uintptr_t target)
{
    return patch_code(g_base + cell, &target, sizeof(target));
}

static bool point_site(uintptr_t site, uintptr_t cell)
{
    const int64_t distance = (int64_t)(g_base + cell) - (int64_t)(g_base + site + LEA_SIZE);

    if (distance < INT32_MIN || distance > INT32_MAX)
        return false;

    const int32_t displacement = (int32_t)distance;

    return patch_code(g_base + site + LEA_DISPLACEMENT, &displacement, sizeof(displacement));
}

static bool point_tables()
{
    bool all = point_cell(s1_addr::serve::codePaddingTablesBase, (uintptr_t)g_tables) &&
               point_cell(s1_addr::serve::codePaddingTablesSecond, (uintptr_t)(g_tables + SECOND_TABLE_SLOT * NETFIELD_SLOT_STRIDE));

    if (!all)
        return false;

    for (uintptr_t site : TABLE_SITES)
        all &= point_site(site, s1_addr::serve::codePaddingTablesSecond);

    all &= point_site(s1_addr::serve::MSG_WriteDeltaEntity_tables, s1_addr::serve::codePaddingTablesBase);

    for (uintptr_t site : FRAGMENT_SITES)
        all &= patch_value<uint8_t>(g_base + site, FRAGMENT_STOCK);

    return all;
}

bool s1_serve_install()
{
    g_base = (uintptr_t)get_base_address();

    memcpy(g_tables_stock, (const void*)(g_base + s1_addr::net::netFieldTables), sizeof(g_tables_stock));
    memcpy(g_tables_pc, g_tables_stock, sizeof(g_tables_pc));
    s1_netfields_pc_tables(g_tables_pc, sizeof(g_tables_pc));
    memcpy(g_tables, g_tables_stock, sizeof(g_tables));

    const bool tables = point_tables();
    const bool scopes = HOOK(SV_ExecuteClientMessage, g_base + s1_addr::serve::SV_ExecuteClientMessage) &&
                        HOOK(SV_SendClientGameState, g_base + s1_addr::serve::SV_SendClientGameState) &&
                        HOOK(SV_BeginClientMessage, g_base + s1_addr::serve::SV_BeginClientMessage) &&
                        HOOK(SV_WriteSnapshotToClient, g_base + s1_addr::serve::SV_WriteSnapshotToClient) &&
                        HOOK(SV_EndClientMessage, g_base + s1_addr::serve::SV_EndClientMessage) &&
                        HOOK(SV_SendMessageToClient, g_base + s1_addr::serve::SV_SendMessageToClient) &&
                        HOOK(SV_DropClient, g_base + s1_addr::serve::SV_DropClient);
    const bool states = HOOK(MSG_WriteDeltaPlayerstate, g_base + s1_addr::serve::MSG_WriteDeltaPlayerstate) &&
                        HOOK(MSG_WriteDeltaClient, g_base + s1_addr::serve::MSG_WriteDeltaClient) &&
                        HOOK(MSG_WriteDeltaEntity, g_base + s1_addr::serve::MSG_WriteDeltaEntity) &&
                        HOOK(MSG_WriteDeltaOmnvars, g_base + s1_addr::serve::MSG_WriteDeltaOmnvars) &&
                        HOOK(MSG_WriteEventField, g_base + s1_addr::serve::MSG_WriteEventField);
    const bool wire = HOOK(MSG_ReadDeltaKey, g_base + s1_addr::serve::MSG_ReadDeltaKey) &&
                      HOOK(MSG_HuffmanCompress, g_base + s1_addr::serve::MSG_HuffmanCompress) &&
                      HOOK(MSG_HuffmanDecompress, g_base + s1_addr::serve::MSG_HuffmanDecompress);

    if (!tables || !scopes || !states || !wire)
        printf("[serve] PC players in a hosted match: field tables %s, player scopes %s, delta writers %s, Huffman and usercmd %s\n",
               tables ? "on" : "FAILED", scopes ? "on" : "FAILED", states ? "on" : "FAILED", wire ? "on" : "FAILED");

    return tables && scopes && states && wire;
}
