#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr char BGB_MENU_DVAR[] = "codx_bgb_menu";
static constexpr char BGB_SERVER_DVAR[] = "codx_bgb_server";
static constexpr char BGB_HELLO[] = "codx_bgb_hello";
static constexpr char BGB_READY[] = "codx_bgb_ready";
static constexpr uint64_t HELLO_FIRST_US = 3ull * 1000 * 1000;
static constexpr uint64_t HELLO_EVERY_US = 10ull * 1000 * 1000;
static constexpr int HELLO_TRIES = 6;
static constexpr char PACK_FIELD[] = "bgb_pack";
static constexpr char SHUFFLE_FIELD[] = "bgb_pack_randomized";

static constexpr uint32_t SCRIPT_INSTANCE = 0;
static constexpr size_t VAR_GLOB_HASH = 0;
static constexpr size_t VAR_GLOB_LIST = 16 * sizeof(uint64_t);
static constexpr size_t VAR_SIZE = 64;
static constexpr size_t VAR_TYPE = 8;
static constexpr size_t VAR_NAME = 40;
static constexpr size_t VAR_NEXT = 60;
static constexpr size_t VAR_PARENT = 56;
static constexpr uint32_t VAR_HASH_MASK = 0xFFFF;
static constexpr uint32_t VAR_HASH_PARENT = 101;
static constexpr uint32_t TYPE_POINTER = 1;
static constexpr uint32_t TYPE_ARRAY = 25;
static constexpr uint32_t SEARCH_LIMIT = 4096;

static constexpr size_t VM_TOP = 32;
static constexpr size_t VM_IN_PARAMS = 48;
static constexpr size_t VM_OUT_PARAMS = 52;
static constexpr size_t VM_VALUE_SIZE = 16;

static constexpr size_t ENTITY_SIZE = 1264;
static constexpr size_t ENTITY_CLIENT = 592;

static constexpr uint32_t SCRIPT_HASH_BASIS = 0x4B9ACE2Fu;
static constexpr uint32_t SCRIPT_HASH_PRIME = 0x1000193u;

using get_entity_id_t = uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t);
using script_method_t = void (*)(uint32_t, int32_t, uint16_t);
using make_array_t = void (*)(uint32_t);
using add_string_t = void (*)(uint32_t, const char*);
using add_array_t = void (*)(uint32_t);
using alloc_variable_t = uint32_t (*)(uint32_t, int32_t, uint64_t, uint32_t);
using link_child_t = void (*)(uint32_t, uint32_t, uint32_t);
using get_string_t = uint32_t (*)(const char*, uint32_t, uint32_t);
using remove_ref_t = void (*)(uint32_t, void*);

static bool g_menu_dvar_made = false;
static uintptr_t g_server_dvar = 0;
static int g_server_shown = -1;
static uint64_t g_hello_connection = 0;
static uint64_t g_hello_at = 0;
static int g_hello_tries = 0;
static volatile bool g_server_ready = false;
static constexpr int32_t PACK_SIZE = 5;
static constexpr size_t GUM_NAME_MAX = T7_BGB_NAME_MAX;

struct refresh_t
{
    bool wanted;
    int32_t player;
    int32_t count;
    char names[PACK_SIZE][GUM_NAME_MAX];
    int32_t quantities[PACK_SIZE];
};

static constexpr char BGB_RESPONSE[] = "codx_bgb";
static constexpr char BGB_MENU[] = "StartMenu_Main";
static constexpr int32_t QUANTITY_UNKNOWN = -1;
static constexpr int32_t CLIENT_SLOTS = 18;
static constexpr size_t RESPONSE_MAX = 512;

static refresh_t g_refresh = {};
static volatile int g_refresh_lock = 0;

static uint32_t field_hash(const char* name)
{
    uint32_t hash = SCRIPT_HASH_BASIS;

    for (const char* c = name; *c; ++c)
        hash = (hash ^ (uint8_t)tolower((uint8_t)*c)) * SCRIPT_HASH_PRIME;

    return hash * SCRIPT_HASH_PRIME;
}

static uint8_t* variables()
{
    return *(uint8_t**)(game_offset(t7_addr::server::scrVarGlob) + VAR_GLOB_LIST);
}

static uint32_t find_variable(uint32_t parent, uint64_t name)
{
    const uint32_t* const hash = *(const uint32_t* const*)(game_offset(t7_addr::server::scrVarGlob) + VAR_GLOB_HASH);
    uint8_t* const list = variables();

    if (!hash || !list)
        return 0;

    uint32_t id = hash[(uint16_t)((uint32_t)name + VAR_HASH_PARENT * parent) & VAR_HASH_MASK];

    for (uint32_t steps = 0; id && steps < SEARCH_LIMIT; ++steps)
    {
        uint8_t* const entry = list + (size_t)id * VAR_SIZE;

        if (*(const uint32_t*)(entry + VAR_PARENT) == parent && *(const uint64_t*)(entry + VAR_NAME) == name)
            return id;

        id = *(const uint32_t*)(entry + VAR_NEXT);
    }

    return 0;
}

static constexpr size_t VAR_SIBLING = 48;
static constexpr uint32_t TYPE_STRING = 2;

static constexpr char STATS_FIELD[] = "bgb_stats";
static constexpr char STATS_USED_FIELD[] = "bgb_used_this_game";
static constexpr uint32_t STATS_REMAINING_FIELD = 0xE0B06B47u;
static constexpr uint32_t TYPE_INT = 7;
static constexpr uint32_t TYPE_STRUCT = 22;
static constexpr size_t VAR_FIRST_CHILD = 0;
static constexpr size_t VAR_LAST_CHILD = 4;
static constexpr size_t VAR_SIZE_FIELD = 24;
static constexpr int32_t STATS_MAX = 32;
static constexpr int32_t NAME_TYPE = 1;

static uint32_t array_of(uint32_t field)
{
    uint8_t* const entry = variables() + (size_t)field * VAR_SIZE;

    return *(const uint32_t*)(entry + VAR_TYPE) == TYPE_POINTER ? *(const uint32_t*)entry : 0;
}

static int32_t string_children(uint32_t array, uint32_t* ids, int32_t max)
{
    uint8_t* const list = variables();
    int32_t count = 0;
    uint32_t child = array ? *(const uint32_t*)(list + (size_t)array * VAR_SIZE + VAR_FIRST_CHILD) : 0;

    while (child && count < max)
    {
        const uint8_t* const entry = list + (size_t)child * VAR_SIZE;

        if (*(const uint32_t*)(entry + VAR_TYPE) == TYPE_STRING)
            ids[count++] = *(const uint32_t*)entry;

        child = *(const uint32_t*)(entry + VAR_SIBLING);
    }

    return count;
}

static constexpr size_t VAR_PUB_LEVEL = 0x2C;

bool t7_level_int(const char* field, int32_t* value)
{
    uint8_t* const list = variables();
    const uint32_t level = *(const uint32_t*)(game_offset(t7_addr::maps::scrVarPub) + VAR_PUB_LEVEL);

    if (!list || !level)
        return false;

    const uint32_t id = find_variable(level, field_hash(field));

    if (!id || *(const uint32_t*)(list + (size_t)id * VAR_SIZE + VAR_TYPE) != TYPE_INT)
        return false;

    *value = *(const int32_t*)(list + (size_t)id * VAR_SIZE);
    return true;
}

static uint32_t new_variable(uint64_t name, uint32_t parent)
{
    const uint32_t id = ((alloc_variable_t)game_offset(t7_addr::server::ScrVar_AllocVariable))(SCRIPT_INSTANCE, NAME_TYPE, name, parent);

    if (id && parent)
        ((link_child_t)game_offset(t7_addr::server::ScrVar_LinkChild))(SCRIPT_INSTANCE, parent, id);

    return id;
}

static void set_int(uint32_t variable, int32_t value)
{
    uint8_t* const entry = variables() + (size_t)variable * VAR_SIZE;

    *(uint64_t*)entry = (uint32_t)value;
    *(uint32_t*)(entry + VAR_TYPE) = TYPE_INT;
}

bool t7_player_int_field(int32_t entity, const char* field, int32_t value)
{
    const uintptr_t slot = game_offset(t7_addr::server::g_entities) + (size_t)entity * ENTITY_SIZE;

    if (!variables() || !*(const uint64_t*)(slot + ENTITY_CLIENT))
        return false;

    const uint32_t object = ((get_entity_id_t)game_offset(t7_addr::server::ScrVar_GetEntityId))(SCRIPT_INSTANCE, (uint32_t)entity, 0, 0);

    if (!object)
        return false;

    const uint64_t name = field_hash(field);
    uint32_t variable = find_variable(object, name);

    if (!variable)
        variable = new_variable(name, object);

    if (!variable)
        return false;

    set_int(variable, value);
    return true;
}

static bool stats_key_offset(uint32_t stats, const uint32_t* old_ids, int32_t old_count, int64_t* offset)
{
    uint8_t* const list = variables();
    uint32_t child = *(const uint32_t*)(list + (size_t)stats * VAR_SIZE + VAR_FIRST_CHILD);
    bool found = false;

    for (int32_t n = 0; child && n < STATS_MAX; ++n)
    {
        const uint8_t* const entry = list + (size_t)child * VAR_SIZE;
        const uint64_t name = *(const uint64_t*)(entry + VAR_NAME);

        for (int32_t i = 0; i < old_count && !found; ++i)
            if ((uint32_t)name == old_ids[i])
            {
                *offset = (int64_t)(name - old_ids[i]);
                found = true;
            }

        child = *(const uint32_t*)(entry + VAR_SIBLING);
    }

    return found;
}

static void add_megachew_stats(int32_t entity, uint32_t object, int32_t controller, const uint32_t* old_ids, int32_t old_count, const char (*names)[GUM_NAME_MAX], const int32_t* quantities, int32_t count)
{
    const uint32_t field = find_variable(object, field_hash(STATS_FIELD));
    const uint32_t stats = field ? array_of(field) : 0;

    if (!stats)
        return;

    int64_t offset = 0;

    if (!stats_key_offset(stats, old_ids, old_count, &offset))
        return;

    for (int32_t i = 0; i < count; ++i)
    {
        bool consumable = false;
        int32_t quantity = 0;

        if (!t7_loot_gum((uint32_t)controller, names[i], &consumable, &quantity) || !consumable)
            continue;

        if (quantities[i] != QUANTITY_UNKNOWN)
            quantity = quantities[i];

        const uint32_t id = ((get_string_t)game_offset(t7_addr::server::SL_GetStringOfSize))(names[i], 0, (uint32_t)strlen(names[i]) + 1);
        const uint64_t key = (uint64_t)((int64_t)id + offset);

        if (find_variable(stats, key))
            continue;

        const uint32_t slot = new_variable(key, stats);
        const uint32_t record = new_variable(0, 0);

        if (!slot || !record)
            continue;

        uint8_t* const entry = variables() + (size_t)record * VAR_SIZE;

        *(uint32_t*)(entry + VAR_FIRST_CHILD) = 0;
        *(uint32_t*)(entry + VAR_LAST_CHILD) = 0;
        *(uint32_t*)(entry + VAR_TYPE) = TYPE_STRUCT;
        *(uint32_t*)(entry + VAR_SIZE_FIELD) = 0;

        uint8_t* const holder = variables() + (size_t)slot * VAR_SIZE;

        *(uint64_t*)holder = record;
        *(uint32_t*)(holder + VAR_TYPE) = TYPE_POINTER;

        set_int(new_variable(STATS_REMAINING_FIELD, record), quantity);
        set_int(new_variable(field_hash(STATS_USED_FIELD), record), 0);
    }
}

static uint8_t* vm_top()
{
    return *(uint8_t**)(game_offset(t7_addr::server::scrVmPub) + VM_TOP);
}

static bool take_top_array(uint8_t* field)
{
    uint8_t* const top = vm_top();

    if (!top || *(const uint32_t*)(top + VAR_TYPE) != TYPE_POINTER)
        return false;

    const uint32_t array = *(const uint32_t*)top;

    if (!array || *(const uint32_t*)(variables() + (size_t)array * VAR_SIZE + VAR_TYPE) != TYPE_ARRAY)
        return false;

    uint8_t old[VM_VALUE_SIZE];

    memcpy(old, field, VM_VALUE_SIZE);
    memcpy(field, top, VM_VALUE_SIZE);

    *(uint8_t**)(game_offset(t7_addr::server::scrVmPub) + VM_TOP) = top - VM_VALUE_SIZE;
    --*(int32_t*)(game_offset(t7_addr::server::scrVmPub) + VM_IN_PARAMS);

    ((remove_ref_t)game_offset(t7_addr::server::RemoveRefToValue))(SCRIPT_INSTANCE, old);
    return true;
}

static bool refresh_player(int32_t entity, const char (*names)[GUM_NAME_MAX], const int32_t* quantities, int32_t count)
{
    const uintptr_t slot = game_offset(t7_addr::server::g_entities) + (size_t)entity * ENTITY_SIZE;

    if (!*(const uint64_t*)(slot + ENTITY_CLIENT))
        return false;

    const uint32_t object = ((get_entity_id_t)game_offset(t7_addr::server::ScrVar_GetEntityId))(SCRIPT_INSTANCE, (uint32_t)entity, 0, 0);

    if (!object)
        return false;

    const uint32_t pack = find_variable(object, field_hash(PACK_FIELD));
    const uint32_t shuffle = find_variable(object, field_hash(SHUFFLE_FIELD));

    if (!pack)
        return false;

    if (*(const int32_t*)(game_offset(t7_addr::server::scrVmPub) + VM_OUT_PARAMS) != 0)
        return false;

    uint32_t old_ids[PACK_SIZE * 2] = {};
    const int32_t old_count = string_children(array_of(pack), old_ids, PACK_SIZE * 2);

    ((make_array_t)game_offset(t7_addr::server::Scr_MakeArray))(SCRIPT_INSTANCE);

    for (int32_t i = 0; i < count; ++i)
    {
        ((add_string_t)game_offset(t7_addr::server::Scr_AddString))(SCRIPT_INSTANCE, names[i]);
        ((add_array_t)game_offset(t7_addr::server::Scr_AddArray))(SCRIPT_INSTANCE);
    }

    if (!take_top_array(variables() + (size_t)pack * VAR_SIZE))
    {
        log_warning("bgb", "The new GobbleGum pack could not be used in this match.");
        return false;
    }

    add_megachew_stats(entity, object, 0, old_ids, old_count, names, quantities, count);

    if (shuffle)
    {
        ((make_array_t)game_offset(t7_addr::server::Scr_MakeArray))(SCRIPT_INSTANCE);
        take_top_array(variables() + (size_t)shuffle * VAR_SIZE);
    }

    return true;
}

static bool hosting();

bool t7_bgb_server_reply(const char* text)
{
    if (!text || !strstr(text, BGB_READY))
        return false;

    g_server_ready = true;
    return true;
}

static void say_hello()
{
    const uint64_t connection = t7_join_in_match();

    if (!connection)
    {
        g_hello_connection = 0;
        return;
    }

    if (connection != g_hello_connection)
    {
        g_hello_connection = connection;
        g_hello_at = sceKernelGetProcessTime() + HELLO_FIRST_US;
        g_hello_tries = 0;
        g_server_ready = false;
    }

    const uint64_t now = sceKernelGetProcessTime();

    if (g_server_ready || g_hello_tries >= HELLO_TRIES || now < g_hello_at)
        return;

    const int32_t mode = *(const int32_t*)game_offset(t7_addr::console::sessionModeState) & t7_cmd::SESSION_MODE_BITS;

    if (mode != t7_cmd::SESSION_MODE_ZM)
        return;

    char lua[160];

    snprintf(lua, sizeof(lua), "Engine.SendMenuResponse(0,\"%s\",\"%s\")", BGB_MENU, BGB_HELLO);

    if (!t7_lua_run(lua))
        return;

    g_hello_at = now + HELLO_EVERY_US;
    ++g_hello_tries;
}

static void show_server_state()
{
    const bool usable = hosting() || (t7_join_in_match() && g_server_ready);

    if (!g_server_dvar)
    {
        if (!t7_dvar_register_bool(BGB_SERVER_DVAR, usable))
            return;

        g_server_dvar = t7_dvar_find(BGB_SERVER_DVAR);
        g_server_shown = usable ? 1 : 0;
        return;
    }

    if ((usable ? 1 : 0) == g_server_shown)
        return;

    g_server_shown = usable ? 1 : 0;
    t7_dvar_set_bool(g_server_dvar, usable);
}

void t7_bgb_frame()
{
    say_hello();
    show_server_state();

    if (!g_menu_dvar_made && t7_lui_kept_missing() == 0)
    {
        g_menu_dvar_made = true;

        if (!t7_dvar_register_bool(BGB_MENU_DVAR, true))
            log_warning("bgb", "The GobbleGum Packs button is missing from the pause menu.");
    }

    if (!g_refresh.wanted)
        return;

    spin_lock(&g_refresh_lock);
    const refresh_t request = g_refresh;
    g_refresh.wanted = false;
    spin_unlock(&g_refresh_lock);

    if (request.player >= 0 && request.player < CLIENT_SLOTS && request.count == PACK_SIZE)
        refresh_player(request.player, request.names, request.quantities, request.count);
}

static bool hosting()
{
    const uintptr_t running = *(const uintptr_t*)game_offset(t7_addr::client::dvarSvRunning);

    return running && t7_dvar_get_bool(running);
}

static void queue_request(const refresh_t& request)
{
    spin_lock(&g_refresh_lock);
    g_refresh = request;
    g_refresh.wanted = true;
    spin_unlock(&g_refresh_lock);
}

bool t7_bgb_request(int32_t player, const char (*names)[T7_BGB_NAME_MAX], int32_t count)
{
    if (count != PACK_SIZE)
        return false;

    refresh_t request = {};

    request.player = player;
    request.count = count;

    for (int32_t i = 0; i < count; ++i)
        str_copy(request.names[i], sizeof(request.names[i]), names[i]);

    for (int32_t i = 0; i < PACK_SIZE; ++i)
    {
        bool consumable = false;
        int32_t quantity = 0;

        request.quantities[i] = t7_loot_gum((uint32_t)request.player, request.names[i], &consumable, &quantity) && consumable ? quantity : QUANTITY_UNKNOWN;
    }

    if (hosting())
    {
        queue_request(request);
        return true;
    }

    char response[RESPONSE_MAX];
    size_t used = (size_t)snprintf(response, sizeof(response), "%s", BGB_RESPONSE);

    for (int32_t i = 0; i < PACK_SIZE; ++i)
        used += (size_t)snprintf(response + used, used < sizeof(response) ? sizeof(response) - used : 0, ",%s:%d", request.names[i], request.quantities[i]);

    if (used >= sizeof(response))
        return true;

    char lua[RESPONSE_MAX + 128];

    snprintf(lua, sizeof(lua), "Engine.SendMenuResponse(%d,\"%s\",\"%s\")", request.player, BGB_MENU, response);
    t7_lua_run(lua);
    return true;
}

bool t7_bgb_remote(int32_t client, const char* response)
{
    if (response && !strcmp(response, BGB_HELLO))
    {
        const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);

        if (clients && client >= 0 && client < CLIENT_SLOTS)
            ((t7_cmd::send_command_t)game_offset(t7_addr::server::SV_GameSendServerCommand))(clients + t7_cmd::SERVER_CLIENT_SIZE * (uintptr_t)client, 0, "%c \"%c%s\"", t7_cmd::GAME_MESSAGE, t7_cmd::LITERAL_TEXT, BGB_READY);

        return true;
    }

    if (!response || strncmp(response, BGB_RESPONSE, sizeof(BGB_RESPONSE) - 1) || response[sizeof(BGB_RESPONSE) - 1] != ',')
        return false;

    if (client < 0 || client >= CLIENT_SLOTS)
        return true;

    refresh_t request = {};
    const char* at = response + sizeof(BGB_RESPONSE);

    request.player = client;

    while (*at && request.count < PACK_SIZE)
    {
        size_t length = 0;

        while (at[length] && at[length] != ':' && at[length] != ',')
            ++length;

        if (!length || length >= GUM_NAME_MAX)
            return true;

        memcpy(request.names[request.count], at, length);
        request.names[request.count][length] = 0;
        at += length;
        request.quantities[request.count] = QUANTITY_UNKNOWN;

        if (*at == ':')
            request.quantities[request.count] = (int32_t)strtol(at + 1, (char**)&at, 10);

        ++request.count;

        while (*at && *at != ',')
            ++at;

        if (*at == ',')
            ++at;
    }

    if (request.count == PACK_SIZE)
        queue_request(request);

    return true;
}
