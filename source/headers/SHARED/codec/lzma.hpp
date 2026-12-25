#pragma once

struct lzma_unpacker_t
{
    void* stream;
    bool  no_memory;
};

bool lzma_unpack(lzma_unpacker_t* unpacker, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size);
void lzma_unpacker_free(lzma_unpacker_t* unpacker);
