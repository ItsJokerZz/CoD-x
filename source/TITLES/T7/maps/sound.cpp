#include "TITLES/T7/includes.hpp"

static constexpr int VOICE_COUNT = 288;
static constexpr size_t VOICE_SIZE = 18816;
static constexpr size_t CODEC_SIZE = 0x70;
static constexpr int FORMAT_MP3 = 5;
static constexpr int FORMAT_FLAC = 8;
static constexpr uint32_t MAX_CHANNELS = 8;

static constexpr size_t SLOT_PRE = 2;
static constexpr size_t SLOT_POST = 3;
static constexpr size_t SLOT_AVAILABLE = 4;
static constexpr size_t SLOT_RELEASED = 5;
static constexpr size_t SLOT_HAS_ROOM = 6;
static constexpr size_t SLOT_QUEUE = 7;
static constexpr size_t SLOT_READ = 8;
static constexpr size_t SLOT_STOP = 9;
static constexpr size_t SLOT_CREATE = 10;
static constexpr size_t SLOT_LENGTH = 11;

static constexpr size_t VOICE_CODEC_STATE = 8;
static constexpr size_t VOICE_FRAME_COUNT = 24;
static constexpr size_t VOICE_CHANNELS = 41;
static constexpr size_t VOICE_LOOPING = 42;
static constexpr size_t VOICE_LAST_DATA = 88;
static constexpr size_t VOICE_CONSUMED = 96;
static constexpr size_t VOICE_LAST_QUEUED = 104;
static constexpr size_t MP3_BUFFER_A = 8;
static constexpr size_t MP3_BUFFER_B = 16;
static constexpr size_t MP3_AVAILABLE = 72;

static const uint8_t ACCEPT_MP3_AND_FLAC[] = { 0x3C, 0x05, 0x74, 0x09, 0x3C, 0x08, 0x0F, 0x85, 0xBC, 0x02, 0x00, 0x00, 0x90 };

static flac_voice_t g_voices[VOICE_COUNT];
static flac_voice_work_t g_work = {};
static bool g_installed = false;
static bool g_failed = false;
static uintptr_t g_voice_base = 0;

static int voice_index(uintptr_t voice)
{
    if (voice < g_voice_base)
        return -1;

    const size_t index = (voice - g_voice_base) / VOICE_SIZE;
    return index < (size_t)VOICE_COUNT ? (int)index : -1;
}

static flac_voice_t* voice_of(uintptr_t voice)
{
    const int index = voice_index(voice);
    return index < 0 ? nullptr : &g_voices[index];
}

static constexpr uint32_t REPORTS_MAX = 8;
static uint32_t g_reports = 0;

static void report(flac_voice_t* flac)
{
    if (flac->error[0])
    {
        if (g_reports++ < REPORTS_MAX)
            log_warning("maps", "A sound could not be played: %s", flac->error);
        flac->error[0] = 0;
    }
}

static void codec_nothing(uintptr_t)
{
}

static uint32_t codec_available(uintptr_t voice, uint32_t wanted)
{
    flac_voice_t* const flac = voice_of(voice);

    if (!flac)
        return 0;

    const size_t available = flac_voice_available(flac, wanted, &g_work);

    if (flac->finished)
        report(flac);

    return (uint32_t)available;
}

static bool codec_released(uintptr_t voice, const uint8_t* data)
{
    flac_voice_t* const flac = voice_of(voice);
    return !flac || flac_voice_released(flac, data);
}

static bool codec_has_room(uintptr_t voice)
{
    flac_voice_t* const flac = voice_of(voice);
    return flac && flac_voice_has_room(flac);
}

static void codec_queue(uintptr_t voice, const uint8_t* data, uint64_t size, uint8_t last)
{
    flac_voice_t* const flac = voice_of(voice);

    if (!flac || !flac_voice_has_room(flac))
        return;

    *(uint32_t*)(voice + VOICE_LAST_QUEUED) = last;
    *(const uint8_t**)(voice + VOICE_LAST_DATA) = data;
    flac_voice_queue(flac, data, (size_t)(uint32_t)size, last != 0);
}

static uint32_t codec_read(uintptr_t voice, uint32_t count, float* out)
{
    flac_voice_t* const flac = voice_of(voice);

    if (!flac)
        return 0;

    const size_t read = flac_voice_read(flac, count, out);
    *(uint64_t*)(voice + VOICE_CONSUMED) += read;
    return (uint32_t)read;
}

static constexpr size_t READ_GRANULE = 8;

static uint32_t codec_stop(uintptr_t voice)
{
    flac_voice_t* const flac = voice_of(voice);

    if (flac)
        flac_voice_release(flac);

    return 0;
}

static uintptr_t codec_create(uintptr_t voice, uintptr_t entry)
{
    const int index = voice_index(voice);

    if (index < 0)
        return voice;

    uint32_t channels = *(const uint8_t*)(entry + VOICE_CHANNELS - 16);

    if (channels < 1 || channels > MAX_CHANNELS)
        channels = 2;

    flac_voice_reset(&g_voices[index], channels, *(const uint8_t*)(entry + VOICE_LOOPING - 16) != 0);

    const uintptr_t base = (uintptr_t)get_base_address();
    *(uint32_t*)(base + t7_addr::sound::snd_mp3DecodeState + (size_t)index * sizeof(uint32_t)) = 0;

    const uintptr_t mp3 = *(const uintptr_t*)(voice + VOICE_CODEC_STATE);

    if (mp3)
    {
        *(uint64_t*)(mp3 + MP3_BUFFER_A) = 0;
        *(uint64_t*)(mp3 + MP3_BUFFER_B) = 0;
        *(uint64_t*)(mp3 + MP3_AVAILABLE) = 0;
    }

    return voice;
}

static uint32_t codec_length(uintptr_t voice)
{
    flac_voice_t* const flac = voice_of(voice);
    const uint32_t frames = *(const uint32_t*)(voice + VOICE_FRAME_COUNT);

    if (!flac || !flac->finished || flac->pcm_end - flac->pcm_start >= READ_GRANULE || flac->looping)
        return frames;

    const uint64_t consumed = *(const uint64_t*)(voice + VOICE_CONSUMED);

    return consumed < frames ? (uint32_t)consumed : frames;
}

static void install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    uintptr_t* const mp3 = (uintptr_t*)(base + t7_addr::sound::snd_codecTable + FORMAT_MP3 * CODEC_SIZE);
    uintptr_t* const flac = (uintptr_t*)(base + t7_addr::sound::snd_codecTable + FORMAT_FLAC * CODEC_SIZE);

    if (!mp3[SLOT_CREATE])
        return;

    if (!flac_voice_work_init(&g_work))
    {
        log_error("maps", "Out of memory for PC map sounds, they stay silent");
        g_failed = true;
        return;
    }

    g_voice_base = base + t7_addr::sound::snd_voices;

    flac[SLOT_PRE] = (uintptr_t)&codec_nothing;
    flac[SLOT_POST] = (uintptr_t)&codec_nothing;
    flac[SLOT_AVAILABLE] = (uintptr_t)&codec_available;
    flac[SLOT_RELEASED] = (uintptr_t)&codec_released;
    flac[SLOT_HAS_ROOM] = (uintptr_t)&codec_has_room;
    flac[SLOT_QUEUE] = (uintptr_t)&codec_queue;
    flac[SLOT_READ] = (uintptr_t)&codec_read;
    flac[SLOT_STOP] = (uintptr_t)&codec_stop;
    flac[SLOT_LENGTH] = (uintptr_t)&codec_length;
    flac[SLOT_CREATE] = (uintptr_t)&codec_create;

    if (!patch_code(base + t7_addr::sound::SND_CreateVoice_formatCheck, ACCEPT_MP3_AND_FLAC, sizeof(ACCEPT_MP3_AND_FLAC)))
    {
        log_error("maps", "Couldn't patch the sound engine, PC map sounds stay silent");
        g_failed = true;
        return;
    }

    g_installed = true;
}

void t7_sound_frame()
{
    if (!g_installed && !g_failed)
        install();
}
