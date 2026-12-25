#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/console/cheats.hpp"

static constexpr int REQUEST_SLOTS = 16;
static constexpr size_t REQUEST_LINE = 256;
static constexpr size_t WEAPON_NAME = 256;
static constexpr int WEAPON_SLOTS = 15;
static constexpr int AMMO_FULL = 9999;
static constexpr int HOST_PLAYER = 0;
static constexpr int32_t VALUE_STRING = 2;
static constexpr int32_t VALUE_INTEGER = 6;
static constexpr int32_t INVENTORY_PRIMARY = 0;
static constexpr int DEFAULT_HEALTH = 100;
static constexpr uint32_t ENTITY_GOD = 1;
static constexpr uint32_t ENTITY_DEMIGOD = 2;
static constexpr uint32_t ENTITY_NOTARGET = 4;
static constexpr uint32_t CLIENT_NOCLIP = 1;
static constexpr uint32_t CLIENT_UFO = 2;
static constexpr char NO_WEAPON[] = "none";
static constexpr char SUSTAIN_DVAR[] = "player_sustainAmmo";
static constexpr uint8_t OPCODE_SUBTRACT = 0x29;
static constexpr uint8_t OPCODE_COMPARE = 0x39;
static constexpr char TEXT_CHEATS_OFF[] = "Cheats are not enabled on this server.";
static constexpr char TEXT_MUST_BE_ALIVE[] = "You must be alive to use this command.";

struct value_t
{
    uint64_t data;
    int32_t  type;
    int32_t  unused;
};

struct vm_t
{
    value_t* top;
    uint32_t in;
    uint32_t out;
};

struct request_t
{
    int  slot;
    bool typed;
    char line[REQUEST_LINE];
};

struct player_t
{
    int       slot;
    bool      typed;
    uintptr_t entity;
    uintptr_t client;
};

struct result_t
{
    bool given;
    int  number;
    char text[WEAPON_NAME];
};

using add_string_t = void (*)(const char* text);
using remove_ref_t = void (*)(int32_t type, uint64_t value);
using string_text_t = const char* (*)(uint32_t id);
using method_t = void (*)(uint32_t entity);
using weapon_name_t = void (*)(uint32_t weapon, char* out, int size);
using weapon_name_alt_t = void (*)(uint32_t weapon, bool alt, char* out, int size);
using weapon_field_t = int32_t (*)(uint32_t weapon, bool alt, int offset);

static uintptr_t g_base = 0;
static request_t g_requests[REQUEST_SLOTS] = {};
static int g_first = 0;
static int g_waiting = 0;
static volatile int g_lock = 0;
static volatile bool g_muted[IW_PLAYERS] = {};
static void* SV_RunFrame_s = nullptr;
static uintptr_t g_sustain_dvar = 0;
static bool g_sustain = false;

static bool push_request(int slot, bool typed, const char* line)
{
    spin_lock(&g_lock);

    const bool room = g_waiting < REQUEST_SLOTS;

    if (room)
    {
        request_t& request = g_requests[(g_first + g_waiting) % REQUEST_SLOTS];

        request.slot = slot;
        request.typed = typed;
        str_copy(request.line, sizeof(request.line), line);
        ++g_waiting;
    }

    spin_unlock(&g_lock);

    return room;
}

static bool pop_request(request_t* out)
{
    spin_lock(&g_lock);

    const bool found = g_waiting != 0;

    if (found)
    {
        *out = g_requests[g_first];
        g_first = (g_first + 1) % REQUEST_SLOTS;
        --g_waiting;
    }

    spin_unlock(&g_lock);

    return found;
}

static void tell_player(const player_t& player, const char* command, const char* format, ...)
{
    char text[REQUEST_LINE];
    char line[REQUEST_LINE + 8];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    for (char* at = text; *at; ++at)
        if (*at == '"')
            *at = '\'';

    if (player.typed)
        log_info(command, "%s", text);

    snprintf(line, sizeof(line), "f \"%s\"", text);
    iw_server_send(player.slot, line);
}

static const char* string_text(uint32_t id)
{
    if (g_iw->cheats.SL_ConvertToString)
        return ((string_text_t)(g_base + g_iw->cheats.SL_ConvertToString))(id);

    const uintptr_t strings = *(const uintptr_t*)(g_base + g_iw->cheats.scrMemTreeBuffer);

    return id && strings ? (const char*)(strings + g_iw->cheats.string_size * (uintptr_t)id + g_iw->cheats.string_text) : nullptr;
}

static void call_method(int slot, uintptr_t method, const char* text, const int* number, result_t* result)
{
    vm_t* const vm = (vm_t*)(g_base + g_iw->cheats.scrVmPub_top);
    const vm_t before = *vm;

    if (result)
        *result = {};

    vm->in = 0;
    vm->out = 0;

    if (number)
    {
        value_t* const value = vm->top + 1;

        value->data = (uint32_t)*number;
        value->type = VALUE_INTEGER;
        vm->top = value;
        ++vm->in;
    }

    if (text)
        ((add_string_t)(g_base + g_iw->cheats.Scr_AddString))(text);

    vm->out = vm->in;
    vm->in = 0;
    ((method_t)(g_base + method))((uint32_t)slot);

    if (result && vm->in && vm->top > before.top)
    {
        const value_t& value = *vm->top;

        result->given = true;

        if (value.type == VALUE_INTEGER)
            result->number = (int)value.data;
        else if (value.type == VALUE_STRING)
        {
            const char* const name = string_text((uint32_t)value.data);

            if (name)
                str_copy(result->text, sizeof(result->text), name);
        }
    }

    while (vm->top > before.top)
    {
        const value_t value = *vm->top--;

        ((remove_ref_t)(g_base + g_iw->cheats.RemoveRefToValue))(value.type, value.data);
    }

    vm->in = before.in;
    vm->out = before.out;
}

static bool holds(const player_t& player, const char* weapon)
{
    result_t result;

    call_method(player.slot, g_iw->cheats.PlayerCmd_hasWeapon, weapon, nullptr, &result);

    return result.number != 0;
}

static bool weapon_in_hand(const player_t& player, char* out, size_t size)
{
    result_t result;

    call_method(player.slot, g_iw->cheats.PlayerCmd_getCurrentWeapon, nullptr, nullptr, &result);
    str_copy(out, size, result.text);

    return out[0] && strcmp(out, NO_WEAPON) != 0;
}

static bool weapon_in_slot(const player_t& player, int index, char* out, size_t size, bool* primary)
{
    const uint32_t weapon = *(const uint32_t*)(player.client + g_iw->cheats.client_weapons + sizeof(uint32_t) * (size_t)index);
    const uint32_t id = weapon & g_iw->cheats.weapon_mask;

    out[0] = 0;

    if (!id)
        return false;

    const uintptr_t name_of = g_base + g_iw->cheats.BG_GetWeaponName;

    if (g_iw->cheats.weapon_name_alt)
        ((weapon_name_alt_t)name_of)(weapon, false, out, (int)size);
    else
        ((weapon_name_t)name_of)(weapon, out, (int)size);

    if (g_iw->cheats.BG_GetWeaponField)
        *primary = ((weapon_field_t)(g_base + g_iw->cheats.BG_GetWeaponField))(weapon, false, (int)g_iw->cheats.weapon_inventory) == INVENTORY_PRIMARY;
    else
    {
        const uintptr_t def = ((const uintptr_t*)(g_base + g_iw->cheats.bg_weaponCompleteDefs))[id];

        *primary = def && *(const int32_t*)(def + g_iw->cheats.weapon_inventory) == INVENTORY_PRIMARY;
    }

    return out[0] != 0;
}

static void switch_to_any(const player_t& player)
{
    char name[WEAPON_NAME];
    bool primary = false;

    for (int i = 0; i < WEAPON_SLOTS; ++i)
    {
        if (!weapon_in_slot(player, i, name, sizeof(name), &primary) || !primary)
            continue;

        call_method(player.slot, g_iw->cheats.PlayerCmd_switchToWeapon, name, nullptr, nullptr);
        return;
    }
}

static int reserve_of(const player_t& player, const char* weapon)
{
    result_t result;

    call_method(player.slot, g_iw->cheats.PlayerCmd_getWeaponAmmoStock, weapon, nullptr, &result);

    return result.number;
}

static void set_reserve(const player_t& player, const char* weapon, int amount)
{
    call_method(player.slot, g_iw->cheats.PlayerCmd_setWeaponAmmoStock, weapon, &amount, nullptr);
}

static void set_clip(const player_t& player, const char* weapon, int amount)
{
    call_method(player.slot, g_iw->cheats.PlayerCmd_setWeaponAmmoClip, weapon, &amount, nullptr);
}

static void change_ammo(const player_t& player, bool held_only, int amount, bool give)
{
    char name[WEAPON_NAME];
    char hand[WEAPON_NAME];
    bool primary = false;

    if (held_only && amount)
    {
        if (weapon_in_hand(player, hand, sizeof(hand)))
            set_reserve(player, hand, reserve_of(player, hand) + (give ? amount : -amount));

        return;
    }

    for (int i = 0; i < WEAPON_SLOTS; ++i)
    {
        if (!weapon_in_slot(player, i, name, sizeof(name), &primary))
            continue;

        if (amount)
        {
            set_reserve(player, name, reserve_of(player, name) + (give ? amount : -amount));
            continue;
        }

        set_reserve(player, name, give ? AMMO_FULL : 0);
        set_clip(player, name, give ? AMMO_FULL : 0);
    }
}

static int32_t* health_of(const player_t& player)
{
    return (int32_t*)(player.entity + g_iw->cheats.entity_health);
}

static int full_health()
{
    char value[32];

    if (!iw_dvar_text(iw_dvar_find("scr_player_maxhealth"), IW_DVAR_CURRENT, value, sizeof(value)))
        return DEFAULT_HEALTH;

    const int health = atoi(value);

    return health > 0 ? health : DEFAULT_HEALTH;
}

static bool wanted_state(const console_args_t& args, bool* on)
{
    const char* const value = console_arg(args, 1);

    return !value[0] || parse_bool(value, on);
}

static void toggle(const player_t& player, const console_args_t& args, uintptr_t flags_at, uint32_t flag, uint32_t other, const char* label)
{
    uint32_t* const flags = (uint32_t*)flags_at;
    bool on = !(*flags & flag);

    if (!wanted_state(args, &on))
    {
        tell_player(player, console_arg(args, 0), "usage: %s [on|off]", console_arg(args, 0));
        return;
    }

    *flags = on ? (*flags & ~other) | flag : *flags & ~flag;
    tell_player(player, console_arg(args, 0), "%s %s", label, on ? "ON" : "OFF");
}

static void god(const player_t& player, const console_args_t& args)
{
    toggle(player, args, player.entity + g_iw->cheats.entity_flags, ENTITY_GOD, 0, "godmode");
}

static void demigod(const player_t& player, const console_args_t& args)
{
    toggle(player, args, player.entity + g_iw->cheats.entity_flags, ENTITY_DEMIGOD, 0, "demigod mode");
}

static void notarget(const player_t& player, const console_args_t& args)
{
    toggle(player, args, player.entity + g_iw->cheats.entity_flags, ENTITY_NOTARGET, 0, "notarget");
}

static void noclip(const player_t& player, const console_args_t& args)
{
    toggle(player, args, player.client + g_iw->cheats.client_flags, CLIENT_NOCLIP, CLIENT_UFO, "noclip");
}

static void ufo(const player_t& player, const console_args_t& args)
{
    toggle(player, args, player.client + g_iw->cheats.client_flags, CLIENT_UFO, CLIENT_NOCLIP, "ufo");
}

static void kill(const player_t& player, const console_args_t&)
{
    call_method(player.slot, g_iw->cheats.PlayerCmd_Suicide, nullptr, nullptr, nullptr);
}

static void give(const player_t& player, const console_args_t& args)
{
    const char* const name = console_arg(args, 1);
    const int amount = atoi(console_arg(args, 2));
    const bool all = str_equals_nocase(name, "all");

    if (!name[0])
    {
        tell_player(player, "give", "usage: give <weapon|item|ammo|allammo|health|all> [amount]");
        return;
    }

    if (all || str_equals_nocase(name, "health"))
        *health_of(player) = amount > 0 ? *health_of(player) + amount : full_health();

    if (all || str_equals_nocase(name, "ammo") || str_equals_nocase(name, "allammo"))
        change_ammo(player, str_equals_nocase(name, "ammo"), all || amount < 0 ? 0 : amount, true);

    if (all || str_equals_nocase(name, "health") || str_equals_nocase(name, "ammo") || str_equals_nocase(name, "allammo"))
        return;

    call_method(player.slot, g_iw->cheats.PlayerCmd_giveWeapon, name, nullptr, nullptr);

    if (!holds(player, name))
    {
        tell_player(player, "give", "'%s' could not be given.", name);
        return;
    }

    set_reserve(player, name, AMMO_FULL);
    set_clip(player, name, AMMO_FULL);
    call_method(player.slot, g_iw->cheats.PlayerCmd_switchToWeapon, name, nullptr, nullptr);
}

static void take(const player_t& player, const console_args_t& args)
{
    const char* name = console_arg(args, 1);
    const int amount = atoi(console_arg(args, 2));
    const bool all = str_equals_nocase(name, "all");
    const bool ammo = str_equals_nocase(name, "ammo") || str_equals_nocase(name, "allammo");
    char hand[WEAPON_NAME];
    const bool armed = weapon_in_hand(player, hand, sizeof(hand));

    if (all || str_equals_nocase(name, "health"))
        *health_of(player) = amount > 0 && *health_of(player) > amount ? *health_of(player) - amount : 1;

    if (all || str_equals_nocase(name, "weapons"))
    {
        call_method(player.slot, g_iw->cheats.PlayerCmd_takeAllWeapons, nullptr, nullptr, nullptr);
        return;
    }

    if (ammo)
        change_ammo(player, str_equals_nocase(name, "ammo"), amount > 0 ? amount : 0, false);

    if (ammo || str_equals_nocase(name, "health"))
        return;

    if (!name[0])
    {
        if (!armed)
        {
            tell_player(player, "take", "You hold no weapon.");
            return;
        }

        name = hand;
    }

    if (!holds(player, name))
    {
        tell_player(player, "take", "You don't have '%s'.", name);
        return;
    }

    call_method(player.slot, g_iw->cheats.PlayerCmd_takeWeapon, name, nullptr, nullptr);

    if (armed && str_equals_nocase(name, hand))
        switch_to_any(player);
}

static void drop_weapon(const player_t& player, const char* name)
{
    call_method(player.slot, g_iw->cheats.PlayerCmd_dropItem, name, nullptr, nullptr);

    if (holds(player, name))
        call_method(player.slot, g_iw->cheats.PlayerCmd_takeWeapon, name, nullptr, nullptr);
}

static void drop(const player_t& player, const console_args_t& args)
{
    char name[WEAPON_NAME];

    if (!str_equals_nocase(console_arg(args, 1), "all"))
    {
        if (!weapon_in_hand(player, name, sizeof(name)))
        {
            tell_player(player, "drop", "You hold no weapon.");
            return;
        }

        drop_weapon(player, name);
        switch_to_any(player);
        return;
    }

    bool primary = false;

    for (int i = 0; i < WEAPON_SLOTS; ++i)
        if (weapon_in_slot(player, i, name, sizeof(name), &primary) && primary)
            drop_weapon(player, name);
}

struct cheat_t
{
    const char* name;
    void (*run)(const player_t& player, const console_args_t& args);
    bool        free;
};

static constexpr cheat_t CHEATS[] = {
    { "god", god, false },
    { "demigod", demigod, false },
    { "notarget", notarget, false },
    { "noclip", noclip, false },
    { "ufo", ufo, false },
    { "give", give, false },
    { "take", take, false },
    { "drop", drop, false },
    { "kill", kill, true },
};

static const cheat_t* cheat_named(const char* name)
{
    for (const cheat_t& cheat : CHEATS)
        if (str_equals_nocase(cheat.name, name))
            return &cheat;

    return nullptr;
}

static void run_request(const request_t& request)
{
    console_args_t args;

    if (!console_tokenize(request.line, &args) || args.argc < 1 || !iw_server_player(request.slot))
        return;

    const cheat_t* const cheat = cheat_named(console_arg(args, 0));
    const uintptr_t entity = g_base + g_iw->cheats.g_entities + g_iw->cheats.entity_size * (uintptr_t)request.slot;
    const player_t player = { request.slot, request.typed, entity, *(const uintptr_t*)(entity + g_iw->cheats.entity_client) };

    if (!cheat || !player.client)
        return;

    if (!cheat->free && !iw_server_cheats())
        tell_player(player, cheat->name, TEXT_CHEATS_OFF);
    else if (*health_of(player) <= 0)
        tell_player(player, cheat->name, TEXT_MUST_BE_ALIVE);
    else
        cheat->run(player, args);
}

static uint64_t SV_RunFrame_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)SV_RunFrame_s)(HOOK_FORWARD);

    if (!g_waiting)
        return result;

    request_t request;

    while (pop_request(&request))
    {
        if (!iw_server_match())
            continue;

        if (request.typed)
        {
            const console_reply_t reply;
            run_request(request);
        }
        else
            run_request(request);
    }

    return result;
}

void iw_cheats_queue(const console_args_t& args)
{
    char line[REQUEST_LINE];

    if (!console_join(args, 0, line, sizeof(line)))
        return;

    if (iw_server_match())
    {
        if (iw_console_player())
        {
            iw_server_forward_second(line);
            return;
        }

        if (!push_request(HOST_PLAYER, true, line))
            log_warning(console_arg(args, 0), "too many commands waiting");

        return;
    }

    if (!iw_server_forward(line))
        log_info(console_arg(args, 0), "Start or join a match first.");
}

bool iw_cheats_from_player(int slot, const char* line)
{
    console_args_t args;

    if (!g_base || !console_tokenize(line, &args) || args.argc < 1 || !cheat_named(console_arg(args, 0)))
        return false;

    push_request(slot, false, line);

    return true;
}

bool iw_player_muted(int slot)
{
    return slot >= 0 && slot < IW_PLAYERS && g_muted[slot];
}

void iw_player_mute(int slot, bool muted)
{
    if (slot >= 0 && slot < IW_PLAYERS)
        g_muted[slot] = muted;
}

void iw_cheats_register_dvars()
{
    if (!g_base || !g_iw->cheats.PM_WeaponUseAmmo_subtract)
        return;

    g_sustain_dvar = iw_dvar_find(SUSTAIN_DVAR);

    if (!g_sustain_dvar)
        g_sustain_dvar = iw_register_bool(SUSTAIN_DVAR, false, DVAR_FLAG_CHEAT | DVAR_FLAG_REPLICATED);
}

void iw_cheats_frame()
{
    if (!g_sustain_dvar)
        return;

    const bool on = *(const uint8_t*)(g_sustain_dvar + IW_DVAR_CURRENT) && iw_server_match();

    if (on == g_sustain)
        return;

    const uint8_t opcode = on ? OPCODE_COMPARE : OPCODE_SUBTRACT;

    g_sustain = on;

    if (!patch_code(g_base + g_iw->cheats.PM_WeaponUseAmmo_subtract, &opcode, sizeof(opcode)))
        log_warning("cheats", "%s could not be turned %s", SUSTAIN_DVAR, on ? "on" : "off");
}

bool iw_cheats_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (!g_iw->cheats.SV_RunFrame || !HOOK(SV_RunFrame, base + g_iw->cheats.SV_RunFrame))
    {
        log_warning("cheats", "the server frame could not be hooked, god, give and the other cheat commands are off");
        return false;
    }

    g_base = base;

    return true;
}
