#include "TITLES/IW6/includes.hpp"

static constexpr size_t CONNECTION_STRIDE = 333320;
static constexpr size_t SERVER_COMMANDS = 131396;
static constexpr uint32_t SERVER_COMMAND_MASK = 0x7F;
static constexpr uint32_t SERVER_COMMAND_SHIFT = 10;
static constexpr size_t SERVER_COMMAND_SIZE = 1 << SERVER_COMMAND_SHIFT;
static constexpr char CHAT_COMMAND = 'T';

using server_command_t = uint64_t (*)(uint32_t local_client, int32_t sequence, int32_t a3, int64_t a4, int32_t a5, int32_t a6);

static uintptr_t g_base = 0;
static void* CG_DeployServerCommand_s = nullptr;

static uint64_t CG_DeployServerCommand_d(uint32_t local_client, int32_t sequence, int32_t a3, int64_t a4, int32_t a5, int32_t a6)
{
    const uintptr_t connection = *(const uintptr_t*)(g_base + iw6_addr::net::clientConnection);

    if (connection)
    {
        const char* const command = (const char*)(connection + CONNECTION_STRIDE * local_client + SERVER_COMMANDS + ((size_t)((uint32_t)sequence & SERVER_COMMAND_MASK) << SERVER_COMMAND_SHIFT));

        if (command[0] == CHAT_COMMAND && (command[1] == ' ' || command[1] == 0) && strnlen(command, SERVER_COMMAND_SIZE) < SERVER_COMMAND_SIZE)
            iw_chat_receive(command + 1);
    }

    return ((server_command_t)CG_DeployServerCommand_s)(local_client, sequence, a3, a4, a5, a6);
}

bool iw6_chat_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(CG_DeployServerCommand, g_base + iw6_addr::client::CG_DeployServerCommand);

    if (!hooked)
        printf("[chat] server chat lines are NOT shown, the command hook failed\n");

    return hooked;
}
