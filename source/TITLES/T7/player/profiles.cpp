#include "TITLES/T7/includes.hpp"

using cache_entry_t = uint8_t* (*)(uint32_t controller, uint64_t xuid, int type);
using unpack_t = int32_t (*)(const void* source, int32_t source_size, void* target, int32_t target_size);
using pack_t = int32_t (*)(const void* source, int32_t source_size, void* target, int32_t target_size, int32_t window_bits);
using ddl_attach_t = bool (*)(void* data, int32_t size, uintptr_t definition, void* state, uint64_t, uint64_t);
using ddl_find_t = bool (*)(uintptr_t context, void* field, const char* name);
using ddl_bits_t = int64_t (*)(uintptr_t data, int32_t base, int32_t offset, int32_t bits, int32_t limit);
using emblem_read_t = void (*)(uintptr_t context, void* state, void* emblem);
using emblem_write_t = void (*)(uintptr_t context, void* state, const void* emblem, uint32_t background);

static constexpr int PROFILES_MAX = 18;
static constexpr size_t PROFILE_SIZE = 0x2000;
static constexpr size_t PACKED_MAX = 0x2100;
static constexpr int32_t PROFILE_VERSION = 3;
static constexpr int32_t WINDOW_BITS = -13;
static constexpr size_t PAYLOAD_HEADER = sizeof(uint64_t) + sizeof(int32_t) + sizeof(uint32_t);
static constexpr size_t PAYLOAD_MAX = PAYLOAD_HEADER + PACKED_MAX;
static constexpr uint32_t PIECES_MAX = (uint32_t)((PAYLOAD_MAX + FRAGMENT_DATA - 1) / FRAGMENT_DATA);
static constexpr int ASSEMBLIES_MAX = 2;
static constexpr uint64_t ASSEMBLY_TIMEOUT_US = 5ull * 1000 * 1000;
static constexpr char COMMAND[] = "profileInfo ";
static constexpr size_t COMMAND_LENGTH = sizeof(COMMAND) - 1;
static constexpr size_t PACKET_MAX = NET_OOB_HEADER + COMMAND_LENGTH + FRAGMENT_HEADER + FRAGMENT_DATA;
static constexpr int CACHE_PROFILE = 0;
static constexpr int32_t CACHE_LOCK = 50;
static constexpr size_t TLS_LOCK_DEPTHS = 576;
static constexpr size_t ENTRY_UPDATED = 16;
static constexpr size_t ENTRY_FLAGS = 24;
static constexpr size_t ENTRY_VERSION = 56;
static constexpr size_t ENTRY_PROFILE = 60;
static constexpr size_t ENTRY_STATE = 8256;
static constexpr size_t ENTRY_BYTES = 8312;
static constexpr uint8_t ENTRY_LOADED = 1;
static constexpr size_t STATE_DATA = 0;
static constexpr size_t STATE_DEFINITION = 16;
static constexpr size_t STATE_BYTES = 64;
static constexpr size_t DEFINITION_LIMIT = 20;
static constexpr size_t DEFINITION_BASE = 72;
static constexpr size_t MEMBER_BITS = 24;
static constexpr size_t MEMBER_LIMIT = 28;
static constexpr size_t MEMBER_KIND = 36;
static constexpr size_t MEMBER_COUNT = 56;
static constexpr int32_t KIND_TEXT = 8;
static constexpr int32_t KIND_STRUCT = 10;
static constexpr size_t EMBLEM_BYTES = 7236;
static constexpr size_t EMBLEM_LAYERS = 64;
static constexpr size_t LAYER_STRIDE = 0x60;
static constexpr size_t LAYER_MATERIAL = 0x00;
static constexpr size_t LAYER_COLORS = 0x04;
static constexpr size_t LAYER_GRADIENT_FILL = 0x2C;
static constexpr size_t LAYER_SHOWN = 0x5B;
static constexpr size_t LAYER_ICON = 0x5C;
static constexpr size_t LAYER_GROUP = 0x5E;
static constexpr uint16_t LAYER_NONE = 0xFFFF;
static constexpr float GRADIENT_FILL = 0.5f;
static constexpr size_t BLOCK_STRIDE = 8288;
static constexpr size_t BLOCK_DATA = 28;
static constexpr size_t BLOCK_READY = 8282;
static constexpr size_t USER_XUID = 0;
static constexpr size_t USER_SIGNIN = 48;
static constexpr int64_t CARD_ID_MAX = 0x7FFF;
static constexpr int SENDS = 2;
static constexpr int FRAMES_BETWEEN_SENDS = 600;
static constexpr int FRAMES_BETWEEN_CHECKS = 120;
static constexpr int FRAMES_BETWEEN_PACKS = 300;
static constexpr int FRAMES_BETWEEN_PACK_TRIES = 30;
static constexpr char BACKGROUND_FIELD[] = "background";

struct profile_t
{
    bool     used;
    bool     from_pc;
    bool     shown;
    uint8_t  ip[4];
    uint16_t port;
    int      sends_left;
    int      send_at;
    uint64_t xuid;
    int32_t  version;
    uint32_t size;
    uint8_t  packed[PACKED_MAX];
};

struct own_t
{
    uint64_t xuid;
    uint32_t size;
    uint8_t  packed[PACKED_MAX];
};

struct ddl_field_t
{
    uint8_t   found;
    uint8_t   pad[3];
    int32_t   offset;
    int32_t   index;
    int32_t   spare;
    uintptr_t member;
    uintptr_t definition;
};

static volatile int g_lock = 0;
static profile_t g_profiles[PROFILES_MAX];
static own_t g_own[LOCAL_PLAYERS];
static fragment_table_t g_fragments = { ASSEMBLIES_MAX, PIECES_MAX, ASSEMBLY_TIMEOUT_US, {} };
static profile_t g_work;
static uint8_t g_emblem[EMBLEM_BYTES];
static uint8_t g_scratch[PROFILE_SIZE];
static uint8_t g_scratch_state[STATE_BYTES];
static uint8_t g_packed[PACKED_MAX];
static uint8_t g_payload[PAYLOAD_MAX];
static uint64_t g_fragment_id = 0;
static bool g_pack_failed[LOCAL_PLAYERS] = {};
static int g_frames = 0;

static int32_t* cache_lock_depth()
{
    return (int32_t*)(thread_pointer() - TLS_LOCK_DEPTHS + 4 * (uintptr_t)CACHE_LOCK);
}

static volatile int32_t* cache_lock_word()
{
    return (volatile int32_t*)(game_base() + t7_addr::lua::luaLockWords + 4 * (uintptr_t)CACHE_LOCK);
}

static void cache_lock()
{
    int32_t* const depth = cache_lock_depth();

    if ((*depth)++ > 0)
        return;

    while (!__sync_bool_compare_and_swap(cache_lock_word(), 0, 1))
        scePthreadYield();
}

static void cache_unlock()
{
    int32_t* const depth = cache_lock_depth();

    if (--*depth == 0)
        *cache_lock_word() = 0;
}

static bool local_xuid(uint32_t controller, uint64_t* xuid)
{
    const uintptr_t user = *(const uintptr_t*)(game_base() + t7_addr::account::platformUsers + (uintptr_t)controller * sizeof(uintptr_t));

    if (!user || !readable(user, USER_SIGNIN + sizeof(int32_t)) || *(const int32_t*)(user + USER_SIGNIN) <= 0)
        return false;

    *xuid = *(const uint64_t*)(user + USER_XUID);

    return *xuid != 0;
}

static bool is_local(uint64_t xuid)
{
    for (uint32_t controller = 0; controller < (uint32_t)LOCAL_PLAYERS; ++controller)
    {
        uint64_t local = 0;

        if (local_xuid(controller, &local) && local == xuid)
            return true;
    }

    return false;
}

static void emblem_defaults(uint8_t* emblem)
{
    static const float colors[8] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f };
    const float fill = GRADIENT_FILL;

    memset(emblem, 0, EMBLEM_BYTES);

    for (size_t layer = 0; layer < EMBLEM_LAYERS; ++layer)
    {
        uint8_t* const at = emblem + layer * LAYER_STRIDE;

        *(uint16_t*)(at + LAYER_MATERIAL) = LAYER_NONE;
        memcpy(at + LAYER_COLORS, colors, sizeof(colors));
        memcpy(at + LAYER_GRADIENT_FILL, &fill, sizeof(fill));
        at[LAYER_SHOWN] = 1;
        *(uint16_t*)(at + LAYER_ICON) = LAYER_NONE;
        at[LAYER_GROUP] = UINT8_MAX;
    }
}

static bool read_state_number(const uint8_t* state, const char* name, int32_t* value)
{
    ddl_field_t field;

    memset(&field, 0, sizeof(field));
    field.index = -1;

    ((ddl_find_t)(game_base() + t7_addr::profile::DDL_FindField))(game_base() + t7_addr::profile::emblemContext, &field, name);

    const uintptr_t data = *(const uintptr_t*)(state + STATE_DATA);
    const uintptr_t definition = *(const uintptr_t*)(state + STATE_DEFINITION);

    if (!data || !definition || !field.found || !field.member || field.definition != definition)
        return false;

    const int32_t kind = *(const int32_t*)(field.member + MEMBER_KIND);
    const int32_t count = *(const int32_t*)(field.member + MEMBER_COUNT);

    if ((kind & ~1) == KIND_TEXT || kind == KIND_STRUCT || count <= 0 || field.offset >= *(const int32_t*)(definition + DEFINITION_LIMIT))
        return false;

    *value = (int32_t)((ddl_bits_t)(game_base() + t7_addr::profile::DDL_ReadBits))(data, *(const int32_t*)(definition + DEFINITION_BASE), field.offset, *(const int32_t*)(field.member + MEMBER_BITS) / count,
        *(const int32_t*)(field.member + MEMBER_LIMIT));

    return true;
}

static bool read_number(const uint8_t* entry, const char* name, int32_t* value)
{
    return read_state_number(entry + ENTRY_STATE, name, value);
}

static bool unpack_into(uint8_t* entry, const profile_t& profile)
{
    const uintptr_t definition = *(const uintptr_t*)(game_base() + t7_addr::profile::publicProfileDdl);
    uint8_t* const data = entry + ENTRY_PROFILE;
    uint8_t* const state = entry + ENTRY_STATE;
    bool valid = false;

    if (definition && profile.version == PROFILE_VERSION && profile.size)
    {
        const int32_t unpacked = ((unpack_t)(game_base() + t7_addr::profile::Zip_Decompress))(profile.packed, (int32_t)profile.size, data, (int32_t)PROFILE_SIZE);

        if (unpacked > 0)
        {
            *(int32_t*)(entry + ENTRY_VERSION) = profile.version;
            valid = ((ddl_attach_t)(game_base() + t7_addr::profile::DDL_Validate))(data, (int32_t)PROFILE_SIZE, definition, state, 0, 0);
        }
    }

    if (!valid && definition)
    {
        ((ddl_attach_t)(game_base() + t7_addr::profile::DDL_Reset))(data, (int32_t)PROFILE_SIZE, definition, state, 0, 0);
        *(int32_t*)(entry + ENTRY_VERSION) = PROFILE_VERSION;
    }

    *(uint32_t*)(entry + ENTRY_UPDATED) = (uint32_t)time(nullptr);
    entry[ENTRY_FLAGS] = (uint8_t)(entry[ENTRY_FLAGS] | ENTRY_LOADED);

    return valid;
}

static int32_t default_card(uint64_t xuid)
{
    const int32_t id = t7_emblem_default_card(xuid);

    return id >= 0 ? id : 0;
}

static void show_for(uint32_t controller, const profile_t& profile)
{
    cache_lock();

    uint8_t* const entry = ((cache_entry_t)(game_base() + t7_addr::account::PCache_GetEntry))(controller, profile.xuid, CACHE_PROFILE);

    if (entry && readable((uintptr_t)entry, ENTRY_BYTES))
    {
        int32_t background = -1;

        const bool valid = unpack_into(entry, profile);

        emblem_defaults(g_emblem);

        if (valid)
        {
            ((emblem_read_t)(game_base() + t7_addr::profile::Emblem_ReadProfile))(game_base() + t7_addr::profile::emblemContext, entry + ENTRY_STATE, g_emblem);

            if (!read_number(entry, BACKGROUND_FIELD, &background) || background < 0 || background >= CARD_ID_MAX)
                background = -1;
        }

        t7_emblem_write(controller, profile.xuid, g_emblem, (uint32_t)(background >= 0 ? background : default_card(profile.xuid)));
    }

    cache_unlock();
}

static void show(const profile_t& profile)
{
    if (is_local(profile.xuid))
        return;

    for (uint32_t controller = 0; controller < (uint32_t)LOCAL_PLAYERS; ++controller)
    {
        uint64_t local = 0;

        if (local_xuid(controller, &local))
            show_for(controller, profile);
    }
}

static bool still_shown(uint64_t xuid)
{
    bool shown = true;
    bool checked = false;

    for (uint32_t controller = 0; controller < (uint32_t)LOCAL_PLAYERS; ++controller)
    {
        uint64_t local = 0;

        if (!local_xuid(controller, &local))
            continue;

        checked = true;
        cache_lock();
        shown = t7_emblem_shown(controller, xuid) && shown;
        cache_unlock();
    }

    return checked && shown;
}

static bool pack_own(uint32_t controller)
{
    uint64_t xuid = 0;
    const uintptr_t block = game_base() + t7_addr::account::PublicProfile_blocks + BLOCK_STRIDE * (uintptr_t)controller;
    const uintptr_t definition = *(const uintptr_t*)(game_base() + t7_addr::profile::publicProfileDdl);

    if (!local_xuid(controller, &xuid) || !definition || !readable(block, BLOCK_STRIDE))
        return false;

    memset(g_scratch_state, 0, sizeof(g_scratch_state));

    if (*(const uint8_t*)(block + BLOCK_READY))
    {
        memcpy(g_scratch, (const void*)(block + BLOCK_DATA), PROFILE_SIZE);

        if (!((ddl_attach_t)(game_base() + t7_addr::profile::DDL_Validate))(g_scratch, (int32_t)PROFILE_SIZE, definition, g_scratch_state, 0, 0))
            return false;
    }
    else
    {
        memset(g_scratch, 0, sizeof(g_scratch));

        if (!((ddl_attach_t)(game_base() + t7_addr::profile::DDL_Reset))(g_scratch, (int32_t)PROFILE_SIZE, definition, g_scratch_state, 0, 0))
            return false;
    }

    const uint8_t* emblem = nullptr;
    uint32_t background = 0;
    const bool saved = t7_emblem_saved(controller, &emblem, &background);
    const bool from_game = !saved && *(const uint8_t*)(block + BLOCK_READY);

    if (!saved)
    {
        emblem_defaults(g_emblem);
        background = (uint32_t)default_card(xuid);

        if (from_game)
        {
            int32_t own = -1;

            ((emblem_read_t)(game_base() + t7_addr::profile::Emblem_ReadProfile))(game_base() + t7_addr::profile::emblemContext, g_scratch_state, g_emblem);

            if (read_state_number(g_scratch_state, BACKGROUND_FIELD, &own) && own > 0 && own < CARD_ID_MAX && own != LAYER_NONE)
                background = (uint32_t)own;
        }

        emblem = g_emblem;
    }

    ((emblem_write_t)(game_base() + t7_addr::profile::Emblem_WriteProfile))(game_base() + t7_addr::profile::emblemContext, g_scratch_state, emblem, background);

    const int32_t size = ((pack_t)(game_base() + t7_addr::profile::Zip_Compress))(g_scratch, (int32_t)PROFILE_SIZE, g_packed, (int32_t)PACKED_MAX, WINDOW_BITS);

    if (size <= 0 || (size_t)size > PACKED_MAX)
    {
        if (!g_pack_failed[controller])
        {
            g_pack_failed[controller] = true;
            log_warning("profiles", "Other players will not see the emblem of player %u.", controller + 1);
        }

        return false;
    }

    spin_lock(&g_lock);
    g_own[controller].xuid = xuid;
    g_own[controller].size = (uint32_t)size;
    memcpy(g_own[controller].packed, g_packed, (size_t)size);
    spin_unlock(&g_lock);

    return true;
}

static void pack_all_own()
{
    for (uint32_t controller = 0; controller < (uint32_t)LOCAL_PLAYERS; ++controller)
        pack_own(controller);
}

static void pack_due()
{
    for (uint32_t controller = 0; controller < (uint32_t)LOCAL_PLAYERS; ++controller)
    {
        spin_lock(&g_lock);
        const bool have = g_own[controller].size != 0;
        spin_unlock(&g_lock);

        if (g_frames % (have ? FRAMES_BETWEEN_PACKS : FRAMES_BETWEEN_PACK_TRIES) == 0)
            pack_own(controller);
    }
}

static void send_payload(const uint8_t ip[4], uint16_t port, size_t size)
{
    if (!g_fragment_id && !random_bytes(&g_fragment_id, sizeof(g_fragment_id)))
        g_fragment_id = sceKernelGetProcessTime();

    SceNetSockaddrIn to;
    uint8_t packet[PACKET_MAX];
    const uint32_t count = (uint32_t)((size + FRAGMENT_DATA - 1) / FRAGMENT_DATA);
    const uint64_t id = ++g_fragment_id;

    net_sockaddr_make(ip, port, &to);

    for (uint32_t index = 0; index < count; ++index)
    {
        size_t used = 0;

        memset(packet, 0xFF, NET_OOB_HEADER);
        used += NET_OOB_HEADER;
        memcpy(packet + used, COMMAND, COMMAND_LENGTH);
        used += COMMAND_LENGTH;
        used += fragment_write(packet + used, id, count, index, g_payload, size);

        t7_wire_send_raw(packet, used, &to, sizeof(to));
    }
}

static bool send_profile(const uint8_t ip[4], uint16_t port, uint64_t xuid, int32_t version, const uint8_t* packed, uint32_t size)
{
    if (!xuid || !size || size > PACKED_MAX)
        return false;

    memcpy(g_payload, &xuid, sizeof(xuid));
    memcpy(g_payload + sizeof(xuid), &version, sizeof(version));
    memcpy(g_payload + sizeof(xuid) + sizeof(version), &size, sizeof(size));
    memcpy(g_payload + PAYLOAD_HEADER, packed, size);
    send_payload(ip, port, PAYLOAD_HEADER + size);

    return true;
}

static int send_own(const uint8_t ip[4], uint16_t port)
{
    int sent = 0;

    for (int controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        spin_lock(&g_lock);
        const uint64_t xuid = g_own[controller].xuid;
        const uint32_t size = g_own[controller].size;

        if (size)
            memcpy(g_packed, g_own[controller].packed, size);

        spin_unlock(&g_lock);

        if (size && send_profile(ip, port, xuid, PROFILE_VERSION, g_packed, size))
            ++sent;
    }

    return sent;
}

static void welcome_and_share(int index)
{
    const profile_t& pc = g_work;
    send_own(pc.ip, pc.port);

    for (int other = 0; other < PROFILES_MAX; ++other)
    {
        if (other == index)
            continue;

        spin_lock(&g_lock);
        const profile_t* const entry = &g_profiles[other];
        const bool usable = entry->used && entry->xuid != pc.xuid;
        const bool reachable = usable && entry->from_pc;
        uint8_t ip[4];
        uint16_t port = 0;
        uint64_t xuid = 0;
        int32_t version = 0;
        uint32_t size = 0;

        if (usable)
        {
            memcpy(ip, entry->ip, sizeof(ip));
            port = entry->port;
            xuid = entry->xuid;
            version = entry->version;
            size = entry->size;
            memcpy(g_packed, entry->packed, size);
        }

        spin_unlock(&g_lock);

        if (!usable)
            continue;

        send_profile(pc.ip, pc.port, xuid, version, g_packed, size);

        if (reachable)
            send_profile(ip, port, pc.xuid, pc.version, pc.packed, pc.size);
    }
}

static void share_with_pcs()
{
    bool packed = false;

    for (int index = 0; index < PROFILES_MAX; ++index)
    {
        bool due = false;

        spin_lock(&g_lock);
        profile_t& entry = g_profiles[index];

        if (entry.used && entry.from_pc && entry.sends_left > 0 && g_frames >= entry.send_at)
        {
            --entry.sends_left;
            entry.send_at = g_frames + FRAMES_BETWEEN_SENDS;
            memcpy(&g_work, &entry, sizeof(entry));
            due = true;
        }

        spin_unlock(&g_lock);

        if (!due)
            continue;

        if (!packed)
        {
            pack_all_own();
            packed = true;
        }

        welcome_and_share(index);
    }
}

static void show_new()
{
    for (int index = 0; index < PROFILES_MAX; ++index)
    {
        bool fresh = false;

        spin_lock(&g_lock);

        if (g_profiles[index].used && !g_profiles[index].shown)
        {
            g_profiles[index].shown = true;
            memcpy(&g_work, &g_profiles[index], sizeof(profile_t));
            fresh = true;
        }

        spin_unlock(&g_lock);

        if (fresh)
            show(g_work);
    }
}

static void show_again()
{
    for (int index = 0; index < PROFILES_MAX; ++index)
    {
        bool used = false;

        spin_lock(&g_lock);

        if (g_profiles[index].used && g_profiles[index].shown)
        {
            memcpy(&g_work, &g_profiles[index], sizeof(profile_t));
            used = true;
        }

        spin_unlock(&g_lock);

        if (used && !is_local(g_work.xuid) && !still_shown(g_work.xuid))
            show(g_work);
    }
}

static void store(uint64_t xuid, int32_t version, const uint8_t* packed, size_t size, bool from_pc, const uint8_t ip[4], uint16_t port)
{
    if (!xuid || !packed || !size || size > PACKED_MAX)
        return;

    spin_lock(&g_lock);

    profile_t* slot = nullptr;

    for (profile_t& profile : g_profiles)
        if (profile.used && profile.xuid == xuid)
            slot = &profile;

    for (int index = 0; !slot && index < PROFILES_MAX; ++index)
        if (!g_profiles[index].used)
            slot = &g_profiles[index];

    if (slot)
    {
        slot->used = true;
        slot->from_pc = from_pc;
        slot->shown = false;
        slot->sends_left = from_pc ? SENDS : 0;
        slot->send_at = 0;
        slot->xuid = xuid;
        slot->version = version;
        slot->size = (uint32_t)size;
        memcpy(slot->packed, packed, size);

        if (ip)
            memcpy(slot->ip, ip, sizeof(slot->ip));

        slot->port = port;
    }

    spin_unlock(&g_lock);
}

void t7_profiles_from_pc(uint64_t xuid, int32_t version, const uint8_t* packed, size_t size, const uint8_t ip[4], uint16_t port)
{
    if (!xuid || !size || size > PACKED_MAX)
        return;

    store(xuid, version, packed, size, true, ip, port);
}

static void take_payload(const uint8_t* data, size_t size)
{
    if (size < PAYLOAD_HEADER)
        return;

    uint64_t xuid = 0;
    int32_t version = 0;
    uint32_t packed_size = 0;

    memcpy(&xuid, data, sizeof(xuid));
    memcpy(&version, data + sizeof(xuid), sizeof(version));
    memcpy(&packed_size, data + sizeof(xuid) + sizeof(version), sizeof(packed_size));

    if (packed_size > size - PAYLOAD_HEADER)
        return;

    store(xuid, version, data + PAYLOAD_HEADER, packed_size, false, nullptr, 0);
}

bool t7_profiles_oob(const uint8_t* packet, size_t size)
{
    if (!packet || size < NET_OOB_HEADER + COMMAND_LENGTH || !net_is_oob(packet, size) || memcmp(packet + NET_OOB_HEADER, COMMAND, COMMAND_LENGTH))
        return false;

    const uint8_t* const body = packet + NET_OOB_HEADER + COMMAND_LENGTH;
    const size_t body_size = size - NET_OOB_HEADER - COMMAND_LENGTH;

    static uint8_t complete[PIECES_MAX * FRAGMENT_DATA];
    size_t complete_size = 0;

    spin_lock(&g_lock);

    fragment_slot_t* slot = nullptr;
    size_t total = 0;

    if (const uint8_t* const payload = fragment_take(&g_fragments, nullptr, 0, body, body_size, sceKernelGetProcessTime(), &total, &slot))
    {
        if (total <= sizeof(complete))
        {
            memcpy(complete, payload, total);
            complete_size = total;
        }

        fragment_release(slot);
    }

    spin_unlock(&g_lock);

    if (complete_size)
        take_payload(complete, complete_size);

    return true;
}

size_t t7_profiles_pack_own(int controller, uint8_t* out, size_t capacity)
{
    if (controller < 0 || controller >= LOCAL_PLAYERS || !out)
        return 0;

    pack_own((uint32_t)controller);

    spin_lock(&g_lock);
    const size_t size = g_own[controller].size <= capacity ? g_own[controller].size : 0;

    if (size)
        memcpy(out, g_own[controller].packed, size);

    spin_unlock(&g_lock);

    return size;
}

static void forget(bool from_pc)
{
    spin_lock(&g_lock);

    for (profile_t& profile : g_profiles)
        if (profile.used && profile.from_pc == from_pc)
            profile.used = false;

    if (!from_pc)
        fragment_clear(&g_fragments);

    spin_unlock(&g_lock);
}

void t7_profiles_forget_pcs()
{
    forget(true);
}

void t7_profiles_forget_server()
{
    forget(false);
}

void t7_profiles_frame()
{
    ++g_frames;

    pack_due();
    show_new();

    if (g_frames % FRAMES_BETWEEN_CHECKS == 0)
        show_again();

    if (t7_host_active())
        share_with_pcs();
}
