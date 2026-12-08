#include "SHARED/codec/flac.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t SYNC = 0x3FFE;
static constexpr int METADATA_STREAMINFO = 0;
static constexpr uint32_t STREAMINFO_SIZE = 34;
static constexpr int MAX_LPC_ORDER = 32;
static constexpr int MAX_FIXED_ORDER = 4;
static constexpr uint32_t CHANNELS_LEFT_SIDE = 8;
static constexpr uint32_t CHANNELS_SIDE_RIGHT = 9;
static constexpr uint32_t CHANNELS_MID_SIDE = 10;

struct bits_t
{
    const uint8_t* data;
    size_t         size;
    size_t         bit;
    bool           bad;
};

static uint32_t read_bits(bits_t* b, int count)
{
    uint32_t value = 0;

    for (int i = 0; i < count; ++i)
    {
        if (b->bit >= b->size * 8)
        {
            b->bad = true;
            return 0;
        }

        const uint8_t byte = b->data[b->bit >> 3];
        value = (value << 1) | (uint32_t)((byte >> (7 - (b->bit & 7))) & 1);
        ++b->bit;
    }

    return value;
}

static uint64_t read_bits64(bits_t* b, int count)
{
    uint64_t value = 0;

    while (count > 0)
    {
        const int take = count > 32 ? 32 : count;
        value = (value << take) | read_bits(b, take);
        count -= take;
    }

    return value;
}

static int32_t read_signed(bits_t* b, int count)
{
    if (count == 0)
        return 0;

    const uint32_t value = read_bits(b, count);
    const uint32_t sign = 1u << (count - 1);

    if (count == 32)
        return (int32_t)value;

    return (int32_t)((value ^ sign) - sign);
}

static uint32_t read_unary(bits_t* b)
{
    uint32_t zeros = 0;

    while (true)
    {
        if (b->bit >= b->size * 8)
        {
            b->bad = true;
            return 0;
        }

        const uint8_t byte = b->data[b->bit >> 3];
        const int shift = 7 - (int)(b->bit & 7);

        if ((b->bit & 7) == 0 && byte == 0 && b->bit + 8 <= b->size * 8)
        {
            zeros += 8;
            b->bit += 8;
            continue;
        }

        ++b->bit;

        if ((byte >> shift) & 1)
            return zeros;

        ++zeros;
    }
}

static void align_byte(bits_t* b)
{
    b->bit = (b->bit + 7) & ~(size_t)7;
}

static uint8_t crc8(const uint8_t* data, size_t size)
{
    uint8_t crc = 0;

    for (size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];

        for (int k = 0; k < 8; ++k)
            crc = (uint8_t)((crc & 0x80) ? (crc << 1) ^ 0x07 : crc << 1);
    }

    return crc;
}

static uint16_t crc16(const uint8_t* data, size_t size)
{
    uint16_t crc = 0;

    for (size_t i = 0; i < size; ++i)
    {
        crc ^= (uint16_t)(data[i] << 8);

        for (int k = 0; k < 8; ++k)
            crc = (uint16_t)((crc & 0x8000) ? (crc << 1) ^ 0x8005 : crc << 1);
    }

    return crc;
}

flac_result_t flac_header(const uint8_t* data, size_t size, flac_info_t* info, size_t* consumed, char* error, size_t error_size)
{
    *consumed = 0;

    if (size < 4)
    {
        error_text(error, error_size, "FLAC stream header is cut short");
        return FLAC_SHORT;
    }

    if (memcmp(data, "fLaC", 4))
    {
        error_text(error, error_size, "not a FLAC stream");
        return FLAC_BAD;
    }

    size_t at = 4;
    bool streaminfo = false;
    bool last = false;

    while (!last)
    {
        if (at + 4 > size)
        {
            error_text(error, error_size, "FLAC metadata runs past the end");
            return FLAC_SHORT;
        }

        last = (data[at] & 0x80) != 0;
        const int type = data[at] & 0x7F;
        const size_t length = ((size_t)data[at + 1] << 16) | ((size_t)data[at + 2] << 8) | data[at + 3];
        at += 4;

        if (at + length > size)
        {
            error_text(error, error_size, "FLAC metadata block runs past the end");
            return FLAC_SHORT;
        }

        if (type == METADATA_STREAMINFO && length >= STREAMINFO_SIZE)
        {
            bits_t b = { data + at, length, 0, false };
            info->min_block = read_bits(&b, 16);
            info->max_block = read_bits(&b, 16);
            read_bits(&b, 24);
            read_bits(&b, 24);
            info->sample_rate = read_bits(&b, 20);
            info->channels = read_bits(&b, 3) + 1;
            info->bits = read_bits(&b, 5) + 1;
            info->total_frames = read_bits64(&b, 36);
            streaminfo = true;
        }

        at += length;
    }

    if (!streaminfo)
    {
        error_text(error, error_size, "FLAC stream has no STREAMINFO");
        return FLAC_BAD;
    }

    *consumed = at;
    return FLAC_OK;
}

bool flac_open(flac_t* flac, const uint8_t* data, size_t size, char* error, size_t error_size)
{
    memset(flac, 0, sizeof(*flac));

    size_t consumed = 0;

    if (flac_header(data, size, &flac->info, &consumed, error, error_size) != FLAC_OK)
        return false;

    flac->work = (int32_t*)codx_malloc(FLAC_WORK_BYTES);

    if (!flac->work)
    {
        error_text(error, error_size, "out of memory for the FLAC decoder");
        return false;
    }

    flac->data = data;
    flac->size = size;
    flac->position = consumed;
    return true;
}

void flac_close(flac_t* flac)
{
    codx_free(flac->work);
    flac->work = nullptr;
}


static bool read_residual(bits_t* b, int32_t* out, uint32_t block, int order, char* error, size_t error_size)
{
    const uint32_t method = read_bits(b, 2);

    if (method > 1)
    {
        error_text(error, error_size, "FLAC residual method %u is reserved", method);
        return false;
    }

    const int param_bits = method == 0 ? 4 : 5;
    const uint32_t escape = method == 0 ? 15 : 31;
    const uint32_t partition_order = read_bits(b, 4);
    const uint32_t partitions = 1u << partition_order;

    if ((block >> partition_order) < (uint32_t)order && partition_order)
    {
        error_text(error, error_size, "FLAC residual partition is smaller than the predictor order");
        return false;
    }

    uint32_t at = (uint32_t)order;

    for (uint32_t p = 0; p < partitions; ++p)
    {
        uint32_t count = block >> partition_order;

        if (p == 0)
        {
            if (count < (uint32_t)order)
            {
                error_text(error, error_size, "FLAC residual partition is smaller than the predictor order");
                return false;
            }

            count -= (uint32_t)order;
        }

        if (at + count > block)
        {
            error_text(error, error_size, "FLAC residual overruns the block");
            return false;
        }

        const uint32_t param = read_bits(b, param_bits);

        if (param == escape)
        {
            const int raw = (int)read_bits(b, 5);

            for (uint32_t i = 0; i < count; ++i)
                out[at++] = read_signed(b, raw);
        }
        else
        {
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint32_t q = read_unary(b);
                const uint32_t value = (q << param) | (param ? read_bits(b, (int)param) : 0);
                out[at++] = (int32_t)(value >> 1) ^ -(int32_t)(value & 1);
            }
        }

        if (b->bad)
        {
            error_text(error, error_size, "FLAC residual runs past the frame");
            return false;
        }
    }

    return true;
}

static bool read_subframe(bits_t* b, int32_t* out, uint32_t block, int bits, char* error, size_t error_size)
{
    if (read_bits(b, 1) != 0)
    {
        error_text(error, error_size, "FLAC subframe padding bit is set");
        return false;
    }

    const uint32_t type = read_bits(b, 6);
    int wasted = 0;

    if (read_bits(b, 1))
        wasted = (int)read_unary(b) + 1;

    const int sample_bits = bits - wasted;

    if (sample_bits <= 0 || sample_bits > 32)
    {
        error_text(error, error_size, "FLAC subframe has %d bits per sample", sample_bits);
        return false;
    }

    if (type == 0)
    {
        const int32_t value = read_signed(b, sample_bits);

        for (uint32_t i = 0; i < block; ++i)
            out[i] = value;
    }
    else if (type == 1)
    {
        for (uint32_t i = 0; i < block; ++i)
            out[i] = read_signed(b, sample_bits);
    }
    else if (type >= 8 && type <= 12)
    {
        const int order = (int)(type & 7);

        if (order > MAX_FIXED_ORDER || (uint32_t)order > block)
        {
            error_text(error, error_size, "FLAC fixed predictor order %d is invalid", order);
            return false;
        }

        for (int i = 0; i < order; ++i)
            out[i] = read_signed(b, sample_bits);

        if (!read_residual(b, out, block, order, error, error_size))
            return false;

        for (uint32_t i = (uint32_t)order; i < block; ++i)
        {
            int64_t prediction = 0;

            switch (order)
            {
                case 1:
                    prediction = out[i - 1];
                    break;
                case 2:
                    prediction = 2 * (int64_t)out[i - 1] - out[i - 2];
                    break;
                case 3:
                    prediction = 3 * (int64_t)out[i - 1] - 3 * (int64_t)out[i - 2] + out[i - 3];
                    break;
                case 4:
                    prediction = 4 * (int64_t)out[i - 1] - 6 * (int64_t)out[i - 2] + 4 * (int64_t)out[i - 3] - out[i - 4];
                    break;
                default:
                    break;
            }

            out[i] = (int32_t)(prediction + out[i]);
        }
    }
    else if (type >= 32)
    {
        const int order = (int)(type & 31) + 1;

        if ((uint32_t)order > block)
        {
            error_text(error, error_size, "FLAC LPC order %d exceeds the block", order);
            return false;
        }

        for (int i = 0; i < order; ++i)
            out[i] = read_signed(b, sample_bits);

        const int precision = (int)read_bits(b, 4) + 1;

        if (precision == 16)
        {
            error_text(error, error_size, "FLAC LPC precision is reserved");
            return false;
        }

        const int shift = read_signed(b, 5);

        if (shift < 0)
        {
            error_text(error, error_size, "FLAC LPC shift is negative");
            return false;
        }

        int32_t coefficients[MAX_LPC_ORDER];

        for (int i = 0; i < order; ++i)
            coefficients[i] = read_signed(b, precision);

        if (!read_residual(b, out, block, order, error, error_size))
            return false;

        for (uint32_t i = (uint32_t)order; i < block; ++i)
        {
            int64_t sum = 0;

            for (int j = 0; j < order; ++j)
                sum += (int64_t)coefficients[j] * out[i - 1 - (uint32_t)j];

            out[i] = (int32_t)((sum >> shift) + out[i]);
        }
    }
    else
    {
        error_text(error, error_size, "FLAC subframe type %u is reserved", type);
        return false;
    }

    if (wasted)
        for (uint32_t i = 0; i < block; ++i)
            out[i] = (int32_t)((uint32_t)out[i] << wasted);

    if (b->bad)
    {
        error_text(error, error_size, "FLAC subframe runs past the stream");
        return false;
    }

    return true;
}

static int16_t to16(int32_t value, uint32_t bits)
{
    if (bits == 16)
        return (int16_t)value;

    if (bits > 16)
        return (int16_t)(value >> (bits - 16));

    return (int16_t)((uint32_t)value << (16 - bits));
}

flac_result_t flac_frame(const flac_info_t* info, int32_t* work, const uint8_t* data, size_t size, int16_t* out, size_t capacity_frames, size_t* frames,
    uint32_t* channels_out, size_t* consumed, char* error, size_t error_size)
{
    *frames = 0;
    *consumed = 0;
    *channels_out = 0;

    bits_t b = { data, size, 0, false };

    if (read_bits(&b, 14) != SYNC)
    {
        error_text(error, error_size, "FLAC frame sync not found");
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    read_bits(&b, 1);
    read_bits(&b, 1);

    const uint32_t block_code = read_bits(&b, 4);
    const uint32_t rate_code = read_bits(&b, 4);
    const uint32_t assignment = read_bits(&b, 4);
    const uint32_t size_code = read_bits(&b, 3);
    read_bits(&b, 1);

    const uint32_t first = read_bits(&b, 8);
    int extra = 0;

    if ((first & 0x80) == 0)
        extra = 0;
    else if ((first & 0xE0) == 0xC0)
        extra = 1;
    else if ((first & 0xF0) == 0xE0)
        extra = 2;
    else if ((first & 0xF8) == 0xF0)
        extra = 3;
    else if ((first & 0xFC) == 0xF8)
        extra = 4;
    else if ((first & 0xFE) == 0xFC)
        extra = 5;
    else if (first == 0xFE)
        extra = 6;
    else
    {
        error_text(error, error_size, "FLAC frame number is malformed");
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    for (int i = 0; i < extra; ++i)
        read_bits(&b, 8);

    uint32_t block = 0;

    if (block_code == 1)
        block = 192;
    else if (block_code >= 2 && block_code <= 5)
        block = 576u << (block_code - 2);
    else if (block_code == 6)
        block = read_bits(&b, 8) + 1;
    else if (block_code == 7)
        block = read_bits(&b, 16) + 1;
    else if (block_code >= 8)
        block = 256u << (block_code - 8);

    if (rate_code == 12)
        read_bits(&b, 8);
    else if (rate_code == 13 || rate_code == 14)
        read_bits(&b, 16);

    const size_t header_bytes = b.bit / 8;
    const uint32_t header_crc = read_bits(&b, 8);

    if (b.bad || crc8(data, header_bytes) != header_crc)
    {
        error_text(error, error_size, "FLAC frame header CRC mismatch");
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    static const uint32_t SIZES[8] = { 0, 8, 12, 0, 16, 20, 24, 32 };
    const uint32_t bits = size_code == 0 ? info->bits : SIZES[size_code];
    const uint32_t channels = assignment < CHANNELS_LEFT_SIDE ? assignment + 1 : 2;

    if (block == 0 || block > FLAC_MAX_BLOCK || bits == 0 || assignment > CHANNELS_MID_SIDE || channels > FLAC_MAX_CHANNELS)
    {
        error_text(error, error_size, "FLAC frame has an unsupported layout (block %u, bits %u, channels %u)", block, bits, assignment);
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    if (capacity_frames < block)
    {
        error_text(error, error_size, "FLAC output buffer holds %zu frames, the block has %u", capacity_frames, block);
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    for (uint32_t c = 0; c < channels; ++c)
    {
        int channel_bits = (int)bits;

        if ((assignment == CHANNELS_LEFT_SIDE && c == 1) || (assignment == CHANNELS_SIDE_RIGHT && c == 0) || (assignment == CHANNELS_MID_SIDE && c == 1))
            ++channel_bits;

        if (!read_subframe(&b, work + (size_t)c * FLAC_MAX_BLOCK, block, channel_bits, error, error_size))
            return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    align_byte(&b);

    const size_t frame_bytes = b.bit / 8;
    const uint32_t frame_crc = read_bits(&b, 16);

    if (b.bad || crc16(data, frame_bytes) != frame_crc)
    {
        error_text(error, error_size, "FLAC frame CRC mismatch");
        return b.bad ? FLAC_SHORT : FLAC_BAD;
    }

    int32_t* const a = work;
    int32_t* const s = work + FLAC_MAX_BLOCK;

    if (assignment == CHANNELS_LEFT_SIDE)
    {
        for (uint32_t i = 0; i < block; ++i)
            s[i] = a[i] - s[i];
    }
    else if (assignment == CHANNELS_SIDE_RIGHT)
    {
        for (uint32_t i = 0; i < block; ++i)
            a[i] = a[i] + s[i];
    }
    else if (assignment == CHANNELS_MID_SIDE)
    {
        for (uint32_t i = 0; i < block; ++i)
        {
            const int32_t side = s[i];
            const int32_t mid = (int32_t)(((uint32_t)a[i] << 1) | (uint32_t)(side & 1));
            a[i] = (mid + side) >> 1;
            s[i] = (mid - side) >> 1;
        }
    }

    for (uint32_t i = 0; i < block; ++i)
        for (uint32_t c = 0; c < channels; ++c)
            out[(size_t)i * channels + c] = to16(work[(size_t)c * FLAC_MAX_BLOCK + i], bits);

    *consumed = b.bit / 8;
    *channels_out = channels;
    *frames = block;
    return FLAC_OK;
}

bool flac_next(flac_t* flac, int16_t* out, size_t capacity_frames, size_t* frames, char* error, size_t error_size)
{
    *frames = 0;

    if (flac->position >= flac->size)
    {
        flac->ended = true;
        return true;
    }

    uint32_t channels = 0;
    size_t consumed = 0;

    if (flac_frame(&flac->info, flac->work, flac->data + flac->position, flac->size - flac->position, out, capacity_frames, frames, &channels, &consumed, error,
            error_size) != FLAC_OK)
        return false;

    flac->position += consumed;
    flac->frames_out += *frames;
    return true;
}


bool flac_decode_all(const uint8_t* data, size_t size, int16_t** out, uint64_t* frames, flac_info_t* info, char* error, size_t error_size)
{
    flac_t flac;
    *out = nullptr;
    *frames = 0;

    if (!flac_open(&flac, data, size, error, error_size))
        return false;

    *info = flac.info;

    const size_t channels = flac.info.channels;
    size_t capacity = (size_t)(flac.info.total_frames ? flac.info.total_frames : FLAC_MAX_BLOCK);
    int16_t* buffer = (int16_t*)codx_malloc((capacity + FLAC_MAX_BLOCK) * channels * sizeof(int16_t));
    size_t used = 0;

    if (!buffer)
    {
        flac_close(&flac);
        error_text(error, error_size, "out of memory for %zu decoded FLAC frames", capacity);
        return false;
    }

    while (!flac.ended)
    {
        if (used + FLAC_MAX_BLOCK > capacity + FLAC_MAX_BLOCK)
        {
            capacity = (used + FLAC_MAX_BLOCK) * 2;
            int16_t* const grown = (int16_t*)codx_realloc(buffer, (capacity + FLAC_MAX_BLOCK) * channels * sizeof(int16_t));

            if (!grown)
            {
                codx_free(buffer);
                flac_close(&flac);
                error_text(error, error_size, "out of memory for decoded FLAC audio");
                return false;
            }

            buffer = grown;
        }

        size_t got = 0;

        if (!flac_next(&flac, buffer + used * channels, FLAC_MAX_BLOCK, &got, error, error_size))
        {
            codx_free(buffer);
            flac_close(&flac);
            return false;
        }

        used += got;
    }

    flac_close(&flac);
    *out = buffer;
    *frames = used;
    return true;
}
