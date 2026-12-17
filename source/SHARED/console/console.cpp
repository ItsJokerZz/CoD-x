#include "includes.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/memory/arena.hpp"

static constexpr int DEPTH_MAX = 8;
static constexpr int INSPECT_IDLE = 0;
static constexpr int INSPECT_QUEUED = 1;
static constexpr int INSPECT_WORKING = 3;
static constexpr int INSPECT_DONE = 2;
static constexpr int INSPECT_WAIT_MS = 600;
static constexpr int INSPECT_FINISH_MS = 300;
static constexpr char SECRET_COMMAND[] = "rcon";

struct console_binding_t
{
    char              name[CONSOLE_NAME_MAX];
    console_handler_t handler;
    bool              hidden;
    console_value_t   value;
    const char*       reset;
};

struct console_state_t
{
    volatile int      lock;
    volatile int      depth;
    console_exec_t    executor;
    console_inspect_t inspector;
    console_enumerator_t enumerator;
    console_describer_t  describer;
    const char*       dictionary;
    int               read;
    int               pending;
    int               selected;
    int               running;
    int               write_at;
    int               line_offsets[CONSOLE_QUEUE_SLOTS];
    int               line_players[CONSOLE_QUEUE_SLOTS];
    bool              line_quiet[CONSOLE_QUEUE_SLOTS];
    char              bytes[CONSOLE_QUEUE_BYTES];
    int               handler_count;
    console_binding_t handlers[CONSOLE_HANDLERS_MAX];
};

struct inspect_mailbox_t
{
    volatile int           lock;
    volatile int           state;
    console_inspect_batch_t batch;
};

struct describe_mailbox_t
{
    volatile int     lock;
    volatile int     state;
    char             name[CONSOLE_INSPECT_NAME];
    bool             found;
    console_detail_t detail;
};

static console_state_t g_console;
static inspect_mailbox_t g_inspect;
static describe_mailbox_t g_describe;

static int clamp_player(int player)
{
    return player < 0 ? 0 : player >= LOCAL_PLAYERS ? LOCAL_PLAYERS - 1 : player;
}

int console_player()
{
    return g_console.depth > 0 ? g_console.running : g_console.selected;
}

void console_set_player(int player)
{
    char prompt[OVERLAY_LABEL_LEN];

    g_console.selected = clamp_player(player);

    if (g_console.selected > 0)
        snprintf(prompt, sizeof(prompt), "CoD-x P%d: %s> ", g_console.selected + 1, OVERLAY_VERSION);
    else
        prompt[0] = 0;

    overlay_set_prompt(prompt);
}

static bool name_valid(const char* name)
{
    if (!name || !name[0])
        return false;

    for (size_t i = 0; i < CONSOLE_NAME_MAX; ++i)
    {
        if (!name[i])
            return true;

        if (is_whitespace(name[i]) || name[i] == ';' || name[i] == '"')
            return false;
    }

    return false;
}

static bool is_secret(const char* command)
{
    const size_t length = sizeof(SECRET_COMMAND) - 1;

    return str_starts_with_nocase(command, SECRET_COMMAND) && (!command[length] || is_whitespace(command[length]));
}

static console_handler_t find_handler(const char* name)
{
    console_handler_t handler = nullptr;

    spin_lock(&g_console.lock);

    for (int i = 0; i < g_console.handler_count; ++i)
    {
        if (str_equals_nocase(g_console.handlers[i].name, name))
        {
            handler = g_console.handlers[i].handler;
            break;
        }
    }

    spin_unlock(&g_console.lock);

    return handler;
}

static bool find_value(const char* name, console_value_t* value, const char** reset)
{
    bool found = false;

    spin_lock(&g_console.lock);

    for (int i = 0; i < g_console.handler_count; ++i)
    {
        if (g_console.handlers[i].value && str_equals_nocase(g_console.handlers[i].name, name))
        {
            *value = g_console.handlers[i].value;
            *reset = g_console.handlers[i].reset;
            found = true;
            break;
        }
    }

    spin_unlock(&g_console.lock);

    return found;
}

bool console_command_has_value(const char* name)
{
    console_value_t value = nullptr;
    const char* reset = nullptr;

    return name && find_value(name, &value, &reset);
}

static bool command_value(const char* name, char* out, size_t size, bool* found)
{
    console_value_t value = nullptr;
    const char* reset = nullptr;

    if (!find_value(name, &value, &reset))
        return false;

    *found = value(out, size);
    return true;
}

bool console_command_value(const char* name, console_handler_t handler, console_value_t value, const char* reset)
{
    if (!console_command(name, handler))
        return false;

    spin_lock(&g_console.lock);

    for (int i = 0; i < g_console.handler_count; ++i)
    {
        if (str_equals_nocase(g_console.handlers[i].name, name))
        {
            g_console.handlers[i].value = value;
            g_console.handlers[i].reset = reset;
        }
    }

    spin_unlock(&g_console.lock);
    return true;
}

bool console_command(const char* name, console_handler_t handler)
{
    if (!name_valid(name))
        return false;

    bool ok = true;

    spin_lock(&g_console.lock);

    int index = -1;

    for (int i = 0; i < g_console.handler_count; ++i)
    {
        if (str_equals_nocase(g_console.handlers[i].name, name))
        {
            index = i;
            break;
        }
    }

    if (!handler)
    {
        if (index >= 0)
        {
            for (int i = index; i + 1 < g_console.handler_count; ++i)
                g_console.handlers[i] = g_console.handlers[i + 1];

            memset(&g_console.handlers[--g_console.handler_count], 0, sizeof(console_binding_t));
        }
    }
    else if (index >= 0)
    {
        g_console.handlers[index].handler = handler;
    }
    else if (g_console.handler_count < CONSOLE_HANDLERS_MAX)
    {
        console_binding_t& binding = g_console.handlers[g_console.handler_count++];

        str_copy(binding.name, sizeof(binding.name), name);
        binding.handler = handler;
        binding.hidden = false;
        binding.value = nullptr;
        binding.reset = nullptr;
    }
    else
    {
        ok = false;
    }

    spin_unlock(&g_console.lock);

    if (!ok)
        printf("[commands] command table full, dropped %s\n", name);

    return ok;
}

void console_set_executor(console_exec_t executor)
{
    spin_lock(&g_console.lock);
    g_console.executor = executor;
    spin_unlock(&g_console.lock);
}

void console_set_inspector(console_inspect_t inspector)
{
    spin_lock(&g_console.lock);
    g_console.inspector = inspector;
    spin_unlock(&g_console.lock);
}

bool console_inspect_batch(console_inspect_batch_t* batch)
{
    if (!batch || batch->count <= 0 || batch->count > CONSOLE_INSPECT_BATCH)
        return false;

    spin_lock(&g_inspect.lock);

    g_inspect.batch = *batch;
    __sync_synchronize();
    g_inspect.state = INSPECT_QUEUED;

    for (int waited = 0; waited < INSPECT_WAIT_MS && g_inspect.state != INSPECT_DONE; ++waited)
        sceKernelUsleep(1000);

    bool done = g_inspect.state == INSPECT_DONE;

    if (!done && __sync_bool_compare_and_swap(&g_inspect.state, INSPECT_QUEUED, INSPECT_IDLE))
    {
        spin_unlock(&g_inspect.lock);
        return false;
    }

    for (int waited = 0; !done && waited < INSPECT_FINISH_MS; ++waited)
    {
        sceKernelUsleep(1000);
        done = g_inspect.state == INSPECT_DONE;
    }

    if (done)
        *batch = g_inspect.batch;

    g_inspect.state = INSPECT_IDLE;

    spin_unlock(&g_inspect.lock);

    return done;
}

bool console_describe_wait(const char* name, console_detail_t* out)
{
    if (!name || !name[0] || !out)
        return false;

    spin_lock(&g_describe.lock);
    str_copy(g_describe.name, sizeof(g_describe.name), name);
    g_describe.found = false;
    __sync_synchronize();
    g_describe.state = INSPECT_QUEUED;

    for (int waited = 0; waited < INSPECT_WAIT_MS && g_describe.state != INSPECT_DONE; ++waited)
        sceKernelUsleep(1000);

    bool done = g_describe.state == INSPECT_DONE;

    if (!done && __sync_bool_compare_and_swap(&g_describe.state, INSPECT_QUEUED, INSPECT_IDLE))
    {
        spin_unlock(&g_describe.lock);
        return false;
    }

    for (int waited = 0; !done && waited < INSPECT_FINISH_MS; ++waited)
    {
        sceKernelUsleep(1000);
        done = g_describe.state == INSPECT_DONE;
    }

    const bool found = done && g_describe.found;

    if (found)
        *out = g_describe.detail;

    g_describe.state = INSPECT_IDLE;
    spin_unlock(&g_describe.lock);

    return found;
}

bool console_inspect(const char* name, char* out, size_t size)
{
    if (!out || !size)
        return false;

    out[0] = 0;

    if (!name || !name[0])
        return false;

    bool found = false;

    if (command_value(name, out, size, &found))
        return found;

    spin_lock(&g_console.lock);
    const console_inspect_t inspector = g_console.inspector;
    spin_unlock(&g_console.lock);

    return inspector && inspector(name, out, size);
}

static constexpr uint64_t BUILD_LINE_INTERVAL_US = 1000000;
static constexpr char BUILD_LINE_DVAR[] = "version";
static constexpr size_t BUILD_LINE_SIZE = 128;

static char g_build_lines[2][BUILD_LINE_SIZE];
static volatile int g_build_current = -1;
static uint64_t g_build_checked = 0;

const char* console_build_line()
{
    const int current = g_build_current;

    return current < 0 ? OVERLAY_BUILD_LINE : g_build_lines[current];
}

static void refresh_build_line()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_build_checked && now - g_build_checked < BUILD_LINE_INTERVAL_US)
        return;

    g_build_checked = now;

    char value[BUILD_LINE_SIZE];

    if (!console_inspect(BUILD_LINE_DVAR, value, sizeof(value)) || !value[0])
        return;

    const int current = g_build_current;

    if (current >= 0 && !strcmp(g_build_lines[current], value))
        return;

    const int next = current == 0 ? 1 : 0;

    str_copy(g_build_lines[next], sizeof(g_build_lines[next]), value);
    __sync_synchronize();
    g_build_current = next;
}

static constexpr uint64_t SNAPSHOT_INTERVAL_US = 3000000;

static constexpr size_t SNAPSHOT_START = 32768;
static constexpr size_t SNAPSHOT_SLACK = 256;

struct snapshot_text_t
{
    char*  data;
    size_t size;
    size_t capacity;
    bool   failed;
};

static int g_snapshot_lock = 0;
static snapshot_text_t g_snapshot = {};
static uint64_t g_snapshot_time = 0;
static bool g_snapshot_ready = false;
static bool g_snapshot_short_noted = false;

static bool snapshot_room(snapshot_text_t& text, size_t needed)
{
    if (needed <= text.capacity)
        return true;

    size_t capacity = text.capacity ? text.capacity : SNAPSHOT_START;

    while (capacity < needed)
        capacity *= 2;

    char* const grown = (char*)codx_realloc(text.data, capacity);

    if (!grown)
        return false;

    text.data = grown;
    text.capacity = capacity;
    return true;
}

static void snapshot_entry(const char* name, bool command, void* user)
{
    snapshot_text_t& text = *(snapshot_text_t*)user;
    const size_t length = strlen(name);

    if (text.failed || !snapshot_room(text, text.size + length + 3))
    {
        text.failed = true;
        return;
    }

    text.data[text.size++] = command ? 'c' : 'v';
    text.data[text.size++] = '\t';
    memcpy(text.data + text.size, name, length);
    text.size += length;
    text.data[text.size++] = '\n';
}

static void refresh_snapshot()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_snapshot_ready && now - g_snapshot_time < SNAPSHOT_INTERVAL_US)
        return;

    g_snapshot_time = now;

    snapshot_text_t text = {};

    if (snapshot_room(text, g_snapshot.size + SNAPSHOT_SLACK))
        console_enumerate(snapshot_entry, &text);
    else
        text.failed = true;

    if (text.failed)
    {
        codx_free(text.data);

        if (!g_snapshot_short_noted)
            printf("[commands] out of memory for the command list the web console reads, the last one is kept\n");

        g_snapshot_short_noted = true;
        return;
    }

    spin_lock(&g_snapshot_lock);
    char* const old = g_snapshot.data;
    g_snapshot = text;
    g_snapshot_ready = true;
    spin_unlock(&g_snapshot_lock);

    codx_free(old);
}

bool console_snapshot(console_snapshot_t each, void* user)
{
    spin_lock(&g_snapshot_lock);

    const bool ready = g_snapshot_ready;

    if (ready)
        each(g_snapshot.data, g_snapshot.size, user);

    spin_unlock(&g_snapshot_lock);

    return ready;
}

static void service_describe();

void console_service()
{
    refresh_build_line();
    refresh_snapshot();
    service_describe();

    if (g_inspect.state != INSPECT_QUEUED || !__sync_bool_compare_and_swap(&g_inspect.state, INSPECT_QUEUED, INSPECT_WORKING))
        return;

    spin_lock(&g_console.lock);
    const console_inspect_t inspector = g_console.inspector;
    spin_unlock(&g_console.lock);

    console_inspect_batch_t& batch = g_inspect.batch;

    for (int i = 0; i < batch.count; ++i)
    {
        bool found = false;

        if (command_value(batch.names[i], batch.values[i], sizeof(batch.values[i]), &found))
            batch.found[i] = found;
        else
            batch.found[i] = inspector && inspector(batch.names[i], batch.values[i], sizeof(batch.values[i]));
    }

    __sync_synchronize();
    g_inspect.state = INSPECT_DONE;
}

static void service_describe()
{
    if (g_describe.state != INSPECT_QUEUED || !__sync_bool_compare_and_swap(&g_describe.state, INSPECT_QUEUED, INSPECT_WORKING))
        return;

    g_describe.found = console_describe(g_describe.name, &g_describe.detail);
    __sync_synchronize();
    g_describe.state = INSPECT_DONE;
}

void console_set_dictionary(const char* text)
{
    spin_lock(&g_console.lock);
    g_console.dictionary = text;
    spin_unlock(&g_console.lock);
}

const char* console_dictionary()
{
    return g_console.dictionary;
}

struct enumerate_context_t
{
    console_entry_t each;
    void*           user;
};

static void enumerate_registered(const char* name, void* user)
{
    const enumerate_context_t* const context = (const enumerate_context_t*)user;

    context->each(name, !console_command_has_value(name), context->user);
}

void console_set_enumerator(console_enumerator_t enumerator)
{
    spin_lock(&g_console.lock);
    g_console.enumerator = enumerator;
    spin_unlock(&g_console.lock);
}

void console_set_describer(console_describer_t describer)
{
    spin_lock(&g_console.lock);
    g_console.describer = describer;
    spin_unlock(&g_console.lock);
}

static void enumerate_dictionary(const char* at, console_entry_t each, void* user)
{
    while (at && *at)
    {
        const char* const end = strchr(at, '\n');
        size_t length = end ? (size_t)(end - at) : strlen(at);

        if (length && at[length - 1] == '\r')
            --length;

        if (length > 2 && at[1] == ' ' && (at[0] == 'c' || at[0] == 'v'))
        {
            char name[CONSOLE_INSPECT_NAME];
            const size_t size = length - 2 < sizeof(name) - 1 ? length - 2 : sizeof(name) - 1;

            memcpy(name, at + 2, size);
            name[size] = 0;
            each(name, at[0] == 'c', user);
        }

        if (!end)
            break;

        at = end + 1;
    }
}

void console_enumerate(console_entry_t each, void* user)
{
    if (!each)
        return;

    spin_lock(&g_console.lock);
    const console_enumerator_t enumerator = g_console.enumerator;
    const char* const dictionary = g_console.dictionary;
    spin_unlock(&g_console.lock);

    if (enumerator)
        enumerator(each, user);
    else
        enumerate_dictionary(dictionary, each, user);

    enumerate_context_t context = { each, user };

    console_names(enumerate_registered, &context);
}

bool console_describe(const char* name, console_detail_t* out)
{
    if (!name || !name[0] || !out)
        return false;

    spin_lock(&g_console.lock);
    const console_describer_t describer = g_console.describer;
    spin_unlock(&g_console.lock);

    memset(out, 0, sizeof(*out));

    console_value_t value = nullptr;
    const char* reset = nullptr;

    if (find_value(name, &value, &reset))
    {
        str_copy(out->reset, sizeof(out->reset), reset ? reset : "");
        return value(out->value, sizeof(out->value));
    }

    return describer && describer(name, out);
}

bool console_command_hidden(const char* name, console_handler_t handler)
{
    if (!console_command(name, handler))
        return false;

    spin_lock(&g_console.lock);

    for (int i = 0; i < g_console.handler_count; ++i)
        if (str_equals_nocase(g_console.handlers[i].name, name))
            g_console.handlers[i].hidden = true;

    spin_unlock(&g_console.lock);
    return true;
}

void console_names(console_name_t each, void* user)
{
    if (!each)
        return;

    char name[CONSOLE_NAME_MAX];

    for (int i = 0;; ++i)
    {
        spin_lock(&g_console.lock);

        const bool valid = i < g_console.handler_count;
        const bool hidden = valid && g_console.handlers[i].hidden;

        if (valid)
            str_copy(name, sizeof(name), g_console.handlers[i].name);

        spin_unlock(&g_console.lock);

        if (!valid)
            break;

        if (!hidden)
            each(name, user);
    }
}

static int queue_place(int need)
{
    if (!g_console.pending)
        return need <= CONSOLE_QUEUE_BYTES ? 0 : -1;

    const int read_at = g_console.line_offsets[g_console.read];
    const int write_at = g_console.write_at;

    if (write_at > read_at)
    {
        if (need <= CONSOLE_QUEUE_BYTES - write_at)
            return write_at;

        return need <= read_at ? 0 : -1;
    }

    return need <= read_at - write_at ? write_at : -1;
}

static bool push_line(const char* line, bool quiet, int player)
{
    if (!line || !line[0])
        return false;

    const size_t length = strlen(line);

    if (length >= CONSOLE_LINE_MAX)
    {
        printf("[commands] rejected a command longer than %u bytes\n", (unsigned)(CONSOLE_LINE_MAX - 1));
        return false;
    }

    spin_lock(&g_console.lock);

    const int place = g_console.pending < CONSOLE_QUEUE_SLOTS ? queue_place((int)length + 1) : -1;
    const bool room = place >= 0;

    if (room)
    {
        const int slot = (g_console.read + g_console.pending) % CONSOLE_QUEUE_SLOTS;

        memcpy(g_console.bytes + place, line, length + 1);
        g_console.write_at = place + (int)length + 1;
        g_console.line_offsets[slot] = place;
        g_console.line_players[slot] = player >= 0 ? clamp_player(player) : g_console.selected;
        g_console.line_quiet[slot] = quiet;
        ++g_console.pending;
    }

    spin_unlock(&g_console.lock);

    if (!room)
        printf("[commands] queue full, command rejected\n");

    return room;
}

bool console_push(const char* line)
{
    return push_line(line, false, -1);
}

bool console_push_quiet(const char* line)
{
    return push_line(line, true, -1);
}

bool console_push_player(const char* line, int player)
{
    return push_line(line, false, player < 0 ? 0 : player);
}

int console_pending()
{
    return g_console.pending;
}

static bool run_line(const char* line, int player, bool quiet);

static void run_part(const char* part, void* user)
{
    run_line(part, *(const int*)user, true);
}

static bool run_line(const char* line, int player, bool quiet)
{
    if (!line || g_console.depth >= DEPTH_MAX)
        return false;

    while (is_whitespace(*line))
        ++line;

    if ((line[0] == '/' && line[1] != '/') || line[0] == '\\')
        ++line;

    size_t length = strlen(line);

    while (length && is_whitespace(line[length - 1]))
        --length;

    if (!length || length >= CONSOLE_LINE_MAX)
        return false;

    char command[CONSOLE_LINE_MAX];

    memcpy(command, line, length);
    command[length] = 0;

    if (!quiet)
    {
        const char* shown = is_secret(command) ? "rcon [redacted]" : command;
        char echo[LINES_LEN];

        printf("[console] %s\n", shown);
        snprintf(echo, sizeof(echo), "]%s", shown);
        overlay_add_line(echo);
    }

    if (console_compound(command))
    {
        __sync_add_and_fetch(&g_console.depth, 1);
        console_split(command, run_part, &player);
        __sync_sub_and_fetch(&g_console.depth, 1);
        return true;
    }

    console_handler_t handler = nullptr;
    console_args_t args;

    if (console_tokenize(command, &args) && args.argc > 0)
        handler = find_handler(args.argv[0]);

    const int outer = g_console.running;

    if (handler)
    {
        g_console.running = player;
        __sync_add_and_fetch(&g_console.depth, 1);
        handler(args);
        __sync_sub_and_fetch(&g_console.depth, 1);
        g_console.running = outer;
        return true;
    }

    spin_lock(&g_console.lock);
    const console_exec_t executor = g_console.executor;
    spin_unlock(&g_console.lock);

    if (!executor)
        return false;

    g_console.running = player;
    __sync_add_and_fetch(&g_console.depth, 1);
    executor(command);
    __sync_sub_and_fetch(&g_console.depth, 1);
    g_console.running = outer;

    return true;
}

bool console_run(const char* line)
{
    return run_line(line, g_console.selected, false);
}

int console_drain(int budget)
{
    int ran = 0;

    for (; ran < budget; ++ran)
    {
        char line[CONSOLE_LINE_MAX];

        spin_lock(&g_console.lock);

        if (!g_console.pending)
        {
            spin_unlock(&g_console.lock);
            break;
        }

        const char* slot = g_console.bytes + g_console.line_offsets[g_console.read];
        const int player = g_console.line_players[g_console.read];
        const bool quiet = g_console.line_quiet[g_console.read];

        memcpy(line, slot, strlen(slot) + 1);
        g_console.read = (g_console.read + 1) % CONSOLE_QUEUE_SLOTS;
        --g_console.pending;

        spin_unlock(&g_console.lock);

        run_line(line, player, quiet);
    }

    return ran;
}

void console_reset()
{
    spin_lock(&g_console.lock);

    g_console.executor = nullptr;
    g_console.inspector = nullptr;
    g_console.enumerator = nullptr;
    g_console.describer = nullptr;
    g_console.dictionary = nullptr;
    g_console.read = 0;
    g_console.pending = 0;
    g_console.write_at = 0;
    g_console.selected = 0;
    g_console.running = 0;
    g_console.handler_count = 0;
    memset(g_console.handlers, 0, sizeof(g_console.handlers));

    spin_unlock(&g_console.lock);
}

static bool mentions_error(const char* text)
{
    for (; *text; ++text)
        if (!strncasecmp(text, "error", 5))
            return true;

    return false;
}

static void reply_with(const char* tag, const char* prefix, const char* format, va_list args)
{
    const int channel = prefix == CONSOLE_ERROR_PREFIX ? OVERLAY_CHANNEL_ERROR : OVERLAY_CHANNEL_DONTFILTER;
    char body[160];
    char text[176];

    vsnprintf(body, sizeof(body), format, args);

    if (prefix == CONSOLE_ERROR_PREFIX && mentions_error(body))
        prefix = CONSOLE_ERROR_COLOR;

    snprintf(text, sizeof(text), "%s%s", prefix, body);
    printf("[%s] %s\n", tag, text);
    overlay_add_line_channel(text, channel);
}

void console_reply(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    reply_with(tag, "", format, args);
    va_end(args);
}

void console_error(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    reply_with(tag, CONSOLE_ERROR_PREFIX, format, args);
    va_end(args);
}

void console_warning(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    reply_with(tag, CONSOLE_WARNING_PREFIX, format, args);
    va_end(args);
}
