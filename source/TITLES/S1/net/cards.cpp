#include "TITLES/S1/includes.hpp"

static constexpr size_t PARTY_MEMBER_SIZE = 896;
static constexpr size_t PARTY_MEMBER_NAME = 48;
static constexpr size_t PARTY_MEMBER_PATCH = 36;
static constexpr size_t PARTY_MEMBER_BACKGROUND = 40;
static constexpr size_t PARTY_NAME_COMPARE = 16;
static constexpr size_t CLIENT_INFOS = 0x180770;
static constexpr size_t CLIENT_INFO_SIZE = 128;
static constexpr size_t CLIENT_INFO_NAME = 1;
static constexpr size_t CLIENT_INFO_PATCH = 0x44;
static constexpr size_t CLIENT_INFO_BACKGROUND = 0x48;
static constexpr int CLIENTS_MAX = 18;

static void* Party_GetMember_s = nullptr;
static uintptr_t g_base = 0;
alignas(16) static uint8_t g_member[PARTY_MEMBER_SIZE];

static const uint8_t* client_info(int client)
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + s1_addr::client::cgArray);

    if (!clients || client < 0 || client >= CLIENTS_MAX)
        return nullptr;

    return (const uint8_t*)(clients + CLIENT_INFOS + CLIENT_INFO_SIZE * (size_t)client);
}

static uint64_t Party_GetMember_d(uint64_t party, uint64_t index)
{
    const uint64_t member = ((uint64_t(*)(uint64_t, uint64_t))Party_GetMember_s)(party, index);
    const uint8_t* info = client_info((int)index);

    if (!info || !info[CLIENT_INFO_NAME])
        return member;

    const char* name = (const char*)info + CLIENT_INFO_NAME;

    if (member && !strncmp((const char*)member + PARTY_MEMBER_NAME, name, PARTY_NAME_COMPARE))
        return member;

    memset(g_member, 0, sizeof(g_member));
    memcpy(g_member + PARTY_MEMBER_PATCH, info + CLIENT_INFO_PATCH, sizeof(int32_t));
    memcpy(g_member + PARTY_MEMBER_BACKGROUND, info + CLIENT_INFO_BACKGROUND, sizeof(int32_t));

    return (uint64_t)g_member;
}

bool s1_cards_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool ok = HOOK(Party_GetMember, g_base + s1_addr::party::Party_GetMember);

    if (!ok)
        log_warning("connect", "calling cards may be wrong on PC servers");

    return ok;
}
