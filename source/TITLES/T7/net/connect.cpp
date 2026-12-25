#include "TITLES/T7/includes.hpp"

static constexpr size_t INFO_MAX = 2048;
static constexpr size_t BODY_MAX = 4096;
static constexpr size_t CONNECT_LINE_MAX = INFO_MAX + 16;
static constexpr uint32_t PROFILE_VERSION = 3;
static constexpr size_t PROFILE_MAX = 0x2100;
static constexpr char PC_PROTOCOL[] = "18532";
static constexpr char PC_NETFIELD_CHECKSUM[] = "1555298985";

static console_args_t* g_args = nullptr;
static char g_info[INFO_MAX];
static char g_scratch[INFO_MAX];
static char g_line[CONNECT_LINE_MAX];
static uint8_t g_profile[PROFILE_MAX];

static bool put_u32(uint8_t* out, size_t capacity, size_t* used, uint32_t value)
{
    if (*used + sizeof(value) > capacity)
        return false;

    memcpy(out + *used, &value, sizeof(value));
    *used += sizeof(value);

    return true;
}

static bool put_string(uint8_t* out, size_t capacity, size_t* used, const void* data, size_t size)
{
    if (!put_u32(out, capacity, used, (uint32_t)size) || size > capacity - *used)
        return false;

    memcpy(out + *used, data, size);
    *used += size;

    return true;
}

static bool replace(const char* key, const char* value)
{
    if (!info_set(g_info, strlen(g_info), key, value, g_scratch, sizeof(g_scratch)) || strlen(g_scratch) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_scratch, strlen(g_scratch) + 1);

    return true;
}

static bool same_letter(char a, char b)
{
    return (a | 0x20) == (b | 0x20);
}

static bool clan_reserved(const char* tag)
{
    const size_t length = strlen(tag);

    for (size_t i = 0; i < length; ++i)
    {
        const char c = tag[i];

        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
            return true;
    }

    if (length == 4 && tag[0] == '3' && same_letter(tag[1], 'a') && same_letter(tag[2], 'r') && same_letter(tag[3], 'c'))
        return true;

    if (length == 4 && same_letter(tag[0], 'a') && same_letter(tag[1], 't') && same_letter(tag[2], 'v') && same_letter(tag[3], 'i'))
        return true;

    return length >= 3 && same_letter(tag[0], 'c') && (same_letter(tag[1], 'o') || tag[1] == '0') && same_letter(tag[2], 'd');
}

static int slot_for(const char* info)
{
    char text[40];

    if (info_get(info, strlen(info), "xuid", text, sizeof(text)))
    {
        const int slot = identity_slot_of(strtoull(text, nullptr, 16));

        if (slot >= 0)
            return slot;
    }

    return t7_user_joining_identity();
}

static console_args_t* words()
{
    if (!g_args)
        g_args = new console_args_t;

    return g_args;
}

bool t7_connect_build(const uint8_t* body, size_t body_size, const uint8_t* challenge, size_t challenge_size, const char* name, const char* password, uint8_t* out, size_t capacity, size_t* size)
{
    if (size)
        *size = 0;

    if (!body || !challenge || !out || !size || body_size > BODY_MAX)
        return false;

    if (!connect_unwrap(body, body_size, words()) || strlen(g_args->argv[1]) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_args->argv[1], strlen(g_args->argv[1]) + 1);

    const int slot = slot_for(g_info);

    if (!identity_ready(slot))
        return false;

    char second_name[32];
    const char* shown = name;

    if (!shown && slot > 0)
    {
        char first_name[32];

        t7_user_name(slot, second_name, sizeof(second_name));
        t7_user_name(0, first_name, sizeof(first_name));

        if (!strcmp(first_name, second_name))
            snprintf(second_name, sizeof(second_name), "%.30s2", first_name);

        shown = second_name;
    }

    char clan[8];
    bool has_clan = t7_clanname_current(slot, clan, sizeof(clan));

    if (!has_clan && info_get(g_info, strlen(g_info), "clanAbbrev", clan, sizeof(clan)) && clan[0] && clan_reserved(clan))
        has_clan = true;

    if (has_clan && clan_reserved(clan))
    {
        log_info("connect", "Clan tag \"%s\" is reserved, joining without it.", clan);
        clan[0] = 0;
    }

    const uint64_t xuid = identity_xuid(slot);
    char xuid_text[IDENTITY_XUID_TEXT];

    snprintf(xuid_text, sizeof(xuid_text), "%08x%08x", (uint32_t)(xuid >> 32), (uint32_t)xuid);

    const bool edited = (!shown || replace("name", shown)) && (!has_clan || replace("clanAbbrev", clan)) && replace("protocol", PC_PROTOCOL) && replace("netfieldchk", PC_NETFIELD_CHECKSUM) &&
        replace("xuid", xuid_text) && replace("invited", "1") && replace("migrating", "0") && (!password || !password[0] || replace("password", password));

    if (!edited)
    {
        log_error("connect", "The player info or password is too long for this server.");
        return false;
    }

    const int line_size = snprintf(g_line, sizeof(g_line), "connect \"%s\"", g_info);

    if (line_size <= 0 || (size_t)line_size >= sizeof(g_line))
        return false;

    uint8_t key[P521_PUBLIC_DER_MAX];
    size_t key_size = 0;

    if (!identity_public_der(key, sizeof(key), &key_size, slot))
    {
        log_error("connect", "The player's public key could not be read.");
        return false;
    }

    uint8_t digest[SHA512_SIZE];
    uint8_t signature[P521_SIGNATURE_MAX];
    size_t signature_size = 0;

    sha512(challenge, challenge_size, digest);

    if (!identity_sign(digest, sizeof(digest), signature, sizeof(signature), &signature_size, slot))
    {
        log_error("connect", "Signing the server's challenge failed.");
        return false;
    }

    const size_t profile_size = t7_profiles_pack_own(slot, g_profile, sizeof(g_profile));
    size_t used = 0;

    if (!put_string(out, capacity, &used, key, key_size) || !put_string(out, capacity, &used, signature, signature_size) || !put_u32(out, capacity, &used, PROFILE_VERSION) ||
        !put_string(out, capacity, &used, g_profile, profile_size) || !put_string(out, capacity, &used, g_line, (size_t)line_size))
    {
        log_error("connect", "The connect message is too long.");
        return false;
    }

    *size = used;

    return true;
}
