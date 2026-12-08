#pragma once

#include "SHARED/codec/flac.hpp"

inline constexpr int FLAC_VOICE_BUFFERS = 2;
inline constexpr size_t FLAC_VOICE_STITCH = 128 * 1024;

struct flac_voice_t
{
    const uint8_t* buffers[FLAC_VOICE_BUFFERS];
    size_t         sizes[FLAC_VOICE_BUFFERS];
    bool           lasts[FLAC_VOICE_BUFFERS];
    int            count;
    size_t         position;
    bool           looping;
    bool           have_info;
    bool           finished;
    bool           decoded_since_wrap;
    bool           delivered_dry;
    uint32_t       channels;
    flac_info_t    info;
    int16_t*       pcm;
    size_t         pcm_capacity;
    size_t         pcm_start;
    size_t         pcm_end;
    uint64_t       delivered;
    char           error[FLAC_ERROR_SIZE];
};

struct flac_voice_work_t
{
    int32_t* work;
    uint8_t* stitch;
};

bool flac_voice_work_init(flac_voice_work_t* work);
void flac_voice_reset(flac_voice_t* voice, uint32_t channels, bool looping);
void flac_voice_release(flac_voice_t* voice);
bool flac_voice_has_room(const flac_voice_t* voice);
void flac_voice_queue(flac_voice_t* voice, const uint8_t* data, size_t size, bool last);
bool flac_voice_released(const flac_voice_t* voice, const uint8_t* data);
size_t flac_voice_available(flac_voice_t* voice, size_t wanted, const flac_voice_work_t* work);
size_t flac_voice_read(flac_voice_t* voice, size_t count, float* out);
