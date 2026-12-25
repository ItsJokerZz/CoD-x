#pragma once

inline constexpr size_t CONSOLE_LINE_MAX = 4096;

struct console_args_t
{
    int          argc = 0;
    const char** argv = nullptr;
    size_t       room = 0;

    console_args_t() = default;
    ~console_args_t();
    console_args_t(const console_args_t&) = delete;
    console_args_t& operator=(const console_args_t&) = delete;
};

bool console_tokenize(const char* line, console_args_t* out);
int console_set_target(const console_args_t& args);
const char* console_arg(const console_args_t& args, int index);
bool console_join(const console_args_t& args, int first, char* out, size_t size);
bool console_compound(const char* line);
void console_split(const char* line, void (*each)(const char* command, void* user), void* user);
bool console_quote(const char* value, char* out, size_t size);
