#include "includes.hpp"

static constexpr int SAVED_MAX = 16;
static constexpr size_t PASSWORD_MAX = 64;
static constexpr size_t ADDRESS_MAX = 24;
static constexpr size_t STACK_SIZE = 128 * 1024;
static constexpr char KEYBOARD_TITLE[] = "Server password";

struct saved_t
{
    char address[ADDRESS_MAX];
    char password[PASSWORD_MAX];
};

struct ask_t
{
    char            address[ADDRESS_MAX];
    password_join_t join;
    uint8_t         request[PASSWORD_REQUEST_MAX];
};

static saved_t g_saved[SAVED_MAX];
static int g_saved_next = 0;
static ask_t g_ask = {};
static volatile int g_asking = 0;
static volatile int g_cancel = 0;
static ScePthread g_thread;

static saved_t* find_saved(const char* address)
{
    for (saved_t& entry : g_saved)
        if (entry.address[0] && !strcmp(entry.address, address))
            return &entry;

    return nullptr;
}

static void remember(const char* address, const char* password)
{
    saved_t* entry = find_saved(address);

    if (!entry)
    {
        entry = &g_saved[g_saved_next++ % SAVED_MAX];
        snprintf(entry->address, sizeof(entry->address), "%s", address);
    }

    snprintf(entry->password, sizeof(entry->password), "%s", password);
}

static void* ask_thread(void*)
{
    char typed[KEYBOARD_TEXT_MAX];

    if (keyboard_open(KEYBOARD_TITLE, "", typed, sizeof(typed), &g_cancel) && typed[0])
    {
        remember(g_ask.address, typed);
        printf("[password] a password was typed for %s, joining\n", g_ask.address);
        g_ask.join(g_ask.address, typed, g_ask.request);
    }
    else
    {
        printf("[password] no password was typed for %s\n", g_ask.address);
    }

    secure_zero(typed, sizeof(typed));
    __sync_synchronize();
    g_asking = 0;

    return nullptr;
}

bool password_ask(const char* address, password_join_t join, const void* request, size_t size)
{
    if (!address || !address[0] || !join || size > sizeof(g_ask.request))
        return false;

    if (const saved_t* entry = find_saved(address))
    {
        printf("[password] using the password typed earlier for %s\n", address);
        return join(address, entry->password, request);
    }

    if (__sync_lock_test_and_set(&g_asking, 1))
    {
        printf("[password] the keyboard is already open, %s ignored\n", address);
        return false;
    }

    snprintf(g_ask.address, sizeof(g_ask.address), "%s", address);
    g_ask.join = join;
    memset(g_ask.request, 0, sizeof(g_ask.request));

    if (request && size)
        memcpy(g_ask.request, request, size);

    g_cancel = 0;

    const bool started = thread_start(&g_thread, ask_thread, "CoD-x Password", STACK_SIZE, true);

    if (!started)
    {
        printf("[password] could not start the keyboard thread\n");
        g_asking = 0;
        return false;
    }

    printf("[password] %s needs a password, the keyboard is open\n", address);

    return true;
}

void password_forget(const char* address)
{
    if (saved_t* entry = find_saved(address))
    {
        secure_zero(entry, sizeof(*entry));
        printf("[password] forgot the password for %s\n", address);
    }
}
