#include "includes.hpp"
#include "SHARED/core/text.hpp"

static constexpr size_t PATH_BUFFER = 256;

static char g_path[PATH_BUFFER] = {};

bool console_config_use(const char* path)
{
    if (!path || !path[0])
    {
        g_path[0] = 0;
        return true;
    }

    return snprintf(g_path, sizeof(g_path), "%s", path) < (int)sizeof(g_path);
}

bool console_config_path(char* out, size_t size)
{
    if (!out || !size)
        return false;

    if (g_path[0])
        return snprintf(out, size, "%s", g_path) < (int)size;

    return data_path(out, size, CONSOLE_CONFIG_FILE);
}

static bool is_comment(const char* line)
{
    return line[0] == '#' || (line[0] == '/' && line[1] == '/');
}

static bool has_byte_order_mark(const char* text, size_t size)
{
    return size >= 3 && (uint8_t)text[0] == 0xEF && (uint8_t)text[1] == 0xBB && (uint8_t)text[2] == 0xBF;
}

using config_line_t = bool (*)(const char* line, void* user);

static void scan_lines(const char* text, size_t size, config_line_t each, void* user, int* dropped)
{
    size_t at = has_byte_order_mark(text, size) ? 3 : 0;

    while (at < size)
    {
        size_t end = at;

        while (end < size && text[end] != '\n')
            ++end;

        size_t first = at;
        size_t last = end;

        at = end < size ? end + 1 : end;

        while (first < last && is_line_blank(text[first]))
            ++first;

        while (last > first && is_line_blank(text[last - 1]))
            --last;

        const size_t length = last - first;

        if (!length)
            continue;

        char line[CONSOLE_LINE_MAX];

        if (length >= sizeof(line))
        {
            ++*dropped;
            continue;
        }

        memcpy(line, text + first, length);
        line[length] = 0;

        if (strlen(line) != length || is_comment(line))
            continue;

        if (!each(line, user))
            ++*dropped;
    }
}

static bool queue_line(const char* line, void* user)
{
    int* const count = (int*)user;

    if (*count >= CONSOLE_CONFIG_LINES || !console_push_quiet(line))
        return false;

    ++*count;

    return true;
}

static std::string console_config_quoted(const std::string& line);

static void quote_file(const char* path, const uint8_t* data, size_t size)
{
    std::string result;
    size_t at = has_byte_order_mark((const char*)data, size) ? 3 : 0;
    bool changed = at != 0;

    while (at < size)
    {
        size_t end = at;

        while (end < size && data[end] != '\n')
            ++end;

        std::string line((const char*)data + at, end - at);
        const bool carriage = !line.empty() && line.back() == '\r';

        if (carriage)
            line.pop_back();

        const std::string quoted = console_config_quoted(line);

        changed = changed || carriage || quoted != line;
        result += quoted;

        if (end < size)
            result += '\n';

        at = end + 1;
    }

    if (changed && file_write_atomic(path, result.data(), result.size()))
        printf("[config] %s now keeps every value in quotes\n", path);
}

bool console_config_load(const char* path, int* queued)
{
    if (queued)
        *queued = 0;

    if (!path || !path[0] || !file_exists(path))
        return false;

    size_t size = 0;
    uint8_t* data = file_read_all(path, CONSOLE_CONFIG_BYTES, &size);

    if (!data)
    {
        printf("[config] could not read %s\n", path);
        return false;
    }

    int count = 0;
    int dropped = 0;

    scan_lines((const char*)data, size, queue_line, &count, &dropped);
    quote_file(path, data, size);
    codx_free(data);

    if (dropped)
        printf("[config] config queued %d command(s), dropped %d\n", count, dropped);
    else
        printf("[config] config queued %d command(s)\n", count);

    if (queued)
        *queued = count;

    return true;
}

struct config_each_state_t
{
    console_config_each_t each;
    void*                 user;
    console_args_t*       args;
};

static bool tokenize_line(const char* line, void* user)
{
    config_each_state_t* const state = (config_each_state_t*)user;

    if (console_tokenize(line, state->args) && state->args->argc > 0)
        state->each(*state->args, state->user);

    return true;
}

bool console_config_each(const char* path, console_config_each_t each, void* user)
{
    if (!path || !path[0] || !each || !file_exists(path))
        return false;

    size_t size = 0;
    uint8_t* const data = file_read_all(path, CONSOLE_CONFIG_BYTES, &size);

    if (!data)
        return false;

    console_args_t* const args = new console_args_t;
    config_each_state_t state = { each, user, args };
    int dropped = 0;

    scan_lines((const char*)data, size, tokenize_line, &state, &dropped);
    quote_file(path, data, size);

    delete args;
    codx_free(data);

    return true;
}

bool console_config_run(int* queued)
{
    char path[PATH_BUFFER];

    if (queued)
        *queued = 0;

    return console_config_path(path, sizeof(path)) && console_config_load(path, queued);
}

static bool line_has_key(const std::string& line, const char* key)
{
    size_t at = 0;

    while (at < line.size() && is_line_blank(line[at]))
        ++at;

    if (at >= line.size() || is_comment(line.c_str() + at))
        return false;

    const size_t length = strlen(key);

    return line.size() - at >= length && !strncasecmp(line.c_str() + at, key, length) && (at + length == line.size() || is_line_blank(line[at + length]));
}

static const char* const NAMED_VERBS[] = { "set", "seta", "sets", "setu", "bind", "bind2", "modvar" };

static size_t skip_blanks(const std::string& line, size_t at)
{
    while (at < line.size() && is_line_blank(line[at]))
        ++at;

    return at;
}

static size_t skip_word(const std::string& line, size_t at)
{
    while (at < line.size() && !is_line_blank(line[at]))
        ++at;

    return at;
}

static std::string console_config_quoted(const std::string& line)
{
    const size_t start = skip_blanks(line, 0);

    if (start >= line.size() || is_comment(line.c_str() + start))
        return line;

    const size_t verb_end = skip_word(line, start);
    size_t head_end = verb_end;
    const std::string verb = line.substr(start, verb_end - start);

    for (const char* const named : NAMED_VERBS)
        if (!strcasecmp(verb.c_str(), named))
        {
            const size_t name_start = skip_blanks(line, verb_end);

            if (name_start >= line.size())
                return line;

            head_end = skip_word(line, name_start);
            break;
        }

    const size_t value_start = skip_blanks(line, head_end);

    if (value_start >= line.size() || line[value_start] == '"' || line.find('"', value_start) != std::string::npos)
        return line;

    size_t value_end = line.size();

    while (value_end > value_start && is_line_blank(line[value_end - 1]))
        --value_end;

    return line.substr(0, head_end) + " \"" + line.substr(value_start, value_end - value_start) + "\"";
}

bool console_config_set(const char* key, const char* line)
{
    char path[PATH_BUFFER];

    return console_config_path(path, sizeof(path)) && console_config_set_in(path, key, line);
}

bool console_config_set_in(const char* path, const char* key, const char* line)
{
    return console_config_set_many_in(path, &key, &line, 1);
}

bool console_config_set_many_in(const char* path, const char* const* keys, const char* const* lines, int count)
{
    if (!path || !path[0] || !keys || !lines || count <= 0)
        return false;

    for (int i = 0; i < count; ++i)
        if (!keys[i] || !keys[i][0] || !lines[i])
            return false;

    std::string text;

    if (file_exists(path))
    {
        size_t size = 0;
        uint8_t* const data = file_read_all(path, CONSOLE_CONFIG_BYTES, &size);

        if (!data)
            return false;

        text.assign((const char*)data, size);
        codx_free(data);
    }

    std::string result;
    std::string written((size_t)count, '\0');

    for (size_t at = 0; at < text.size();)
    {
        size_t end = text.find('\n', at);

        if (end == std::string::npos)
            end = text.size();

        std::string current = text.substr(at, end - at);

        at = end + 1;

        if (!current.empty() && current.back() == '\r')
            current.pop_back();

        int key = -1;

        for (int i = 0; i < count && key < 0; ++i)
            if (line_has_key(current, keys[i]))
                key = i;

        if (key < 0)
        {
            result += console_config_quoted(current);
            result += '\n';
            continue;
        }

        if (!written[(size_t)key])
        {
            result += console_config_quoted(lines[key]);
            result += '\n';
            written[(size_t)key] = 1;
        }
    }

    for (int i = 0; i < count; ++i)
    {
        if (written[(size_t)i])
            continue;

        result += console_config_quoted(lines[i]);
        result += '\n';
    }

    return file_write_atomic(path, result.data(), result.size());
}
