#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
static constexpr size_t DVAR_SPAN = 96;
static constexpr size_t MESSAGE_SIZE = 256;
static constexpr size_t CLIENT_SPAN = 0x16B48;

volatile int g_command_player = -1;

static char g_message[CLIENT_SLOTS][MESSAGE_SIZE] = {};
static volatile bool g_message_ready[CLIENT_SLOTS] = {};

uint8_t* dvar_at(uintptr_t offset)
{
    const uintptr_t slot = game_offset(offset);

    if (!readable(slot, sizeof(uintptr_t)))
        return nullptr;

    const uintptr_t dvar = *(const uintptr_t*)slot;

    return dvar && writable(dvar, DVAR_SPAN) ? (uint8_t*)dvar : nullptr;
}

bool server_running()
{
    const uintptr_t running = *(const uintptr_t*)game_offset(t7_addr::client::dvarSvRunning);

    return running && t7_dvar_get_bool(running);
}

bool hosting(const char* tag)
{
    if (server_running())
        return true;

    log_error(tag, "You are not hosting a match.");
    return false;
}

uintptr_t player_entity(int entity)
{
    return game_offset(t7_addr::server::g_entities) + ENTITY_SIZE * (size_t)entity;
}

uintptr_t entity_client(int entity)
{
    const uintptr_t ent = player_entity(entity);

    if (!readable(ent + ENTITY_CLIENT, sizeof(uintptr_t)))
        return 0;

    const uintptr_t client = *(const uintptr_t*)(ent + ENTITY_CLIENT);

    return client && writable(client, CLIENT_SPAN) ? client : 0;
}

int command_player()
{
    if (g_command_player >= 0)
        return g_command_player;

    return console_player() < 0 ? 0 : console_player();
}

int32_t* health_of(int entity)
{
    return (int32_t*)(player_entity(entity) + ENTITY_HEALTH);
}

void game_message(int entity, const char* tag, const char* text)
{
    log_info(tag, "%s", text);

    if (entity < 0 || entity >= CLIENT_SLOTS || g_message_ready[entity])
        return;

    str_copy(g_message[entity], sizeof(g_message[entity]), text);
    __sync_synchronize();
    g_message_ready[entity] = true;
}

void send_message(int entity)
{
    if (!g_message_ready[entity])
        return;

    char command[MESSAGE_SIZE + 8];

    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);

    if (clients)
    {
        snprintf(command, sizeof(command), "%c \"%c%s\"", GAME_MESSAGE, LITERAL_TEXT, g_message[entity]);
        ((send_command_t)game_offset(t7_addr::server::SV_GameSendServerCommand))(clients + SERVER_CLIENT_SIZE * (uintptr_t)entity, 0, "%s", command);
    }
    __sync_synchronize();
    g_message_ready[entity] = false;
}
}
