#include "includes.hpp"

using debug_out_text_t = int (*)(int32_t channel, const char* text);

enum class Sink
{
    None,
    Ps4,
    Ps5
};

static constexpr size_t BODY_MAX = 1024;
static constexpr size_t LINE_CHUNK = 900;
static constexpr int KERNEL_LOG_TEXT = 7;
static constexpr uintptr_t KERNEL_SPAN = 32u * 1024 * 1024;

static constexpr int RING_LINES = 700;
static constexpr int RINGS = 2;
static constexpr size_t RING_TEXT = 220;

struct ring_lines_t
{
    uint32_t count;
    uint32_t seq[RING_LINES];
    uint8_t  kind[RING_LINES];
    char     text[RING_LINES][RING_TEXT];
};

struct log_ring_t
{
    volatile int lock;
    uint32_t     last;
    uint32_t     floor;
    uint32_t     clears;
    ring_lines_t rings[RINGS];
};

static debug_out_text_t g_debug_out_text = nullptr;
static log_ring_t g_ring;

void log_ring_add(int kind, const char* text)
{
    if (!text)
        return;

    spin_lock(&g_ring.lock);

    ring_lines_t& ring = g_ring.rings[kind == LOG_KIND_CONSOLE];
    const uint32_t slot = ring.count++ % RING_LINES;
    size_t used = 0;

    ring.seq[slot] = ++g_ring.last;
    ring.kind[slot] = (uint8_t)kind;

    for (; text[used] && used + 1 < RING_TEXT; ++used)
        ring.text[slot][used] = (uint8_t)text[used] < 0x20 ? ' ' : text[used];

    ring.text[slot][used] = 0;

    spin_unlock(&g_ring.lock);
}

void log_ring_clear()
{
    spin_lock(&g_ring.lock);
    g_ring.floor = g_ring.last;
    ++g_ring.clears;
    spin_unlock(&g_ring.lock);
}

static uint32_t ring_first(const ring_lines_t& ring, uint32_t from)
{
    uint32_t low = ring.count > RING_LINES ? ring.count - RING_LINES : 0;
    uint32_t high = ring.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (ring.seq[middle % RING_LINES] < from)
            low = middle + 1;
        else
            high = middle;
    }

    return low;
}

size_t log_ring_read(uint32_t since, char* out, size_t capacity)
{
    if (!out || capacity < 16)
        return 0;

    spin_lock(&g_ring.lock);

    const uint32_t last = g_ring.last;
    const uint32_t from = (since > g_ring.floor ? since : g_ring.floor) + 1;
    uint32_t at[RINGS];
    int written = snprintf(out, capacity, "#%u %u\n", last, g_ring.clears);
    size_t used = written > 0 ? (size_t)written : 0;

    for (int i = 0; i < RINGS; ++i)
        at[i] = ring_first(g_ring.rings[i], from);

    for (;;)
    {
        int next = -1;

        for (int i = 0; i < RINGS; ++i)
            if (at[i] < g_ring.rings[i].count && (next < 0 || g_ring.rings[i].seq[at[i] % RING_LINES] < g_ring.rings[next].seq[at[next] % RING_LINES]))
                next = i;

        if (next < 0)
            break;

        const ring_lines_t& ring = g_ring.rings[next];
        const uint32_t slot = at[next]++ % RING_LINES;

        written = snprintf(out + used, capacity - used, "%u\t%d\t%s\n", ring.seq[slot], (int)ring.kind[slot], ring.text[slot]);

        if (written <= 0 || used + (size_t)written >= capacity)
            break;

        used += (size_t)written;
    }

    spin_unlock(&g_ring.lock);

    return used;
}

static void ring_lines(int kind, const char* text)
{
    char line[RING_TEXT];
    const uint64_t now_ms = sceKernelGetProcessTime() / 1000;
    const int stamp = snprintf(line, sizeof(line), "[%llu.%03llu] ", (unsigned long long)(now_ms / 1000), (unsigned long long)(now_ms % 1000));
    const size_t start = stamp > 0 ? (size_t)stamp : 0;

    for (size_t at = 0; text[at];)
    {
        size_t length = 0;

        while (text[at + length] && text[at + length] != '\n' && start + length + 1 < sizeof(line))
        {
            line[start + length] = text[at + length];
            ++length;
        }

        line[start + length] = 0;

        if (length)
            log_ring_add(kind, line);

        at += length;

        if (text[at] == '\n')
            ++at;
    }
}

static bool kernel_log_bound()
{
    const uintptr_t log = import_target((uintptr_t)&mdbg_service);
    const uintptr_t kernel = import_target((uintptr_t)&sceKernelUsleep);

    return log && kernel && (log > kernel ? log - kernel : kernel - log) < KERNEL_SPAN;
}

static Sink get_sink()
{
    static bool resolved = false;
    static Sink sink = Sink::None;

    if (resolved)
        return sink;

    resolved = true;

    if (is_ps5())
    {
        if (kernel_log_bound())
            sink = Sink::Ps5;
    }
    else
    {
        g_debug_out_text = (debug_out_text_t)find_kernel_symbol("sceKernelDebugOutText");

        if (g_debug_out_text)
            sink = Sink::Ps4;
    }

    return sink;
}

static constexpr char LOG_DIR[] = "logs";
static constexpr char LOG_FILE[] = "logs/current.txt";
static constexpr char LOG_PREVIOUS_FILE[] = "logs/previous.txt";
static constexpr size_t EARLY_BYTES = 32 * 1024;

static char g_early[EARLY_BYTES];
static size_t g_early_used = 0;

static bool log_dirs(bool (*make_path)(char*, size_t, const char*))
{
    char directory[128];

    return make_path(directory, sizeof(directory), LOG_DIR) && dir_make_all(directory);
}

static bool log_paths(char* path, char* previous, size_t size)
{
    if (data_path(path, size, LOG_FILE) && data_path(previous, size, LOG_PREVIOUS_FILE) && log_dirs(data_path))
        return true;

    return data_root_path(path, size, LOG_FILE) && data_root_path(previous, size, LOG_PREVIOUS_FILE) && log_dirs(data_root_path);
}

static void write_file(const char* data, size_t size)
{
    static bool ready = false;
    static char path[128];

    if (!ready)
    {
        if (!g_game_detected)
        {
            const size_t room = EARLY_BYTES - g_early_used;
            const size_t take = size < room ? size : room;

            memcpy(g_early + g_early_used, data, take);
            g_early_used += take;
            return;
        }

        char previous[128];

        if (log_paths(path, previous, sizeof(path)))
        {
            if (file_exists(path))
                file_copy(path, previous);

            file_write(path, g_early, g_early_used);
        }
        else
        {
            path[0] = 0;
        }

        g_early_used = 0;
        ready = true;
    }

    if (path[0])
        file_append(path, data, size);
}

static void write_sink(Sink sink, const char* line)
{
    if (sink == Sink::Ps5)
    {
        char klog[LINE_CHUNK + 40];
        snprintf(klog, sizeof(klog), "<118>%s", line);
        mdbg_service(KERNEL_LOG_TEXT, klog, nullptr);
    }
    else if (sink == Sink::Ps4)
        g_debug_out_text(0, line);
}

static constexpr size_t QUEUE_BYTES = 128 * 1024;
static constexpr uint32_t FLUSH_INTERVAL_US = 50000;
static constexpr size_t FLUSH_STACK = 64 * 1024;

static int g_queue_lock = 0;
static int g_flush_lock = 0;
static char g_queue[QUEUE_BYTES];
static size_t g_queue_used = 0;
static char g_flushing[QUEUE_BYTES];
static volatile int g_flusher_state = 0;

static void flush_queue(bool wait)
{
    if (wait)
        spin_lock(&g_flush_lock);
    else if (__sync_lock_test_and_set(&g_flush_lock, 1))
        return;

    spin_lock(&g_queue_lock);

    const size_t size = g_queue_used;

    if (size)
        memcpy(g_flushing, g_queue, size);

    g_queue_used = 0;
    spin_unlock(&g_queue_lock);

    if (size)
    {
        write_file(g_flushing, size);

        const Sink sink = get_sink();

        for (size_t at = 0; sink != Sink::None && at < size;)
        {
            size_t end = at;

            while (end < size && g_flushing[end] != '\n')
                ++end;

            char line[LINE_CHUNK + 40];
            const size_t length = end - at < sizeof(line) - 2 ? end - at : sizeof(line) - 2;

            memcpy(line, g_flushing + at, length);
            line[length] = '\n';
            line[length + 1] = 0;
            write_sink(sink, line);
            at = end + 1;
        }
    }

    spin_unlock(&g_flush_lock);
}

static void* flusher(void*)
{
    for (;;)
    {
        sceKernelUsleep(FLUSH_INTERVAL_US);
        flush_queue(true);
    }

    return nullptr;
}

static bool flusher_running()
{
    if (g_flusher_state == 0 && __sync_bool_compare_and_swap(&g_flusher_state, 0, 1))
    {
        ScePthread thread;

        g_flusher_state = thread_start(&thread, flusher, "CoD-x Logs", FLUSH_STACK, true) ? 2 : 3;
    }

    return g_flusher_state == 2;
}

void log_hold_thread(bool hold)
{
    if (hold)
        __sync_bool_compare_and_swap(&g_flusher_state, 0, 3);
    else
        __sync_bool_compare_and_swap(&g_flusher_state, 3, 0);
}

static void enqueue(const char* line, size_t length)
{
    for (;;)
    {
        spin_lock(&g_queue_lock);

        if (g_queue_used + length <= sizeof(g_queue))
        {
            memcpy(g_queue + g_queue_used, line, length);
            g_queue_used += length;
            spin_unlock(&g_queue_lock);
            return;
        }

        spin_unlock(&g_queue_lock);
        flush_queue(true);
    }
}

static void write_text(int kind, const char* text)
{
    ring_lines(kind, text);

    const bool queued = flusher_running();

    for (size_t left = strlen(text); left;)
    {
        const size_t take = left < LINE_CHUNK ? left : LINE_CHUNK;
        const char* newline = text[take - 1] == '\n' ? "" : "\n";

        char line[LINE_CHUNK + 48];
        const uint64_t now_ms = sceKernelGetProcessTime() / 1000;
        const int length = snprintf(line, sizeof(line), "[CoD-x] [%llu.%03llu] %.*s%s", (unsigned long long)(now_ms / 1000), (unsigned long long)(now_ms % 1000), (int)take, text, newline);

        if (length > 0)
        {
            const size_t size = (size_t)length < sizeof(line) ? (size_t)length : sizeof(line) - 1;

            if (queued)
                enqueue(line, size);
            else
            {
                write_file(line, size);
                write_sink(get_sink(), line);
            }
        }

        text += take;
        left -= take;
    }
}

void log_flush()
{
    flush_queue(true);
}

void log_block(const char* text, size_t size)
{
    if (!text || !size)
        return;

    flush_queue(false);
    write_file(text, size);

    const Sink sink = get_sink();

    if (sink == Sink::None)
        return;

    for (size_t at = 0; at < size;)
    {
        size_t end = at;

        while (end < size && text[end] != '\n' && end - at < LINE_CHUNK)
            ++end;

        char line[LINE_CHUNK + 32];

        if (snprintf(line, sizeof(line), "[CoD-x] %.*s\n", (int)(end - at), text + at) > 0)
            write_sink(sink, line);

        at = end < size && text[end] == '\n' ? end + 1 : end;
    }
}

static volatile bool g_strict = false;

void log_set_strict(bool enabled)
{
    g_strict = enabled;
}

bool log_strict_enabled()
{
    return g_strict;
}

static const char* level_color(int kind)
{
    return kind == LOG_KIND_ERROR ? CONSOLE_ERROR_COLOR : kind == LOG_KIND_WARNING ? CONSOLE_WARNING_COLOR : "";
}

static void write_level(int kind, const char* tag, const char* format, va_list args)
{
    char body[BODY_MAX];
    char text[BODY_MAX + 64];

    vsnprintf(body, sizeof(body), format, args);
    snprintf(text, sizeof(text), "[%s] %s", tag, body);
    write_text(kind, text);

    if (kind == LOG_KIND_PRINT || (kind != LOG_KIND_ERROR && !console_replying()))
        return;

    snprintf(text, sizeof(text), "%s%s", level_color(kind), body);
    overlay_add_line_channel(text, kind == LOG_KIND_ERROR ? OVERLAY_CHANNEL_ERROR : OVERLAY_CHANNEL_DONTFILTER);
}

void log_error(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    write_level(LOG_KIND_ERROR, tag, format, args);
    va_end(args);
}

void log_warning(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    write_level(LOG_KIND_WARNING, tag, format, args);
    va_end(args);
}

void log_info(const char* tag, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    write_level(LOG_KIND_INFO, tag, format, args);
    va_end(args);
}

void log_strict(const char* tag, const char* format, ...)
{
    if (!g_strict)
        return;

    va_list args;
    va_start(args, format);
    write_level(LOG_KIND_PRINT, tag, format, args);
    va_end(args);
}

void log_command(const char* command)
{
    char text[BODY_MAX];

    snprintf(text, sizeof(text), "[console] %s", command);
    write_text(LOG_KIND_PRINT, text);
    snprintf(text, sizeof(text), "]%s", command);
    overlay_add_line(text);
}

void log_console(const char* text)
{
    overlay_add_line(text);
}

static constexpr size_t ENGINE_TEXT_MAX = 1024;
static constexpr size_t ENGINE_FORMAT_SPAN = 160;
static constexpr int ENGINE_LINES_MAX = 1500;
static constexpr int ENGINE_SEEN_MAX = 1500;
static constexpr int ENGINE_FORMAT_REPEATS = 48;
static constexpr int ENGINE_FORMAT_SLOTS = 256;

static const char* const ENGINE_WORDS[] = {
    "error", "couldn't", "could not", "can't", "cannot", "unknown", "missing", "not found", "failed", "invalid", "unable", "assert", "mismatch", "overflow", "exceed", "warning", "no model", "not loaded", "not precached",
};

struct engine_log_t
{
    uint32_t      seen[ENGINE_SEEN_MAX];
    int           seen_used;
    uint32_t      format[ENGINE_FORMAT_SLOTS];
    int           format_count[ENGINE_FORMAT_SLOTS];
    int           format_used;
    int           lines;
    volatile bool busy;
};

static engine_log_t g_engine;

static uint32_t engine_hash(const char* text, size_t limit)
{
    return fnv1a(text, strnlen(text, limit)) | 1u;
}

static bool engine_wanted(const char* text)
{
    char lower[ENGINE_TEXT_MAX];
    size_t at = 0;

    for (; text[at] && at < sizeof(lower) - 1; ++at)
        lower[at] = ascii_lower(text[at]);

    lower[at] = 0;

    for (const char* word : ENGINE_WORDS)
        if (strstr(lower, word))
            return true;

    return false;
}

static bool engine_first_time(uint32_t hash)
{
    for (int i = 0; i < g_engine.seen_used; ++i)
        if (g_engine.seen[i] == hash)
            return false;

    if (g_engine.seen_used >= ENGINE_SEEN_MAX)
        return false;

    g_engine.seen[g_engine.seen_used++] = hash;

    return true;
}

static bool engine_format_allowed(const char* format)
{
    const uint32_t hash = engine_hash(format, ENGINE_FORMAT_SPAN);

    for (int i = 0; i < g_engine.format_used; ++i)
        if (g_engine.format[i] == hash)
            return ++g_engine.format_count[i] <= ENGINE_FORMAT_REPEATS;

    if (g_engine.format_used >= ENGINE_FORMAT_SLOTS)
        return false;

    g_engine.format[g_engine.format_used] = hash;
    g_engine.format_count[g_engine.format_used++] = 1;

    return true;
}

static void write_engine(int channel, int level, const char* text)
{
    char line[ENGINE_TEXT_MAX + 32];

    snprintf(line, sizeof(line), "[engine] %d/%d %.400s", channel, level, text);
    write_text(LOG_KIND_PRINT, line);
}

void log_engine_print(const char* format, int level, int channel, void* args)
{
    if (!format || !args || g_engine.busy || g_engine.lines >= ENGINE_LINES_MAX)
        return;

    g_engine.busy = true;

    char text[ENGINE_TEXT_MAX];
    va_list list;

    memcpy(&list, args, sizeof(list));
    vsnprintf(text, sizeof(text), format, list);

    size_t length = strlen(text);

    while (length && (text[length - 1] == '\n' || text[length - 1] == '\r' || text[length - 1] == ' '))
        text[--length] = 0;

    for (size_t i = 0; i < length; ++i)
        if (text[i] == '\n' || text[i] == '\r')
            text[i] = ' ';

    if (length && engine_wanted(text) && engine_first_time(engine_hash(text, sizeof(text))) && engine_format_allowed(format))
    {
        ++g_engine.lines;
        write_engine(channel, level, text);
    }

    g_engine.busy = false;
}
