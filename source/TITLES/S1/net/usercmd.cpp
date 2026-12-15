#include "TITLES/S1/includes.hpp"

using write_bit_t = void (*)(uint64_t msg);
using write_bits_t = void (*)(uint64_t msg, uint32_t value, uint32_t bits);
using write_long_t = void (*)(uint64_t msg, int32_t value);
using write_byte_t = void (*)(uint64_t msg, int32_t value);
using write_short_t = void (*)(uint64_t msg, int32_t value);

static constexpr uint32_t TIME_DELTA_MAX = 0xFF;
static constexpr uint32_t BUTTON_BITS = 30;
static constexpr uint32_t WEAPON_BITS = 18;
static constexpr uint32_t END_BITS = 3;
static constexpr uint32_t END_SAME = 7;
static constexpr uint32_t END_TURN = 2;
static constexpr uint32_t END_FULL = 5;
static constexpr uint32_t OFFHAND_BITS = 11;
static constexpr uint32_t OFFHAND_SLOT_BITS = 8;
static constexpr uint32_t REMOTE_BITS = 16;
static constexpr uint32_t BUTTON_EXTRA = 0x10000;
static constexpr uint32_t BUTTON_EXO = 0x100000;
static constexpr uint32_t BUTTON_OFFHAND = 4;
static constexpr uint32_t BUTTON_REMOTE = 0x8000000;

static void* MSG_WriteDeltaUsercmdKey_s = nullptr;
static uintptr_t g_base = 0;
static bool g_pc = false;

template <typename T>
static T at(const uint8_t* cmd, size_t offset)
{
    T value;
    memcpy(&value, cmd + offset, sizeof(value));
    return value;
}

struct writer_t
{
    uint64_t msg;
    write_bit_t zero;
    write_bit_t one;
    write_bits_t bits;
    write_long_t longs;
    write_byte_t byte;
    write_short_t shorts;

    void changed_short(const uint8_t* from, const uint8_t* to, size_t offset, uint32_t key)
    {
        const uint16_t value = at<uint16_t>(to, offset);

        if (at<uint16_t>(from, offset) == value)
            return zero(msg);

        one(msg);
        shorts(msg, (int32_t)(uint16_t)(key ^ value));
    }

    void changed_byte(const uint8_t* from, const uint8_t* to, size_t offset, uint32_t key)
    {
        const uint8_t value = to[offset];

        if (from[offset] == value)
            return zero(msg);

        one(msg);
        byte(msg, (int32_t)(uint8_t)(key ^ (uint32_t)(int32_t)(int8_t)value));
    }

    void changed_bits(uint32_t before, uint32_t value, uint32_t key, uint32_t count)
    {
        if (before == value)
            return zero(msg);

        one(msg);
        bits(msg, key ^ value, count);
    }
};

static void write_pc(writer_t& w, uint32_t key, const uint8_t* from, const uint8_t* to)
{
    const uint32_t time = at<uint32_t>(to, 0);
    const uint32_t delta = time - at<uint32_t>(from, 0);

    if (delta > TIME_DELTA_MAX)
    {
        w.zero(w.msg);
        w.longs(w.msg, (int32_t)time);
    }
    else
    {
        w.one(w.msg);
        w.byte(w.msg, (int32_t)delta);
    }

    if (at<uint32_t>(to, 48) == at<uint32_t>(from, 48))
        w.zero(w.msg);
    else
    {
        w.one(w.msg);
        w.bits(w.msg, at<uint32_t>(from, 48) ^ at<uint32_t>(to, 48), WEAPON_BITS);
    }

    if (!memcmp(from + 52, to + 52, 16))
        w.zero(w.msg);
    else
    {
        w.one(w.msg);

        for (size_t offset = 52; offset <= 64; offset += 4)
            w.longs(w.msg, (int32_t)(at<uint32_t>(from, offset) ^ at<uint32_t>(to, offset)));
    }

    w.zero(w.msg);

    const uint32_t buttons = at<uint32_t>(to, 4);
    const uint32_t old_buttons = at<uint32_t>(from, 4);
    const bool moves_same = to[28] == from[28] && to[29] == from[29];
    const bool rest_same = ((buttons ^ old_buttons) & ~1u) == 0 && at<uint32_t>(from, 20) == at<uint32_t>(to, 20) && at<uint32_t>(from, 24) == at<uint32_t>(to, 24) && at<uint32_t>(from, 16) == at<uint32_t>(to, 16) && at<uint16_t>(from, 34) == at<uint16_t>(to, 34) && from[36] == to[36];

    uint32_t end = END_FULL;

    if (rest_same)
    {
        if (at<uint32_t>(from, 8) == at<uint32_t>(to, 8) && at<uint32_t>(from, 12) == at<uint32_t>(to, 12) && ((buttons ^ old_buttons) & 1) == 0 && moves_same)
        {
            w.bits(w.msg, key, 1);
            end = END_SAME;
        }
        else
        {
            w.bits(w.msg, key ^ 1, 1);
            w.bits(w.msg, key, 1);

            const uint32_t turn_key = time ^ key;

            w.bits(w.msg, turn_key ^ buttons, 1);
            w.changed_short(from, to, 8, turn_key);
            w.changed_short(from, to, 12, turn_key);
            w.changed_byte(from, to, 28, turn_key);
            w.changed_byte(from, to, 29, turn_key);
            end = END_TURN;
        }
    }
    else
    {
        w.bits(w.msg, key ^ 1, 1);
        w.bits(w.msg, key ^ 1, 1);
        w.bits(w.msg, key ^ buttons, 1);
        w.changed_short(from, to, 8, key);
        w.changed_short(from, to, 12, key);
        w.changed_byte(from, to, 28, key);
        w.changed_byte(from, to, 29, key);

        const uint32_t full_key = time ^ key;

        w.changed_short(from, to, 16, full_key);
        w.changed_bits(old_buttons >> 1, buttons >> 1, full_key, BUTTON_BITS);
        w.changed_bits(at<uint32_t>(from, 20), at<uint32_t>(to, 20), full_key, 32);
        w.changed_bits(at<uint32_t>(from, 24), at<uint32_t>(to, 24), full_key, 32);

        if (buttons & BUTTON_EXTRA)
            for (size_t offset = 37; offset <= 39; ++offset)
                w.changed_byte(from, to, offset, full_key);

        if (buttons & BUTTON_EXO)
            for (size_t offset = 40; offset <= 44; ++offset)
                w.changed_byte(from, to, offset, full_key);

        if (buttons & BUTTON_OFFHAND)
        {
            w.changed_bits((uint32_t)(int32_t)at<int16_t>(from, 34), (uint32_t)(int32_t)at<int16_t>(to, 34), full_key, OFFHAND_BITS);
            w.changed_bits(from[36], to[36], full_key, OFFHAND_SLOT_BITS);
        }

        if (buttons & BUTTON_REMOTE)
            w.changed_bits(at<uint16_t>(from, 32), at<uint16_t>(to, 32), full_key, REMOTE_BITS);
    }

    w.bits(w.msg, end, END_BITS);
}

static uint64_t MSG_WriteDeltaUsercmdKey_d(HOOK_ARGS)
{
    if (!g_pc || !a3 || !a4)
        return ((hook_passthrough_t)MSG_WriteDeltaUsercmdKey_s)(HOOK_FORWARD);

    writer_t w;
    w.msg = a1;
    w.zero = (write_bit_t)(g_base + s1_addr::net::MSG_WriteBit0);
    w.one = (write_bit_t)(g_base + s1_addr::net::MSG_WriteBit1);
    w.bits = (write_bits_t)(g_base + s1_addr::net::MSG_WriteBits);
    w.longs = (write_long_t)(g_base + s1_addr::net::MSG_WriteLong);
    w.byte = (write_byte_t)(g_base + s1_addr::net::MSG_WriteByte);
    w.shorts = (write_short_t)(g_base + s1_addr::net::MSG_WriteShort);

    write_pc(w, (uint32_t)a2, (const uint8_t*)a3, (const uint8_t*)a4);

    return 0;
}

void s1_usercmd_pc(bool on)
{
    g_pc = on;
}

bool s1_usercmd_install()
{
    g_base = (uintptr_t)get_base_address();

    return HOOK(MSG_WriteDeltaUsercmdKey, g_base + s1_addr::net::MSG_WriteDeltaUsercmdKey);
}
