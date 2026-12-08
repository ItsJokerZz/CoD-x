#include "includes.hpp"
#include "SHARED/core/text.hpp"

bool console_tokenize(const char* line, console_args_t* out)
{
    if (!line || !out)
        return false;

    out->argc = 0;

    if (strlen(line) >= CONSOLE_LINE_MAX)
        return false;

    size_t used = 0;

    for (const char* p = line;;)
    {
        while (is_whitespace(*p))
            ++p;

        if (!*p || (p[0] == '/' && p[1] == '/'))
            return true;

        if (out->argc >= CONSOLE_ARGS_MAX)
            return false;

        out->argv[out->argc++] = out->storage + used;

        if (*p == '"')
        {
            for (++p; *p && *p != '"'; ++p)
                out->storage[used++] = *p;

            if (*p == '"')
                ++p;
        }
        else
        {
            for (; *p && !is_whitespace(*p); ++p)
                out->storage[used++] = *p;
        }

        out->storage[used++] = 0;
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
    char command[CONSOLE_LINE_MAX];
    size_t length = 0;
    bool quoted = false;

    for (const char* p = line; p; ++p)
    {
        const char c = *p;

        if (c && (quoted || (c != ';' && c != '\n')))
        {
            if (!quoted && !length && (c == '>' || c == ' ' || c == '\t'))
                continue;

            if (c == '"')
                quoted = !quoted;

            if (length < sizeof(command) - 1)
                command[length++] = c;

            continue;
        }

        command[length] = 0;

        if (length)
            each(command, user);

        length = 0;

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
