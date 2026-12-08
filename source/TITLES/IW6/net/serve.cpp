#include "TITLES/IW6/includes.hpp"

static constexpr int NETFIELD_SLOTS = 28;
static constexpr size_t NETFIELD_SLOT_STRIDE = 16;
static constexpr size_t TABLES_SIZE = NETFIELD_SLOTS * NETFIELD_SLOT_STRIDE;
static constexpr int SECOND_TABLE_SLOT = 21;
static constexpr size_t HUFF_ENCODE_SIZE = 0x400;
static constexpr size_t HUFF_DECODE_SIZE = 0x3B0;
static constexpr size_t PLAYERSTATE_SIZE = 13056;
static constexpr size_t PLAYERSTATE_SCRATCH = 13184;
static constexpr int USERCMD_BUTTON_BITS = 29;
static constexpr int USERCMD_BUTTON_BITS_PC = 30;
static constexpr int32_t PC_ONLY_FIRST = 1052;
static constexpr int32_t PC_SHIFT = 89;
static constexpr int32_t NATIVE_CONFIGSTRINGS = 3435;
static constexpr int CS_INDEX_BITS = 12;
static constexpr char CONFIGSTRING_COMMAND = 'd';
static constexpr int CLIENTS_MAX = 18;
static constexpr int RELIABLE_RING = 128;
static constexpr size_t CLIENT_STRIDE = 473728;
static constexpr uint8_t FRAGMENT_STOCK = 0xDF;
static constexpr uint8_t FRAGMENT_PC = 0xDE;
static constexpr size_t TABLE_SITE_SIZE = 10;

struct table_site_t
{
    uintptr_t address;
    uint8_t   rex;
    uint8_t   opcode;
    bool      second;
};

static const table_site_t TABLE_SITES[] = {
    { iw6_addr::serve::MSG_WriteDeltaEntity_tables, 0x49, 0xBC, false },
    { iw6_addr::serve::MSG_WriteDeltaArchived_tables, 0x48, 0xB8, true },
    { iw6_addr::serve::MSG_WriteDeltaHud_tables, 0x48, 0xB9, true },
    { iw6_addr::serve::MSG_WriteDeltaObjective_tables, 0x48, 0xB9, true },
    { iw6_addr::serve::MSG_WriteDeltaPlayerstate_tables1, 0x48, 0xB8, true },
    { iw6_addr::serve::MSG_WriteDeltaPlayerstate_tables2, 0x48, 0xB8, true },
    { iw6_addr::serve::MSG_WriteDeltaAgents_tables, 0x48, 0xB8, true },
};

static const uintptr_t FRAGMENT_SEND_SITES[] = {
    iw6_addr::net::Netchan_fragmentSize1, iw6_addr::net::Netchan_fragmentSize2,
    iw6_addr::net::Netchan_fragmentSize3, iw6_addr::net::Netchan_fragmentSize4,
};

using client_t = uint64_t (*)(uint64_t a1, uint64_t a2, uint64_t a3);
using huff_put_t = int32_t (*)(const void* table, uint32_t byte, uint8_t* out, int32_t bit);
using huff_get_t = uint8_t (*)(const void* table, const uint8_t* in, int32_t* bit);
using write_bit_t = int64_t (*)(int64_t msg);
using write_bits_t = int64_t (*)(int64_t msg, int value, int bits);
using read_key_t = uint32_t (*)(int64_t msg, int32_t key, uint32_t old, int32_t bits);
using ps_write_t = int64_t (*)(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to);
using command_t = int64_t (*)(int64_t msg, char* text, int32_t sequence);

struct scope_t
{
    const uint8_t* client;
    bool           pc;
};

static uintptr_t g_base = 0;
alignas(16) static uint8_t g_tables[TABLES_SIZE];
alignas(16) static uint8_t g_tables_stock[TABLES_SIZE];
alignas(16) static uint8_t g_tables_pc[TABLES_SIZE];
alignas(16) static uint8_t g_encode_pc[HUFF_ENCODE_SIZE];
alignas(16) static uint8_t g_decode_pc[HUFF_DECODE_SIZE];
alignas(16) static uint8_t g_ps_from[PLAYERSTATE_SCRATCH];
alignas(16) static uint8_t g_ps_to[PLAYERSTATE_SCRATCH];
static scope_t g_scope = {};
static ScePthread g_thread = 0;
static bool g_tables_are_pc = false;
static bool g_ready = false;
static int32_t g_gamestate_last = -1;
static int32_t g_rewritten[CLIENTS_MAX][RELIABLE_RING];
static uint32_t g_pc_packets = 0;

static void* SV_ExecuteClientMessage_s = nullptr;
static void* SV_SendClientGameState_s = nullptr;
static void* SV_BeginClientMessage_s = nullptr;
static void* SV_WriteSnapshotToClient_s = nullptr;
static void* SV_EndClientMessage_s = nullptr;
static void* SV_SendMessageToClient_s = nullptr;
static void* SV_WriteServerCommand_s = nullptr;
static void* MSG_WriteDeltaPlayerstate_s = nullptr;
static void* MSG_ReadDeltaKey_s = nullptr;
static void* MSG_WriteOneBit_s = nullptr;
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

    for (uintptr_t site : FRAGMENT_SEND_SITES)
        *(volatile uint8_t*)(g_base + site) = fragment;

    g_tables_are_pc = pc;
}

static scope_t enter(const void* client)
{
    const scope_t previous = g_scope;
    const bool pc = client && iw6_host_pc_client(client);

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

static uint64_t SV_ExecuteClientMessage_d(uint64_t client, uint64_t msg, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((client_t)SV_ExecuteClientMessage_s)(client, msg, a3);
    leave(previous);
    return result;
}

static uint64_t SV_SendClientGameState_d(uint64_t client, uint64_t a2, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    g_gamestate_last = -1;

    if (g_scope.pc)
        printf("[serve] sending the match state to a PC player in the PC's format\n");

    const uint64_t result = ((client_t)SV_SendClientGameState_s)(client, a2, a3);
    leave(previous);
    return result;
}

static uint64_t SV_BeginClientMessage_d(uint64_t client, uint64_t msg, uint64_t buffer)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((client_t)SV_BeginClientMessage_s)(client, msg, buffer);
    leave(previous);
    return result;
}

static uint64_t SV_WriteSnapshotToClient_d(uint64_t client, uint64_t msg, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);

    if (g_scope.pc && !g_pc_packets++)
        printf("[serve] first snapshot for a PC player written with the PC's Huffman table, field tables, configstring numbers and fragment size\n");

    const uint64_t result = ((client_t)SV_WriteSnapshotToClient_s)(client, msg, a3);
    leave(previous);
    return result;
}

static uint64_t SV_EndClientMessage_d(uint64_t client, uint64_t msg, uint64_t buffer)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((client_t)SV_EndClientMessage_s)(client, msg, buffer);
    leave(previous);
    return result;
}

static uint64_t SV_SendMessageToClient_d(uint64_t msg, uint64_t client, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((client_t)SV_SendMessageToClient_s)(msg, client, a3);
    leave(previous);
    return result;
}

static int client_slot(const uint8_t* client)
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + iw6_addr::server::svs_clients);

    if (!clients || (uintptr_t)client < clients)
        return -1;

    const uintptr_t slot = ((uintptr_t)client - clients) / CLIENT_STRIDE;

    return slot < CLIENTS_MAX ? (int)slot : -1;
}

static void renumber_configstring(char* text, int32_t sequence)
{
    if (text[0] != CONFIGSTRING_COMMAND || text[1] != ' ')
        return;

    const int slot = client_slot(g_scope.client);

    if (slot < 0 || g_rewritten[slot][sequence & (RELIABLE_RING - 1)] == sequence)
        return;

    g_rewritten[slot][sequence & (RELIABLE_RING - 1)] = sequence;

    char* const number = text + 2;
    char* end = nullptr;
    const long index = strtol(number, &end, 10);

    if (end == number || index < PC_ONLY_FIRST || index >= NATIVE_CONFIGSTRINGS)
        return;

    char shifted[16];
    const int length = snprintf(shifted, sizeof(shifted), "%ld", index + PC_SHIFT);

    if (length == end - number)
        memcpy(number, shifted, (size_t)length);
}

static int64_t SV_WriteServerCommand_d(int64_t msg, char* text, int32_t sequence)
{
    if (in_pc_scope() && text)
        renumber_configstring(text, sequence);

    return ((command_t)SV_WriteServerCommand_s)(msg, text, sequence);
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

static uint32_t MSG_ReadDeltaKey_d(int64_t msg, int32_t key, uint32_t old, int32_t bits)
{
    if (bits == USERCMD_BUTTON_BITS && (uintptr_t)__builtin_return_address(0) == g_base + iw6_addr::serve::MSG_ReadDeltaUsercmdKey_buttonsReturn && in_pc_scope())
        bits = USERCMD_BUTTON_BITS_PC;

    return ((read_key_t)MSG_ReadDeltaKey_s)(msg, key, old, bits);
}

static int64_t MSG_WriteOneBit_d(int64_t msg)
{
    if ((uintptr_t)__builtin_return_address(0) != g_base + iw6_addr::serve::SV_SendClientGameState_nextReturn || !in_pc_scope())
        return ((write_bit_t)MSG_WriteOneBit_s)(msg);

    const int32_t index = g_gamestate_last + 1;
    g_gamestate_last = index;

    if (index < PC_ONLY_FIRST || index - 1 >= PC_ONLY_FIRST)
        return ((write_bit_t)MSG_WriteOneBit_s)(msg);

    ((write_bit_t)(g_base + iw6_addr::serve::MSG_WriteZeroBit))(msg);
    return ((write_bits_t)(g_base + iw6_addr::net::MSG_WriteBits))(msg, index + PC_SHIFT, CS_INDEX_BITS);
}

void iw6_serve_write_bits(uintptr_t return_address, int* value)
{
    if (return_address != g_base + iw6_addr::serve::SV_SendClientGameState_indexReturn || !in_pc_scope())
        return;

    g_gamestate_last = *value;

    if (*value >= PC_ONLY_FIRST && *value < NATIVE_CONFIGSTRINGS)
        *value += PC_SHIFT;
}

static int32_t MSG_HuffmanCompress_d(int64_t a1, const uint8_t* in, uint8_t* out, int32_t count)
{
    if (!in_pc_scope())
        return (int32_t)((uint64_t (*)(int64_t, const uint8_t*, uint8_t*, int32_t))MSG_HuffmanCompress_s)(a1, in, out, count);

    const huff_put_t put = (huff_put_t)(g_base + iw6_addr::serve::Huff_offsetTransmit);
    int32_t bit = 0;

    for (int32_t i = 0; i < count; ++i)
        bit = put(g_encode_pc, in[i], out, bit);

    return count ? (bit + 7) >> 3 : 0;
}

static int32_t MSG_HuffmanDecompress_d(const uint8_t* in, int32_t size, uint8_t* out, int32_t capacity)
{
    if (!in_pc_scope())
        return (int32_t)((uint64_t (*)(const uint8_t*, int32_t, uint8_t*, int32_t))MSG_HuffmanDecompress_s)(in, size, out, capacity);

    const huff_get_t get = (huff_get_t)(g_base + iw6_addr::serve::Huff_offsetReceive);
    const int32_t bits = size * 8;
    int32_t bit = 0;
    int32_t written = 0;

    if (bits <= 0)
        return 0;

    while (written < capacity)
    {
        out[written++] = get(g_decode_pc, in, &bit);

        if (bit >= bits)
            return written;
    }

    return -1;
}

static bool point_sites()
{
    bool all = true;

    for (const table_site_t& site : TABLE_SITES)
    {
        const uintptr_t target = (uintptr_t)g_tables + (site.second ? SECOND_TABLE_SLOT * NETFIELD_SLOT_STRIDE : 0);
        uint8_t code[TABLE_SITE_SIZE];

        code[0] = site.rex;
        code[1] = site.opcode;
        memcpy(code + 2, &target, sizeof(target));
        all &= patch_code(g_base + site.address, code, sizeof(code));
    }

    for (uintptr_t site : FRAGMENT_SEND_SITES)
        all &= patch_value<uint8_t>(g_base + site, FRAGMENT_STOCK);

    return all;
}

bool iw6_serve_install()
{
    g_base = (uintptr_t)get_base_address();

    iw6_protocol_pc_copies(g_tables_stock, g_tables_pc, TABLES_SIZE, g_encode_pc, HUFF_ENCODE_SIZE, g_decode_pc, HUFF_DECODE_SIZE);
    memcpy(g_tables, g_tables_stock, sizeof(g_tables));
    memset(g_rewritten, 0xFF, sizeof(g_rewritten));

    const bool sites = point_sites();
    const bool scopes = HOOK(SV_ExecuteClientMessage, g_base + iw6_addr::serve::SV_ExecuteClientMessage) &&
                        HOOK(SV_SendClientGameState, g_base + iw6_addr::serve::SV_SendClientGameState) &&
                        HOOK(SV_BeginClientMessage, g_base + iw6_addr::serve::SV_BeginClientMessage) &&
                        HOOK(SV_WriteSnapshotToClient, g_base + iw6_addr::serve::SV_WriteSnapshotToClient) &&
                        HOOK(SV_EndClientMessage, g_base + iw6_addr::serve::SV_EndClientMessage) &&
                        HOOK(SV_SendMessageToClient, g_base + iw6_addr::serve::SV_SendMessageToClient);
    const bool wire = HOOK(SV_WriteServerCommand, g_base + iw6_addr::serve::SV_WriteServerCommand) &&
                      HOOK(MSG_WriteDeltaPlayerstate, g_base + iw6_addr::serve::MSG_WriteDeltaPlayerstate) &&
                      HOOK(MSG_ReadDeltaKey, g_base + iw6_addr::serve::MSG_ReadDeltaKey) &&
                      HOOK(MSG_WriteOneBit, g_base + iw6_addr::serve::MSG_WriteOneBit) &&
                      HOOK(MSG_HuffmanCompress, g_base + iw6_addr::serve::MSG_HuffmanCompress) &&
                      HOOK(MSG_HuffmanDecompress, g_base + iw6_addr::serve::MSG_HuffmanDecompress);

    g_ready = sites && scopes && wire;

    printf("[serve] PC players in a hosted match get the PC wire (server field tables %s, per-player scopes %s, Huffman, usercmd buttons, configstring numbers and playerState %s)\n",
           sites ? "on" : "FAILED", scopes ? "on" : "FAILED", wire ? "on" : "FAILED");

    return g_ready;
}
