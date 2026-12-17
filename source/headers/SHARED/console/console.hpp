#pragma once

inline constexpr char CONSOLE_ERROR_PREFIX[] = "^1Error: ";
inline constexpr char CONSOLE_ERROR_COLOR[] = "^1";
inline constexpr char CONSOLE_WARNING_PREFIX[] = "^3";

inline constexpr int CONSOLE_QUEUE_SLOTS = 512;
inline constexpr int CONSOLE_QUEUE_BYTES = 128 * 1024;
inline constexpr int CONSOLE_HANDLERS_MAX = 64;
inline constexpr size_t CONSOLE_NAME_MAX = 32;

using console_handler_t = void (*)(const console_args_t& args);
using console_value_t = bool (*)(char* out, size_t size);
using console_exec_t = void (*)(const char* line);
using console_inspect_t = bool (*)(const char* name, char* out, size_t size);
using console_name_t = void (*)(const char* name, void* user);

inline constexpr int CONSOLE_INSPECT_BATCH = 24;
inline constexpr size_t CONSOLE_INSPECT_NAME = 96;
inline constexpr size_t CONSOLE_INSPECT_VALUE = 200;
inline constexpr size_t CONSOLE_DOMAIN_MAX = 1024;

using console_entry_t = void (*)(const char* name, bool command, void* user);
using console_enumerator_t = void (*)(console_entry_t each, void* user);

struct console_detail_t
{
    char value[CONSOLE_INSPECT_VALUE];
    char latched[CONSOLE_INSPECT_VALUE];
    char reset[CONSOLE_INSPECT_VALUE];
    bool has_latched;
    char domain[CONSOLE_DOMAIN_MAX];
};

using console_describer_t = bool (*)(const char* name, console_detail_t* out);

struct console_inspect_batch_t
{
    int  count;
    char names[CONSOLE_INSPECT_BATCH][CONSOLE_INSPECT_NAME];
    char values[CONSOLE_INSPECT_BATCH][CONSOLE_INSPECT_VALUE];
    bool found[CONSOLE_INSPECT_BATCH];
};

bool console_command(const char* name, console_handler_t handler);
bool console_command_hidden(const char* name, console_handler_t handler);
bool console_command_value(const char* name, console_handler_t handler, console_value_t value, const char* reset);
bool console_command_has_value(const char* name);
void console_set_executor(console_exec_t executor);
void console_set_inspector(console_inspect_t inspector);
bool console_inspect_batch(console_inspect_batch_t* batch);
bool console_describe_wait(const char* name, console_detail_t* out);
bool console_inspect(const char* name, char* out, size_t size);
const char* console_build_line();
void console_service();
void console_set_dictionary(const char* text);
const char* console_dictionary();
void console_names(console_name_t each, void* user);
void console_set_enumerator(console_enumerator_t enumerator);
void console_set_describer(console_describer_t describer);
void console_enumerate(console_entry_t each, void* user);

using console_snapshot_t = void (*)(const char* text, size_t size, void* user);

bool console_snapshot(console_snapshot_t each, void* user);
bool console_describe(const char* name, console_detail_t* out);

bool console_push(const char* line);
bool console_push_quiet(const char* line);
bool console_push_player(const char* line, int player);
int console_pending();
int console_drain(int budget);
bool console_run(const char* line);

void console_reply(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void console_error(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void console_warning(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));

int console_player();
void console_set_player(int player);

void console_reset();
