#include "includes.hpp"

EMBED_TEXT(web_console_html, "source/data/web/console.html");
EMBED_TEXT(web_console_css, "source/data/web/console.css");
EMBED_TEXT(web_console_js, "source/data/web/console.js");

static constexpr uint16_t FIRST_PORT = 8080;
static constexpr int PORT_ATTEMPTS = 10;
static constexpr char HTML_TYPE[] = "text/html; charset=utf-8";
static constexpr char CSS_TYPE[] = "text/css; charset=utf-8";
static constexpr char JS_TYPE[] = "text/javascript; charset=utf-8";
static constexpr char TEXT_TYPE[] = "text/plain; charset=utf-8";

struct names_context_t
{
    web_reply_t* reply;
};

static void fail(web_reply_t* reply, int status, const char* text)
{
    reply->status = status;
    reply->type = TEXT_TYPE;
    reply->size = 0;

    web_reply_append(reply, text, strlen(text));
}

static void log_handler(const web_request_t& request, web_reply_t* reply)
{
    char text[16];
    int64_t since = 0;

    if (web_query_get(request.query, "since", text, sizeof(text)))
        parse_int(text, 0, 0x7FFFFFFF, &since);

    reply->size = log_ring_read((uint32_t)since, reply->data, reply->capacity);
}

static void clean(char* text)
{
    for (; *text; ++text)
        if ((uint8_t)*text < 0x20)
            *text = ' ';
}

static void run_handler(const web_request_t& request, web_reply_t* reply)
{
    if (strcmp(request.method, "POST") || !request.marked)
    {
        fail(reply, 403, "commands need a POST from the console page");
        return;
    }

    if (!request.body_size || request.body_size >= CONSOLE_LINE_MAX)
    {
        fail(reply, 400, "empty or too long");
        return;
    }

    char line[CONSOLE_LINE_MAX];

    memcpy(line, request.body, request.body_size);
    line[request.body_size] = 0;
    clean(line);

    const char* start = line;

    while (*start == ' ')
        ++start;

    if (!*start)
    {
        fail(reply, 400, "empty");
        return;
    }

    if (!console_push(start))
    {
        fail(reply, 503, "the command queue is full");
        return;
    }

    web_reply_append(reply, "ok", 2);
}

static void add_command(const char* name, void* user)
{
    web_reply_printf(((names_context_t*)user)->reply, "%c\t%s\n", console_command_has_value(name) ? 'v' : 'c', name);
}

static bool g_names_large_noted = false;

static void send_snapshot(const char* text, size_t size, void* user)
{
    if (web_reply_append((web_reply_t*)user, text, size) || g_names_large_noted)
        return;

    g_names_large_noted = true;
    printf("[web] the name list is %u KB, too big for one reply, so the console page gets no names\n", (unsigned)(size / 1024));
}

static void names_handler(const web_request_t&, web_reply_t* reply)
{
    if (console_snapshot(send_snapshot, reply))
        return;

    names_context_t context = { reply };

    console_names(add_command, &context);

    const char* dictionary = console_dictionary();

    while (dictionary && *dictionary)
    {
        const char* end = strchr(dictionary, '\n');
        const size_t length = end ? (size_t)(end - dictionary) : strlen(dictionary);

        if (length > 2 && dictionary[1] == ' ' && (dictionary[0] == 'c' || dictionary[0] == 'v'))
        {
            size_t used = length;

            if (dictionary[used - 1] == '\r')
                --used;

            web_reply_printf(reply, "%c\t%.*s\n", dictionary[0], (int)(used - 2), dictionary + 2);
        }

        if (!end)
            break;

        dictionary = end + 1;
    }
}

static void values_handler(const web_request_t& request, web_reply_t* reply)
{
    char list[CONSOLE_INSPECT_BATCH * 48];

    if (!web_query_get(request.query, "names", list, sizeof(list)))
        return;

    console_inspect_batch_t batch;

    batch.count = 0;

    for (char* at = list; *at && batch.count < CONSOLE_INSPECT_BATCH;)
    {
        char* end = strchr(at, ',');

        if (end)
            *end = 0;

        if (at[0] && str_copy(batch.names[batch.count], sizeof(batch.names[batch.count]), at) < sizeof(batch.names[batch.count]))
            ++batch.count;

        if (!end)
            break;

        at = end + 1;
    }

    if (!batch.count || !console_inspect_batch(&batch))
        return;

    for (int i = 0; i < batch.count; ++i)
    {
        if (batch.found[i])
        {
            clean(batch.values[i]);
            web_reply_printf(reply, "%s\t=%s\n", batch.names[i], batch.values[i]);
        }
        else
        {
            web_reply_printf(reply, "%s\t?\n", batch.names[i]);
        }
    }
}

static void detail_handler(const web_request_t& request, web_reply_t* reply)
{
    char name[CONSOLE_INSPECT_NAME];
    console_detail_t detail;

    if (!web_query_get(request.query, "name", name, sizeof(name)) || !console_describe_wait(name, &detail))
        return;

    clean(detail.value);
    clean(detail.latched);
    clean(detail.reset);

    web_reply_printf(reply, "value\t%s\nlatched\t%s\nreset\t%s\nhaslatched\t%d\n%s", detail.value, detail.latched, detail.reset, detail.has_latched ? 1 : 0, detail.domain);
}

static void colors_handler(const web_request_t&, web_reply_t* reply)
{
    web_reply_printf(reply, "%s", iw_colors_web_text());
}

static void version_handler(const web_request_t&, web_reply_t* reply)
{
    web_reply_printf(reply, "%s\n%s", CODX_VERSION, console_build_line());
}

bool webconsole_start()
{
    web_route("/", HTML_TYPE, web_console_html);
    web_route("/index.html", HTML_TYPE, web_console_html);
    web_route("/console.css", CSS_TYPE, web_console_css);
    web_route("/console.js", JS_TYPE, web_console_js);
    web_handle("/api/log", log_handler);
    web_handle("/api/run", run_handler);
    web_handle("/api/names", names_handler);
    web_handle("/api/values", values_handler);
    web_handle("/api/detail", detail_handler);
    web_handle("/api/version", version_handler);
    web_handle("/api/colors", colors_handler);

    return web_start(FIRST_PORT, PORT_ATTEMPTS);
}

void webconsole_stop()
{
    web_stop();
}
