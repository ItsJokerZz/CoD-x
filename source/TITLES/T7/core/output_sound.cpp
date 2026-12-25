#include "TITLES/T7/includes.hpp"

#include "SHARED/console/output.hpp"

static constexpr int BANK_SLOTS = 32;
static constexpr uintptr_t BANK_FIRST = 0x14060;
static constexpr uintptr_t BANK_SIZE = 0x1270;
static constexpr uintptr_t BANK_LOADED_PATH = 4384;
static constexpr uintptr_t BANK_LOADED_ENTRIES = 4664;
static constexpr uintptr_t BANK_LOADED_DATA = 4672;
static constexpr uintptr_t BANK_PATCH = 4700;
static constexpr uintptr_t BANK_STATE = 4716;
static constexpr uintptr_t FILE_PATH = 2048;
static constexpr uintptr_t FILE_ENTRIES = 2304;
static constexpr uintptr_t FILE_COUNT = 20;

static void* SND_AddBank_s = nullptr;
static void* SND_RemoveBank_s = nullptr;
static void* SND_UpdateBankLoads_s = nullptr;
static void* SND_LoadBankEntries_s = nullptr;

struct bank_t
{
    uintptr_t   at;
    uintptr_t   sounds;
    const char* name;
    bool        patch;
    int32_t     state;
    uint64_t    entries;
};

static bank_t bank_at(int slot)
{
    const uintptr_t at = game_offset(t7_addr::sound::snd_banks) + BANK_FIRST + BANK_SIZE * (uintptr_t)slot;
    const uintptr_t sounds = *(const uintptr_t*)at;

    return { at, sounds, sounds ? *(const char* const*)sounds : nullptr, *(const int32_t*)(at + BANK_PATCH) != 0, *(const int32_t*)(at + BANK_STATE),
             *(const uint64_t*)(at + BANK_LOADED_ENTRIES) };
}

static uint64_t SND_AddBank_d(HOOK_ARGS)
{
    if (a1 && *(const char* const*)a1)
        output_bank_adding(*(const char* const*)a1, (int)a2, (uint32_t)a3 != 0);

    int room = 0;

    for (int i = 0; i < BANK_SLOTS; ++i)
        room += bank_at(i).sounds ? 0 : 1;

    if (room < ((uint32_t)a3 ? 2 : 1))
    {
        log_warning("sound", "The game has no room for the sound bank %s, its sounds are missing", a1 && *(const char* const*)a1 ? *(const char* const*)a1 : "?");
        return 0;
    }

    return ((hook_passthrough_t)SND_AddBank_s)(HOOK_FORWARD);
}

static uint64_t SND_RemoveBank_d(HOOK_ARGS)
{
    for (int i = 0; i < BANK_SLOTS; ++i)
    {
        const bank_t bank = bank_at(i);

        if (a1 && bank.sounds == a1 && bank.name)
            output_bank_removing(i, bank.name, bank.patch);
    }

    return ((hook_passthrough_t)SND_RemoveBank_s)(HOOK_FORWARD);
}

static uint64_t SND_UpdateBankLoads_d(HOOK_ARGS)
{
    bank_t before[BANK_SLOTS];

    for (int i = 0; i < BANK_SLOTS; ++i)
        before[i] = bank_at(i);

    const uint64_t result = ((hook_passthrough_t)SND_UpdateBankLoads_s)(HOOK_FORWARD);

    for (int i = 0; i < BANK_SLOTS; ++i)
    {
        const bank_t bank = bank_at(i);

        if (!bank.name || bank.sounds != before[i].sounds)
            continue;

        if (bank.entries && !before[i].entries)
            output_bank_loaded((const char*)(bank.at + BANK_LOADED_PATH), bank.entries, *(const uint64_t*)(bank.at + BANK_LOADED_DATA));

        if (bank.state != before[i].state)
            output_bank_state(bank.name, bank.patch, before[i].state, bank.state);
    }

    return result;
}

static uint64_t SND_LoadBankEntries_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)SND_LoadBankEntries_s)(HOOK_FORWARD);
    const char* const path = (const char*)(a2 + FILE_PATH);
    const uint32_t count = *(const uint32_t*)(a2 + FILE_COUNT);

    if (!path[0] || !count)
        return result;

    if (*(const uint64_t*)(a2 + FILE_ENTRIES))
        output_bank_entries(path, count);
    else
        output_bank_entries_failed(path);

    return result;
}

bool t7_output_sound_install()
{
    const bool adds = HOOK(SND_AddBank, game_offset(t7_addr::sound::SND_AddBank));
    const bool removes = HOOK(SND_RemoveBank, game_offset(t7_addr::sound::SND_RemoveBank));
    const bool updates = HOOK(SND_UpdateBankLoads, game_offset(t7_addr::sound::SND_UpdateBankLoads));
    const bool entries = HOOK(SND_LoadBankEntries, game_offset(t7_addr::sound::SND_LoadBankEntries));

    return adds && removes && updates && entries;
}
