#include "TITLES/S1/includes.hpp"

static constexpr int BIND_COMMANDS_CONSOLE = 43;
static constexpr size_t CG_SNAPSHOT = 20456;
static constexpr size_t PS_ACTION_SLOT_TYPE = 7880;
static constexpr size_t PS_ACTION_SLOT_PARAM = 7896;
static constexpr size_t PS_PC_ACTION_SLOT_PARAM = 20352;
static constexpr size_t PS_PC_ACTION_SLOT_TYPE = 20368;
static constexpr int ACTION_SLOTS_CONSOLE = 4;
static constexpr int ACTION_SLOTS_PC_EXTRA = 4;
static constexpr int ACTION_SLOT_RIGHT = 3;
static constexpr uint32_t ACTION_SLOT_WEAPON = 1;
static constexpr int STREAK_SLOTS = ACTION_SLOTS_PC_EXTRA + 1;
static constexpr int STREAK_GIMME = 0;

static const char* const BIND_COMMANDS_PC[] = {
    "", "+attack", "-attack", "+melee", "-melee", "+frag", "-frag", "+smoke", "-smoke", "+breath_sprint", "-breath_sprint",
    "+usereload", "-usereload", "+speed_throw", "-speed_throw", "+actionslot 1", "-actionslot 1", "+actionslot 2",
    "-actionslot 2", "+actionslot 3", "-actionslot 3", "+actionslot 4", "-actionslot 4", "+actionslot 5", "-actionslot 5",
    "+actionslot 6", "-actionslot 6", "+actionslot 7", "-actionslot 7", "+actionslot 8", "-actionslot 8", "+stance", "-stance",
    "+gostand", "-gostand", "+melee_zoom", "-melee_zoom", "+changezoom", "-changezoom", "+ads_akimbo_accessible",
    "-ads_akimbo_accessible", "+attack_akimbo_accessible", "-attack_akimbo_accessible", "+melee_breath", "-melee_breath",
    "+sprint_zoom", "-sprint_zoom", "+forward", "-forward", "+back", "-back", "+moveleft", "-moveleft", "+moveright",
    "-moveright", "+movedown", "-movedown", "+left", "-left", "+right", "-right", "+lookup", "-lookup", "+lookdown", "-lookdown",
    "+strafe", "-strafe", "+holdbreath", "-holdbreath", "+activate", "-activate", "+reload", "-reload", "+prone", "-prone",
    "+mlook", "-mlook", "+toggleads_throw", "-toggleads_throw", "+sprint", "-sprint", "+scores", "-scores", "+talk", "-talk",
    "+togglecrouch", "-togglecrouch", "togglemenu", "weapnext", "pause", "chatmodepublic", "chatmodeteam", "weapprev",
    "centerview", "toggleprone", "goprone", "gocrouch", "toggleads", "leaveads", "vote yes", "vote no", "screenshotJpeg",
    "togglescores", "skip"
};

using send_bind_notify_t = int64_t (*)(int64_t client, int64_t binding, int64_t down);
using exec_binding_t = int64_t (*)(int64_t client, int64_t binding, int64_t key, int64_t time);
using cbuf_add_text_t = void (*)(int32_t client, const char* text);

static uintptr_t g_base = 0;
static void* CL_SendBindNotify_s = nullptr;
static void* CL_ExecBinding_s = nullptr;
static int8_t g_bind_to_pc[BIND_COMMANDS_CONSOLE] = {};
static int g_slot_bind[ACTION_SLOTS_CONSOLE][2] = {};
static int g_pc_slot_bind[ACTION_SLOTS_PC_EXTRA][2] = {};
static int g_slot_held[ACTION_SLOTS_CONSOLE] = { -1, -1, -1, -1 };
static int g_bind_override = -1;
static bool g_binds_ready = false;
static int g_ks_select = -1;
static uint32_t g_ks_mask = 0;
static uint32_t g_ks_cycles = 0;
static char g_ks_published[32] = "-";

static int pc_bind_index(const char* name)
{
    for (int pc = 0; pc < (int)(sizeof(BIND_COMMANDS_PC) / sizeof(BIND_COMMANDS_PC[0])); pc++)
        if (!strcmp(name, BIND_COMMANDS_PC[pc]))
            return pc;

    return -1;
}

static bool build_binds()
{
    const char* const* console = (const char* const*)(g_base + s1_addr::console::bindCommands);
    char name[32];
    int matched = 0;
    int slots = 0;

    for (int i = 0; i < BIND_COMMANDS_CONSOLE; i++)
    {
        g_bind_to_pc[i] = -1;

        if (!console[i])
            continue;

        const int pc = pc_bind_index(console[i]);

        if (pc >= 0)
        {
            g_bind_to_pc[i] = (int8_t)pc;
            matched++;
        }
    }

    for (int slot = 0; slot < ACTION_SLOTS_CONSOLE; slot++)
    {
        for (int release = 0; release < 2; release++)
        {
            snprintf(name, sizeof(name), "%cactionslot %d", release ? '-' : '+', slot + 1);
            g_slot_bind[slot][release] = -1;

            for (int i = 0; i < BIND_COMMANDS_CONSOLE; i++)
            {
                if (console[i] && !strcmp(console[i], name))
                {
                    g_slot_bind[slot][release] = i;
                    slots++;
                    break;
                }
            }
        }
    }

    for (int extra = 0; extra < ACTION_SLOTS_PC_EXTRA; extra++)
    {
        for (int release = 0; release < 2; release++)
        {
            snprintf(name, sizeof(name), "%cactionslot %d", release ? '-' : '+', ACTION_SLOTS_CONSOLE + extra + 1);
            g_pc_slot_bind[extra][release] = pc_bind_index(name);

            if (g_pc_slot_bind[extra][release] > 0)
                slots++;
        }
    }

    if (matched != BIND_COMMANDS_CONSOLE || slots != (ACTION_SLOTS_CONSOLE + ACTION_SLOTS_PC_EXTRA) * 2)
        printf("[streaks] only %d of %d binds and %d of %d action slots match the PC bind list, PC server scorestreaks are off\n", matched, BIND_COMMANDS_CONSOLE, slots, (ACTION_SLOTS_CONSOLE + ACTION_SLOTS_PC_EXTRA) * 2);

    return matched == BIND_COMMANDS_CONSOLE && slots == (ACTION_SLOTS_CONSOLE + ACTION_SLOTS_PC_EXTRA) * 2;
}

static uint32_t pc_extra_slot(size_t base, int extra)
{
    return s1_netfields_pc_value(base + sizeof(uint32_t) * (size_t)extra);
}

static uint32_t console_slot_type(const uint8_t* ps, int slot)
{
    return *(const uint32_t*)(ps + PS_ACTION_SLOT_TYPE + sizeof(uint32_t) * (size_t)slot);
}

static uint32_t streak_mask(const uint8_t* ps)
{
    uint32_t mask = console_slot_type(ps, ACTION_SLOT_RIGHT) == ACTION_SLOT_WEAPON ? 1u << STREAK_GIMME : 0;

    for (int extra = 0; extra < ACTION_SLOTS_PC_EXTRA; extra++)
        if (pc_extra_slot(PS_PC_ACTION_SLOT_TYPE, extra) == ACTION_SLOT_WEAPON)
            mask |= 1u << (extra + 1);

    return mask;
}

static int streak_highest(uint32_t mask)
{
    for (int streak = STREAK_SLOTS - 1; streak >= 0; streak--)
        if (mask & (1u << streak))
            return streak;

    return -1;
}

static int streak_count(uint32_t mask)
{
    int count = 0;

    for (int streak = 0; streak < STREAK_SLOTS; streak++)
        count += (mask >> streak) & 1;

    return count;
}

static void streak_track(const uint8_t* ps)
{
    const uint32_t mask = streak_mask(ps);
    const uint32_t added = mask & ~g_ks_mask;
    const bool kept = g_ks_select >= 0 && (mask & (1u << g_ks_select));
    const bool was_in_use = kept && g_ks_mask == (1u << g_ks_select);

    if (added && !was_in_use)
        g_ks_select = streak_highest(added);
    else if (!kept)
        g_ks_select = streak_highest(mask);

    g_ks_mask = mask;
}

static void streak_cycle(int step)
{
    if (g_ks_select < 0 || streak_count(g_ks_mask) < 2)
        return;

    int streak = g_ks_select;

    do
        streak = (streak + step + STREAK_SLOTS) % STREAK_SLOTS;
    while (!(g_ks_mask & (1u << streak)));

    g_ks_select = streak;
    g_ks_cycles++;
}

static void streak_publish(const char* value)
{
    if (!strcmp(value, g_ks_published))
        return;

    snprintf(g_ks_published, sizeof(g_ks_published), "%s", value);

    char line[64];
    snprintf(line, sizeof(line), "set codx_ks_selected \"%s\"\n", value);
    ((cbuf_add_text_t)(g_base + s1_addr::console::Cbuf_AddText))(0, line);
}

static uint8_t* local_cg()
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + s1_addr::client::cgArray);

    if (!clients || !*(const uintptr_t*)(clients + CG_SNAPSHOT))
        return nullptr;

    return (uint8_t*)clients;
}

void s1_streaks_frame()
{
    if (!g_base || !g_binds_ready)
        return;

    uint8_t* const ps = s1_netfields_pc_active() ? local_cg() : nullptr;

    if (!ps)
    {
        g_ks_select = -1;
        g_ks_mask = 0;
        streak_publish("");
        return;
    }

    streak_track(ps);

    char value[32];
    snprintf(value, sizeof(value), "%d %u", g_ks_select, g_ks_cycles);
    streak_publish(value);
}

static int streak_slot_for(const uint8_t* ps, int slot)
{
    int extra = -1;

    if (iw_kbm_active())
    {
        if (slot == 0 || slot == 1)
            extra = slot;
        else if (slot == ACTION_SLOT_RIGHT && console_slot_type(ps, ACTION_SLOT_RIGHT) != ACTION_SLOT_WEAPON)
            extra = ACTION_SLOTS_PC_EXTRA - 1;
    }
    else if (slot == ACTION_SLOT_RIGHT)
    {
        streak_track(ps);

        if (g_ks_select > STREAK_GIMME)
            extra = g_ks_select - 1;
    }

    if (extra < 0 || pc_extra_slot(PS_PC_ACTION_SLOT_TYPE, extra) != ACTION_SLOT_WEAPON)
        return -1;

    return extra;
}

static int64_t CL_ExecBinding_d(int64_t client, int64_t binding, int64_t key, int64_t time)
{
    const exec_binding_t original = (exec_binding_t)CL_ExecBinding_s;
    uint8_t* const ps = s1_netfields_pc_active() && client == 0 ? local_cg() : nullptr;
    int slot = -1;
    int release = 0;

    for (int i = 0; ps && i < ACTION_SLOTS_CONSOLE && slot < 0; i++)
    {
        for (int r = 0; r < 2; r++)
        {
            if (g_slot_bind[i][r] == binding)
            {
                slot = i;
                release = r;
                break;
            }
        }
    }

    if (slot < 0)
        return original(client, binding, key, time);

    if (!release && (slot == 0 || slot == 1) && !iw_kbm_active() && console_slot_type(ps, slot) != ACTION_SLOT_WEAPON)
    {
        streak_track(ps);
        streak_cycle(slot == 0 ? 1 : -1);
        return original(client, binding, key, time);
    }

    const int extra = release ? g_slot_held[slot] : streak_slot_for(ps, slot);

    g_slot_held[slot] = release ? -1 : extra;

    if (extra < 0)
        return original(client, binding, key, time);

    uint32_t* const type = (uint32_t*)(ps + PS_ACTION_SLOT_TYPE + sizeof(uint32_t) * (size_t)slot);
    uint32_t* const param = (uint32_t*)(ps + PS_ACTION_SLOT_PARAM + sizeof(uint32_t) * (size_t)slot);
    const uint32_t saved_type = *type;
    const uint32_t saved_param = *param;

    *type = pc_extra_slot(PS_PC_ACTION_SLOT_TYPE, extra);
    *param = pc_extra_slot(PS_PC_ACTION_SLOT_PARAM, extra);
    g_bind_override = g_pc_slot_bind[extra][release];

    const int64_t result = original(client, binding, key, time);

    g_bind_override = -1;
    *type = saved_type;
    *param = saved_param;

    return result;
}

static int64_t CL_SendBindNotify_d(int64_t client, int64_t binding, int64_t down)
{
    if (s1_netfields_pc_active() && g_bind_override > 0)
        binding = g_bind_override;
    else if (s1_netfields_pc_active() && binding >= 0 && binding < BIND_COMMANDS_CONSOLE && g_bind_to_pc[binding] > 0)
        binding = g_bind_to_pc[binding];

    return ((send_bind_notify_t)CL_SendBindNotify_s)(client, binding, down);
}

bool s1_streaks_install()
{
    g_base = (uintptr_t)get_base_address();
    g_binds_ready = build_binds();

    if (!g_binds_ready)
        return true;

    return HOOK(CL_SendBindNotify, g_base + s1_addr::net::CL_SendBindNotify) && HOOK(CL_ExecBinding, g_base + s1_addr::input::CL_ExecBinding);
}
