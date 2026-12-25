#pragma once

inline constexpr size_t STEAM_NAME_SIZE = 64;
inline constexpr size_t STEAM_TOKEN_SIZE = 2048;
inline constexpr size_t STEAM_REQUEST_SIZE = 64;
inline constexpr size_t STEAM_HINT_SIZE = 64;
inline constexpr size_t STEAM_ADDRESS_SIZE = 128;

inline constexpr uint32_t STEAM_WAY_EMAIL_CODE = 1u << 2;
inline constexpr uint32_t STEAM_WAY_APP_CODE = 1u << 3;
inline constexpr uint32_t STEAM_WAY_APP_CONFIRM = 1u << 4;
inline constexpr uint32_t STEAM_WAY_EMAIL_CONFIRM = 1u << 5;

struct steam_account_t
{
    uint64_t id;
    char     login[STEAM_NAME_SIZE];
    char     name[STEAM_NAME_SIZE];
    char     token[STEAM_TOKEN_SIZE];
};

struct steam_signin_t
{
    uint64_t client;
    uint64_t account;
    uint8_t  request[STEAM_REQUEST_SIZE];
    size_t   request_size;
    float    wait;
    uint32_t ways;
    char     hint[STEAM_HINT_SIZE];
    char     address[STEAM_ADDRESS_SIZE];
};

enum class steam_poll : uint8_t
{
    Waiting,
    Changed,
    Done,
    Lost,
    Ended
};

bool steam_signin_qr(steam_t* steam, const char* device, steam_signin_t* out);
bool steam_signin_password(steam_t* steam, const char* device, const char* login, const char* password, steam_signin_t* out);
bool steam_signin_code(steam_t* steam, const steam_signin_t& signin, const char* code);
steam_poll steam_signin_poll(steam_t* steam, steam_signin_t* signin, steam_account_t* account);
