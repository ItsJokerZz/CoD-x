#include "TITLES/IW6/includes.hpp"

static constexpr size_t PATCH_BYTES = 16;
static constexpr int PATCHES_MAX = 96;
static constexpr int NETFIELD_SLOTS = 28;
static constexpr size_t NETFIELD_SLOT_STRIDE = 16;
static constexpr size_t NETFIELD_ROW = 12;
static constexpr size_t NETFIELD_SLOT_PATCH = 12;
static constexpr size_t NETFIELD_POOL = 48 * 1024;
static constexpr size_t PLAYERSTATE_SIZE = 13056;
static constexpr int USERCMD_BUTTON_BITS = 29;
static constexpr int USERCMD_BUTTON_BITS_PC = 30;
static constexpr size_t CLC_RELIABLE_SEQ = 304;
static constexpr size_t CLC_RELIABLE_ACK = 308;
static constexpr size_t CLC_RELIABLE_CMDS = 312;
static constexpr size_t CLC_RELIABLE_CMD_SIZE = 1024;
static constexpr int32_t CLC_RELIABLE_CMD_MASK = 127;
static constexpr int RETIRE_AFTER_SENDS = 3;
static constexpr char SYNC_COMPLETE[] = "syncComplete";
static constexpr size_t CLIENT_ACTIVE_STRIDE = 57728;
static constexpr size_t CLIENT_ACTIVE_SERVERID = 13728;
static constexpr size_t CLIENT_ACTIVE_ACTIVATE = 13724;
static constexpr int32_t MAX_AGENTS = 24;
static constexpr uint32_t HOST_HANDLES = 2054;
static constexpr size_t NETADR_SESSION = 16;
static const char* const PURE_COMMANDS[] = { "ffcs", "cp" };
static constexpr int WEAPON_SLOTS = 160;
static constexpr int32_t CONNECTION_ACTIVE = 10;
static constexpr size_t GAMESTATE_OFFSETS = 132950;
static constexpr size_t GAMESTATE_DATA = 545540;
static constexpr uint32_t NATIVE_CONFIGSTRINGS = 3435;
static constexpr uint32_t PC_CONFIGSTRINGS = 3524;
static constexpr uint32_t PC_ONLY_FIRST = 1052;
static constexpr uint32_t PC_ONLY_END = 1141;
static constexpr uint32_t PC_SHIFT = PC_ONLY_END - PC_ONLY_FIRST;
static constexpr size_t GAMESTATE_USED = 611076;
static constexpr int32_t GAMESTATE_DATA_SIZE = 0x10000;
static constexpr int CS_INDEX_BITS = 12;
static constexpr size_t CMD_ARGC = 17;
static constexpr size_t CMD_ARGV = 26;
static constexpr int CS_NUMBER_SIZE = 16;
static constexpr char CAMERA_DVAR[] = "camera_thirdPerson";
static constexpr char VIEW_DVAR[] = "cg_thirdPerson";
static constexpr char VIEW_DESCRIPTION[] = "Use third person view";
static constexpr int VIEW_FLIPS_LOGGED = 4;
static constexpr char GAMETYPE_DVAR[] = "ui_gametype";
static constexpr char GAMETYPES_TABLE[] = "mp/gameTypesTable.csv";
static constexpr int GAMETYPES_REF_COLUMN = 0;
static constexpr int GAMETYPES_IMAGE_COLUMN = 3;
static constexpr size_t GAMETYPE_NAME_SIZE = 64;
static constexpr int ANIMCLASS_MISSES_LOGGED = 4;
static constexpr int NET_DVAR_REPORT_PACKETS = 600;
static constexpr uint32_t NCS_LAST_CONFIGSTRING = 0xD6A;
static constexpr uint8_t NCS_GROUP_CODINFO = 22;
static constexpr int CS_REPLACED_LOGGED = 60;
static constexpr uint32_t NET_DVARS_MAX = 256;
static constexpr size_t NET_DVAR_TEXT = 96;
static constexpr uint8_t NET_DVARS_CSV_ONLY[5] = { 0x0F, 0x1F, 0x44, 0x00, 0x00 };
static constexpr size_t ANIMCLASS_NONE_SIZE = 64;

static constexpr uint8_t FRAGMENT_SIZE_PC[] = { 0xDE };
static constexpr uint8_t MAXPACKETS_PC[] = { 0x7D };
static constexpr uint8_t SHORT_JMP[] = { 0xEB };

struct huffman_swap_t
{
    uint32_t a;
    uint32_t b;
};

static constexpr huffman_swap_t HUFFMAN_SYMBOLS[] = { { 0x23, 0xA2 }, { 0x4F, 0xA4 } };
static constexpr huffman_swap_t HUFFMAN_DECODE[] = { { 0x30A, 0x389 }, { 0x329, 0x376 } };

static const uintptr_t FRAGMENT_SITES[] = {
    iw6_addr::net::Netchan_fragmentSize1, iw6_addr::net::Netchan_fragmentSize2, iw6_addr::net::Netchan_fragmentSize3,
    iw6_addr::net::Netchan_fragmentSize4, iw6_addr::net::Netchan_fragmentSize5, iw6_addr::net::Netchan_fragmentSize6,
};

struct patch_t
{
    uintptr_t address;
    size_t    size;
    uint8_t   pc[PATCH_BYTES];
    uint8_t   stock[PATCH_BYTES];
};

using sync_pending_t = int64_t (*)(int64_t client);
using ncs_mismatch_t = int64_t (*)(int64_t index, const char* value, const char* who);
using ps_delta_t = int64_t (*)(int64_t client, int64_t msg, uint32_t time, uint8_t* from, uint8_t* to, int64_t stats);
using write_bits_t = int64_t (*)(int64_t msg, int value, int bits);
using parse_message_t = int64_t (*)(int client, int64_t msg);
using free_handle_t = int64_t (*)(uint8_t* adr);
using check_activation_t = uint64_t (*)(int client);
using parse_configstrings_t = int64_t (*)(int64_t client, int64_t msg);
using configstring_modified_t = int64_t (*)(int client);
using read_short_t = int32_t (*)(int64_t msg);
using read_bits_t = uint32_t (*)(int64_t msg, int bits);
using read_string_t = const char* (*)(int64_t msg);
using is_constant_t = bool (*)(uint32_t index);
using ncs_string_t = const char* (*)(uint32_t index);
using register_bool_t = uintptr_t (*)(const char* name, bool value, uint32_t flags, const char* description);
using db_finished_t = bool (*)();
using get_animclass_t = uintptr_t (*)(uint32_t index);
using use_bots_zone_t = uint64_t (*)();
using playlist_image_t = const char* (*)(int64_t controller, int playlist);
using table_asset_t = uintptr_t (*)(const char* name, uintptr_t* out);
using table_lookup_t = const char* (*)(uintptr_t table, int64_t column, const char* value, int result_column);
using dvar_visit_t = void (*)(uintptr_t dvar, int64_t context);
using dvar_for_each_t = void (*)(dvar_visit_t visit, int64_t context);

static uintptr_t g_base = 0;
static patch_t g_patches[PATCHES_MAX];
static int g_patch_count = 0;
static bool g_built = false;
static volatile bool g_pc = false;

static uint8_t g_netfield_pool[NETFIELD_POOL];
static size_t g_netfield_used = 0;

static uint8_t g_ps_from[PLAYERSTATE_SIZE + 64 + 64];
static uint8_t g_ps_to[PLAYERSTATE_SIZE + 64 + 64];

static void* CL_SyncDataPending_s = nullptr;
static void* NCS_Mismatch_s = nullptr;
static void* NCS_IsNetworked_s = nullptr;
static void* MSG_ReadDeltaPlayerstate_s = nullptr;
static void* MSG_WriteBits_s = nullptr;
static void* CL_ParseServerMessage_s = nullptr;
static void* NET_FreeHostHandle_s = nullptr;
static void* CL_CheckActivation_s = nullptr;
static void* CL_ParseConfigStrings_s = nullptr;
static void* CL_ConfigstringModified_s = nullptr;
static uintptr_t g_camera_dvar = 0;
static uintptr_t g_view_dvar = 0;
static int g_view_flips = 0;
static void* NCS_GetAnimClass_s = nullptr;
static void* Com_UseBotsZone_s = nullptr;
static void* Playlist_GetImageName_s = nullptr;
static bool g_bots_zone_logged = false;
alignas(16) static uint8_t g_animclass_none[ANIMCLASS_NONE_SIZE] = {};
static int g_animclass_misses = 0;
static int g_net_dvar_packets = 0;
static bool g_cs_server[NATIVE_CONFIGSTRINGS] = {};
static uint64_t g_activation_held = 0;

static uint32_t g_pure_for = 0;
static int32_t g_pure_last = -1;
static int32_t g_sent_sequence[RETIRE_AFTER_SENDS] = {};
static int g_sends = 0;
static bool g_pure_sent = false;

static bool add(uintptr_t address, const void* pc, size_t size)
{
    if (g_patch_count >= PATCHES_MAX || size > PATCH_BYTES)
        return false;

    patch_t& patch = g_patches[g_patch_count++];

    patch.address = g_base + address;
    patch.size = size;
    memcpy(patch.pc, pc, size);
    memcpy(patch.stock, (const void*)patch.address, size);

    return true;
}

static bool add_u32(uintptr_t address, uint32_t value)
{
    return add(address, &value, sizeof(value));
}

static void add_huffman()
{
    const uint32_t* encode = (const uint32_t*)(g_base + iw6_addr::net::msgHuff_encode);
    const uint8_t* decode = (const uint8_t*)(g_base + iw6_addr::net::msgHuff_decode);

    for (const huffman_swap_t& swap : HUFFMAN_SYMBOLS)
    {
        add_u32(iw6_addr::net::msgHuff_encode + swap.a * sizeof(uint32_t), encode[swap.b]);
        add_u32(iw6_addr::net::msgHuff_encode + swap.b * sizeof(uint32_t), encode[swap.a]);
    }

    for (const huffman_swap_t& swap : HUFFMAN_DECODE)
    {
        add(iw6_addr::net::msgHuff_decode + swap.a, &decode[swap.b], 1);
        add(iw6_addr::net::msgHuff_decode + swap.b, &decode[swap.a], 1);
    }
}

static const uint8_t* padded(const uint8_t* rows, int count, const uint8_t** seen_from, const uint8_t** seen_to, int* seen)
{
    for (int i = 0; i < *seen; ++i)
        if (seen_from[i] == rows)
            return seen_to[i];

    uint32_t span = 1;

    while (span < (uint32_t)count + 1)
        span <<= 1;

    if (span <= (uint32_t)count || g_netfield_used + span * NETFIELD_ROW > sizeof(g_netfield_pool))
        return rows;

    uint8_t* const copy = g_netfield_pool + g_netfield_used;

    g_netfield_used += span * NETFIELD_ROW;
    memcpy(copy, rows, (size_t)count * NETFIELD_ROW);

    for (uint32_t row = (uint32_t)count; row < span; ++row)
        memcpy(copy + row * NETFIELD_ROW, rows, NETFIELD_ROW);

    seen_from[*seen] = rows;
    seen_to[*seen] = copy;
    ++*seen;

    return copy;
}

static int add_netfields()
{
    const uint8_t* seen_from[NETFIELD_SLOTS];
    const uint8_t* seen_to[NETFIELD_SLOTS];
    int seen = 0;
    int replaced = 0;

    for (int slot = 0; slot < NETFIELD_SLOTS; ++slot)
    {
        const uintptr_t at = g_base + iw6_addr::net::netFieldTables + (uintptr_t)slot * NETFIELD_SLOT_STRIDE;
        const uint8_t* rows = *(const uint8_t* const*)at;
        int32_t count = *(const int32_t*)(at + sizeof(uintptr_t));

        for (int i = 0; i < IW6_PC_NETFIELD_COUNT; ++i)
        {
            if (IW6_PC_NETFIELDS[i].slot == slot)
            {
                rows = IW6_PC_NETFIELDS[i].rows;
                count = IW6_PC_NETFIELDS[i].count;
                ++replaced;
            }
        }

        if (!rows || count <= 0)
            continue;

        uint8_t value[NETFIELD_SLOT_PATCH];
        const uint8_t* const table = padded(rows, count, seen_from, seen_to, &seen);

        memcpy(value, &table, sizeof(table));
        memcpy(value + sizeof(table), &count, sizeof(count));
        add(iw6_addr::net::netFieldTables + (uintptr_t)slot * NETFIELD_SLOT_STRIDE, value, sizeof(value));
    }

    return replaced;
}

static void build()
{
    for (uintptr_t site : FRAGMENT_SITES)
        add(site, FRAGMENT_SIZE_PC, sizeof(FRAGMENT_SIZE_PC));

    add(iw6_addr::net::CL_ParseServerMessage_ackGate, SHORT_JMP, sizeof(SHORT_JMP));
    add(iw6_addr::net::cl_maxpackets_default, MAXPACKETS_PC, sizeof(MAXPACKETS_PC));
    add(iw6_addr::net::cl_maxpackets_max, MAXPACKETS_PC, sizeof(MAXPACKETS_PC));
    add(iw6_addr::net::CL_ParseGamestate_checksumJz, SHORT_JMP, sizeof(SHORT_JMP));
    add(iw6_addr::net::CL_ParseGamestate_boundJb, SHORT_JMP, sizeof(SHORT_JMP));
    add(iw6_addr::net::CL_ConfigstringModified_boundJb, SHORT_JMP, sizeof(SHORT_JMP));

    add_huffman();

    const int tables = add_netfields();

    printf("[protocol] PC wire ready: %d patches (Huffman 0x23/0xA2 0x4F/0xA4, %d netfield tables from the PC, %u of %u netfield bytes padded, configstrings kept in this console's numbering, fragment 1246, cl_maxpackets 125)\n",
           g_patch_count, tables, (unsigned)g_netfield_used, (unsigned)sizeof(g_netfield_pool));

    g_built = true;
}

static void overlay(uintptr_t base, uint8_t* out, size_t size, bool pc)
{
    for (int i = 0; i < g_patch_count; ++i)
    {
        const patch_t& patch = g_patches[i];

        if (patch.address >= base && patch.address + patch.size <= base + size)
            memcpy(out + (patch.address - base), pc ? patch.pc : patch.stock, patch.size);
    }
}

void iw6_protocol_pc_copies(uint8_t* tables_stock, uint8_t* tables_pc, size_t tables_size, uint8_t* encode_pc, size_t encode_size, uint8_t* decode_pc, size_t decode_size)
{
    if (!g_built)
        build();

    const uintptr_t tables = g_base + iw6_addr::net::netFieldTables;
    const uintptr_t encode = g_base + iw6_addr::net::msgHuff_encode;
    const uintptr_t decode = g_base + iw6_addr::net::msgHuff_decode;

    memcpy(tables_stock, (const void*)tables, tables_size);
    overlay(tables, tables_stock, tables_size, false);
    memcpy(tables_pc, tables_stock, tables_size);
    overlay(tables, tables_pc, tables_size, true);

    memcpy(encode_pc, (const void*)encode, encode_size);
    overlay(encode, encode_pc, encode_size, false);
    overlay(encode, encode_pc, encode_size, true);

    memcpy(decode_pc, (const void*)decode, decode_size);
    overlay(decode, decode_pc, decode_size, false);
    overlay(decode, decode_pc, decode_size, true);
}

void iw6_protocol_pc(bool on)
{
    if (on == g_pc)
        return;

    if (!g_built)
        build();

    int written = 0;

    for (int i = 0; i < g_patch_count; ++i)
    {
        const patch_t& patch = g_patches[i];

        if (patch_code(patch.address, on ? patch.pc : patch.stock, patch.size))
            ++written;
    }

    g_pc = on;
    g_pure_for = 0;
    g_pure_last = -1;
    g_sends = 0;
    g_pure_sent = false;
    g_activation_held = 0;
    g_view_flips = 0;
    g_animclass_misses = 0;
    g_net_dvar_packets = 0;
    memset(g_cs_server, 0, sizeof(g_cs_server));
    g_bots_zone_logged = false;

    printf("[protocol] %s: %d of %d patches written\n", on ? "PC server wire on" : "stock console wire back", written, g_patch_count);
}

bool iw6_protocol_pc_on()
{
    return g_pc;
}

void iw6_protocol_retire_sync()
{
    if (!g_pc)
        return;

    const uintptr_t connection = *(const uintptr_t*)(g_base + iw6_addr::net::clientConnection);

    if (!connection)
        return;

    if (g_sends < RETIRE_AFTER_SENDS)
        return;

    volatile int32_t* const acknowledged = (volatile int32_t*)(connection + CLC_RELIABLE_ACK);
    const int32_t queued = *(const volatile int32_t*)(connection + CLC_RELIABLE_SEQ);
    const int32_t sequence = queued < g_sent_sequence[0] ? queued : g_sent_sequence[0];
    const int32_t from = *acknowledged;
    int32_t at = from;

    while (at < sequence)
    {
        const char* const command = (const char*)(connection + CLC_RELIABLE_CMDS + (uintptr_t)((at + 1) & CLC_RELIABLE_CMD_MASK) * CLC_RELIABLE_CMD_SIZE);

        const bool pure = g_pure_sent && (!strncmp(command, "ffcs ", 5) || !strncmp(command, "cp ", 3));

        if (strncmp(command, SYNC_COMPLETE, sizeof(SYNC_COMPLETE) - 1) && !pure)
            break;

        ++at;
    }

    if (at != from)
        *acknowledged = at;
}

void iw6_protocol_note_send()
{
    if (!g_pc)
        return;

    const uintptr_t connection = *(const uintptr_t*)(g_base + iw6_addr::net::clientConnection);

    if (!connection)
        return;

    for (int i = 0; i + 1 < RETIRE_AFTER_SENDS; ++i)
        g_sent_sequence[i] = g_sent_sequence[i + 1];

    g_sent_sequence[RETIRE_AFTER_SENDS - 1] = *(const int32_t*)(connection + CLC_RELIABLE_SEQ);

    if (g_sends < RETIRE_AFTER_SENDS)
        ++g_sends;

    if (g_pure_last < 0 || g_pure_sent)
        return;

    if (*(const int32_t*)(connection + CLC_RELIABLE_SEQ) >= g_pure_last && *(const int32_t*)(connection + CLC_RELIABLE_ACK) < g_pure_last)
        g_pure_sent = true;
}

static void announce_pure(int client)
{
    const uintptr_t active = *(const uintptr_t*)(g_base + iw6_addr::net::clientActive);
    const uintptr_t connection = *(const uintptr_t*)(g_base + iw6_addr::net::clientConnection);

    if (!active || !connection)
        return;

    const uint32_t server_id = *(const uint32_t*)(active + CLIENT_ACTIVE_STRIDE * (size_t)client + CLIENT_ACTIVE_SERVERID);

    if (!server_id || server_id == g_pure_for)
        return;

    g_pure_for = server_id;
    g_pure_sent = false;

    for (const char* name : PURE_COMMANDS)
    {
        volatile int32_t* const sequence = (volatile int32_t*)(connection + CLC_RELIABLE_SEQ);
        const int32_t next = *sequence + 1;
        char* const slot = (char*)(connection + CLC_RELIABLE_CMDS + (uintptr_t)(next & CLC_RELIABLE_CMD_MASK) * CLC_RELIABLE_CMD_SIZE);

        snprintf(slot, CLC_RELIABLE_CMD_SIZE, "%s %u", name, server_id);
        *sequence = next;
        g_pure_last = next;
    }

    printf("[protocol] told the server this is a pure client (ffcs/cp %u), iw6x drops clients that never send it\n", server_id);
}

static void fill_weapons()
{
    uintptr_t* const defs = (uintptr_t*)(g_base + iw6_addr::net::bg_weaponDefs);
    uintptr_t* const complete = (uintptr_t*)(g_base + iw6_addr::net::bg_weaponCompleteDefs);
    uintptr_t donor = 0;
    uintptr_t donor_complete = 0;
    int real = 0;

    for (int i = 1; i < WEAPON_SLOTS; ++i)
    {
        if (defs[i])
        {
            ++real;

            if (!donor)
                donor = defs[i];
        }

        if (complete[i] && !donor_complete)
            donor_complete = complete[i];
    }

    if (!donor || !donor_complete)
        return;

    int filled = 0;

    for (int i = 1; i < WEAPON_SLOTS; ++i)
    {
        if (!defs[i])
        {
            defs[i] = donor;
            ++filled;
        }

        if (!complete[i])
        {
            complete[i] = donor_complete;
            ++filled;
        }
    }

    if (filled)
        printf("[protocol] %d weapons registered from the server, %d empty weapon slots given a real weapon so unchecked reads stay valid\n", real, filled);
}

static uint32_t native_index(uint32_t wire)
{
    if (wire >= PC_CONFIGSTRINGS || (wire >= PC_ONLY_FIRST && wire < PC_ONLY_END))
        return NATIVE_CONFIGSTRINGS;

    return wire >= PC_ONLY_END ? wire - PC_SHIFT : wire;
}

static int64_t CL_ParseConfigStrings_d(int64_t client, int64_t msg)
{
    if (!g_pc)
        return ((parse_configstrings_t)CL_ParseConfigStrings_s)(client, msg);

    uint8_t* const state = (uint8_t*)(g_base + iw6_addr::net::cl_gameState);
    int32_t* const offsets = (int32_t*)state + GAMESTATE_OFFSETS;
    char* const strings = (char*)state + GAMESTATE_DATA;
    int32_t* const used = (int32_t*)(state + GAMESTATE_USED);
    const read_bits_t read_bits = (read_bits_t)(g_base + iw6_addr::net::MSG_ReadBits);
    const read_string_t read_string = (read_string_t)(g_base + iw6_addr::net::MSG_ReadString);
    const is_constant_t is_constant = (is_constant_t)(g_base + iw6_addr::net::NCS_IsNetworked);

    const ncs_string_t ncs_string = (ncs_string_t)(g_base + iw6_addr::net::NCS_GetConfigstring);
    int replaced = 0;

    memset(g_cs_server, 0, sizeof(g_cs_server));
    memset(offsets, 0, NATIVE_CONFIGSTRINGS * sizeof(int32_t));
    strings[0] = 0;
    *used = 1;

    const int32_t count = (int16_t)((read_short_t)(g_base + iw6_addr::net::MSG_ReadShort))(msg);
    uint32_t wire = UINT32_MAX;
    int stored = 0;
    int dropped = 0;
    int constant = 0;
    bool full = false;

    for (int32_t i = 0; i < count && !*(const int32_t*)msg; ++i)
    {
        wire = read_bits(msg, 1) ? wire + 1 : read_bits(msg, CS_INDEX_BITS);

        const char* const value = read_string(msg);
        const uint32_t index = native_index(wire);

        if (index >= NATIVE_CONFIGSTRINGS)
        {
            ++dropped;
            continue;
        }

        if (is_constant(index))
        {
            const char* const own = ncs_string(index);

            if (!own || !strcmp(own, value))
            {
                ++constant;
                continue;
            }

            if (replaced++ < CS_REPLACED_LOGGED)
                printf("[protocol] configstring %u: server has %.60s, this console's list has %.60s, the server's is used\n", index, value, own);

            g_cs_server[index] = true;
        }

        const int32_t size = (int32_t)strlen(value) + 1;

        if (*used + size > GAMESTATE_DATA_SIZE)
        {
            full = true;
            break;
        }

        printf("[protocol] configstring wire %u -> %u: %.80s\n", wire, index, value);

        offsets[index] = *used;
        memcpy(strings + *used, value, (size_t)size);
        *used += size;
        ++stored;
    }

    printf("[protocol] gamestate: %d of %d configstrings stored at this console's numbers (%d bytes), %d PC-only dropped, %d constant ones left to this console's lists, %d constant ones replaced by the server's%s\n",
           stored, count, *used, dropped, constant, replaced, full ? ", STRING SPACE FULL" : "");

    return 0;
}

static int64_t CL_ConfigstringModified_d(int client)
{
    if (!g_pc)
        return ((configstring_modified_t)CL_ConfigstringModified_s)(client);

    const int32_t* const args = (const int32_t*)(g_base + iw6_addr::net::cmd_args);
    const int32_t nest = args[0];

    if (args[nest + CMD_ARGC] >= 2)
    {
        char* const number = (*(char* const* const*)&args[2 * nest + CMD_ARGV])[1];
        const uint32_t wire = (uint32_t)strtoul(number, nullptr, 10);
        const uint32_t index = native_index(wire);

        if (index >= NATIVE_CONFIGSTRINGS)
            return 0;

        g_cs_server[index] = true;

        if (index != wire)
        {
            char text[CS_NUMBER_SIZE];
            const int length = snprintf(text, sizeof(text), "%u", index);

            if (length > 0 && (size_t)length <= strlen(number))
                memcpy(number, text, (size_t)length + 1);
        }
    }

    return ((configstring_modified_t)CL_ConfigstringModified_s)(client);
}

static uint64_t CL_CheckActivation_d(int client)
{
    if (g_pc && client == 0 && *(const int32_t*)(g_base + iw6_addr::client::connectionStatus) == CONNECTION_ACTIVE)
    {
        const uintptr_t active = *(const uintptr_t*)(g_base + iw6_addr::net::clientActive);

        if (active && *(const int32_t*)(active + CLIENT_ACTIVE_STRIDE * (size_t)client + CLIENT_ACTIVE_ACTIVATE) && !((db_finished_t)(g_base + iw6_addr::net::DB_FinishedLoading))())
        {
            if (!g_activation_held++)
                printf("[protocol] the server is ready but the map is still loading, the match start waits for the load so the render thread can finish it\n");

            return 0;
        }

        if (g_activation_held)
        {
            printf("[protocol] map load finished after %llu held frames, the match starts\n", (unsigned long long)g_activation_held);
            g_activation_held = 0;
        }
    }

    return ((check_activation_t)CL_CheckActivation_s)(client);
}

static void keep_view()
{
    if (!g_camera_dvar)
        g_camera_dvar = iw6_dvar_find(CAMERA_DVAR);

    if (!g_view_dvar)
        g_view_dvar = iw6_dvar_find(VIEW_DVAR);

    if (!g_view_dvar)
        g_view_dvar = ((register_bool_t)(g_base + iw6_addr::console::Dvar_RegisterBool))(VIEW_DVAR, false, 0, VIEW_DESCRIPTION);

    if (!g_camera_dvar || !g_view_dvar)
        return;

    uint8_t* const camera = (uint8_t*)(g_camera_dvar + IW6_DVAR_CURRENT);
    const uint8_t wanted = *(const uint8_t*)(g_view_dvar + IW6_DVAR_CURRENT) ? 1 : 0;

    if (*camera == wanted)
        return;

    if (g_view_flips++ < VIEW_FLIPS_LOGGED)
        printf("[protocol] %s was set to %u from outside, put back to %s %u\n", CAMERA_DVAR, (unsigned)*camera, VIEW_DVAR, (unsigned)wanted);

    *camera = wanted;
}

static void report_console_net_dvar(uintptr_t dvar, int64_t context)
{
    int* const index = (int*)context;
    const uint32_t flags = *(const uint32_t*)(dvar + IW6_DVAR_FLAGS);

    if (!(flags & 0x18))
        return;

    char current[NET_DVAR_TEXT];
    char reset[NET_DVAR_TEXT];

    if (!iw6_dvar_text(dvar, IW6_DVAR_CURRENT, current, sizeof(current)) || !iw6_dvar_text(dvar, IW6_DVAR_RESET, reset, sizeof(reset)))
        current[0] = reset[0] = 0;

    printf("[protocol] console synced dvar %d %s = %s (default %s, flags 0x%x)\n", (*index)++, *(const char* const*)(dvar + IW6_DVAR_NAME), current, reset, flags);
}

static void report_ncs_lists()
{
    const uintptr_t* const lists = (const uintptr_t*)(g_base + iw6_addr::net::ncsGroupLists);

    for (int group = 0; group < 24; ++group)
    {
        printf("[protocol] ncs group %d count %u\n", group, (uint32_t)lists[2 * group + 1]);

        for (uintptr_t node = lists[2 * group]; node; node = *(const uintptr_t*)(node + 8))
        {
            const uintptr_t asset = *(const uintptr_t*)node;
            const uint32_t* const fields = (const uint32_t*)(asset + 8);

            printf("[protocol] ncs group %d: %s type %u order %u count %u\n", group, *(const char* const*)asset, fields[0], fields[1], fields[2]);
        }
    }
}

static void report_net_dvars()
{
    report_ncs_lists();

    const uint32_t count = *(const volatile uint32_t*)(g_base + iw6_addr::net::netDvarCount);
    const uintptr_t* const list = (const uintptr_t*)(g_base + iw6_addr::net::netDvars);
    int changed = 0;

    printf("[protocol] network dvars: %u in the list, the ones the server changed follow\n", count);

    for (uint32_t i = 0; i < count && i < NET_DVARS_MAX; ++i)
    {
        const uintptr_t dvar = list[i];
        char current[NET_DVAR_TEXT];
        char reset[NET_DVAR_TEXT];

        if (!dvar || !iw6_dvar_text(dvar, IW6_DVAR_CURRENT, current, sizeof(current)) || !iw6_dvar_text(dvar, IW6_DVAR_RESET, reset, sizeof(reset)))
            continue;

        if (!strcmp(current, reset))
            continue;

        ++changed;
        printf("[protocol] network dvar %u %s = %s (default %s, flags 0x%x)\n", i, *(const char* const*)(dvar + IW6_DVAR_NAME), current, reset,
               *(const uint32_t*)(dvar + IW6_DVAR_FLAGS));
    }

    printf("[protocol] network dvars: %d changed by the server\n", changed);

    int index = 0;
    ((dvar_for_each_t)(g_base + iw6_addr::net::Dvar_ForEach))(report_console_net_dvar, (int64_t)&index);
}

static int64_t CL_ParseServerMessage_d(int client, int64_t msg)
{
    if (g_pc && client == 0)
    {
        volatile int32_t* const agents = (volatile int32_t*)(g_base + iw6_addr::net::maxAgents);

        if (!*agents)
            *agents = MAX_AGENTS;
    }

    const int64_t result = ((parse_message_t)CL_ParseServerMessage_s)(client, msg);

    if (g_pc && client == 0)
    {
        announce_pure(client);
        keep_view();
        iw6_protocol_retire_sync();

        if (*(const int32_t*)(g_base + iw6_addr::client::connectionStatus) >= CONNECTION_ACTIVE)
        {
            fill_weapons();

            if (++g_net_dvar_packets == NET_DVAR_REPORT_PACKETS)
                report_net_dvars();
        }
    }

    return result;
}

static uintptr_t NCS_GetAnimClass_d(uint32_t index)
{
    const uintptr_t found = ((get_animclass_t)NCS_GetAnimClass_s)(index);

    if (found || !g_pc)
        return found;

    if (g_animclass_misses++ < ANIMCLASS_MISSES_LOGGED)
        printf("[protocol] the server named anim class %u, which this console's lists do not have, the entity gets none\n", index);

    return (uintptr_t)g_animclass_none;
}

static const char* Playlist_GetImageName_d(int64_t controller, int playlist)
{
    const char* const stock = ((playlist_image_t)Playlist_GetImageName_s)(controller, playlist);

    if (!g_pc)
        return stock;

    char gametype[GAMETYPE_NAME_SIZE];

    if (!iw6_dvar_text(iw6_dvar_find(GAMETYPE_DVAR), IW6_DVAR_CURRENT, gametype, sizeof(gametype)) || !gametype[0])
        return stock;

    uintptr_t table = 0;

    ((table_asset_t)(g_base + iw6_addr::net::StringTable_GetAsset))(GAMETYPES_TABLE, &table);

    if (!table)
        return stock;

    const char* const image = ((table_lookup_t)(g_base + iw6_addr::net::StringTable_Lookup))(table, GAMETYPES_REF_COLUMN, gametype, GAMETYPES_IMAGE_COLUMN);

    return image && image[0] ? image : stock;
}

static uint64_t Com_UseBotsZone_d()
{
    const uint64_t stock = ((use_bots_zone_t)Com_UseBotsZone_s)();

    if (!g_pc || stock || *(const volatile uint8_t*)(g_base + iw6_addr::net::aliensMode))
        return stock;

    if (!g_bots_zone_logged)
    {
        g_bots_zone_logged = true;
        printf("[protocol] common_bots_mp loads with the map, PC servers number its dog_animclass like the PC does\n");
    }

    return 1;
}

static int64_t NET_FreeHostHandle_d(uint8_t* adr)
{
    if (!adr || *(const uint32_t*)(adr + NETADR_SESSION) >= HOST_HANDLES)
        return 0;

    return ((free_handle_t)NET_FreeHostHandle_s)(adr);
}

static uint64_t CL_SyncDataPending_d(HOOK_ARGS)
{
    if (g_pc)
        return 0;

    return ((hook_passthrough_t)CL_SyncDataPending_s)(HOOK_FORWARD);
}

static bool NCS_IsNetworked_d(uint32_t index)
{
    if (g_pc && index < NATIVE_CONFIGSTRINGS && g_cs_server[index])
        return false;

    if (g_pc && index <= NCS_LAST_CONFIGSTRING && *(const volatile uint8_t*)(g_base + iw6_addr::net::ncsConfigstringGroups + index) == NCS_GROUP_CODINFO)
        return false;

    return ((is_constant_t)NCS_IsNetworked_s)(index);
}

static int64_t NCS_Mismatch_d(int64_t index, const char* value, const char* who)
{
    if (g_pc)
        return 0;

    return ((ncs_mismatch_t)NCS_Mismatch_s)(index, value, who);
}

static int64_t MSG_ReadDeltaPlayerstate_d(int64_t client, int64_t msg, uint32_t time, uint8_t* from, uint8_t* to, int64_t stats)
{
    const ps_delta_t original = (ps_delta_t)MSG_ReadDeltaPlayerstate_s;

    if (!g_pc || !to)
        return original(client, msg, time, from, to, stats);

    if (from)
        memcpy(g_ps_from, from, PLAYERSTATE_SIZE);
    else
        memset(g_ps_from, 0, PLAYERSTATE_SIZE);

    memcpy(g_ps_from + PLAYERSTATE_SIZE, g_ps_to + PLAYERSTATE_SIZE, IW6_PC_PLAYERSTATE_SCRATCH_END - PLAYERSTATE_SIZE);
    memcpy(g_ps_to, to, PLAYERSTATE_SIZE);

    const int64_t result = original(client, msg, time, g_ps_from, g_ps_to, stats);

    memcpy(to, g_ps_to, PLAYERSTATE_SIZE);

    return result;
}

static int64_t MSG_WriteBits_d(int64_t msg, int value, int bits)
{
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);

    if (g_pc && bits == USERCMD_BUTTON_BITS && caller == g_base + iw6_addr::net::MSG_WriteDeltaUsercmd_buttonsReturn)
        bits = USERCMD_BUTTON_BITS_PC;

    iw6_serve_write_bits(caller, &value);

    return ((write_bits_t)MSG_WriteBits_s)(msg, value, bits);
}

bool iw6_protocol_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool sync = HOOK(CL_SyncDataPending, g_base + iw6_addr::net::CL_SyncDataPending);
    const bool mismatch = HOOK(NCS_Mismatch, g_base + iw6_addr::net::NCS_Mismatch);
    const bool codinfo = HOOK(NCS_IsNetworked, g_base + iw6_addr::net::NCS_IsNetworked);
    const bool delta = HOOK(MSG_ReadDeltaPlayerstate, g_base + iw6_addr::net::MSG_ReadDeltaPlayerstate);
    const bool buttons = HOOK(MSG_WriteBits, g_base + iw6_addr::net::MSG_WriteBits);
    const bool parse = HOOK(CL_ParseServerMessage, g_base + iw6_addr::net::CL_ParseServerMessage);
    const bool handles = HOOK(NET_FreeHostHandle, g_base + iw6_addr::net::NET_FreeHostHandle);
    const bool activation = HOOK(CL_CheckActivation, g_base + iw6_addr::net::CL_CheckActivation);
    const bool gamestate = HOOK(CL_ParseConfigStrings, g_base + iw6_addr::net::CL_ParseConfigStrings);
    const bool modified = HOOK(CL_ConfigstringModified, g_base + iw6_addr::net::CL_ConfigstringModified);
    const bool animclass = HOOK(NCS_GetAnimClass, g_base + iw6_addr::net::NCS_GetAnimClass);
    const bool bots_zone = HOOK(Com_UseBotsZone, g_base + iw6_addr::net::Com_UseBotsZone);
    const bool mode_icon = HOOK(Playlist_GetImageName, g_base + iw6_addr::net::Playlist_GetImageName);
    const uint32_t net_dvars_built = *(const volatile uint32_t*)(g_base + iw6_addr::net::netDvarCount);
    const bool net_dvars = patch_code(g_base + iw6_addr::net::NetDvars_Init_forEachCall, NET_DVARS_CSV_ONLY, sizeof(NET_DVARS_CSV_ONLY)) && !net_dvars_built;

    crash_stall_thread((const ScePthread*)(g_base + iw6_addr::net::databaseThread), "Database");
    crash_stall_thread((const ScePthread*)(g_base + iw6_addr::net::deviceOwnerThread), "GPU device owner");

    build();

    printf("[protocol] PC server hooks: sync data skip %s, NCS mismatch quiet %s, playerState scratch %s, usercmd buttons %s, pure client + sync retire %s, host handle guard %s, configstrings to console numbering %s, match start waits for the map load %s, unknown anim classes as none %s, bots zone with PC maps %s, mode icon from the gametype table %s, network dvars from scriptClientData.csv only like iw6x %s, server codinfo dvar names %s\n",
           sync ? "on" : "FAILED", mismatch ? "on" : "FAILED", delta ? "on" : "FAILED", buttons ? "on" : "FAILED", parse ? "on" : "FAILED", handles ? "on" : "FAILED", gamestate && modified ? "on" : "FAILED", activation ? "on" : "FAILED", animclass ? "on" : "FAILED", bots_zone ? "on" : "FAILED", mode_icon ? "on" : "FAILED", net_dvars ? "on" : net_dvars_built ? "TOO LATE" : "FAILED", codinfo ? "on" : "FAILED");

    return sync && mismatch && delta && buttons && parse && handles && gamestate && modified && activation && animclass && bots_zone && mode_icon && net_dvars && codinfo;
}
