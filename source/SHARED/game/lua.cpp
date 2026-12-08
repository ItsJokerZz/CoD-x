#include "includes.hpp"

static constexpr size_t SLOT_PAYLOAD = 8;
static constexpr size_t STRING_CHARS = 20;

static bool read_frame(uintptr_t state, uintptr_t* base, uintptr_t* top)
{
    if (!readable(state + LUA_STATE_TOP, LUA_STATE_BASE + sizeof(uintptr_t) - LUA_STATE_TOP))
        return false;

    *top = *(const uintptr_t*)(state + LUA_STATE_TOP);
    *base = *(const uintptr_t*)(state + LUA_STATE_BASE);

    return *base && *top >= *base && (*top - *base) % LUA_SLOT_SIZE == 0;
}

static bool arg_slot(uintptr_t state, int index, uintptr_t* slot)
{
    uintptr_t base, top;

    if (index < 0 || !read_frame(state, &base, &top))
        return false;

    const uintptr_t at = base + (uintptr_t)index * LUA_SLOT_SIZE;

    if (at >= top || !readable(at, LUA_SLOT_SIZE))
        return false;

    *slot = at;
    return true;
}

static uint64_t slot_payload(uintptr_t slot)
{
    return *(const uint64_t*)(slot + SLOT_PAYLOAD);
}

static bool push_slot(uintptr_t state, uint32_t type, uint64_t payload)
{
    uintptr_t base, top;

    if (!read_frame(state, &base, &top) || !writable(state + LUA_STATE_TOP, sizeof(uintptr_t)) || !writable(top, LUA_SLOT_SIZE))
        return false;

    *(uint32_t*)top = type;
    *(uint64_t*)(top + SLOT_PAYLOAD) = payload;
    *(uintptr_t*)(state + LUA_STATE_TOP) = top + LUA_SLOT_SIZE;
    return true;
}

int lua_argc(uintptr_t state)
{
    uintptr_t base, top;

    if (!read_frame(state, &base, &top))
        return -1;

    return (int)((top - base) / LUA_SLOT_SIZE);
}

int lua_arg_type(uintptr_t state, int index)
{
    uintptr_t slot;

    if (!arg_slot(state, index, &slot))
        return -1;

    return (int)(*(const uint32_t*)slot & LUA_TYPE_MASK);
}

bool lua_arg_bool(uintptr_t state, int index, bool* out)
{
    uintptr_t slot;

    if (!out || !arg_slot(state, index, &slot) || (*(const uint32_t*)slot & LUA_TYPE_MASK) != LUA_BOOL)
        return false;

    *out = (slot_payload(slot) & 0xFF) != 0;
    return true;
}

bool lua_arg_number(uintptr_t state, int index, float* out)
{
    uintptr_t slot;

    if (!out || !arg_slot(state, index, &slot) || (*(const uint32_t*)slot & LUA_TYPE_MASK) != LUA_NUMBER)
        return false;

    const uint32_t bits = (uint32_t)slot_payload(slot);
    memcpy(out, &bits, sizeof(*out));
    return true;
}

bool lua_arg_int(uintptr_t state, int index, int32_t* out)
{
    float number;

    if (!out || !lua_arg_number(state, index, &number) || !(number >= -2147483648.0f && number < 2147483648.0f))
        return false;

    *out = (int32_t)number;
    return true;
}

size_t lua_arg_string(uintptr_t state, int index, char* out, size_t capacity)
{
    uintptr_t slot;

    if (!out || !capacity)
        return 0;

    out[0] = 0;

    if (!arg_slot(state, index, &slot) || (*(const uint32_t*)slot & LUA_TYPE_MASK) != LUA_STRING)
        return 0;

    const uintptr_t chars = (uintptr_t)slot_payload(slot) + STRING_CHARS;
    size_t length = 0;

    while (length + 1 < capacity)
    {
        const uintptr_t at = chars + length;
        const uintptr_t end = readable_end(at);

        if (!end)
            break;

        const char* text = (const char*)at;
        size_t room = (size_t)(end - at);

        if (room > capacity - 1 - length)
            room = capacity - 1 - length;

        size_t i = 0;

        for (; i < room && text[i]; ++i)
            out[length + i] = text[i];

        length += i;

        if (i < room)
            break;
    }

    out[length] = 0;
    return length;
}

bool lua_set_arg_int(uintptr_t state, int index, int32_t value)
{
    uintptr_t slot;

    if (!arg_slot(state, index, &slot) || (*(const uint32_t*)slot & LUA_TYPE_MASK) != LUA_NUMBER || !writable(slot + SLOT_PAYLOAD, sizeof(uint64_t)))
        return false;

    const float number = (float)value;
    uint32_t bits;

    memcpy(&bits, &number, sizeof(bits));
    *(uint64_t*)(slot + SLOT_PAYLOAD) = bits;
    return true;
}

bool lua_push_nil(uintptr_t state)
{
    return push_slot(state, LUA_NIL, 0);
}

bool lua_push_bool(uintptr_t state, bool value)
{
    return push_slot(state, LUA_BOOL, value ? 1 : 0);
}

bool lua_push_number(uintptr_t state, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return push_slot(state, LUA_NUMBER, bits);
}
