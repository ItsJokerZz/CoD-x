#include "SHARED/codec/flacvoice.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr float PCM_SCALE = 1.0f / 32767.0f;
static constexpr size_t PCM_MIN_FRAMES = 8192;

enum step_t
{
    STEP_PROGRESS,
    STEP_STALL,
    STEP_DONE,
};

bool flac_voice_work_init(flac_voice_work_t* work)
{
    if (!work->work)
        work->work = (int32_t*)codx_malloc(FLAC_WORK_BYTES);

    if (!work->stitch)
        work->stitch = (uint8_t*)codx_malloc(FLAC_VOICE_STITCH);

    return work->work && work->stitch;
}

void flac_voice_reset(flac_voice_t* voice, uint32_t channels, bool looping)
{
    int16_t* const pcm = voice->pcm;
    const size_t capacity = voice->pcm_capacity;

    memset(voice, 0, sizeof(*voice));
    voice->pcm = pcm;
    voice->pcm_capacity = capacity;
    voice->channels = channels;
    voice->looping = looping;
}

void flac_voice_release(flac_voice_t* voice)
{
    codx_free(voice->pcm);
    memset(voice, 0, sizeof(*voice));
}

bool flac_voice_has_room(const flac_voice_t* voice)
{
    return !voice->finished && voice->count < FLAC_VOICE_BUFFERS;
}

void flac_voice_queue(flac_voice_t* voice, const uint8_t* data, size_t size, bool last)
{
    if (voice->finished || voice->count >= FLAC_VOICE_BUFFERS)
        return;

    voice->buffers[voice->count] = data;
    voice->sizes[voice->count] = size;
    voice->lasts[voice->count] = last;
    ++voice->count;
}

bool flac_voice_released(const flac_voice_t* voice, const uint8_t* data)
{
    for (int i = 0; i < voice->count; ++i)
        if (voice->buffers[i] == data)
            return false;

    return true;
}

static void pop(flac_voice_t* voice)
{
    for (int i = 1; i < voice->count; ++i)
    {
        voice->buffers[i - 1] = voice->buffers[i];
        voice->sizes[i - 1] = voice->sizes[i];
        voice->lasts[i - 1] = voice->lasts[i];
    }

    --voice->count;
    voice->buffers[voice->count] = nullptr;
    voice->sizes[voice->count] = 0;
    voice->lasts[voice->count] = false;
    voice->position = 0;
}

static void finish(flac_voice_t* voice)
{
    voice->finished = true;

    while (voice->count)
        pop(voice);
}

static step_t buffer_end(flac_voice_t* voice)
{
    if (voice->looping && voice->count == 1 && voice->lasts[0])
    {
        if (!voice->decoded_since_wrap)
        {
            finish(voice);
            return STEP_DONE;
        }

        voice->decoded_since_wrap = false;
        voice->position = 0;
        return STEP_PROGRESS;
    }

    const bool last = voice->lasts[0];
    pop(voice);

    if (last)
    {
        finish(voice);
        return STEP_DONE;
    }

    return STEP_PROGRESS;
}

static step_t advance(flac_voice_t* voice, size_t consumed)
{
    const size_t rest = voice->sizes[0] - voice->position;

    if (consumed < rest)
    {
        voice->position += consumed;
        return STEP_PROGRESS;
    }

    if (consumed == rest)
        return buffer_end(voice);

    const size_t into_next = consumed - rest;
    pop(voice);
    voice->position = into_next;

    if (voice->count && voice->position >= voice->sizes[0])
        return buffer_end(voice);

    return STEP_PROGRESS;
}

static bool more_may_come(const flac_voice_t* voice, bool stitched)
{
    if (stitched)
        return !voice->lasts[1];

    if (voice->count > 1)
        return true;

    return !voice->lasts[0];
}

static bool reserve(flac_voice_t* voice, size_t block)
{
    const size_t unread = voice->pcm_end - voice->pcm_start;

    if (voice->pcm_start && voice->pcm)
    {
        memmove(voice->pcm, voice->pcm + voice->pcm_start * voice->channels, unread * voice->channels * sizeof(int16_t));
        voice->pcm_start = 0;
        voice->pcm_end = unread;
    }

    const size_t needed = (unread + block) * voice->channels;

    if (needed <= voice->pcm_capacity)
        return true;

    size_t capacity = voice->pcm_capacity ? voice->pcm_capacity : PCM_MIN_FRAMES * voice->channels;

    while (capacity < needed)
        capacity *= 2;

    int16_t* const grown = (int16_t*)codx_realloc(voice->pcm, capacity * sizeof(int16_t));

    if (!grown)
        return false;

    voice->pcm = grown;
    voice->pcm_capacity = capacity;
    return true;
}

static step_t step(flac_voice_t* voice, const flac_voice_work_t* work)
{
    if (voice->finished)
        return STEP_DONE;

    if (!voice->count)
        return STEP_STALL;

    const size_t rest = voice->sizes[0] - voice->position;

    if (!rest)
        return buffer_end(voice);

    const uint8_t* view = voice->buffers[0] + voice->position;
    size_t length = rest;
    bool stitched = false;

    if (voice->count > 1 && rest < FLAC_VOICE_STITCH)
    {
        const size_t take = voice->sizes[1] < FLAC_VOICE_STITCH - rest ? voice->sizes[1] : FLAC_VOICE_STITCH - rest;
        memcpy(work->stitch, view, rest);
        memcpy(work->stitch + rest, voice->buffers[1], take);
        view = work->stitch;
        length = rest + take;
        stitched = true;
    }

    size_t consumed = 0;
    flac_result_t result;

    if (length >= 4 && !memcmp(view, "fLaC", 4))
    {
        result = flac_header(view, length, &voice->info, &consumed, voice->error, sizeof(voice->error));

        if (result == FLAC_OK)
        {
            voice->have_info = true;
            return advance(voice, consumed);
        }
    }
    else if (!voice->have_info)
    {
        snprintf(voice->error, sizeof(voice->error), "FLAC sound does not start with a stream header");
        result = FLAC_BAD;
    }
    else
    {
        const size_t block = voice->info.max_block ? voice->info.max_block : FLAC_MAX_BLOCK;

        if (!reserve(voice, block))
        {
            snprintf(voice->error, sizeof(voice->error), "out of memory for %zu decoded FLAC frames", block);
            finish(voice);
            return STEP_DONE;
        }

        size_t frames = 0;
        uint32_t channels = 0;
        int16_t* const out = voice->pcm + voice->pcm_end * voice->channels;
        result = flac_frame(&voice->info, work->work, view, length, out, voice->pcm_capacity / voice->channels - voice->pcm_end, &frames, &channels, &consumed, voice->error,
            sizeof(voice->error));

        if (result == FLAC_OK)
        {
            if (channels != voice->channels)
            {
                snprintf(voice->error, sizeof(voice->error), "FLAC frame has %u channels, the sound has %u", channels, voice->channels);
                finish(voice);
                return STEP_DONE;
            }

            voice->pcm_end += frames;
            voice->decoded_since_wrap = true;
            return advance(voice, consumed);
        }
    }

    if (result == FLAC_SHORT && length < FLAC_VOICE_STITCH && more_may_come(voice, stitched))
        return STEP_STALL;

    finish(voice);
    return STEP_DONE;
}

size_t flac_voice_available(flac_voice_t* voice, size_t wanted, const flac_voice_work_t* work)
{
    int guard = 0;

    while (voice->pcm_end - voice->pcm_start < wanted && guard++ < 64)
    {
        if (step(voice, work) != STEP_PROGRESS)
            break;
    }

    return voice->pcm_end - voice->pcm_start;
}

size_t flac_voice_read(flac_voice_t* voice, size_t count, float* out)
{
    const size_t available = voice->pcm_end - voice->pcm_start;

    if (count > available)
        count = available;

    const int16_t* const in = voice->pcm + voice->pcm_start * voice->channels;
    const size_t samples = count * voice->channels;

    for (size_t i = 0; i < samples; ++i)
        out[i] = (float)in[i] * PCM_SCALE;

    voice->pcm_start += count;
    voice->delivered += count;

    if (voice->pcm_start == voice->pcm_end)
    {
        voice->pcm_start = 0;
        voice->pcm_end = 0;
    }

    return count;
}
