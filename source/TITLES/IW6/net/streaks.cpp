#include "TITLES/IW6/includes.hpp"

static constexpr int BIND_COMMANDS_CONSOLE = 43;
static constexpr size_t CG_SIZE = 1115136;
static constexpr size_t PS_ACTION_SLOT_TYPE = 3648;
static constexpr size_t PS_ACTION_SLOT_PARAM = 3664;
static constexpr size_t PS_PC_ACTION_SLOT_PARAM = 13056;
static constexpr size_t PS_PC_ACTION_SLOT_TYPE = 13068;
static constexpr int ACTION_SLOTS_CONSOLE = 4;
static constexpr int ACTION_SLOTS_PC_EXTRA = 3;
static constexpr int ACTION_SLOT_RIGHT = 3;
static constexpr uint32_t ACTION_SLOT_WEAPON = 1;
static constexpr int STREAK_SLOTS = ACTION_SLOTS_PC_EXTRA + 1;
static constexpr int STREAK_GIMME = 0;
static constexpr int32_t CONNECTION_ACTIVE = 10;
static constexpr size_t CMD_ARGC = 17;
static constexpr size_t CMD_ARGV = 26;
static constexpr int CS_NUMBER_SIZE = 16;

static const char* const BIND_COMMANDS_PC[] = {
    "", "+attack", "-attack", "+melee", "-melee", "+frag", "-frag", "+smoke", "-smoke", "+breath_sprint", "-breath_sprint",
    "+usereload", "-usereload", "+speed_throw", "-speed_throw", "+actionslot 1", "-actionslot 1", "+actionslot 2", "-actionslot 2",
    "+actionslot 3", "-actionslot 3", "+actionslot 4", "-actionslot 4", "+actionslot 5", "-actionslot 5", "+actionslot 6", "-actionslot 6",
    "+actionslot 7", "-actionslot 7", "+stance", "-stance", "+gostand", "-gostand", "+melee_zoom", "-melee_zoom", "+changezoom", "-changezoom",
    "+ads_akimbo_accessible", "-ads_akimbo_accessible", "+attack_akimbo_accessible", "-attack_akimbo_accessible", "+melee_breath", "-melee_breath",
    "+sprint_zoom", "-sprint_zoom", "+forward", "-forward", "+back", "-back", "+moveleft", "-moveleft", "+moveright", "-moveright",
    "+movedown", "-movedown", "+left", "-left", "+right", "-right", "+lookup", "-lookup", "+lookdown", "-lookdown", "+strafe", "-strafe",
    "+holdbreath", "-holdbreath", "+activate", "-activate", "+reload", "-reload", "+prone", "-prone", "+mlook", "-mlook",
    "+toggleads_throw", "-toggleads_throw", "+sprint", "-sprint", "+scores", "-scores", "+talk", "-talk", "+togglecrouch", "-togglecrouch",
    "togglemenu", "weapnext", "pause", "chatmodepublic", "chatmodeteam", "weapprev", "centerview", "toggleprone", "goprone", "gocrouch",
    "toggleads", "leaveads", "vote yes", "vote no", "togglescores", "skip"
};

using send_bind_notify_t = int64_t (*)(int64_t client, int64_t binding, int64_t down);
using bind_notify_t = void (*)(int64_t client);
using exec_binding_t = int64_t (*)(int64_t client, int64_t binding, int64_t key, int64_t time);
using cbuf_add_text_t = void (*)(int client, const char* text);

static uintptr_t g_base = 0;
static bool g_binds_ready = false;
static void* CL_SendBindNotify_s = nullptr;
static void* SV_BindNotify_s = nullptr;
static int8_t g_bind_to_pc[BIND_COMMANDS_CONSOLE] = {};
static void* CL_ExecBinding_s = nullptr;
static int g_slot_bind[ACTION_SLOTS_CONSOLE][2] = {};
static int g_pc_slot_bind[ACTION_SLOTS_PC_EXTRA][2] = {};
static int g_slot_held[ACTION_SLOTS_CONSOLE] = { -1, -1, -1, -1 };
static int g_bind_override = -1;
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

static bool build_slot_binds()
{
    const char* const* console = (const char* const*)(g_base + iw6_addr::console::bindCommands);
    char name[32];
    int found = 0;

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
                    found++;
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
                found++;
        }
    }

    return found == (ACTION_SLOTS_CONSOLE + ACTION_SLOTS_PC_EXTRA) * 2;
}

static uint32_t pc_extra_slot(size_t base, int extra)
{
    return iw6_protocol_pc_value(base + sizeof(uint32_t) * (size_t)extra);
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
    ((cbuf_add_text_t)(g_base + iw6_addr::console::Cbuf_AddText))(0, line);
}

void iw6_streaks_frame()
{
    if (!g_base || !g_binds_ready)
        return;

    const uintptr_t clients = iw6_protocol_pc_on() ? *(const uintptr_t*)(g_base + iw6_addr::client::cgArray) : 0;

    if (!clients || *(const int32_t*)(g_base + iw6_addr::client::connectionStatus) < CONNECTION_ACTIVE)
    {
        g_ks_select = -1;
        g_ks_mask = 0;
        streak_publish("");
        return;
    }

    streak_track((const uint8_t*)clients);

    char value[32];
    snprintf(value, sizeof(value), "%d %u", g_ks_select, g_ks_cycles);
    streak_publish(value);
}

static int streak_slot_for(const uint8_t* ps, int slot, bool pad)
{
    int extra = -1;

    if (!pad)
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
    const uintptr_t clients = iw6_protocol_pc_on() ? *(const uintptr_t*)(g_base + iw6_addr::client::cgArray) : 0;
    const bool pad = iw_key_is_pad((int)key);
    int slot = -1;
    int release = 0;

    for (int i = 0; clients && i < ACTION_SLOTS_CONSOLE && slot < 0; i++)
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

    if (slot < 0 || client < 0)
        return original(client, binding, key, time);

    uint8_t* const ps = (uint8_t*)(clients + CG_SIZE * (size_t)client);

    if (!release && (slot == 0 || slot == 1) && pad)
    {
        streak_track(ps);
        streak_cycle(slot == 0 ? 1 : -1);
        return original(client, binding, key, time);
    }

    const int extra = release ? g_slot_held[slot] : streak_slot_for(ps, slot, pad);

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

static bool build_bind_map()
{
    const char* const* console = (const char* const*)(g_base + iw6_addr::console::bindCommands);
    int matched = 0;

    for (int i = 0; i < BIND_COMMANDS_CONSOLE; i++)
    {
        g_bind_to_pc[i] = -1;

        if (!console[i])
            continue;

        for (int pc = 0; pc < (int)(sizeof(BIND_COMMANDS_PC) / sizeof(BIND_COMMANDS_PC[0])); pc++)
        {
            if (!strcmp(console[i], BIND_COMMANDS_PC[pc]))
            {
                g_bind_to_pc[i] = (int8_t)pc;
                matched++;
                break;
            }
        }
    }

    return matched == BIND_COMMANDS_CONSOLE && build_slot_binds();
}

static int64_t CL_SendBindNotify_d(int64_t client, int64_t binding, int64_t down)
{
    if (iw6_protocol_pc_on() && g_bind_override > 0)
        binding = g_bind_override;
    else if (iw6_protocol_pc_on() && binding >= 0 && binding < BIND_COMMANDS_CONSOLE && g_bind_to_pc[binding] > 0)
        binding = g_bind_to_pc[binding];

    return ((send_bind_notify_t)CL_SendBindNotify_s)(client, binding, down);
}

static void SV_BindNotify_d(int64_t client)
{
    const int32_t* const args = (const int32_t*)(g_base + iw6_addr::server::sv_cmd_args);
    const int32_t nest = args[0];

    if (args[nest + CMD_ARGC] >= 2 && iw6_host_pc_client_num((int)client))
    {
        char* const number = (*(char* const* const*)&args[2 * nest + CMD_ARGV])[1];
        const unsigned long pc = strtoul(number, nullptr, 10);
        int console = 0;

        if (pc > 0 && pc < sizeof(BIND_COMMANDS_PC) / sizeof(BIND_COMMANDS_PC[0]))
        {
            for (int i = 1; i < BIND_COMMANDS_CONSOLE; i++)
            {
                if (g_bind_to_pc[i] == (int8_t)pc)
                {
                    console = i;
                    break;
                }
            }
        }

        char text[CS_NUMBER_SIZE];
        const int length = snprintf(text, sizeof(text), "%d", console);

        if (length > 0 && (size_t)length <= strlen(number))
            memcpy(number, text, (size_t)length + 1);
    }

    ((bind_notify_t)SV_BindNotify_s)(client);
}

bool iw6_streaks_install()
{
    g_base = (uintptr_t)get_base_address();
    g_binds_ready = build_bind_map();

    const bool binds = g_binds_ready && HOOK(CL_SendBindNotify, g_base + iw6_addr::net::CL_SendBindNotify) && HOOK(SV_BindNotify, g_base + iw6_addr::server::SV_BindNotify) && HOOK(CL_ExecBinding, g_base + iw6_addr::input::CL_ExecBinding);

    if (!binds)
        log_warning("connect", "scorestreaks may not work on PC servers, the button numbers could not be changed");

    return binds;
}
