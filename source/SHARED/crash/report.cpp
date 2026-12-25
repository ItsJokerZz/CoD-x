#include "includes.hpp"

static constexpr int SIGNAL_ILL = 4;
static constexpr int SIGNAL_TRAP = 5;
static constexpr int SIGNAL_ABORT = 6;
static constexpr int SIGNAL_FPE = 8;
static constexpr int SIGNAL_BUS = 10;
static constexpr int SIGNAL_SEGV = 11;
static constexpr int SIGNAL_SYS = 12;
static constexpr uint32_t TRAP_PAGE_FAULT = 12;
static constexpr int BACKTRACE_FRAMES = 48;
static constexpr size_t STACK_SCAN_WORDS = 256;
static constexpr size_t FIRST_LOOK_STACK_WORDS = 40;
static constexpr size_t FIRST_LOOK_STACK_ROW = 4;
static constexpr size_t CODE_BYTES = 16;
static constexpr size_t CODE_BYTES_BEFORE = 32;
static constexpr uint64_t PS5_MODULE_START = 0x800000000ull;
static constexpr char GAME_MODULE_FOLDER[] = "/app0/sce_module/";

static crash_symbol_t g_symbols = nullptr;

void crash_set_symbols(crash_symbol_t lookup)
{
    g_symbols = lookup;
}

static bool in_game(uint64_t address, const crash_game_t& game)
{
    return game.base && address >= game.base && address < game.text_end;
}

static size_t readable_words(uint64_t address, size_t limit)
{
    if (!address || (address & 7))
        return 0;

    const uintptr_t end = readable_end((uintptr_t)address);

    if (end <= address)
        return 0;

    const size_t words = (size_t)((end - address) / 8);

    return words < limit ? words : limit;
}

static void module_path(const module_range_t& range, const crash_game_t& game, char* out, size_t size)
{
    if (range.text_start >= PS5_MODULE_START)
    {
        if (game.sandbox_word && game.sandbox_word[0])
            snprintf(out, size, "/%s/common/lib/%s", game.sandbox_word, range.name);
        else
            snprintf(out, size, "/system/common/lib/%s", range.name);

        return;
    }

    if (in_game(range.text_start, game))
    {
        snprintf(out, size, "/app0/%s", range.name);
        return;
    }

    char shipped[160];

    snprintf(shipped, sizeof(shipped), "%s%s", GAME_MODULE_FOLDER, range.name);
    snprintf(out, size, "%s", file_exists(shipped) ? shipped : range.name);
}

void crash_line(crash_writer_t* writer, const char* format, ...)
{
    if (!writer->capacity || writer->used + 2 >= writer->capacity)
        return;

    char* at = writer->out + writer->used;
    const size_t room = writer->capacity - writer->used - 1;

    va_list args;
    va_start(args, format);
    const int length = vsnprintf(at, room, format, args);
    va_end(args);

    if (length < 0)
        return;

    writer->used += (size_t)length < room ? (size_t)length : room - 1;
    writer->out[writer->used++] = '\n';
    writer->out[writer->used] = 0;
}

const char* crash_signal_name(int signal)
{
    switch (signal)
    {
    case SIGNAL_ILL:
        return "SIGILL";
    case SIGNAL_TRAP:
        return "SIGTRAP";
    case SIGNAL_ABORT:
        return "SIGABRT";
    case SIGNAL_FPE:
        return "SIGFPE";
    case SIGNAL_BUS:
        return "SIGBUS";
    case SIGNAL_SEGV:
        return "SIGSEGV";
    case SIGNAL_SYS:
        return "SIGSYS";
    default:
        return "unknown";
    }
}

const char* crash_trap_name(uint32_t trap)
{
    switch (trap)
    {
    case 1:
        return "privileged instruction fault";
    case 3:
        return "breakpoint instruction fault";
    case 6:
        return "arithmetic trap";
    case 9:
        return "general protection fault";
    case 10:
        return "trace trap";
    case 12:
        return "page fault";
    case 14:
        return "alignment fault";
    case 18:
        return "integer divide fault";
    case 19:
        return "non-maskable interrupt trap";
    case 20:
        return "overflow trap";
    case 21:
        return "FPU bounds check fault";
    case 22:
        return "FPU device not available";
    case 23:
        return "double fault";
    case 24:
        return "FPU operand fetch fault";
    case 25:
        return "invalid TSS fault";
    case 26:
        return "segment not present fault";
    case 27:
        return "stack fault";
    case 28:
        return "machine check trap";
    case 29:
        return "SIMD floating-point exception";
    default:
        return nullptr;
    }
}

struct crash_range_t
{
    char     name[MODULE_NAME_MAX];
    uint64_t start;
    uint64_t end;
};

static crash_range_t g_ranges[CRASH_RANGES_MAX];
static int g_range_count = 0;

void crash_add_range(const char* name, uint64_t base, uint64_t size)
{
    if (!name || !base || !size)
        return;

    for (int i = 0; i < g_range_count; ++i)
        if (g_ranges[i].start == base)
        {
            g_ranges[i].end = base + size;
            return;
        }

    if (g_range_count >= CRASH_RANGES_MAX)
        return;

    crash_range_t& range = g_ranges[g_range_count];

    memset(&range, 0, sizeof(range));
    snprintf(range.name, sizeof(range.name), "%s", name);
    range.start = base;
    range.end = base + size;
    __sync_synchronize();
    ++g_range_count;
}

static const crash_range_t* find_range(uint64_t address)
{
    for (int i = 0; i < g_range_count; ++i)
        if (address >= g_ranges[i].start && address < g_ranges[i].end)
            return &g_ranges[i];

    return nullptr;
}

bool crash_where(char* out, size_t size, uint64_t address, const crash_game_t& game, const module_table_t& modules)
{
    int used = -1;

    if (const module_range_t* range = module_find(modules, address))
        used = snprintf(out, size, "%s+%llx", range->name, (unsigned long long)(address - range->text_start));
    else if (in_game(address, game))
        used = snprintf(out, size, "%s+%llx", game.process_name && game.process_name[0] ? game.process_name : "main", (unsigned long long)(address - game.base));
    else if (const crash_range_t* named = find_range(address))
        used = snprintf(out, size, "%s+%llx", named->name, (unsigned long long)(address - named->start));

    if (used < 0)
    {
        out[0] = 0;
        return false;
    }

    const char* symbol = nullptr;
    uint64_t offset = 0;

    if (g_symbols && (size_t)used < size && g_symbols(address, &symbol, &offset) && symbol)
        snprintf(out + used, size - (size_t)used, " (%s+%llx)", symbol, (unsigned long long)offset);

    return true;
}

void crash_backtrace(crash_writer_t* w, uint64_t frame, const crash_game_t& game, const module_table_t& modules)
{
    char where[128];

    for (int i = 0; i < BACKTRACE_FRAMES && frame && !(frame & 7) && readable((uintptr_t)frame, 16); ++i)
    {
        const uint64_t back = ((const uint64_t*)frame)[1];
        const uint64_t next = ((const uint64_t*)frame)[0];

        if (!back)
            break;

        crash_where(where, sizeof(where), back, game, modules);
        crash_line(w, "# %016llx  %s", (unsigned long long)back, where[0] ? where : "outside every loaded module");

        if (next <= frame)
            break;

        frame = next;
    }
}

void crash_modules(crash_writer_t* w, const crash_game_t& game, const module_table_t& modules)
{
    crash_line(w, "# dynamic libraries:");

    for (int i = 0; i < modules.count; ++i)
    {
        const module_range_t& range = modules.modules[i];
        char path[128];
        char print[2 * MODULE_FINGERPRINT_BYTES + 1];

        module_path(range, game, path, sizeof(path));

        for (size_t b = 0; b < MODULE_FINGERPRINT_BYTES; ++b)
            snprintf(print + 2 * b, 3, "%02x", range.fingerprint[b]);

        crash_line(w, "# %s", path);

        if (range.execute_only)
            crash_line(w, "#  xotext: %016llx:%016llx nsegs: %u", (unsigned long long)range.text_start, (unsigned long long)range.text_end, range.segments);
        else
            crash_line(w, "#    text: %016llx:%016llx nsegs: %u", (unsigned long long)range.text_start, (unsigned long long)range.text_end, range.segments);

        crash_line(w, "#  fingerprint: %s", print);
    }
}

static void append(char* out, size_t size, size_t* used, const char* format, ...) __attribute__((format(printf, 4, 5)));

static void append(char* out, size_t size, size_t* used, const char* format, ...)
{
    if (*used + 1 >= size)
        return;

    const size_t room = size - *used;

    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out + *used, room, format, args);
    va_end(args);

    if (length > 0)
        *used += (size_t)length < room ? (size_t)length : room - 1;
}

size_t crash_first_look(char* out, size_t size, const crash_snapshot_t& s, const crash_game_t& game)
{
    if (!size)
        return 0;

    size_t used = 0;
    const char* name = game.process_name && game.process_name[0] ? game.process_name : "main";

    out[0] = 0;

    append(out, size, &used, "[Crash] signal %d (%s) on thread %d", s.signal, crash_signal_name(s.signal), s.thread_id);

    if (in_game(s.rip, game))
        append(out, size, &used, ", crashed at %s+%llx", name, (unsigned long long)(s.rip - game.base));
    else
        append(out, size, &used, ", crashed at %llx", (unsigned long long)s.rip);

    if (s.trap == TRAP_PAGE_FAULT)
        append(out, size, &used, "\n[Crash] %s at %llx (%s)", (s.error & 16) ? "instruction fetch" : (s.error & 2) ? "write" : "read", (unsigned long long)s.fault,
            (s.error & 1) ? "protection violation" : "page not present");
    else if (const char* trap = crash_trap_name(s.trap))
        append(out, size, &used, "\n[Crash] %s", trap);
    else
        append(out, size, &used, "\n[Crash] trap %u", s.trap);

    if (s.on_alternate_stack)
        append(out, size, &used, ", caught on CoD-x's emergency stack");

    append(out, size, &used, "\n[Crash] trap %u, error %llx, %s base %llx", s.trap, (unsigned long long)s.error, name, (unsigned long long)game.base);
    append(out, size, &used, "\n[Crash] rip %016llx  rsp %016llx  rbp %016llx", (unsigned long long)s.rip, (unsigned long long)s.rsp, (unsigned long long)s.rbp);
    append(out, size, &used, "\n[Crash] rax %016llx  rbx %016llx  rcx %016llx  rdx %016llx", (unsigned long long)s.rax, (unsigned long long)s.rbx, (unsigned long long)s.rcx, (unsigned long long)s.rdx);
    append(out, size, &used, "\n[Crash] rsi %016llx  rdi %016llx  r8  %016llx  r9  %016llx", (unsigned long long)s.rsi, (unsigned long long)s.rdi, (unsigned long long)s.r8, (unsigned long long)s.r9);
    append(out, size, &used, "\n[Crash] r10 %016llx  r11 %016llx  r12 %016llx  r13 %016llx", (unsigned long long)s.r10, (unsigned long long)s.r11, (unsigned long long)s.r12, (unsigned long long)s.r13);
    append(out, size, &used, "\n[Crash] r14 %016llx  r15 %016llx", (unsigned long long)s.r14, (unsigned long long)s.r15);
    append(out, size, &used, "\n[Crash] code at rip:    ");

    if (readable((uintptr_t)s.rip, CODE_BYTES))
    {
        for (size_t i = 0; i < CODE_BYTES; ++i)
            append(out, size, &used, " %02x", ((const uint8_t*)s.rip)[i]);
    }
    else
    {
        append(out, size, &used, " unreadable");
    }

    append(out, size, &used, "\n[Crash] code before rip:");

    if (s.rip > CODE_BYTES_BEFORE && readable((uintptr_t)(s.rip - CODE_BYTES_BEFORE), CODE_BYTES_BEFORE))
    {
        for (size_t i = 0; i < CODE_BYTES_BEFORE; ++i)
            append(out, size, &used, " %02x", ((const uint8_t*)(s.rip - CODE_BYTES_BEFORE))[i]);
    }
    else
    {
        append(out, size, &used, " unreadable");
    }

    const size_t words = readable_words(s.rsp, FIRST_LOOK_STACK_WORDS);

    for (size_t i = 0; i < words; ++i)
    {
        if (i % FIRST_LOOK_STACK_ROW == 0)
            append(out, size, &used, "\n[Crash] stack rsp+%04llx:", (unsigned long long)(i * sizeof(uint64_t)));

        append(out, size, &used, " %016llx", (unsigned long long)((const uint64_t*)s.rsp)[i]);
    }

    return used;
}

size_t crash_report(char* out, size_t capacity, const crash_snapshot_t& s, const crash_game_t& game, const module_table_t& modules, bool process_stops, crash_notes_t notes)
{
    crash_writer_t writer = { out, capacity, 0 };
    crash_writer_t* w = &writer;
    char where[128];

    if (capacity)
        out[0] = 0;

    crash_line(w, "#");
    crash_line(w, "# A user thread receives a fatal signal");
    crash_line(w, "#");
    crash_line(w, "# signal: %d (%s)", s.signal, crash_signal_name(s.signal));
    crash_line(w, "# thread ID: %d", s.thread_id);
    crash_line(w, "# thread name: %s", s.thread_name);
    crash_line(w, "# proc ID: %d", s.process_id);
    crash_line(w, "# proc name: %s", s.process_name);

    if (s.trap == TRAP_PAGE_FAULT)
    {
        crash_line(w, "# reason: page fault (%s %s, %s)", (s.error & 4) ? "user" : "supervisor", (s.error & 16) ? "instruction fetch" : (s.error & 2) ? "write data" : "read data",
            (s.error & 1) ? "protection violation" : "page not present");
        crash_line(w, "# fault address: %016llx", (unsigned long long)s.fault);
    }
    else if (const char* name = crash_trap_name(s.trap))
    {
        crash_line(w, "# reason: %s", name);
    }
    else
    {
        crash_line(w, "# reason: trap %u", s.trap);
    }

    crash_where(where, sizeof(where), s.rip, game, modules);
    crash_line(w, "# crashed at: %s", where[0] ? where : "outside every loaded module");

    if (notes)
        notes(w, s);

    crash_line(w, "#");
    crash_line(w, "# registers:");
    crash_line(w, "# rax: %016llx  rbx: %016llx", (unsigned long long)s.rax, (unsigned long long)s.rbx);
    crash_line(w, "# rcx: %016llx  rdx: %016llx", (unsigned long long)s.rcx, (unsigned long long)s.rdx);
    crash_line(w, "# rsi: %016llx  rdi: %016llx", (unsigned long long)s.rsi, (unsigned long long)s.rdi);
    crash_line(w, "# rbp: %016llx  rsp: %016llx", (unsigned long long)s.rbp, (unsigned long long)s.rsp);
    crash_line(w, "# r8 : %016llx  r9 : %016llx", (unsigned long long)s.r8, (unsigned long long)s.r9);
    crash_line(w, "# r10: %016llx  r11: %016llx", (unsigned long long)s.r10, (unsigned long long)s.r11);
    crash_line(w, "# r12: %016llx  r13: %016llx", (unsigned long long)s.r12, (unsigned long long)s.r13);
    crash_line(w, "# r14: %016llx  r15: %016llx", (unsigned long long)s.r14, (unsigned long long)s.r15);
    crash_line(w, "# rip: %016llx  eflags: %08llx", (unsigned long long)s.rip, (unsigned long long)s.flags);
    crash_line(w, "# lbf: %016llx  lbt: %016llx", (unsigned long long)s.branch_from, (unsigned long long)s.branch_to);
    crash_line(w, "# aux1: %016llx  aux2: %016llx", (unsigned long long)s.aux1, (unsigned long long)s.aux2);
    crash_line(w, "# fsbase: %016llx  gsbase: %016llx", (unsigned long long)s.fsbase, (unsigned long long)s.gsbase);

    if (s.branch_from && s.branch_from != ~0ull)
    {
        crash_where(where, sizeof(where), s.branch_from, game, modules);
        crash_line(w, "# last branch from: %s", where[0] ? where : "outside every loaded module");
    }

    if (s.branch_to && s.branch_to != ~0ull)
    {
        crash_where(where, sizeof(where), s.branch_to, game, modules);
        crash_line(w, "# last branch to: %s", where[0] ? where : "outside every loaded module");
    }

    if (!s.rsp)
        crash_line(w, "# the thread had no stack left (rsp 0), so it was caught on CoD-x's emergency stack; the registers were cleared before the fault");

    crash_line(w, "#");
    crash_line(w, "# backtrace:");
    crash_backtrace(w, s.rbp, game, modules);
    crash_line(w, "#");
    crash_modules(w, game, modules);

    crash_line(w, "#");
    crash_line(w, "# code addresses on the stack:");

    const size_t words = readable_words(s.rsp, STACK_SCAN_WORDS);

    for (size_t i = 0; i < words; ++i)
    {
        const uint64_t value = ((const uint64_t*)s.rsp)[i];

        if (crash_where(where, sizeof(where), value, game, modules))
            crash_line(w, "# rsp+%04zx: %016llx  %s", 8 * i, (unsigned long long)value, where);
    }

    if (process_stops)
        crash_line(w, "# if this happens again at the same place the game stops here; if the game keeps going, the system dealt with it");

    crash_line(w, "#");

    return writer.used;
}
