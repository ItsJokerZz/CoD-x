#include "TITLES/T7/includes.hpp"


static constexpr uint8_t RETURN[] = { 0xC3 };
static constexpr uint8_t READINESS[] = { 0xC7, 0x06, 0xDE, 0x23, 0xF1, 0x1F, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 };
static constexpr uint8_t ZERO_R13[] = { 0x45, 0x31, 0xED };
static constexpr uint8_t LAN_FLAG[] = { 0x00 };
static constexpr uint8_t LAN_LEVEL[] = { 0x06 };
static constexpr uint8_t SHORT_JUMP[] = { 0xEB };
static constexpr uint8_t JUMP_PAST_WAIT[] = { 0xE9, 0xB8, 0x00, 0x00, 0x00, 0x90 };
static constexpr uint8_t JUMP_PAST_ERROR[] = { 0xE9, 0x82, 0x00, 0x00, 0x00, 0x90 };
static constexpr uint8_t NOP5[] = { 0x0F, 0x1F, 0x44, 0x00, 0x00 };
static constexpr uint8_t NOP6[] = { 0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00 };

static constexpr uint32_t PLATFORM_SESSIONS_HASH = 0xDA4EEA7A;
static constexpr uintptr_t BUCKET_MASK = 0x3FF;
static constexpr int LINKS_MAX = 64;

struct byte_patch_t
{
    uintptr_t      offset;
    const uint8_t* bytes;
    size_t         size;
};

static const byte_patch_t PATCHES[] = {
    { t7_addr::demonware::OnlineReadiness, READINESS, sizeof(READINESS) },
    { t7_addr::demonware::DWNetStart_onlineFlag, ZERO_R13, sizeof(ZERO_R13) },
    { t7_addr::demonware::DWNetStart_restartFlag, LAN_FLAG, sizeof(LAN_FLAG) },
    { t7_addr::demonware::HostCreate_onlineLevel, LAN_LEVEL, sizeof(LAN_LEVEL) },
    { t7_addr::demonware::SigninLocalClient_waitBranch, JUMP_PAST_WAIT, sizeof(JUMP_PAST_WAIT) },
    { t7_addr::demonware::SigninLocalClient_errorBranch, JUMP_PAST_ERROR, sizeof(JUMP_PAST_ERROR) },
    { t7_addr::demonware::Live_OnDWDisconnect, RETURN, sizeof(RETURN) },
    { t7_addr::demonware::DWConnect_failPopupCall, NOP5, sizeof(NOP5) },
    { t7_addr::demonware::LobbyHostAddLocal_onlineBranch, NOP6, sizeof(NOP6) },
    { t7_addr::demonware::LocalClientsReady_onlineBranch, NOP6, sizeof(NOP6) },
    { t7_addr::demonware::LiveUpdate_errorBranchA, SHORT_JUMP, sizeof(SHORT_JUMP) },
    { t7_addr::demonware::LiveUpdate_errorBranchB, SHORT_JUMP, sizeof(SHORT_JUMP) }
};

static uint8_t* find_dvar(uint32_t hash)
{
    const uintptr_t bucket = (uintptr_t)get_base_address() + t7_addr::console::dvarHashTable + (hash & BUCKET_MASK) * sizeof(uintptr_t);

    if (!readable(bucket, sizeof(uintptr_t)))
        return nullptr;

    uintptr_t dvar = *(const uintptr_t*)bucket;

    for (int links = 0; dvar && links < LINKS_MAX; ++links)
    {
        if (!readable(dvar, T7_DVAR_NEXT + sizeof(uintptr_t)))
            return nullptr;

        if (*(const uint32_t*)dvar == hash)
            return (uint8_t*)dvar;

        dvar = *(const uintptr_t*)(dvar + T7_DVAR_NEXT);
    }

    return nullptr;
}

bool t7_demonware_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    size_t applied = 0;
    size_t total = 1;

    if (patch_jump(base + t7_addr::demonware::IsSignedInToDemonware, base + t7_addr::account::IsProfileLoggedOnAndOnline))
        ++applied;

    for (const byte_patch_t& patch : PATCHES)
    {
        ++total;

        if (patch_code(base + patch.offset, patch.bytes, patch.size))
            ++applied;
    }

    log_info("demonware", "%zu of %zu online service checks answered by the client", applied, total);

    return applied == total;
}

void t7_demonware_tick()
{
    uint8_t* dvar = find_dvar(PLATFORM_SESSIONS_HASH);

    if (!dvar || *(const uint32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_INT)
        return;

    volatile int* value = (volatile int*)(dvar + T7_DVAR_CURRENT);
    const int was = *value;

    if (was == 0)
        return;

    t7_dvar_set_int((uintptr_t)dvar, 0);

    if (*value != 0)
        *value = 0;
}
