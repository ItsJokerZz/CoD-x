#pragma once

inline constexpr size_t CRASH_THREAD_NAME = 40;
inline constexpr size_t CRASH_PROCESS_NAME = 64;
inline constexpr size_t CRASH_REPORT_MAX = 48 * 1024;
inline constexpr size_t CRASH_FIRST_LOOK_MAX = 1800;
inline constexpr int CRASH_RANGES_MAX = 8;

struct crash_snapshot_t
{
    int      signal;
    int      thread_id;
    int      process_id;
    char     thread_name[CRASH_THREAD_NAME];
    char     process_name[CRASH_PROCESS_NAME];
    uint32_t trap;
    uint64_t error;
    uint64_t fault;
    uint64_t rip;
    uint64_t rsp;
    uint64_t rbp;
    uint64_t flags;
    uint64_t branch_from;
    uint64_t branch_to;
    uint64_t aux1;
    uint64_t aux2;
    uint64_t fsbase;
    uint64_t gsbase;
    uint64_t rax, rbx, rcx, rdx, rsi, rdi;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
    bool     on_alternate_stack;
};

struct crash_game_t
{
    uint64_t    base;
    uint64_t    text_end;
    const char* sandbox_word;
    const char* process_name;
};

struct crash_writer_t
{
    char*  out;
    size_t capacity;
    size_t used;
};

using crash_notes_t = void (*)(crash_writer_t* writer, const crash_snapshot_t& snapshot);
using crash_symbol_t = bool (*)(uint64_t address, const char** name, uint64_t* offset);

void crash_line(crash_writer_t* writer, const char* format, ...) __attribute__((format(printf, 2, 3)));

const char* crash_signal_name(int signal);
const char* crash_trap_name(uint32_t trap);
void crash_set_symbols(crash_symbol_t lookup);
void crash_add_range(const char* name, uint64_t base, uint64_t size);
bool crash_where(char* out, size_t size, uint64_t address, const crash_game_t& game, const module_table_t& modules);
void crash_backtrace(crash_writer_t* writer, uint64_t frame, const crash_game_t& game, const module_table_t& modules);
void crash_modules(crash_writer_t* writer, const crash_game_t& game, const module_table_t& modules);

size_t crash_first_look(char* out, size_t size, const crash_snapshot_t& snapshot, const crash_game_t& game);
size_t crash_report(char* out, size_t capacity, const crash_snapshot_t& snapshot, const crash_game_t& game, const module_table_t& modules, bool process_stops, crash_notes_t notes);
