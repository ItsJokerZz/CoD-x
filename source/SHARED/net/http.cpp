#include "includes.hpp"

static constexpr int REDIRECTS_MAX = 5;
static constexpr int STATUS_MOVED = 301;
static constexpr int STATUS_FOUND = 302;
static constexpr int STATUS_SEE_OTHER = 303;
static constexpr int STATUS_TEMPORARY = 307;
static constexpr int STATUS_PERMANENT = 308;
static constexpr int STATUS_EMPTY = 204;
static constexpr int STATUS_UNCHANGED = 304;
static constexpr size_t HEADER_LINE = 2048;
static constexpr int HEADERS_MAX = 100;
static constexpr size_t BODY_FIRST = 64 * 1024;
static constexpr uint64_t DRAIN_MAX = 64 * 1024;
static constexpr uint16_t PORT_PLAIN = 80;
static constexpr uint16_t PORT_SECURE = 443;

http_t* http_create(net_stop_t stopped, bool checked)
{
    http_t* const http = (http_t*)codx_malloc(sizeof(http_t));

    if (!http)
        return nullptr;

    memset(http, 0, sizeof(*http));
    http->tls.socket = -1;
    http->stopped = stopped;
    http->checked = checked;

    return http;
}

static void hang_up(http_t* http)
{
    if (http->open)
        tls_close(&http->tls);

    http->open = false;
}

void http_free(http_t* http)
{
    if (!http)
        return;

    hang_up(http);
    codx_free(http);
}

bool http_url_split(const char* url, http_url_t* out)
{
    const bool secure = str_starts_with_nocase(url, "https://");

    if (!secure && !str_starts_with_nocase(url, "http://"))
        return false;

    url += secure ? 8 : 7;

    const size_t name = strcspn(url, "/?#");
    size_t host = strcspn(url, ":");
    int64_t port = secure ? PORT_SECURE : PORT_PLAIN;

    if (host > name)
        host = name;

    if (!host || host >= sizeof(out->host) || memchr(url, '@', name))
        return false;

    if (host < name)
    {
        char digits[8] = {};

        if (name - host - 1 >= sizeof(digits))
            return false;

        memcpy(digits, url + host + 1, name - host - 1);

        if (!parse_int(digits, 1, 65535, &port))
            return false;
    }

    memcpy(out->host, url, host);
    out->host[host] = 0;
    out->port = (uint16_t)port;
    out->secure = secure;

    const char* const path = url + name;
    const size_t length = strcspn(path, "#");
    const int wrote = snprintf(out->path, sizeof(out->path), "%s%.*s", path[0] == '/' ? "" : "/", (int)length, path);

    if (wrote <= 0 || (size_t)wrote >= sizeof(out->path))
        return false;

    for (const char* c = out->path; *c; ++c)
        if ((uint8_t)*c <= ' ' || *c == 0x7F)
            return false;

    for (const char* c = out->host; *c; ++c)
        if ((uint8_t)*c <= ' ' || *c == 0x7F)
            return false;

    return true;
}

bool http_url_escape(const char* text, char* out, size_t size)
{
    static constexpr char DIGITS[] = "0123456789ABCDEF";
    size_t at = 0;

    for (; *text; ++text)
    {
        const uint8_t c = (uint8_t)*text;
        const bool plain = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || strchr("-._~/", c);

        if (at + 4 > size)
            return false;

        if (plain)
        {
            out[at++] = (char)c;
            continue;
        }

        out[at++] = '%';
        out[at++] = DIGITS[c >> 4];
        out[at++] = DIGITS[c & 15];
    }

    out[at] = 0;

    return true;
}

static bool fill(http_t* http)
{
    const int got = tls_read(&http->tls, http->buffer, sizeof(http->buffer));

    http->buffer_at = 0;
    http->buffer_end = got > 0 ? (size_t)got : 0;

    return got > 0;
}

static bool read_line(http_t* http, char* out, size_t size)
{
    size_t at = 0;

    for (;;)
    {
        if (http->buffer_at == http->buffer_end && !fill(http))
            return false;

        const char c = (char)http->buffer[http->buffer_at++];

        if (c == '\n')
            break;

        if (at + 1 < size)
            out[at++] = c;
    }

    if (at && out[at - 1] == '\r')
        --at;

    out[at] = 0;

    return true;
}

static const char* header_value(const char* line, const char* name)
{
    const size_t size = strlen(name);

    if (!str_starts_with_nocase(line, name) || line[size] != ':')
        return nullptr;

    line += size + 1;

    while (is_line_blank(*line))
        ++line;

    return line;
}

static int read_answer(http_t* http, char* moved, size_t moved_size)
{
    char line[HEADER_LINE];
    int status = 0;

    do
    {
        if (!read_line(http, line, sizeof(line)) || !str_starts_with_nocase(line, "HTTP/1.") || strlen(line) < 12)
            return HTTP_NO_ANSWER;

        status = atoi(line + 9);
        http->keep = line[7] == '1';
        http->chunked = false;
        http->sized = false;
        http->left = 0;
        http->total = 0;
        moved[0] = 0;

        for (int i = 0;; ++i)
        {
            if (i == HEADERS_MAX || !read_line(http, line, sizeof(line)))
                return HTTP_NO_ANSWER;

            if (!line[0])
                break;

            if (const char* const length = header_value(line, "Content-Length"))
            {
                http->left = strtoull(length, nullptr, 10);
                http->total = http->left;
                http->sized = true;
            }
            else if (const char* const coding = header_value(line, "Transfer-Encoding"))
            {
                http->chunked = str_contains_nocase(coding, "chunked");
            }
            else if (const char* const connection = header_value(line, "Connection"))
            {
                if (str_contains_nocase(connection, "close"))
                    http->keep = false;
            }
            else if (const char* const location = header_value(line, "Location"))
            {
                str_copy(moved, moved_size, location);
            }
        }
    } while (status >= 100 && status < 200);

    if (http->chunked)
    {
        http->sized = false;
        http->total = 0;
        http->left = 0;
    }

    if (status == STATUS_EMPTY || status == STATUS_UNCHANGED)
        http->sized = true;

    http->done = http->sized && !http->left;

    return status;
}

static bool send_request(http_t* http, const char* form, uint64_t from, uint64_t to)
{
    char head[HTTP_URL_SIZE + 512];
    char range[64] = "";
    char body[96] = "";
    char port[8] = "";

    if (to)
        snprintf(range, sizeof(range), "Range: bytes=%llu-%llu\r\n", (unsigned long long)from, (unsigned long long)to);
    else if (from)
        snprintf(range, sizeof(range), "Range: bytes=%llu-\r\n", (unsigned long long)from);

    if (form)
        snprintf(body, sizeof(body), "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: %u\r\n", (unsigned)strlen(form));

    if (http->at.port != (http->at.secure ? PORT_SECURE : PORT_PLAIN))
        snprintf(port, sizeof(port), ":%u", http->at.port);

    const int size = snprintf(head, sizeof(head), "%s %s HTTP/1.1\r\nHost: %s%s\r\nUser-Agent: CoD-x\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: keep-alive\r\n%s%s\r\n", form ? "POST" : "GET", http->at.path, http->at.host, port, range, body);

    return size > 0 && (size_t)size < sizeof(head) && tls_write(&http->tls, head, (size_t)size) && (!form || tls_write(&http->tls, form, strlen(form)));
}

static void drain(http_t* http)
{
    uint8_t rest[1024];

    if (!http->open)
        return;

    if (!http->done && http->sized && http->left <= DRAIN_MAX)
        while (!http->done && http_read(http, rest, sizeof(rest)) > 0)
            continue;

    if (!http->done || !http->keep)
        hang_up(http);
}

static int ask(http_t* http, const http_url_t& to, const char* form, uint64_t from, uint64_t last, char* moved, size_t moved_size)
{
    drain(http);

    if (http->open && (http->at.port != to.port || http->at.secure != to.secure || strcasecmp(http->at.host, to.host)))
        hang_up(http);

    const bool kept = http->open;

    http->at = to;

    for (int i = kept ? 0 : 1; i < 2; ++i)
    {
        if (!http->open)
        {
            http->buffer_at = 0;
            http->buffer_end = 0;
            http->open = tls_open(&http->tls, to.host, to.port, to.secure, http->stopped, http->checked);

            if (!http->open)
                return HTTP_NO_ANSWER;
        }

        if (send_request(http, form, from, last))
        {
            const int status = read_answer(http, moved, moved_size);

            if (status != HTTP_NO_ANSWER)
                return status;
        }

        hang_up(http);
    }

    return HTTP_NO_ANSWER;
}

static int request(http_t* http, const char* url, const char* form, uint64_t from, uint64_t last)
{
    http_url_t to;

    if (!http_url_split(url, &to))
        return HTTP_NO_ANSWER;

    for (int i = 0; i <= REDIRECTS_MAX; ++i)
    {
        char moved[HTTP_URL_SIZE];
        const int status = ask(http, to, form, from, last, moved, sizeof(moved));
        const bool elsewhere = status == STATUS_MOVED || status == STATUS_FOUND || status == STATUS_SEE_OTHER || status == STATUS_TEMPORARY || status == STATUS_PERMANENT;

        if (!elsewhere || !moved[0])
            return status;

        if (status <= STATUS_SEE_OTHER)
            form = nullptr;

        if (moved[0] == '/' && moved[1] != '/')
        {
            str_copy(to.path, sizeof(to.path), moved);
            continue;
        }

        if (!http_url_split(moved, &to))
            return HTTP_NO_ANSWER;
    }

    return HTTP_NO_ANSWER;
}

int http_get(http_t* http, const char* url, uint64_t from, uint64_t to)
{
    return request(http, url, nullptr, from, to);
}

int http_post(http_t* http, const char* url, const char* form)
{
    return request(http, url, form, 0, 0);
}

static bool next_chunk(http_t* http)
{
    char line[HEADER_LINE];

    if (http->total && (!read_line(http, line, sizeof(line)) || line[0]))
        return false;

    if (!read_line(http, line, sizeof(line)) || hex_digit(line[0]) < 0)
        return false;

    http->left = strtoull(line, nullptr, 16);
    http->total += http->left;

    if (http->left)
        return true;

    do
    {
        if (!read_line(http, line, sizeof(line)))
            return false;
    } while (line[0]);

    http->done = true;

    return true;
}

int http_read(http_t* http, void* out, size_t size)
{
    if (http->done || !size)
        return 0;

    if (!http->open)
        return -1;

    if (http->chunked && !http->left)
    {
        if (!next_chunk(http))
        {
            hang_up(http);
            return -1;
        }

        if (http->done)
            return 0;
    }

    const bool limited = http->sized || http->chunked;
    size_t want = limited && http->left < size ? (size_t)http->left : size;
    int got = 0;

    if (http->buffer_at < http->buffer_end)
    {
        const size_t held = http->buffer_end - http->buffer_at;

        want = held < want ? held : want;
        memcpy(out, http->buffer + http->buffer_at, want);
        http->buffer_at += want;
        got = (int)want;
    }
    else if (http->chunked && want < sizeof(http->buffer))
    {
        return fill(http) ? http_read(http, out, size) : -1;
    }
    else
    {
        got = tls_read(&http->tls, out, want);
    }

    if (got <= 0)
    {
        hang_up(http);

        if (!got && !limited)
        {
            http->done = true;
            return 0;
        }

        return -1;
    }

    if (!limited)
        return got;

    http->left -= (uint64_t)got;

    if (http->sized && !http->left)
        http->done = true;

    return got;
}

bool http_read_all(http_t* http, void* out, size_t size)
{
    uint8_t* bytes = (uint8_t*)out;

    while (size)
    {
        const int got = http_read(http, bytes, size);

        if (got <= 0)
            return false;

        bytes += got;
        size -= (size_t)got;
    }

    return true;
}

uint8_t* http_body(http_t* http, size_t max, size_t* size)
{
    if (http->sized && http->total > max)
        return nullptr;

    size_t room = http->sized ? (size_t)http->total + 1 : BODY_FIRST;
    uint8_t* data = (uint8_t*)codx_malloc(room);
    size_t at = 0;

    while (data)
    {
        if (at + 1 >= room && !http->done)
        {
            uint8_t* const larger = room < max * 2 ? (uint8_t*)codx_realloc(data, room * 2) : nullptr;

            if (!larger)
                break;

            data = larger;
            room *= 2;
        }

        const int got = http_read(http, data + at, room - at - 1);

        if (got < 0 || at + (size_t)got > max)
            break;

        if (!got)
        {
            data[at] = 0;
            *size = at;
            return data;
        }

        at += (size_t)got;
    }

    codx_free(data);

    return nullptr;
}
