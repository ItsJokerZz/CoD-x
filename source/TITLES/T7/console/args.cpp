#include "TITLES/T7/includes.hpp"

static constexpr size_t THREAD_ARGS = 584;
static constexpr size_t THREAD_ARGS_POINTER = 24;
static constexpr int ARGS_LOCAL_CLIENT = 1;
static constexpr int ARGS_COUNT = 25;
static constexpr int ARGS_VALUES = 34;

static void read_args(const int32_t* args, t7_game_args_t* out)
{
    const int nesting = args[0];

    out->count = args[nesting + ARGS_COUNT];
    out->local = args[nesting + ARGS_LOCAL_CLIENT];
    out->values = *(const char* const* const*)&args[2 * nesting + ARGS_VALUES];
}

bool t7_game_args(t7_game_args_t* out)
{
    const uintptr_t thread = thread_pointer();
    const uintptr_t block = thread ? *(const uintptr_t*)(thread - THREAD_ARGS) : 0;
    const int32_t* const args = block ? *(int32_t* const*)(block + THREAD_ARGS_POINTER) : nullptr;

    if (!args || args[0] < 0)
        return false;

    read_args(args, out);
    return out->values != nullptr;
}

const char* t7_server_arg(int index)
{
    t7_game_args_t args;

    read_args((const int32_t*)game_offset(t7_addr::server::sv_cmd_args), &args);

    return index < args.count && args.values ? args.values[index] : nullptr;
}
