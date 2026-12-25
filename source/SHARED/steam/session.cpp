#include "includes.hpp"

static constexpr char SERVERS_URL[] = "https://api.steampowered.com/ISteamDirectory/GetCMList/v1/?cellid=0";
static constexpr char HOSTS_URL[] = "https://api.steampowered.com/IContentServerDirectoryService/GetServersForSteamPipe/v1/?cell_id=0&max_servers=20";
static constexpr char ITEM_URL[] = "https://api.steampowered.com/ISteamRemoteStorage/GetPublishedFileDetails/v1/";
static constexpr char SOCKET_PATH[] = "/cmsocket/";
static constexpr char DETAILS_JOB[] = "PublishedFile.GetDetails#1";
static constexpr char SERVER_DOMAIN[] = ".steamserver.net";
static constexpr char MACHINE_NAME[] = "CoD-x";
static constexpr char CODE_JOB[] = "ContentServerDirectory.GetManifestRequestCode#1";

static constexpr uint32_t PROTO_FLAG = 0x80000000;
static constexpr uint32_t MESSAGE_MULTI = 1;
static constexpr uint32_t MESSAGE_SERVICE_ANSWER = 147;
static constexpr uint32_t MESSAGE_SERVICE_ASK = 151;
static constexpr uint32_t MESSAGE_ALIVE = 703;
static constexpr uint32_t MESSAGE_LOGGED_ON = 751;
static constexpr uint32_t MESSAGE_LOGGED_OFF = 757;
static constexpr uint32_t MESSAGE_KEY_ASK = 5438;
static constexpr uint32_t MESSAGE_KEY_ANSWER = 5439;
static constexpr uint32_t MESSAGE_LOGON = 5514;
static constexpr uint32_t MESSAGE_HELLO = 9805;
static constexpr uint64_t PROTOCOL = 65580;
static constexpr uint64_t RESULT_TOO_OFTEN = 84;
static constexpr uint64_t ANONYMOUS_ID = (1ull << 56) | (10ull << 52);
static constexpr uint64_t PERSON_ID = (1ull << 56) | (1ull << 52) | (1ull << 32);
static constexpr uint64_t OS_UNKNOWN = (uint64_t)-203;
static constexpr uint64_t OS_WINDOWS_10 = 16;
static constexpr uint64_t ANSWER_WAIT_US = 15ull * 1000 * 1000;
static constexpr size_t MESSAGE_MAX = 1024 * 1024;
static constexpr size_t REPLY_MAX = 512 * 1024;
static constexpr size_t SEND_MAX = 4096;
static constexpr size_t LOGON_MAX = STEAM_TOKEN_SIZE + 512;
static constexpr int SERVER_TRIES = 6;
static constexpr int STATUS_OK = 200;

struct answer_t
{
    uint32_t       want;
    bool           found;
    bool           ended;
    const uint8_t* body;
    size_t         size;
    uint64_t       result;
};

static uint8_t* fetch_text(http_t* http, const char* url, const char* form, size_t* size)
{
    const int status = form ? http_post(http, url, form) : http_get(http, url);

    return status == STATUS_OK ? http_body(http, REPLY_MAX, size) : nullptr;
}

static bool enter(json_t* json, const char* name)
{
    char key[64];

    if (!json_object(json))
        return false;

    while (json_member(json, key, sizeof(key)))
    {
        if (!strcmp(key, name))
            return true;

        json_skip(json);
    }

    return false;
}

static uint64_t json_number(json_t* json)
{
    json_t copy = *json;
    int64_t number = 0;
    char text[32];

    if (json_integer(&copy, &number))
    {
        *json = copy;
        return (uint64_t)number;
    }

    return json_string(json, text, sizeof(text)) ? strtoull(text, nullptr, 10) : 0;
}

bool steam_item(http_t* http, const char* id, steam_item_t* item)
{
    char form[96];
    char key[64];
    size_t size = 0;

    memset(item, 0, sizeof(*item));
    snprintf(form, sizeof(form), "itemcount=1&publishedfileids[0]=%s", id);

    char* const text = (char*)fetch_text(http, ITEM_URL, form, &size);

    if (!text)
        return false;

    json_t json;

    json_init(&json, text, size);

    if (enter(&json, "response") && enter(&json, "publishedfiledetails") && json_array(&json) && json_item(&json) && json_object(&json))
    {
        while (json_member(&json, key, sizeof(key)))
        {
            if (!strcmp(key, "title"))
                json_string(&json, item->title, sizeof(item->title));
            else if (!strcmp(key, "hcontent_file"))
                item->manifest = json_number(&json);
            else if (!strcmp(key, "file_size"))
                item->size = json_number(&json);
            else if (!strcmp(key, "consumer_app_id"))
                item->app = (uint32_t)json_number(&json);
            else
                json_skip(&json);
        }
    }

    codx_free(text);

    return item->manifest && item->app;
}

bool steam_hosts(http_t* http, steam_hosts_t* hosts)
{
    size_t size = 0;
    char* const text = (char*)fetch_text(http, HOSTS_URL, nullptr, &size);

    hosts->count = 0;

    if (!text)
        return false;

    json_t json;

    json_init(&json, text, size);

    if (enter(&json, "response") && enter(&json, "servers") && json_array(&json))
    {
        while (json_item(&json) && json_object(&json))
        {
            char key[64];
            char kind[32] = "";
            char host[STEAM_HOST_SIZE] = "";

            while (json_member(&json, key, sizeof(key)))
            {
                if (!strcmp(key, "type"))
                    json_string(&json, kind, sizeof(kind));
                else if (!strcmp(key, "host"))
                    json_string(&json, host, sizeof(host));
                else
                    json_skip(&json);
            }

            if (host[0] && (!strcmp(kind, "SteamCache") || !strcmp(kind, "CDN")) && hosts->count < STEAM_HOSTS_MAX)
                str_copy(hosts->names[hosts->count++], STEAM_HOST_SIZE, host);
        }
    }

    codx_free(text);

    return hosts->count > 0;
}

static bool send_message(steam_t* steam, uint32_t kind, const char* job, const proto_out_t& body)
{
    uint8_t head_bytes[256];
    uint8_t message[SEND_MAX];
    proto_out_t head = { head_bytes, sizeof(head_bytes), 0, false };
    proto_out_t out = { message, sizeof(message), 0, false };
    const uint32_t marked = kind | PROTO_FLAG;

    proto_fixed64(&head, 1, steam->id);
    proto_number(&head, 2, steam->session);

    if (kind != MESSAGE_HELLO && kind != MESSAGE_LOGON)
        proto_fixed64(&head, 10, ++steam->job);

    if (job)
    {
        proto_text(&head, 12, job);
        proto_number(&head, 32, 1);
    }

    const uint32_t head_size = (uint32_t)head.size;

    proto_raw(&out, &marked, sizeof(marked));
    proto_raw(&out, &head_size, sizeof(head_size));
    proto_raw(&out, head.data, head.size);
    proto_raw(&out, body.data, body.size);

    return !head.full && !out.full && !body.full && websocket_send(steam->ws, out.data, out.size);
}

static void take_message(steam_t* steam, const uint8_t* data, size_t size, answer_t* answer)
{
    if (size < 8 || answer->found)
        return;

    const uint32_t kind = read_u32(data) & ~PROTO_FLAG;
    const size_t head_size = read_u32(data + 4);

    if (!(read_u32(data) & PROTO_FLAG) || head_size > size - 8)
        return;

    const uint8_t* const head = data + 8;
    const uint8_t* const body = head + head_size;
    const size_t body_size = size - 8 - head_size;

    if (kind == MESSAGE_LOGGED_OFF)
        answer->ended = true;

    if (kind != answer->want)
        return;

    answer->found = true;
    answer->body = body;
    answer->size = body_size;
    answer->result = proto_find_number(head, head_size, 13, STEAM_RESULT_OK);

    if (kind == MESSAGE_LOGGED_ON)
    {
        steam->id = proto_find_number(head, head_size, 1, steam->id);
        steam->session = (uint32_t)proto_find_number(head, head_size, 2, 0);
    }
}

static bool take_many(steam_t* steam, const uint8_t* data, size_t size, answer_t* answer)
{
    const size_t head_size = read_u32(data + 4);
    proto_field_t inside;

    if (head_size > size - 8 || !proto_find(data + 8 + head_size, size - 8 - head_size, 2, &inside) || !inside.data)
        return false;

    const size_t unpacked = (size_t)proto_find_number(data + 8 + head_size, size - 8 - head_size, 1, 0);
    const uint8_t* list = inside.data;
    size_t left = inside.size;

    if (unpacked)
    {
        size_t written = 0;

        if (unpacked > MESSAGE_MAX || !gzip_unpack(inside.data, inside.size, steam->unpacked, unpacked, &written))
            return false;

        list = steam->unpacked;
        left = written;
    }

    while (left >= 4)
    {
        const size_t part = read_u32(list);

        if (part > left - 4)
            return false;

        take_message(steam, list + 4, part, answer);
        list += 4 + part;
        left -= 4 + part;
    }

    return true;
}

static bool wait_for(steam_t* steam, uint32_t kind, answer_t* answer)
{
    const uint64_t started = sceKernelGetProcessTime();

    *answer = {};
    answer->want = kind;
    steam->result = 0;

    while (!answer->found && !answer->ended && sceKernelGetProcessTime() - started < ANSWER_WAIT_US)
    {
        const uint8_t* data = nullptr;
        size_t size = 0;

        if (!websocket_receive(steam->ws, &data, &size))
            return false;

        if (size < 8)
            continue;

        if ((read_u32(data) & ~PROTO_FLAG) == MESSAGE_MULTI)
        {
            if (!take_many(steam, data, size, answer))
                return false;
        }
        else
        {
            take_message(steam, data, size, answer);
        }
    }

    steam->result = answer->found ? answer->result : 0;

    return steam->result == STEAM_RESULT_OK;
}

static void put_account(proto_out_t* logon, const steam_account_t& account)
{
    uint8_t address[5] = { 1 << 3 | PROTO_FIXED32 };

    random_bytes(address + 1, sizeof(address) - 1);
    proto_number(logon, 7, OS_WINDOWS_10);
    proto_number(logon, 8, 1);
    proto_bytes(logon, 11, address, sizeof(address));
    proto_text(logon, 50, account.login);
    proto_text(logon, 96, MACHINE_NAME);
    proto_text(logon, 108, account.token);
}

static bool sign_in(steam_t* steam, const steam_account_t* account)
{
    uint8_t bytes[LOGON_MAX];
    proto_out_t hello = { bytes, sizeof(bytes), 0, false };

    steam->id = account ? PERSON_ID : ANONYMOUS_ID;
    steam->session = 0;
    steam->result = 0;
    proto_number(&hello, 1, PROTOCOL);

    if (!send_message(steam, MESSAGE_HELLO, nullptr, hello))
        return false;

    proto_out_t logon = { bytes, sizeof(bytes), 0, false };

    proto_number(&logon, 1, PROTOCOL);
    proto_number(&logon, 3, 0);
    proto_text(&logon, 6, "english");

    if (account)
        put_account(&logon, *account);
    else
        proto_number(&logon, 7, OS_UNKNOWN);

    answer_t answer;
    const bool answered = send_message(steam, MESSAGE_LOGON, nullptr, logon) && wait_for(steam, MESSAGE_LOGGED_ON, &answer);

    secure_zero(bytes, sizeof(bytes));

    if (!answered)
        return false;

    steam->result = proto_find_number(answer.body, answer.size, 1, 0);
    steam->signed_in = account && steam->result == STEAM_RESULT_OK;

    return steam->result == STEAM_RESULT_OK;
}

bool steam_refused(uint64_t result)
{
    static constexpr uint64_t REFUSALS[] = { 5, 15, 26, 27 };

    for (const uint64_t refusal : REFUSALS)
        if (result == refusal)
            return true;

    return false;
}

static bool ends_with(const char* text, const char* end)
{
    const size_t size = strlen(text);
    const size_t end_size = strlen(end);

    return size > end_size && !strcmp(text + size - end_size, end);
}

static bool try_server(steam_t* steam, const char* server, bool checked, const steam_account_t* account)
{
    char url[STEAM_HOST_SIZE + 16];
    http_url_t to;

    snprintf(url, sizeof(url), "https://%s", server);

    if (!http_url_split(url, &to) || (checked && !ends_with(to.host, SERVER_DOMAIN)))
        return false;

    steam->ws = websocket_open(to.host, to.port, SOCKET_PATH, MESSAGE_MAX, steam->stopped, checked);

    if (!steam->ws)
    {
        log_warning("steam", "%s did not answer", server);
        return false;
    }

    if (sign_in(steam, account))
        return true;

    log_warning("steam", "%s refused the sign-in with%s an account (%llu)", server, account ? "" : "out", (unsigned long long)steam->result);
    websocket_close(steam->ws);
    steam->ws = nullptr;

    return false;
}

steam_t* steam_open(http_t* http, net_stop_t stopped, bool checked, const steam_account_t* account, uint64_t* refused)
{
    size_t size = 0;
    char* const text = (char*)fetch_text(http, SERVERS_URL, nullptr, &size);

    if (!text)
        return nullptr;

    steam_t* const steam = (steam_t*)codx_malloc(sizeof(steam_t));
    bool signed_in = false;

    if (steam)
    {
        memset(steam, 0, sizeof(*steam));
        steam->http = http;
        steam->stopped = stopped;
        steam->unpacked = (uint8_t*)codx_malloc(MESSAGE_MAX);
    }

    if (steam && steam->unpacked)
    {
        json_t json;

        json_init(&json, text, size);

        if (enter(&json, "response") && enter(&json, "serverlist_websockets") && json_array(&json))
        {
            for (int i = 0; i < SERVER_TRIES && !signed_in && !steam_refused(steam->result) && steam->result != RESULT_TOO_OFTEN && json_item(&json); ++i)
            {
                char server[STEAM_HOST_SIZE];

                if (json_string(&json, server, sizeof(server)) && !(stopped && stopped()))
                    signed_in = try_server(steam, server, checked, account);
            }
        }
    }

    codx_free(text);

    if (refused)
        *refused = steam ? steam->result : 0;

    if (signed_in)
        return steam;

    steam_close(steam);

    return nullptr;
}

bool steam_call(steam_t* steam, const char* method, const proto_out_t& ask, const uint8_t** answer, size_t* size)
{
    answer_t got;

    if (!send_message(steam, MESSAGE_SERVICE_ASK, method, ask) || !wait_for(steam, MESSAGE_SERVICE_ANSWER, &got))
        return false;

    *answer = got.body;
    *size = got.size;

    return true;
}

bool steam_depot_key(steam_t* steam, uint32_t app, uint32_t depot, uint8_t key[STEAM_KEY])
{
    uint8_t bytes[64];
    proto_out_t body = { bytes, sizeof(bytes), 0, false };
    proto_field_t found;
    answer_t answer;

    proto_number(&body, 1, depot);
    proto_number(&body, 2, app);

    if (!send_message(steam, MESSAGE_KEY_ASK, nullptr, body) || !wait_for(steam, MESSAGE_KEY_ANSWER, &answer))
        return false;

    if (proto_find_number(answer.body, answer.size, 1, 0) != STEAM_RESULT_OK || !proto_find(answer.body, answer.size, 3, &found) || found.size != STEAM_KEY)
        return false;

    memcpy(key, found.data, STEAM_KEY);

    return true;
}

bool steam_manifest_code(steam_t* steam, uint32_t app, uint32_t depot, uint64_t manifest, uint64_t* code)
{
    uint8_t bytes[128];
    proto_out_t body = { bytes, sizeof(bytes), 0, false };
    const uint8_t* answer = nullptr;
    size_t size = 0;

    proto_number(&body, 1, app);
    proto_number(&body, 2, depot);
    proto_number(&body, 3, manifest);
    proto_text(&body, 4, "public");

    if (!steam_call(steam, CODE_JOB, body, &answer, &size))
        return false;

    *code = proto_find_number(answer, size, 1, 0);

    return *code != 0;
}

bool steam_alive(steam_t* steam)
{
    const proto_out_t nothing = {};

    return send_message(steam, MESSAGE_ALIVE, nullptr, nothing);
}

bool steam_item_of(steam_t* steam, const char* id, steam_item_t* item)
{
    uint8_t bytes[32];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };
    proto_field_t found;
    proto_field_t title;
    const uint8_t* answer = nullptr;
    size_t size = 0;

    memset(item, 0, sizeof(*item));
    proto_fixed64(&ask, 1, strtoull(id, nullptr, 10));

    if (!steam_call(steam, DETAILS_JOB, ask, &answer, &size) || !proto_find(answer, size, 1, &found) || found.type != PROTO_BYTES)
        return false;

    if (proto_find_number(found.data, found.size, 1, 0) != STEAM_RESULT_OK)
        return false;

    item->app = (uint32_t)proto_find_number(found.data, found.size, 5, 0);
    item->size = proto_find_number(found.data, found.size, 8, 0);
    item->manifest = proto_find_number(found.data, found.size, 14, 0);

    if (proto_find(found.data, found.size, 16, &title) && title.type == PROTO_BYTES && title.size < sizeof(item->title))
        memcpy(item->title, title.data, title.size);

    return item->manifest && item->app;
}

void steam_close(steam_t* steam)
{
    if (!steam)
        return;

    websocket_close(steam->ws);
    codx_free(steam->unpacked);
    codx_free(steam);
}
