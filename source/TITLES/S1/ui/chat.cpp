#include "TITLES/S1/includes.hpp"

static constexpr int CMD_ARGS_COUNT = 17;
static constexpr int CMD_ARGS_VALUES = 13;
static constexpr size_t SERVER_COMMAND_SIZE = 1024;
static constexpr char CHAT_COMMAND[] = "T";

using server_command_t = uint64_t (*)(uint32_t local_client);

static uintptr_t g_base = 0;
static void* CG_DeployServerCommand_s = nullptr;

static const char* command_arg(int index)
{
    const uintptr_t args = g_base + s1_addr::console::cmd_args;
    const int nesting = *(const int32_t*)args;

    if (*(const int32_t*)(args + sizeof(int32_t) * (size_t)(nesting + CMD_ARGS_COUNT)) <= index)
        return nullptr;

    const char* const* const values = *(const char* const* const*)(args + sizeof(uintptr_t) * (size_t)(nesting + CMD_ARGS_VALUES));

    return values ? values[index] : nullptr;
}

static uint64_t CG_DeployServerCommand_d(uint32_t local_client)
{
    const char* const command = command_arg(0);

    if (command && !strcmp(command, CHAT_COMMAND))
    {
        const char* const text = command_arg(1);

        if (text && strnlen(text, SERVER_COMMAND_SIZE) < SERVER_COMMAND_SIZE)
            iw_chat_receive(text);
    }

    return ((server_command_t)CG_DeployServerCommand_s)(local_client);
}

bool s1_chat_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(CG_DeployServerCommand, g_base + s1_addr::client::CG_DeployServerCommand);

    if (!hooked)
        printf("[chat] server chat lines are not shown, the command hook failed\n");

    return hooked;
}
