#include "TITLES/T7/includes.hpp"
#include "SHARED/image/qr.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/workshop/internal.hpp"

using namespace t7_workshop;
using namespace t7_usermap;

static constexpr char DEVICE_NAME[] = "CoD-x";
static constexpr char LOGIN_TITLE[] = "Steam username";
static constexpr char PASSWORD_TITLE[] = "Steam password";
static constexpr char CODE_TITLE[] = "Steam Guard code";
static constexpr size_t LUA_ROOM = 2 * 1024;
static constexpr size_t CODE_SIZE = 16;
static constexpr int QR_SCALE = 10;
static constexpr int QR_BORDER = 3;
static constexpr int LOST_MAX = 3;
static constexpr unsigned IDLE_US = 30 * 1000;
static constexpr uint64_t SECOND_US = 1000 * 1000;
static constexpr uint32_t QR_DARK = 0xFF000000u;
static constexpr uint32_t QR_LIGHT = 0xFFFFFFFFu;
static constexpr uint64_t RESULT_PASSWORD = 5;
static constexpr uint64_t RESULT_EXPIRED = 27;
static constexpr uint64_t RESULT_EMAIL_CODE = 65;
static constexpr uint64_t RESULT_TOO_OFTEN = 84;
static constexpr uint64_t RESULT_THROTTLED = 87;
static constexpr uint64_t RESULT_APP_CODE = 88;

enum class verb_t : int
{
    None,
    Qr,
    Password,
    Code
};

enum class state_t : uint8_t
{
    Idle,
    Working,
    Qr,
    AppCode,
    EmailCode,
    AppConfirm,
    EmailConfirm,
    Failed
};

struct shown_t
{
    state_t     state;
    const char* text;
    uint64_t    result;
    char        picture[PICTURE_KEY];
    char        hint[STEAM_HINT_SIZE];
    bool        confirm;
};

struct worker_t
{
    http_t*        http;
    steam_t*       steam;
    steam_signin_t signin;
    bool           active;
    bool           by_qr;
    int            lost;
    uint64_t       next;
    bool           finished;
};

struct typing_t
{
    thread_t      thread;
    verb_t        verb;
    char          login[STEAM_NAME_SIZE];
    char          password[KEYBOARD_TEXT_MAX];
    char          code[CODE_SIZE];
    bool          typed;
    volatile bool ended;
};

static constexpr const char* STATE_NAMES[] = { "idle", "working", "qr", "app_code", "email_code", "app_confirm", "email_confirm", "failed" };

static volatile int g_lock = 0;
static shown_t g_shown = {};
static volatile int g_verb = 0;
static volatile bool g_stop = false;
static volatile int g_cancel = 0;
static volatile bool g_ended = false;
static thread_t g_thread = {};
static uint32_t g_pictures = 0;
static typing_t g_typing = {};
static char g_sent[LUA_ROOM] = "";

static bool stopped()
{
    return g_stop;
}

static void show(state_t state, const char* text = "", uint64_t result = 0)
{
    spin_lock(&g_lock);
    g_shown.state = state;
    g_shown.text = text;
    g_shown.result = result;
    spin_unlock(&g_lock);
}

static const char* failure_text(uint64_t result)
{
    switch (result)
    {
    case 0: return "CODX_WORKSHOP_NO_STEAM";
    case RESULT_PASSWORD: return "CODX_STEAM_BAD_PASSWORD";
    case RESULT_EXPIRED: return "CODX_STEAM_EXPIRED";
    case RESULT_EMAIL_CODE:
    case RESULT_APP_CODE: return "CODX_STEAM_BAD_CODE";
    case RESULT_TOO_OFTEN:
    case RESULT_THROTTLED: return "CODX_STEAM_TOO_OFTEN";
    default: return "CODX_STEAM_REFUSED";
    }
}

static void disconnect(worker_t* worker)
{
    steam_close(worker->steam);
    worker->steam = nullptr;
}

static void fail(worker_t* worker, uint64_t result)
{
    worker->active = false;
    disconnect(worker);

    if (stopped())
        return;

    log_warning("steam", "The sign-in did not work (%llu)", (unsigned long long)result);
    show(state_t::Failed, failure_text(result), result);
}

static bool connect(worker_t* worker)
{
    if (!worker->steam)
        worker->steam = steam_open(worker->http, stopped, true);

    return worker->steam != nullptr;
}

static uint64_t result_of(const worker_t& worker)
{
    return worker.steam ? worker.steam->result : 0;
}

static bool show_qr(const char* address)
{
    qr_code_t code;

    if (!qr_encode(address, &code))
        return false;

    const int side = (code.side + QR_BORDER * 2) * QR_SCALE;
    uint32_t* const pixels = (uint32_t*)codx_malloc((size_t)side * (size_t)side * sizeof(uint32_t));

    if (!pixels)
        return false;

    for (int y = 0; y < side; ++y)
    {
        for (int x = 0; x < side; ++x)
        {
            const int column = x / QR_SCALE - QR_BORDER;
            const int row = y / QR_SCALE - QR_BORDER;
            const bool inside = column >= 0 && row >= 0 && column < code.side && row < code.side;

            pixels[y * side + x] = inside && code.dark[row][column] ? QR_DARK : QR_LIGHT;
        }
    }

    char key[PICTURE_KEY];

    snprintf(key, sizeof(key), "steam_%u", ++g_pictures);
    pictures_put(key, pixels, side, side);
    spin_lock(&g_lock);
    g_shown.state = state_t::Qr;
    g_shown.text = "";
    str_copy(g_shown.picture, sizeof(g_shown.picture), key);
    spin_unlock(&g_lock);

    return true;
}

static void begin(worker_t* worker, bool by_qr)
{
    worker->active = true;
    worker->by_qr = by_qr;
    worker->lost = 0;
    worker->next = sceKernelGetProcessTime() + (uint64_t)(worker->signin.wait * (float)SECOND_US);
}

static void start_qr(worker_t* worker)
{
    show(state_t::Working);
    worker->active = false;

    if (!connect(worker) || !steam_signin_qr(worker->steam, DEVICE_NAME, &worker->signin))
        fail(worker, result_of(*worker));
    else if (!show_qr(worker->signin.address))
        fail(worker, 0);
    else
        begin(worker, true);
}

static void show_ways(const steam_signin_t& signin)
{
    const bool confirm = (signin.ways & STEAM_WAY_APP_CONFIRM) != 0;
    const state_t state = signin.ways & STEAM_WAY_APP_CODE ? state_t::AppCode : signin.ways & STEAM_WAY_EMAIL_CODE ? state_t::EmailCode : confirm ? state_t::AppConfirm
        : signin.ways & STEAM_WAY_EMAIL_CONFIRM ? state_t::EmailConfirm : state_t::Working;

    spin_lock(&g_lock);
    g_shown.confirm = confirm;
    str_copy(g_shown.hint, sizeof(g_shown.hint), signin.hint);
    spin_unlock(&g_lock);
    show(state);
}

static void trim(char* text)
{
    size_t size = strlen(text);
    size_t start = 0;

    while (size && is_whitespace(text[size - 1]))
        text[--size] = 0;

    while (is_whitespace(text[start]))
        ++start;

    memmove(text, text + start, size - start + 1);
}

static bool type(const char* title, const char* initial, char* out, size_t size, keyboard_kind kind)
{
    return keyboard_open(title, initial, out, size, &g_cancel, kind) && out[0] && !stopped();
}

static void* typing_thread(void*)
{
    typing_t* const typing = &g_typing;
    char before[STEAM_NAME_SIZE];

    str_copy(before, sizeof(before), typing->login);

    if (typing->verb == verb_t::Code)
    {
        typing->typed = type(CODE_TITLE, "", typing->code, sizeof(typing->code), keyboard_kind::Exact);
        trim(typing->code);
    }
    else if (type(LOGIN_TITLE, before, typing->login, sizeof(typing->login), keyboard_kind::Exact))
    {
        trim(typing->login);
        typing->typed = typing->login[0] && type(PASSWORD_TITLE, "", typing->password, sizeof(typing->password), keyboard_kind::Password);
    }

    __atomic_store_n(&typing->ended, true, __ATOMIC_RELEASE);

    return nullptr;
}

static void start_typing(worker_t* worker, verb_t verb)
{
    if (g_typing.thread.running || (verb == verb_t::Code && (!worker->active || worker->by_qr)))
        return;

    if (!worker->active)
        disconnect(worker);

    g_cancel = 0;
    g_typing.verb = verb;
    g_typing.typed = false;
    g_typing.ended = false;

    if (!thread_begin(&g_typing.thread, typing_thread, "codx_steam_type"))
        fail(worker, 0);
}

static void stop_typing()
{
    g_cancel = 1;

    if (g_typing.thread.running)
        thread_end(&g_typing.thread);

    secure_zero(g_typing.password, sizeof(g_typing.password));
    secure_zero(g_typing.code, sizeof(g_typing.code));
}

static void use_password(worker_t* worker)
{
    show(state_t::Working);
    worker->active = false;

    if (!connect(worker) || !steam_signin_password(worker->steam, DEVICE_NAME, g_typing.login, g_typing.password, &worker->signin))
    {
        fail(worker, result_of(*worker));
        return;
    }

    begin(worker, false);
    show_ways(worker->signin);
}

static void use_code(worker_t* worker)
{
    if (!worker->active || worker->by_qr)
        return;

    for (char* at = g_typing.code; *at; ++at)
        *at = ascii_upper(*at);

    show(state_t::Working);

    if (connect(worker) && steam_signin_code(worker->steam, worker->signin, g_typing.code))
    {
        worker->next = 0;
        return;
    }

    const uint64_t result = result_of(*worker);

    if (result != RESULT_EMAIL_CODE && result != RESULT_APP_CODE)
    {
        fail(worker, result);
        return;
    }

    show_ways(worker->signin);
    spin_lock(&g_lock);
    g_shown.text = failure_text(result);
    spin_unlock(&g_lock);
}

static void take_typed(worker_t* worker)
{
    thread_end(&g_typing.thread);

    if (g_typing.typed && !stopped())
    {
        if (g_typing.verb == verb_t::Code)
            use_code(worker);
        else
            use_password(worker);
    }

    stop_typing();
}

static void finish(worker_t* worker, steam_account_t* account)
{
    show(state_t::Working);
    steam_close(worker->steam);
    worker->active = false;
    steam_account_keep(*account);
    worker->steam = steam_open_account(worker->http, stopped);

    if (worker->steam)
    {
        account->id = worker->steam->id;
        steam_person_name(worker->http, account->id, account->name, sizeof(account->name));
        steam_account_keep(*account);
    }

    if (!worker->steam && !stopped())
        log_warning("steam", "The sign-in is saved, but Steam did not let the account in yet");
    else
        log_info("steam", "Signed in to Steam");

    worker->finished = true;
    show(state_t::Idle);
}

static void poll(worker_t* worker)
{
    steam_account_t account = {};

    worker->next = sceKernelGetProcessTime() + (uint64_t)(worker->signin.wait * (float)SECOND_US);

    if (!connect(worker))
    {
        if (++worker->lost >= LOST_MAX)
            fail(worker, 0);

        return;
    }

    switch (steam_signin_poll(worker->steam, &worker->signin, &account))
    {
    case steam_poll::Done:
        finish(worker, &account);
        break;

    case steam_poll::Changed:
        worker->lost = 0;

        if (worker->by_qr)
            show_qr(worker->signin.address);
        break;

    case steam_poll::Waiting:
        worker->lost = 0;
        steam_alive(worker->steam);
        break;

    case steam_poll::Lost:
        disconnect(worker);

        if (++worker->lost >= LOST_MAX)
            fail(worker, 0);
        break;

    case steam_poll::Ended:
        if (worker->by_qr)
            start_qr(worker);
        else
            fail(worker, result_of(*worker));
        break;
    }

    secure_zero(&account, sizeof(account));
}

static void* account_thread(void*)
{
    worker_t worker = {};

    worker.http = http_create(stopped);

    while (worker.http && !worker.finished && !stopped())
    {
        switch ((verb_t)__sync_lock_test_and_set(&g_verb, 0))
        {
        case verb_t::Qr: start_qr(&worker); break;
        case verb_t::Password: start_typing(&worker, verb_t::Password); break;
        case verb_t::Code: start_typing(&worker, verb_t::Code); break;

        default:
            if (g_typing.thread.running && __atomic_load_n(&g_typing.ended, __ATOMIC_ACQUIRE))
                take_typed(&worker);
            else if (worker.active && sceKernelGetProcessTime() >= worker.next)
                poll(&worker);
            else
                sceKernelUsleep(IDLE_US);
            break;
        }
    }

    stop_typing();
    steam_close(worker.steam);
    http_free(worker.http);
    __atomic_store_n(&g_ended, true, __ATOMIC_RELEASE);

    return nullptr;
}

void t7_workshop::account_stop()
{
    g_verb = 0;
    g_stop = true;
}

bool t7_workshop::account_running()
{
    return g_thread.running;
}

void t7_workshop::account_ask(const char* verb)
{
    if (!strcmp(verb, "cancel"))
        account_stop();
    else if (!strcmp(verb, "out"))
        steam_account_forget();
    else
        g_verb = (int)(!strcmp(verb, "password") ? verb_t::Password : !strcmp(verb, "code") ? verb_t::Code : verb_t::Qr);
}

void t7_workshop::account_frame()
{
    steam_account_user(t7_user_id(0));

    if (g_thread.running && __atomic_load_n(&g_ended, __ATOMIC_ACQUIRE))
    {
        thread_end(&g_thread);
        show(state_t::Idle);
    }

    if (g_thread.running || !g_verb)
        return;

    g_stop = false;
    g_ended = false;
    show(state_t::Working);

    if (!thread_begin(&g_thread, account_thread, "codx_steam"))
    {
        g_verb = 0;
        show(state_t::Failed, "CODX_WORKSHOP_MEMORY");
    }
}

bool t7_workshop::account_publish(bool everything)
{
    char lua[LUA_ROOM];
    char name[STEAM_NAME_SIZE];
    bool refused = false;
    size_t used = 0;

    spin_lock(&g_lock);

    const shown_t shown = g_shown;

    spin_unlock(&g_lock);

    const bool signed_in = steam_account_shown(name, sizeof(name), &refused);
    const char* const state = shown.state != state_t::Idle ? STATE_NAMES[(int)shown.state] : !signed_in ? "off" : refused ? "again" : "on";

    lua[0] = 0;
    lua_text(lua, sizeof(lua), &used, "local w = rawget(_G, \"CoDxWorkshop\") if w ~= nil then w.Account({state=\"%s\",signed_in=%s,confirm=%s,picture=\"%s\",result=\"%llu\",text=\"%s\",name=", state, signed_in && !refused ? "true" : "false",
        shown.confirm ? "true" : "false", shown.picture, (unsigned long long)shown.result, shown.text ? shown.text : "");
    lua_quote(lua, sizeof(lua), &used, name);
    lua_text(lua, sizeof(lua), &used, ",hint=");
    lua_quote(lua, sizeof(lua), &used, shown.hint);
    lua_text(lua, sizeof(lua), &used, "}) end");

    if (!everything && !strcmp(lua, g_sent))
        return true;

    if (!lua_send(lua))
        return false;

    str_copy(g_sent, sizeof(g_sent), lua);

    return true;
}
