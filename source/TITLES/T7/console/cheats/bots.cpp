#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using add_test_client_t = void (*)();
using remove_ref_t = void (*)(uint32_t, uintptr_t);
using drop_client_t = void (*)(uintptr_t, const char*, bool, bool);

static constexpr uintptr_t VM_OUT_COUNT = 48;
static constexpr char KICK_REASON[] = "EXE_PLAYERKICKED";

volatile int g_bots_wanted = 0;
volatile int g_bots_unwanted = 0;

static bool add_one_bot()
{
    const uintptr_t vm = game_offset(t7_addr::server::scrVmPub);
    uintptr_t* const top = (uintptr_t*)(vm + VM_TOP);
    uint32_t* const out_count = (uint32_t*)(vm + VM_OUT_COUNT);
    uint32_t* const in_count = (uint32_t*)(vm + VM_PARAMS);
    const uintptr_t top_before = *top;
    const uint32_t out_before = *out_count;
    const uint32_t in_before = *in_count;

    *in_count = 0;
    ((add_test_client_t)game_offset(t7_addr::server::GScr_AddTestClient))();

    const bool added = *top != top_before;

    while (*top > top_before && *out_count > out_before)
    {
        const uintptr_t value = *top;

        *top -= VALUE_SIZE;
        --*out_count;
        ((remove_ref_t)game_offset(t7_addr::server::RemoveRefToValue))(0, value);
    }

    *in_count = in_before;
    return added;
}

static void run_bot_removal()
{
    int unwanted = g_bots_unwanted;

    if (!unwanted)
        return;

    g_bots_unwanted = 0;

    const console_reply_t reply;

    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);
    int removed = 0;

    for (int i = CLIENT_SLOTS - 1; clients && i >= 0 && removed < unwanted; --i)
    {
        const uintptr_t ent = player_entity(i);

        if (!*(const uint64_t*)(ent + ENTITY_CLIENT) || !*(const uint64_t*)(ent + ENTITY_BOT_POINTER))
            continue;

        ((drop_client_t)game_offset(t7_addr::client::SV_DropClient))(clients + SERVER_CLIENT_SIZE * (uintptr_t)i, KICK_REASON, true, true);
        ++removed;
    }

    log_info("removeBot", "Removed %d bots.", removed);
}

void run_bots()
{
    run_bot_removal();

    int wanted = g_bots_wanted;

    if (!wanted)
        return;

    g_bots_wanted = 0;

    const console_reply_t reply;

    int added = 0;

    while (wanted-- > 0 && add_one_bot())
        ++added;

    if (added)
        log_info("spawnBot", "Added %d bots.", added);
    else
        log_warning("spawnBot", "No bots added, the server is full or bots are not allowed here.");
}
}
