#include "includes.hpp"

static constexpr char QR_JOB[] = "Authentication.BeginAuthSessionViaQR#1";
static constexpr char KEY_JOB[] = "Authentication.GetPasswordRSAPublicKey#1";
static constexpr char PASSWORD_JOB[] = "Authentication.BeginAuthSessionViaCredentials#1";
static constexpr char CODE_JOB[] = "Authentication.UpdateAuthSessionWithSteamGuardCode#1";
static constexpr char POLL_JOB[] = "Authentication.PollAuthSessionStatus#1";
static constexpr char WEBSITE[] = "Client";
static constexpr uint64_t PLATFORM_CLIENT = 1;
static constexpr uint64_t PERSISTENT = 1;
static constexpr uint64_t OS_WINDOWS_10 = 16;
static constexpr uint64_t GUARD_EMAIL_CODE = 2;
static constexpr uint64_t GUARD_APP_CODE = 3;
static constexpr uint64_t GUARD_MOST = 7;
static constexpr size_t ASK_SIZE = 1024;
static constexpr size_t DEVICE_SIZE = 128;
static constexpr size_t KEY_DIGITS = RSA_BYTES_MAX * 2 + 1;
static constexpr float WAIT_LEAST = 1.0f;
static constexpr float WAIT_MOST = 30.0f;
static constexpr float WAIT_USUAL = 5.0f;

static bool take_text(const uint8_t* data, size_t size, uint32_t id, char* out, size_t capacity)
{
    proto_field_t field;

    out[0] = 0;

    if (!proto_find(data, size, id, &field) || field.type != PROTO_BYTES || !field.size || field.size >= capacity)
        return false;

    memcpy(out, field.data, field.size);
    out[field.size] = 0;

    return true;
}

static void put_device(proto_out_t* out, uint32_t id, const char* device)
{
    uint8_t bytes[DEVICE_SIZE];
    proto_out_t inside = { bytes, sizeof(bytes), 0, false };

    proto_text(&inside, 1, device);
    proto_number(&inside, 2, PLATFORM_CLIENT);
    proto_number(&inside, 3, OS_WINDOWS_10);
    proto_bytes(out, id, bytes, inside.size);
    out->full = out->full || inside.full;
}

static void take_wait(const uint8_t* data, size_t size, uint32_t id, steam_signin_t* out)
{
    const uint32_t bits = (uint32_t)proto_find_number(data, size, id, 0);
    float wait = 0;

    memcpy(&wait, &bits, sizeof(wait));
    out->wait = wait >= WAIT_LEAST && wait <= WAIT_MOST ? wait : WAIT_USUAL;
}

static void take_ways(const uint8_t* data, size_t size, uint32_t id, steam_signin_t* out)
{
    proto_in_t in = { data, data + size };
    proto_field_t field;

    while (proto_next(&in, &field))
    {
        if (field.id != id || field.type != PROTO_BYTES)
            continue;

        const uint64_t way = proto_find_number(field.data, field.size, 1, 0);

        if (way > GUARD_MOST)
            continue;

        out->ways |= 1u << way;

        if (way == GUARD_EMAIL_CODE)
            take_text(field.data, field.size, 2, out->hint, sizeof(out->hint));
    }
}

static bool take_request(const uint8_t* data, size_t size, uint32_t id, steam_signin_t* out)
{
    proto_field_t field;

    out->client = proto_find_number(data, size, 1, 0);

    if (!out->client || !proto_find(data, size, id, &field) || field.type != PROTO_BYTES || !field.size || field.size > sizeof(out->request))
        return false;

    memcpy(out->request, field.data, field.size);
    out->request_size = field.size;

    return true;
}

bool steam_signin_qr(steam_t* steam, const char* device, steam_signin_t* out)
{
    uint8_t bytes[ASK_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;

    memset(out, 0, sizeof(*out));
    proto_text(&ask, 1, device);
    proto_number(&ask, 2, PLATFORM_CLIENT);
    put_device(&ask, 3, device);
    proto_text(&ask, 4, WEBSITE);

    if (!steam_call(steam, QR_JOB, ask, &answer, &size))
        return false;

    take_wait(answer, size, 4, out);
    take_ways(answer, size, 5, out);

    return take_request(answer, size, 3, out) && take_text(answer, size, 2, out->address, sizeof(out->address));
}

static bool seal_password(steam_t* steam, const char* login, const char* password, char* out, size_t capacity, uint64_t* stamp)
{
    uint8_t bytes[ASK_SIZE];
    uint8_t sealed[RSA_BYTES_MAX];
    char modulus[KEY_DIGITS];
    char exponent[32];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;

    proto_text(&ask, 1, login);

    if (!steam_call(steam, KEY_JOB, ask, &answer, &size))
        return false;

    *stamp = proto_find_number(answer, size, 3, 0);

    if (!take_text(answer, size, 1, modulus, sizeof(modulus)) || !take_text(answer, size, 2, exponent, sizeof(exponent)))
        return false;

    return rsa_encrypt(modulus, exponent, password, strlen(password), sealed, sizeof(sealed), &size) && base64_text(sealed, size, out, capacity);
}

bool steam_signin_password(steam_t* steam, const char* device, const char* login, const char* password, steam_signin_t* out)
{
    uint8_t bytes[ASK_SIZE];
    char sealed[RSA_BYTES_MAX * 4 / 3 + 8];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;
    uint64_t stamp = 0;

    memset(out, 0, sizeof(*out));

    if (!seal_password(steam, login, password, sealed, sizeof(sealed), &stamp))
        return false;

    proto_text(&ask, 1, device);
    proto_text(&ask, 2, login);
    proto_text(&ask, 3, sealed);
    proto_number(&ask, 4, stamp);
    proto_number(&ask, 5, 1);
    proto_number(&ask, 6, PLATFORM_CLIENT);
    proto_number(&ask, 7, PERSISTENT);
    proto_text(&ask, 8, WEBSITE);
    put_device(&ask, 9, device);

    if (!steam_call(steam, PASSWORD_JOB, ask, &answer, &size))
        return false;

    take_wait(answer, size, 3, out);
    take_ways(answer, size, 4, out);
    out->account = proto_find_number(answer, size, 5, 0);

    return take_request(answer, size, 2, out);
}

bool steam_signin_code(steam_t* steam, const steam_signin_t& signin, const char* code)
{
    uint8_t bytes[ASK_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;

    proto_number(&ask, 1, signin.client);
    proto_fixed64(&ask, 2, signin.account);
    proto_text(&ask, 3, code);
    proto_number(&ask, 4, signin.ways & STEAM_WAY_APP_CODE ? GUARD_APP_CODE : GUARD_EMAIL_CODE);

    return steam_call(steam, CODE_JOB, ask, &answer, &size) || steam->result == STEAM_RESULT_ALREADY;
}

steam_poll steam_signin_poll(steam_t* steam, steam_signin_t* signin, steam_account_t* account)
{
    uint8_t bytes[ASK_SIZE];
    char address[STEAM_ADDRESS_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;

    proto_number(&ask, 1, signin->client);
    proto_bytes(&ask, 2, signin->request, signin->request_size);

    if (!steam_call(steam, POLL_JOB, ask, &answer, &size))
        return steam->result ? steam_poll::Ended : steam_poll::Lost;

    signin->client = proto_find_number(answer, size, 1, signin->client);

    if (take_text(answer, size, 3, account->token, sizeof(account->token)))
        return take_text(answer, size, 6, account->login, sizeof(account->login)) ? steam_poll::Done : steam_poll::Ended;

    if (!take_text(answer, size, 2, address, sizeof(address)))
        return steam_poll::Waiting;

    str_copy(signin->address, sizeof(signin->address), address);

    return steam_poll::Changed;
}
