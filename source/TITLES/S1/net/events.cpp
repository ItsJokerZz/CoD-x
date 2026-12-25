#include "TITLES/S1/includes.hpp"

static constexpr uint32_t PC_EVENT_GAP_START = 64;
static constexpr uint32_t PC_EVENT_GAP_SIZE = 4;
static constexpr uint32_t PC_EVENT_COUNT = 199;
static constexpr uint32_t CONSOLE_EVENT_COUNT = PC_EVENT_COUNT + PC_EVENT_GAP_SIZE;
static constexpr uint32_t ENTITY_TYPE_EVENTS = 20;

static void* CG_EntityEvent_s = nullptr;
static uintptr_t g_base = 0;
static bool g_pc = false;
static bool g_saved = false;
static uint32_t g_console_bits[CONSOLE_EVENT_COUNT];
static uint32_t g_pc_bits[CONSOLE_EVENT_COUNT];

uint32_t s1_events_to_pc(uint32_t event)
{
    if (!g_pc || event < PC_EVENT_GAP_START + PC_EVENT_GAP_SIZE || event >= CONSOLE_EVENT_COUNT)
        return event;

    return event - PC_EVENT_GAP_SIZE;
}

static bool swap_parm_bits(bool pc)
{
    uint32_t* const table = (uint32_t*)(g_base + s1_addr::net::eventParmBits);

    if (!g_saved)
    {
        memcpy(g_console_bits, table, sizeof(g_console_bits));

        for (uint32_t i = 0; i < CONSOLE_EVENT_COUNT; ++i)
            g_pc_bits[i] = i < PC_EVENT_GAP_START ? g_console_bits[i] : (i < PC_EVENT_COUNT ? g_console_bits[i + PC_EVENT_GAP_SIZE] : 0);

        g_saved = true;
    }

    return patch_code((uintptr_t)table, pc ? g_pc_bits : g_console_bits, sizeof(g_console_bits));
}

uint32_t s1_events_from_pc(uint32_t event)
{
    if (!g_pc || event < PC_EVENT_GAP_START || event >= PC_EVENT_COUNT)
        return event;

    return event + PC_EVENT_GAP_SIZE;
}

uint8_t s1_events_type_from_pc(uint8_t type)
{
    if (!g_pc || type < ENTITY_TYPE_EVENTS)
        return type;

    return (uint8_t)(ENTITY_TYPE_EVENTS + s1_events_from_pc(type - ENTITY_TYPE_EVENTS));
}

uint8_t s1_events_type_to_pc(uint8_t type)
{
    if (!g_pc || type < ENTITY_TYPE_EVENTS)
        return type;

    return (uint8_t)(ENTITY_TYPE_EVENTS + s1_events_to_pc(type - ENTITY_TYPE_EVENTS));
}

static uint64_t CG_EntityEvent_d(HOOK_ARGS)
{
    if (g_pc && (uint32_t)a3 >= CONSOLE_EVENT_COUNT)
        return 0;

    return ((hook_passthrough_t)CG_EntityEvent_s)(HOOK_FORWARD);
}

void s1_events_pc(bool on)
{
    g_pc = on;

    if (!swap_parm_bits(on))
        log_warning("connect", "the game events could not be switched to the %s format", on ? "PC" : "console");
}

bool s1_events_install()
{
    g_base = (uintptr_t)get_base_address();

    return HOOK(CG_EntityEvent, g_base + s1_addr::net::CG_EntityEvent);
}
