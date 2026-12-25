#include "TITLES/T7/includes.hpp"

static constexpr uint32_t HASH_BASIS = 0x4B9ACE2F;
static constexpr uint32_t HASH_PRIME = 16777619;
static constexpr size_t VALUE_SIZE = 24;

struct dvar_value_t
{
    uint8_t bytes[VALUE_SIZE];
};

struct dvar_limits_t
{
    uint64_t low;
    uint64_t high;
};

using dvar_register_t = uintptr_t (*)(uint32_t, const char*, int32_t, uint32_t, dvar_value_t, dvar_limits_t, const char*, bool);

uint32_t t7_dvar_hash(const char* name)
{
    uint32_t hash = HASH_BASIS;

    for (const char* p = name;; ++p)
    {
        const char c = *p >= 'A' && *p <= 'Z' ? (char)(*p - 'A' + 'a') : *p;

        hash = (hash ^ (uint8_t)c) * HASH_PRIME;

        if (!*p)
            break;
    }

    return hash;
}

uintptr_t t7_dvar_find(const char* name)
{
    return ((uintptr_t (*)(const char*))(game_base() + t7_addr::console::Dvar_Find))(name);
}

static uintptr_t register_dvar(const char* name, int32_t type, const dvar_value_t& value, const dvar_limits_t& limits)
{
    if (const uintptr_t found = t7_dvar_find(name))
        return found;

    return ((dvar_register_t)(game_base() + t7_addr::console::Dvar_RegisterVariant))(t7_dvar_hash(name), name, type, 0, value, limits, "", false);
}

uintptr_t t7_dvar_register_int(const char* name, int32_t value, int32_t min, int32_t max)
{
    dvar_value_t current = {};
    const dvar_limits_t limits = { (uint64_t)(uint32_t)min | (uint64_t)(uint32_t)max << 32, 0 };

    memcpy(current.bytes, &value, sizeof(value));

    return register_dvar(name, T7_DVAR_INT, current, limits);
}

uintptr_t t7_dvar_register_float(const char* name, float value, float min, float max)
{
    dvar_value_t current = {};
    uint32_t low = 0;
    uint32_t high = 0;

    memcpy(current.bytes, &value, sizeof(value));
    memcpy(&low, &min, sizeof(low));
    memcpy(&high, &max, sizeof(high));

    const dvar_limits_t limits = { (uint64_t)low | (uint64_t)high << 32, 0 };

    return register_dvar(name, T7_DVAR_FLOAT, current, limits);
}

uintptr_t t7_dvar_register_bool(const char* name, bool value)
{
    dvar_value_t current = {};

    current.bytes[0] = value ? 1 : 0;

    return register_dvar(name, T7_DVAR_BOOL, current, {});
}

uintptr_t t7_dvar_register_color(const char* name, const uint8_t* rgba)
{
    dvar_value_t current = {};

    memcpy(current.bytes, rgba, 4);

    return register_dvar(name, T7_DVAR_COLOR, current, {});
}

static constexpr uintptr_t THREAD_TEXT_BUFFER = 0x248;

static bool thread_has_text_buffer()
{
    uintptr_t self = 0;

    __asm__ volatile("mov %%fs:0, %0" : "=r"(self));

    return *(const uintptr_t*)(self - THREAD_TEXT_BUFFER) != 0;
}

const char* t7_dvar_string(uintptr_t dvar)
{
    if (dvar && !thread_has_text_buffer())
    {
        const int32_t type = *(const int32_t*)(dvar + T7_DVAR_TYPE);

        if (type == T7_DVAR_STRING)
            return *(const char* const*)(dvar + T7_DVAR_CURRENT);

        if (type != T7_DVAR_BOOL && type != T7_DVAR_ENUM)
            return nullptr;
    }

    return ((const char* (*)(uintptr_t))(game_base() + t7_addr::console::Dvar_String))(dvar);
}

const char* t7_dvar_checked(uintptr_t dvar)
{
    if (!dvar)
        return nullptr;

    const char* const text = t7_dvar_string(dvar);

    return text && readable((uintptr_t)text, 1) ? text : nullptr;
}

const char* t7_dvar_text(const char* name)
{
    const uintptr_t dvar = t7_dvar_find(name);

    return dvar ? t7_dvar_string(dvar) : nullptr;
}

bool t7_dvar_read(const char* name, char* out, size_t size)
{
    out[0] = 0;

    const uintptr_t dvar = t7_dvar_find(name);

    if (!dvar || !readable(dvar, sizeof(uintptr_t)))
        return false;

    const char* const text = t7_dvar_checked(dvar);

    if (!text)
        return false;

    str_copy(out, size, text);

    return true;
}

bool t7_dvar_on(const char* name, bool fallback)
{
    const char* const text = t7_dvar_checked(t7_dvar_find(name));

    if (!text || !text[0])
        return fallback;

    return atoi(text) != 0;
}

int32_t t7_dvar_number(const char* name, int32_t fallback)
{
    const char* const text = t7_dvar_text(name);

    return text && text[0] ? (int32_t)strtol(text, nullptr, 10) : fallback;
}

void t7_dvar_set(const char* name, const char* value)
{
    ((void (*)(const char*, const char*, uint32_t, uint32_t))(game_base() + t7_addr::console::Dvar_SetByName))(name, value, 0, 0);
}

void t7_dvar_set_int(uintptr_t dvar, int32_t value)
{
    ((void (*)(uintptr_t, int32_t, int32_t))(game_base() + t7_addr::console::Dvar_SetInt))(dvar, value, 0);
}

void t7_dvar_set_bool(uintptr_t dvar, bool value)
{
    ((void (*)(uintptr_t, bool, int32_t))(game_base() + t7_addr::console::Dvar_SetBool))(dvar, value, 0);
}

void t7_dvar_set_string(uintptr_t dvar, const char* value)
{
    ((void (*)(uintptr_t, const char*))(game_base() + t7_addr::console::Dvar_SetString))(dvar, value);
}

bool t7_dvar_get_bool(uintptr_t dvar)
{
    return ((bool (*)(uintptr_t))(game_base() + t7_addr::console::Dvar_GetBool))(dvar);
}

void t7_dvar_player_name(char* out, size_t size, const char* name, uint32_t player)
{
    if (player == 0)
        snprintf(out, size, "%s", name);
    else
        snprintf(out, size, "%s_p%u", name, player);
}

static constexpr uint8_t SKIP_PROTECTED_ERROR[] = { 0xC3, 0x90, 0x90, 0x90, 0x90 };

bool t7_dvar_protect_install()
{
    return patch_code(game_offset(t7_addr::console::Dvar_SetVariant_protectedError), SKIP_PROTECTED_ERROR, sizeof(SKIP_PROTECTED_ERROR));
}

static constexpr uint32_t STRING_SHORT = 0xFF;
static constexpr uint32_t STRING_TEXT_AT = 4;
static constexpr uint32_t HASH_BUCKETS = 0xFFFF;
static constexpr uint32_t HASH_STEPS = 0x10000;

static void* SL_FreeString_s = nullptr;

static uint32_t string_bucket(const uint8_t* entry, uint32_t length)
{
    uint32_t hash = 0;

    if (length > STRING_SHORT)
        hash = length >> 2;
    else
        for (uint32_t i = 0; i < length; ++i)
            hash = hash * 31 + (uint32_t)(int32_t)(int8_t)entry[STRING_TEXT_AT + i];

    return hash % HASH_BUCKETS + 1;
}

static bool string_hashed(uint32_t id, uint32_t bucket)
{
    const uint32_t* const table = (const uint32_t*)((uintptr_t)get_base_address() + t7_addr::console::scrStringHash);

    if (table[2 * bucket + 1] == id)
        return true;

    uint32_t at = table[2 * bucket] & 0xFFFF;

    for (uint32_t step = 0; step < HASH_STEPS; ++step)
    {
        if (table[2 * at + 1] == id)
            return true;

        at = table[2 * at] & 0xFFFF;
    }

    return false;
}

static uint64_t SL_FreeString_d(HOOK_ARGS)
{
    const uint32_t id = (uint32_t)a1;
    const uint8_t* const entry = (const uint8_t*)a2;
    const uint32_t length = (uint32_t)a3;

    if (entry && string_hashed(id, string_bucket(entry, length)))
        return ((hook_passthrough_t)SL_FreeString_s)(HOOK_FORWARD);

    return 0;
}

bool t7_strings_guard_install()
{
    return HOOK(SL_FreeString, game_offset(t7_addr::console::SL_FreeString));
}
