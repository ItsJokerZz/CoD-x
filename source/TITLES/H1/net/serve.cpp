#include "TITLES/H1/includes.hpp"

static constexpr size_t LEA_SIZE = 7;
static constexpr size_t LEA_DISPLACEMENT = 3;
static constexpr size_t NEAR_MAP_SIZE = 0x4000;
static constexpr size_t PLAYER_FIELD_COUNT = sizeof(h1_pc_player_fields) / sizeof(h1_pc_player_fields[0]);
static constexpr size_t PLAYER_TABLE_SIZE = (PLAYER_FIELD_COUNT + 1) * sizeof(h1_netfield_t);
static constexpr size_t ENTITY_TYPES = 21;
static constexpr size_t ENTITY_ENTRY_SIZE = 16;
static constexpr size_t ENTITY_TABLES_SIZE = ENTITY_TYPES * ENTITY_ENTRY_SIZE;
static constexpr size_t NEAR_PLAYER = 0;
static constexpr size_t NEAR_CLIENT = 0x800;
static constexpr size_t NEAR_ENTITY = 0xC00;
static constexpr size_t NEAR_HUFFMAN = 0x1000;
static constexpr uint32_t PLAYER_COUNT_PC = PLAYER_FIELD_COUNT;
static constexpr uint32_t PLAYER_LIMIT_PC = PLAYER_FIELD_COUNT + 1;
static constexpr uint32_t CLIENT_COUNT_PC = 92;
static constexpr uint32_t BUTTON_BITS_PC = 29;
static constexpr uint32_t BUTTON_MASK_PC = 0x1F;
static constexpr uint32_t FRAGMENT_PC = 0xDE;
static constexpr size_t PLAYERSTATE_SCRATCH = H1_PLAYER_STATE_SIZE + 64;
static constexpr size_t CLIENT_STATS_RECEIVED = 640376;
static constexpr uint32_t STATS_ALL = 0xFFFFFFFFu;
static constexpr int HUFFMAN_SYMBOLS = 256;
static constexpr int HUFFMAN_LONG = 0x200;
static constexpr uint8_t HUFFMAN_SHORT_MAX = 8;
static constexpr int SITES_MAX = 24;

static_assert(PLAYER_TABLE_SIZE <= NEAR_CLIENT - NEAR_PLAYER, "player table room");
static_assert(sizeof(h1_pc_client_fields) <= NEAR_ENTITY - NEAR_CLIENT, "client table room");
static_assert(ENTITY_TABLES_SIZE <= NEAR_HUFFMAN - NEAR_ENTITY, "entity tables room");
static_assert(NEAR_HUFFMAN + sizeof(h1_pc_huffman_encode) <= NEAR_MAP_SIZE, "huffman room");

struct entity_table_t
{
    uintptr_t            address;
    const h1_netfield_t* pc;
};

static const entity_table_t ENTITY_TABLES[] = {
    { h1_addr::net::entityStateFields[0], h1_pc_entity_fields_1 },
    { h1_addr::net::entityStateFields[1], h1_pc_entity_fields_2 },
    { h1_addr::net::entityStateFields[2], h1_pc_entity_fields_9 },
    { h1_addr::net::entityStateFields[3], h1_pc_entity_fields_18 },
};

struct site_t
{
    uintptr_t address;
    uint32_t  stock;
    uint32_t  pc;
    size_t    size;
};

using scope_call_t = uint64_t (*)(uint64_t a1, uint64_t a2, uint64_t a3);
using packet_event_t = int64_t (*)(h1_msg_t* msg, h1_netadr_t from);
using ps_write_t = int64_t (*)(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to);
using decompress_t = bool (*)(const uint8_t* in, uint8_t* out, int32_t size, int32_t capacity, int32_t* written);

struct scope_t
{
    const uint8_t* client;
    bool           pc;
};

static uintptr_t g_base = 0;
static uint8_t* g_near = nullptr;
static site_t g_sites[SITES_MAX];
static int g_site_count = 0;
alignas(16) static uint8_t g_ps_from[PLAYERSTATE_SCRATCH];
alignas(16) static uint8_t g_ps_to[PLAYERSTATE_SCRATCH];
static scope_t g_scope = {};
static ScePthread g_thread = 0;
static bool g_tables_are_pc = false;

static void* SV_PacketEvent_s = nullptr;
static void* SV_SendClientGameState_s = nullptr;
static void* SV_WriteSnapshotToClient_s = nullptr;
static void* SV_SendMessageToClient_s = nullptr;
static void* SV_TransmitNextFragment_s = nullptr;
static void* SV_DropClient_s = nullptr;
static void* MSG_WriteDeltaPlayerstate_s = nullptr;
static void* MSG_HuffmanDecompress_s = nullptr;

static bool in_pc_scope()
{
    return g_scope.pc && scePthreadSelf() == g_thread;
}

static void write_site(const site_t& site, uint32_t value)
{
    if (site.size == sizeof(uint8_t))
        *(volatile uint8_t*)(g_base + site.address) = (uint8_t)value;
    else
        memcpy((void*)(g_base + site.address), &value, sizeof(value));
}

static void use_tables(bool pc)
{
    if (pc == g_tables_are_pc)
        return;

    for (int i = 0; i < g_site_count; ++i)
        write_site(g_sites[i], pc ? g_sites[i].pc : g_sites[i].stock);

    g_tables_are_pc = pc;
}

static scope_t enter(const void* client, bool pc)
{
    const scope_t previous = g_scope;

    g_thread = scePthreadSelf();
    g_scope.client = (const uint8_t*)client;
    g_scope.pc = pc;
    use_tables(pc);

    return previous;
}

static scope_t enter(const void* client)
{
    return enter(client, client && h1_host_pc_client(client));
}

static void leave(const scope_t& previous)
{
    g_scope = previous;
    use_tables(previous.pc);
}

static int64_t SV_PacketEvent_d(h1_msg_t* msg, h1_netadr_t from)
{
    const scope_t previous = enter(nullptr, h1_host_pc_address(&from));
    const int64_t result = ((packet_event_t)SV_PacketEvent_s)(msg, from);
    leave(previous);
    return result;
}

static uint64_t SV_SendClientGameState_d(uint64_t client, uint64_t a2, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);

    if (g_scope.pc)
        *(uint32_t*)((uint8_t*)client + CLIENT_STATS_RECEIVED) |= STATS_ALL;

    const uint64_t result = ((scope_call_t)SV_SendClientGameState_s)(client, a2, a3);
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

static uint64_t SV_SendMessageToClient_d(uint64_t msg, uint64_t client, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_SendMessageToClient_s)(msg, client, a3);
    leave(previous);
    return result;
}

static uint64_t SV_TransmitNextFragment_d(uint64_t client, uint64_t a2, uint64_t a3)
{
    const scope_t previous = enter((const void*)client);
    const uint64_t result = ((scope_call_t)SV_TransmitNextFragment_s)(client, a2, a3);
    leave(previous);
    return result;
}

static uint64_t SV_DropClient_d(uint64_t client, uint64_t reason, uint64_t a3)
{
    if (client && h1_host_pc_client((const void*)client))
        printf("[serve] a PC player was dropped: %s\n", reason ? (const char*)reason : "no reason given");

    return ((scope_call_t)SV_DropClient_s)(client, reason, a3);
}

static int64_t MSG_WriteDeltaPlayerstate_d(int64_t context, int64_t msg, int32_t time, const uint8_t* from, const uint8_t* to)
{
    if (!in_pc_scope() || !to)
        return ((ps_write_t)MSG_WriteDeltaPlayerstate_s)(context, msg, time, from, to);

    memset(g_ps_to + H1_PLAYER_STATE_SIZE, 0, sizeof(g_ps_to) - H1_PLAYER_STATE_SIZE);
    memcpy(g_ps_to, to, H1_PLAYER_STATE_SIZE);

    if (from)
    {
        memset(g_ps_from + H1_PLAYER_STATE_SIZE, 0, sizeof(g_ps_from) - H1_PLAYER_STATE_SIZE);
        memcpy(g_ps_from, from, H1_PLAYER_STATE_SIZE);
    }

    return ((ps_write_t)MSG_WriteDeltaPlayerstate_s)(context, msg, time, from ? g_ps_from : nullptr, g_ps_to);
}

static bool MSG_HuffmanDecompress_d(const uint8_t* in, uint8_t* out, int32_t size, int32_t capacity, int32_t* written)
{
    if (!in_pc_scope())
        return ((decompress_t)MSG_HuffmanDecompress_s)(in, out, size, capacity, written);

    if (size > capacity)
        return false;

    const int32_t bits = size * 8;

    if (bits <= 0)
    {
        *written = 0;
        return true;
    }

    const uint8_t* const table = h1_pc_huffman_decode;
    int32_t bit = 0;
    int32_t count = 0;

    while (count < capacity)
    {
        const int32_t at = bit >> 3;
        const int32_t shift = bit & 7;
        uint32_t index = (uint32_t)(in[at] >> shift);
        uint8_t length = table[index];
        const int32_t left = 8 - shift;

        if (length > left)
        {
            index = (uint8_t)(index | (uint32_t)(in[at + 1] << left));
            length = table[index];
        }

        uint8_t symbol = table[HUFFMAN_SYMBOLS + index];

        if (length > HUFFMAN_SHORT_MAX)
        {
            bit += 8;

            uint32_t node = symbol | HUFFMAN_LONG;
            uint32_t step = 0;

            do
            {
                const uint32_t branch = (in[bit >> 3] >> (bit & 7)) & 1;
                ++bit;
                step = branch + node;
                node = step + table[step];
            } while (table[step] != 0);

            symbol = table[step + HUFFMAN_SYMBOLS];
        }
        else
            bit += length;

        out[count++] = symbol;

        if (bit >= bits)
        {
            *written = count;
            return true;
        }
    }

    return false;
}

static bool add_site(uintptr_t address, size_t size, uint32_t pc)
{
    if (g_site_count >= SITES_MAX)
        return false;

    uint32_t stock = 0;
    memcpy(&stock, (const void*)(g_base + address), size);

    if (!patch_code(g_base + address, &stock, size))
        return false;

    g_sites[g_site_count++] = { address, stock, pc, size };
    return true;
}

static bool add_lea(uintptr_t site, const void* target)
{
    const int64_t distance = (int64_t)(uintptr_t)target - (int64_t)(g_base + site + LEA_SIZE);

    if (distance < INT32_MIN || distance > INT32_MAX)
        return false;

    return add_site(site + LEA_DISPLACEMENT, sizeof(int32_t), (uint32_t)(int32_t)distance);
}

static void build_tables()
{
    memset(g_near, 0, NEAR_MAP_SIZE);
    memcpy(g_near + NEAR_PLAYER, h1_pc_player_fields, sizeof(h1_pc_player_fields));
    memcpy(g_near + NEAR_CLIENT, h1_pc_client_fields, sizeof(h1_pc_client_fields));
    memcpy(g_near + NEAR_ENTITY, (const void*)(g_base + h1_addr::net::entityTypeFields), ENTITY_TABLES_SIZE);
    memcpy(g_near + NEAR_HUFFMAN, h1_pc_huffman_encode, sizeof(h1_pc_huffman_encode));

    for (size_t type = 0; type < ENTITY_TYPES; ++type)
    {
        uintptr_t* const entry = (uintptr_t*)(g_near + NEAR_ENTITY + type * ENTITY_ENTRY_SIZE);

        for (const entity_table_t& table : ENTITY_TABLES)
        {
            if (*entry == g_base + table.address)
            {
                *entry = (uintptr_t)table.pc;
                break;
            }
        }
    }
}

static bool point_tables()
{
    bool all = true;

    for (uintptr_t site : h1_addr::serve::MSG_WriteDeltaPlayerstate_tables)
        all &= add_lea(site, g_near + NEAR_PLAYER);

    all &= add_site(h1_addr::serve::MSG_WriteDeltaPlayerstate_fieldCount, sizeof(uint32_t), PLAYER_COUNT_PC);
    all &= add_site(h1_addr::serve::MSG_WriteDeltaPlayerstate_fieldLimit, sizeof(uint32_t), PLAYER_LIMIT_PC);
    all &= add_lea(h1_addr::serve::MSG_WriteDeltaClient_table, g_near + NEAR_CLIENT);
    all &= add_site(h1_addr::serve::MSG_WriteDeltaClient_fieldCount, sizeof(uint8_t), CLIENT_COUNT_PC);
    all &= add_lea(h1_addr::serve::MSG_WriteDeltaEntity_tables, g_near + NEAR_ENTITY);
    all &= add_lea(h1_addr::serve::SV_SendMessageToClient_huffman, g_near + NEAR_HUFFMAN);
    all &= add_site(h1_addr::serve::SV_ExecuteClientMessage_buttonBits, sizeof(uint8_t), BUTTON_BITS_PC);
    all &= add_site(h1_addr::serve::SV_ExecuteClientMessage_buttonMask, sizeof(uint8_t), BUTTON_MASK_PC);

    for (uintptr_t site : h1_addr::net::Netchan_fragmentSizes)
        all &= add_site(site, sizeof(uint8_t), FRAGMENT_PC);

    return all;
}

bool h1_serve_install()
{
    g_base = (uintptr_t)get_base_address();
    g_near = (uint8_t*)map_near(g_base + h1_addr::serve::MSG_WriteDeltaPlayerstate, NEAR_MAP_SIZE, PROT_READ | PROT_WRITE);

    bool tables = false;

    if (g_near)
    {
        build_tables();
        tables = point_tables();

        if (!tables)
        {
            for (int i = 0; i < g_site_count; ++i)
                patch_code(g_base + g_sites[i].address, &g_sites[i].stock, g_sites[i].size);

            g_site_count = 0;
        }
    }

    const bool scopes = tables &&
                        HOOK(SV_PacketEvent, g_base + h1_addr::serve::SV_PacketEvent) &&
                        HOOK(SV_SendClientGameState, g_base + h1_addr::serve::SV_SendClientGameState) &&
                        HOOK(SV_WriteSnapshotToClient, g_base + h1_addr::serve::SV_WriteSnapshotToClient) &&
                        HOOK(SV_SendMessageToClient, g_base + h1_addr::serve::SV_SendMessageToClient) &&
                        HOOK(SV_TransmitNextFragment, g_base + h1_addr::serve::SV_TransmitNextFragment) &&
                        HOOK(SV_DropClient, g_base + h1_addr::serve::SV_DropClient);
    const bool states = scopes && HOOK(MSG_WriteDeltaPlayerstate, g_base + h1_addr::serve::MSG_WriteDeltaPlayerstate);
    const bool wire = scopes && HOOK(MSG_HuffmanDecompress, g_base + h1_addr::serve::MSG_HuffmanDecompress);

    if (!tables || !scopes || !states || !wire)
        printf("[serve] PC players in a hosted match: field tables %s, player scopes %s, delta writers %s, Huffman and usercmd %s\n",
               tables ? "on" : "FAILED", scopes ? "on" : "FAILED", states ? "on" : "FAILED", wire ? "on" : "FAILED");

    return tables && scopes && states && wire;
}
