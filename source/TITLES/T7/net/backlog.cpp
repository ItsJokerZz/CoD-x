#include "TITLES/T7/includes.hpp"

static constexpr size_t CONNECTION_STRIDE = 152448;
static constexpr size_t CONN_SERVER_COMMANDS = 17740;
static constexpr int32_t RING_COUNT = 128;
static constexpr size_t RING_TEXT = 1024;
static constexpr int32_t KEPT_COUNT = 16384;
static constexpr int32_t NONE = INT32_MIN;
static constexpr uint8_t JMP_SHORT = 0xEB;

struct kept_t
{
    int32_t number;
    char    text[];
};

struct backlog_t
{
    kept_t** kept;
    int32_t  arrived;
    int32_t  executed;
    int32_t  count;
    int32_t  most;
};

static uintptr_t g_base = 0;
static backlog_t g_backlogs[LOCAL_PLAYERS] = {};

static backlog_t* backlog_of(uintptr_t offset)
{
    return offset % CONNECTION_STRIDE == 0 && offset / CONNECTION_STRIDE < LOCAL_PLAYERS ? &g_backlogs[offset / CONNECTION_STRIDE] : nullptr;
}

static void forget(backlog_t* backlog, int32_t slot)
{
    if (!backlog->kept || !backlog->kept[slot])
        return;

    codx_free(backlog->kept[slot]);
    backlog->kept[slot] = nullptr;
    --backlog->count;
}

static void start_over(backlog_t* backlog)
{
    for (int32_t i = 0; i < KEPT_COUNT && backlog->count; ++i)
        forget(backlog, i);

    backlog->executed = NONE;
    backlog->most = 0;
}

static void keep(backlog_t* backlog, int32_t number, const char* text)
{
    if (!backlog->kept)
    {
        backlog->kept = (kept_t**)codx_malloc(KEPT_COUNT * sizeof(kept_t*));

        if (!backlog->kept)
            return;

        memset(backlog->kept, 0, KEPT_COUNT * sizeof(kept_t*));
    }

    const int32_t slot = number & (KEPT_COUNT - 1);
    const size_t length = strnlen(text, RING_TEXT - 1);

    forget(backlog, slot);

    kept_t* const entry = (kept_t*)codx_malloc(sizeof(kept_t) + length + 1);

    if (!entry)
        return;

    entry->number = number;
    memcpy(entry->text, text, length);
    entry->text[length] = 0;
    backlog->kept[slot] = entry;

    if (++backlog->count > backlog->most)
        backlog->most = backlog->count;
}

static uintptr_t ServerCommandStore_mid(hook_context_t* context)
{
    backlog_t* const backlog = backlog_of(context->r9);
    const int32_t number = (int32_t)context->rdi;

    if (!backlog)
        return 0;

    if (number != backlog->arrived + 1)
        start_over(backlog);

    backlog->arrived = number;

    const int32_t lost = number - RING_COUNT;

    if (lost > backlog->executed)
        keep(backlog, lost, (const char*)(context->rcx + context->r9 + CONN_SERVER_COMMANDS + (size_t)(number & (RING_COUNT - 1)) * RING_TEXT));

    return 0;
}

static uintptr_t ServerCommandRead_mid(hook_context_t* context)
{
    const int32_t number = (int32_t)context->rdx;
    backlog_t* const backlog = backlog_of(context->rcx - *(const uintptr_t*)(g_base + t7_addr::client::connections));

    context->r15 = context->rcx + context->rax + CONN_SERVER_COMMANDS;

    if (!backlog)
        return g_base + t7_addr::client::ServerCommandRead_next;

    backlog->executed = number;

    if (backlog->count)
        forget(backlog, (number - 1) & (KEPT_COUNT - 1));

    if (backlog->arrived - RING_COUNT < number || number > backlog->arrived)
    {
        if (backlog->most)
        {
            log_info("join", "The match caught up with %d server command(s) that came in while it was loading.", backlog->most);
            start_over(backlog);
            backlog->executed = number;
        }

        return g_base + t7_addr::client::ServerCommandRead_next;
    }

    const kept_t* const entry = backlog->kept ? backlog->kept[number & (KEPT_COUNT - 1)] : nullptr;

    context->r15 = (uint64_t)(entry && entry->number == number ? entry->text : "");

    return g_base + t7_addr::client::ServerCommandRead_next;
}

bool t7_backlog_install()
{
    g_base = (uintptr_t)get_base_address();

    for (backlog_t& backlog : g_backlogs)
        backlog.executed = NONE;

    if (!hook_mid("ServerCommandStore", g_base + t7_addr::client::ServerCommandStore, ServerCommandStore_mid) ||
        !hook_mid("ServerCommandRead", g_base + t7_addr::client::ServerCommandRead, ServerCommandRead_mid))
        return false;

    return patch_value<uint8_t>(g_base + t7_addr::client::ServerCommand_cycledOutBranch, JMP_SHORT);
}
