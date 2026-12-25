#include "includes.hpp"
#include "SHARED/core/text.hpp"

console_args_t::~console_args_t()
{
    pool_free(argv);
}

static size_t most_args(size_t length)
{
    return length / 2 + 1;
}

static bool make_room(console_args_t* args, size_t length)
{
    if (args->argv && length <= args->room)
        return true;

    const size_t count = most_args(length);
    const char** const block = (const char**)pool_alloc(count * sizeof(char*) + length + count);

    if (!block)
        return false;

    pool_free(args->argv);
    args->argv = block;
    args->room = length;

    return true;
}

bool console_tokenize(const char* line, console_args_t* out)
{
    if (!line || !out)
        return false;

    out->argc = 0;

    if (!make_room(out, strlen(line)))
        return false;

    char* const storage = (char*)(out->argv + most_args(out->room));
    size_t used = 0;

    for (const char* p = line;;)
    {
        while (is_whitespace(*p))
            ++p;

        if (!*p || (p[0] == '/' && p[1] == '/'))
            return true;

        out->argv[out->argc++] = storage + used;

        if (*p == '"')
        {
            for (++p; *p && *p != '"'; ++p)
                storage[used++] = *p;

            if (*p == '"')
                ++p;
        }
        else
        {
            for (; *p && !is_whitespace(*p); ++p)
                storage[used++] = *p;
        }

        storage[used++] = 0;
    }
}

int console_set_target(const console_args_t& args)
{
    if (args.argc < 2)
        return 0;

    const char* const word = args.argv[0];

    return !strcasecmp(word, "set") || !strcasecmp(word, "seta") || !strcasecmp(word, "setu") || !strcasecmp(word, "sets") ? 1 : 0;
}

const char* console_arg(const console_args_t& args, int index)
{
    return index >= 0 && index < args.argc ? args.argv[index] : "";
}

bool console_join(const console_args_t& args, int first, char* out, size_t size)
{
    if (!out || !size)
        return false;

    out[0] = 0;

    size_t used = 0;

    for (int i = first < 0 ? 0 : first; i < args.argc; ++i)
    {
        const size_t length = strlen(args.argv[i]);
        const size_t separator = used ? 1 : 0;

        if (used + separator + length >= size)
        {
            out[0] = 0;
            return false;
        }

        if (separator)
            out[used++] = ' ';

        memcpy(out + used, args.argv[i], length);
        used += length;
        out[used] = 0;
    }

    return true;
}

bool console_compound(const char* line)
{
    bool quoted = false;

    for (; line && *line; ++line)
    {
        if (*line == '"')
            quoted = !quoted;
        else if (!quoted && (*line == ';' || *line == '\n'))
            return true;
    }

    return false;
}

void console_split(const char* line, void (*each)(const char* command, void* user), void* user)
{
    std::string command;
    bool quoted = false;

    for (const char* p = line; p; ++p)
    {
        const char c = *p;

        if (c && (quoted || (c != ';' && c != '\n')))
        {
            if (!quoted && command.empty() && (c == '>' || c == ' ' || c == '\t'))
                continue;

            if (c == '"')
                quoted = !quoted;

            command += c;
            continue;
        }

        if (!command.empty())
            each(command.c_str(), user);

        command.clear();

        if (!c)
            break;
    }
}

bool console_quote(const char* value, char* out, size_t size)
{
    if (!value || !out || !size)
        return false;

    out[0] = 0;

    if (strpbrk(value, "\"\r\n"))
        return false;

    const size_t length = strlen(value);

    if (length + 3 > size)
        return false;

    out[0] = '"';
    memcpy(out + 1, value, length);
    out[length + 1] = '"';
    out[length + 2] = 0;

    return true;
}
