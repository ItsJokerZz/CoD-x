#include "includes.hpp"

#include "third_party/xz/src/liblzma/api/lzma.h"

static constexpr size_t PROPS_SIZE = 5;
static constexpr size_t WINDOW_MIN = 1024 * 1024;

static void* take(void*, size_t count, size_t size)
{
    return codx_malloc(count * size);
}

static void give(void*, void* address)
{
    codx_free(address);
}

static const lzma_allocator g_allocator = { take, give, nullptr };

static lzma_ret begin(lzma_stream* stream, const uint8_t* props, size_t out_size)
{
    lzma_filter filters[2] = { { LZMA_FILTER_LZMA1, nullptr }, { LZMA_VLI_UNKNOWN, nullptr } };

    const lzma_ret decoded = lzma_properties_decode(&filters[0], &g_allocator, props, PROPS_SIZE);

    if (decoded != LZMA_OK)
        return decoded;

    ((lzma_options_lzma*)filters[0].options)->dict_size = (uint32_t)(out_size < WINDOW_MIN ? WINDOW_MIN : out_size);

    const lzma_ret result = lzma_raw_decoder(stream, filters);

    codx_free(filters[0].options);

    return result;
}

bool lzma_unpack(lzma_unpacker_t* unpacker, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size)
{
    if (in_size <= PROPS_SIZE)
        return false;

    if (!unpacker->stream)
    {
        unpacker->stream = codx_calloc(1, sizeof(lzma_stream));

        unpacker->no_memory = !unpacker->stream;

        if (unpacker->no_memory)
            return false;

        ((lzma_stream*)unpacker->stream)->allocator = &g_allocator;
    }

    lzma_stream* const stream = (lzma_stream*)unpacker->stream;

    const lzma_ret begun = begin(stream, in, out_size);

    unpacker->no_memory = begun == LZMA_MEM_ERROR;

    if (begun != LZMA_OK)
        return false;

    stream->next_in = in + PROPS_SIZE;
    stream->avail_in = in_size - PROPS_SIZE;
    stream->next_out = out;
    stream->avail_out = out_size;

    lzma_ret result = LZMA_OK;

    while (result == LZMA_OK && stream->avail_out)
        result = lzma_code(stream, LZMA_RUN);

    return !stream->avail_out;
}

void lzma_unpacker_free(lzma_unpacker_t* unpacker)
{
    if (unpacker->stream)
        lzma_end((lzma_stream*)unpacker->stream);

    codx_free(unpacker->stream);
    unpacker->stream = nullptr;
}
