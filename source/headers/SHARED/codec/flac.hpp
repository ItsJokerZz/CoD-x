#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr size_t FLAC_ERROR_SIZE = 128;
inline constexpr uint32_t FLAC_MAX_CHANNELS = 8;
inline constexpr uint32_t FLAC_MAX_BLOCK = 65535;
inline constexpr size_t FLAC_WORK_BYTES = sizeof(int32_t) * FLAC_MAX_CHANNELS * FLAC_MAX_BLOCK;

enum flac_result_t
{
    FLAC_OK,
    FLAC_SHORT,
    FLAC_BAD,
};

struct flac_info_t
{
    uint32_t sample_rate;
    uint32_t channels;
    uint32_t bits;
    uint64_t total_frames;
    uint32_t min_block;
    uint32_t max_block;
};

struct flac_t
{
    const uint8_t* data;
    size_t         size;
    size_t         position;
    flac_info_t    info;
    int32_t*       work;
    uint64_t       frames_out;
    bool           ended;
};

flac_result_t flac_header(const uint8_t* data, size_t size, flac_info_t* info, size_t* consumed, char* error, size_t error_size);
flac_result_t flac_frame(const flac_info_t* info, int32_t* work, const uint8_t* data, size_t size, int16_t* out, size_t capacity_frames, size_t* frames,
    uint32_t* channels, size_t* consumed, char* error, size_t error_size);
bool flac_open(flac_t* flac, const uint8_t* data, size_t size, char* error, size_t error_size);
bool flac_next(flac_t* flac, int16_t* out, size_t capacity_frames, size_t* frames, char* error, size_t error_size);
void flac_close(flac_t* flac);
bool flac_decode_all(const uint8_t* data, size_t size, int16_t** out, uint64_t* frames, flac_info_t* info, char* error, size_t error_size);
