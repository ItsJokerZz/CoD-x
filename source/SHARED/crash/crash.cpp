#include "includes.hpp"
#include <assert.h>
#include <setjmp.h>
#include <exception>

static constexpr int SIGNAL_LIST[] = { SIGILL, SIGABRT, SIGFPE, SIGBUS, SIGSEGV };
static constexpr const char* ALT_STACK_NAMES[] = { "sigaltstack", "_sigaltstack", "__sys_sigaltstack" };
static constexpr size_t JUMP_SAVED_RIP = 0;
static constexpr size_t JUMP_SAVED_RSP = 2;
static constexpr size_t JUMP_CHECKED_BYTES = 3 * sizeof(uint64_t);
static constexpr size_t MCONTEXT_OFFSET = 0x40;
static constexpr int KEEPER_STEPS = 10;
static constexpr unsigned KEEPER_STEP_US = 200 * 1000;
static constexpr size_t ALT_STACK_SIZE = 0x10000;
static constexpr int ALT_STACK_SLOTS = 64;
static constexpr size_t ALT_POOL_SIZE = ALT_STACK_SIZE * ALT_STACK_SLOTS;
static constexpr int ALT_SLOT_BITS = 32;
static constexpr int ACTION_FLAGS = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;
static constexpr size_t CALL_REPORT_MAX = 16 * 1024;
static constexpr int SYMBOLS_MAX = 16;
static constexpr uint64_t SYMBOL_REACH = 0x400;
static constexpr size_t TEXT_PEEK = 300;
static constexpr int CALL_LOCK_TRIES = 100;
static constexpr unsigned CALL_LOCK_WAIT_US = 10 * 1000;
static constexpr char LIBC_MODULE[] = "libc.prx";
static constexpr size_t PROCESS_NAME_BUFFER = 256;
static constexpr size_t QUIET_LINE = 192;
static constexpr uint64_t STALL_US = 10ull * 1000 * 1000;
static constexpr uint64_t MICROSECONDS = 1000 * 1000;

struct orbis_mcontext_t
{
    uint64_t onstack;
    uint64_t rdi, rsi, rdx, rcx, r8, r9, rax, rbx, rbp, r10, r11, r12, r13, r14, r15;
    uint32_t trapno;
    uint16_t fs, gs;
    uint64_t addr;
    uint32_t flags;
    uint16_t es, ds;
    uint64_t err;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
    uint64_t length, fpformat, ownedfp;
    uint64_t branch_from, branch_to;
    uint64_t aux1, aux2;
    uint64_t fpstate[104];
    uint64_t fsbase, gsbase;
};

static_assert(offsetof(orbis_mcontext_t, rdi) == 0x08 && offsetof(orbis_mcontext_t, rcx) == 0x20 && offsetof(orbis_mcontext_t, rax) == 0x38, "mcontext general registers");
static_assert(offsetof(orbis_mcontext_t, rbp) == 0x48 && offsetof(orbis_mcontext_t, r15) == 0x78 && offsetof(orbis_mcontext_t, trapno) == 0x80, "mcontext frame registers");
static_assert(offsetof(orbis_mcontext_t, addr) == 0x88 && offsetof(orbis_mcontext_t, err) == 0x98 && offsetof(orbis_mcontext_t, rip) == 0xA0, "mcontext fault registers");
static_assert(offsetof(orbis_mcontext_t, rflags) == 0xB0 && offsetof(orbis_mcontext_t, rsp) == 0xB8 && offsetof(orbis_mcontext_t, branch_from) == 0xE0, "mcontext stack registers");
static_assert(offsetof(orbis_mcontext_t, aux1) == 0xF0 && offsetof(orbis_mcontext_t, fpstate) == 0x100 && offsetof(orbis_mcontext_t, fsbase) == 0x440, "mcontext extended registers");
static_assert(SIGILL == 4 && SIGABRT == 6 && SIGFPE == 8 && SIGBUS == 10 && SIGSEGV == 11, "signal numbers used by the report");

using set_action_t = int (*)(int, const struct sigaction*, struct sigaction*);
using alt_stack_t = int (*)(const stack_t*, stack_t*);
using thread_self_t = ScePthread (*)();
using thread_name_t = int (*)(ScePthread, char*);
using thread_id_t = int (*)();
using process_id_t = int (*)();
using sandbox_word_t = const char* (*)();

struct crash_state_t
{
    volatile int     in_handler;
    volatile int     keeper_stop;
    bool             installed;
    bool             keeper_running;
    ScePthread       keeper;
    set_action_t     set_action;
    alt_stack_t      alt_stack;
    thread_self_t    thread_self;
    thread_name_t    thread_name;
    thread_id_t      thread_id;
    process_id_t     process_id;
    sandbox_word_t   sandbox_word;
    crash_notes_t    notes;
    crash_filter_t   filter;
    crash_filter_t   quiet;
    crash_watch_t    watch;
    uint64_t         last_rip;
    int              last_thread;
    volatile int     stacks_live;
    struct sigaction previous[NSIG];
};

struct crash_frames_t
{
    volatile uint64_t count;
    uint64_t          seen;
    uint64_t          since;
    bool              stalled;
};

struct crash_symbol_entry_t
{
    const char* name;
    uint64_t    address;
};

struct crash_start_t
{
    void* (*entry)(void*);
    void* arg;
};

enum call_kind_t
{
    CALL_PLAIN,
    CALL_STRINGS,
    CALL_STATUS,
};

struct libc_fatal_t
{
    const char* name;
    const void* import;
    void*       detour;
    void**      stub;
};

static constexpr int SAMPLE_SIGNALS[] = { SIGUSR2, SIGUSR1, SIGINFO, SIGPROF, SIGWINCH };
static constexpr const char* SAMPLE_SIGNAL_NAMES[] = { "SIGUSR2", "SIGUSR1", "SIGINFO", "SIGPROF", "SIGWINCH" };
static int g_sample_signal = 0;
static const char* g_sample_signal_name = "";
static constexpr uint64_t SAMPLE_FIRST_US = 15ull * 1000 * 1000;
static constexpr uint64_t SAMPLE_EVERY_US = 10ull * 1000 * 1000;
static constexpr int SAMPLE_FRAMES = 12;
static constexpr int SAMPLES_PER_STALL = 8;
static constexpr int SAMPLE_WAIT_STEPS = 50;
static constexpr unsigned SAMPLE_WAIT_US = 2000;
static constexpr size_t SAMPLE_LINE = 1536;
static constexpr const char* THREAD_KILL_NAMES[] = { "pthread_kill", "scePthreadKill", "_pthread_kill" };
static constexpr const char* ID_KILL_NAMES[] = { "thr_kill", "_thr_kill", "__sys_thr_kill" };

using thread_kill_t = int (*)(ScePthread thread, int sig);
using id_kill_t = int (*)(long id, int sig);

extern "C" int pthread_kill(ScePthread thread, int sig);
extern "C" int sigaltstack(const stack_t* stack, stack_t* old);

struct crash_sample_t
{
    volatile int ready;
    uint64_t     rip;
    uint64_t     frames[SAMPLE_FRAMES];
    int          count;
};

static crash_sample_t g_sample;
static ScePthread g_main_thread = nullptr;
static thread_kill_t g_thread_kill = nullptr;
static id_kill_t g_id_kill = nullptr;
static int g_main_id = 0;
static const char* g_kill_name = "";
static uint64_t g_sample_next = 0;
static int g_samples_taken = 0;
static bool g_boot_watch = false;
static int g_boot_samples = 0;
static constexpr int BOOT_SAMPLES = 20;

static crash_state_t g_crash;
static uint8_t* g_alt_pool = nullptr;
static volatile uint32_t g_alt_used[ALT_STACK_SLOTS / ALT_SLOT_BITS];
static crash_frames_t g_frames;
static module_table_t g_modules;
static char g_report[CRASH_REPORT_MAX];
static char g_first_look[CRASH_FIRST_LOOK_MAX];
static char g_call_report[CALL_REPORT_MAX];
static volatile int g_call_lock = 0;
static crash_symbol_entry_t g_symbol_table[SYMBOLS_MAX];
static int g_symbol_count = 0;
static char g_process_name[CRASH_PROCESS_NAME];

static void* abort_s = nullptr;
static void* dinkum_assert_s = nullptr;
static void* longjmp_s = nullptr;
static void* exit_s = nullptr;
static void* quick_exit_s = nullptr;
static void* immediate_exit_s = nullptr;
static void* terminate_s = nullptr;

static void describe(char* out, size_t size, uint64_t address, const crash_game_t& game)
{
    if (!crash_where(out, size, address, game, g_modules))
        snprintf(out, size, "outside every loaded module");
}

static crash_game_t game_range()
{
    const char* word = g_crash.sandbox_word ? g_crash.sandbox_word() : nullptr;

    return { get_base_address(), g_execEnd, word, g_process_name };
}

static void read_process_name()
{
    using get_name_t = int (*)(char* name);

    const get_name_t get_name = (get_name_t)find_kernel_symbol("sceKernelGetProcessName");
    char name[PROCESS_NAME_BUFFER];

    memset(name, 0, sizeof(name));

    if (get_name && get_name(name) == 0 && name[0])
    {
        name[sizeof(name) - 1] = 0;
        str_copy(g_process_name, sizeof(g_process_name), name);
        return;
    }

    const uint64_t base = get_base_address();

    for (int i = 0; i < g_modules.count; ++i)
        if (base && g_modules.modules[i].text_start == base)
            str_copy(g_process_name, sizeof(g_process_name), g_modules.modules[i].name);
}

static bool symbol_near(uint64_t address, const char** name, uint64_t* offset)
{
    const crash_symbol_entry_t* best = nullptr;

    for (int i = 0; i < g_symbol_count; ++i)
    {
        const crash_symbol_entry_t& entry = g_symbol_table[i];

        if (entry.address <= address && address - entry.address < SYMBOL_REACH && (!best || entry.address > best->address))
            best = &entry;
    }

    if (!best)
        return false;

    *name = best->name;
    *offset = address - best->address;

    return true;
}

static void current_thread_name(char* out, size_t size)
{
    out[0] = 0;

    if (g_crash.thread_self && g_crash.thread_name && size >= CRASH_THREAD_NAME)
        g_crash.thread_name(g_crash.thread_self(), out);

    out[size - 1] = 0;
}

static void fill_names(crash_snapshot_t* snapshot, const crash_game_t& game)
{
    current_thread_name(snapshot->thread_name, sizeof(snapshot->thread_name));
    snapshot->process_id = g_crash.process_id ? g_crash.process_id() : 0;
    str_copy(snapshot->process_name, sizeof(snapshot->process_name), game.process_name ? game.process_name : "");
}

static bool on_alternate_stack()
{
    stack_t current;

    if (!g_crash.alt_stack || g_crash.alt_stack(nullptr, &current) != 0)
        return false;

    return (current.ss_flags & SS_ONSTACK) != 0;
}

static void pass_on(int sig, siginfo_t* info, void* context)
{
    const struct sigaction& previous = g_crash.previous[sig];

    if ((uintptr_t)previous.sa_handler <= (uintptr_t)SIG_IGN)
        return;

    if (previous.sa_flags & SA_SIGINFO)
        previous.sa_sigaction(sig, info, context);
    else
        previous.sa_handler(sig);
}

static void handler(int sig, siginfo_t* info, void* context)
{
    if (sig <= 0 || sig >= NSIG || !context)
        return;

    const orbis_mcontext_t& mc = *(const orbis_mcontext_t*)((const char*)context + MCONTEXT_OFFSET);
    const int self = g_crash.thread_id ? g_crash.thread_id() : 0;
    const uint64_t fault = mc.addr ? mc.addr : info ? (uint64_t)(uintptr_t)info->si_addr : 0;

    if (g_crash.watch && g_crash.watch(sig, fault, mc.rip, mc.rsp))
        return;

    if (g_crash.filter && g_crash.filter(sig, fault, mc.rip))
    {
        pass_on(sig, info, context);
        return;
    }

    if ((mc.rip == g_crash.last_rip && self == g_crash.last_thread) || __sync_lock_test_and_set(&g_crash.in_handler, 1))
    {
        g_crash.set_action(sig, &g_crash.previous[sig], nullptr);
        return;
    }

    g_crash.last_rip = mc.rip;
    g_crash.last_thread = self;

    if (g_crash.quiet && g_crash.quiet(sig, fault, mc.rip))
    {
        char line[QUIET_LINE];
        const int length = snprintf(line, sizeof(line), "[crash] %s at %llx before the first frame: the HEN's start-up step seen every boot, not a crash\n", crash_signal_name(sig),
            (unsigned long long)mc.rip);

        if (length > 0)
            log_block(line, (size_t)length < sizeof(line) ? (size_t)length : sizeof(line) - 1);

        __sync_lock_release(&g_crash.in_handler);
        return;
    }

    crash_snapshot_t snapshot;
    memset(&snapshot, 0, sizeof(snapshot));

    snapshot.signal = sig;
    snapshot.thread_id = self;
    snapshot.trap = mc.trapno;
    snapshot.error = mc.err;
    snapshot.fault = fault;
    snapshot.rip = mc.rip;
    snapshot.rsp = mc.rsp;
    snapshot.rbp = mc.rbp;
    snapshot.flags = mc.rflags;
    snapshot.branch_from = mc.branch_from;
    snapshot.branch_to = mc.branch_to;
    snapshot.aux1 = mc.aux1;
    snapshot.aux2 = mc.aux2;
    snapshot.fsbase = mc.fsbase;
    snapshot.gsbase = mc.gsbase;
    snapshot.rax = mc.rax;
    snapshot.rbx = mc.rbx;
    snapshot.rcx = mc.rcx;
    snapshot.rdx = mc.rdx;
    snapshot.rsi = mc.rsi;
    snapshot.rdi = mc.rdi;
    snapshot.r8 = mc.r8;
    snapshot.r9 = mc.r9;
    snapshot.r10 = mc.r10;
    snapshot.r11 = mc.r11;
    snapshot.r12 = mc.r12;
    snapshot.r13 = mc.r13;
    snapshot.r14 = mc.r14;
    snapshot.r15 = mc.r15;
    snapshot.on_alternate_stack = on_alternate_stack();

    const crash_game_t game = game_range();

    size_t first = crash_first_look(g_first_look, sizeof(g_first_look), snapshot, game);

    if (first + 1 < sizeof(g_first_look))
        g_first_look[first++] = '\n';

    log_block(g_first_look, first);

    modules_collect(&g_modules);
    fill_names(&snapshot, game);

    const struct sigaction& previous = g_crash.previous[sig];
    const uintptr_t chained = (uintptr_t)previous.sa_handler;
    const bool stops = chained <= (uintptr_t)SIG_IGN;

    log_block(g_report, crash_report(g_report, sizeof(g_report), snapshot, game, g_modules, stops, g_crash.notes));

    if (!stops)
    {
        if (previous.sa_flags & SA_SIGINFO)
            previous.sa_sigaction(sig, info, context);
        else
            previous.sa_handler(sig);

        char where[128];
        crash_writer_t writer = { g_report, sizeof(g_report), 0 };

        g_report[0] = 0;
        describe(where, sizeof(where), chained, game);
        crash_line(&writer, "# the game carried on: the handler that was there before (%s) dealt with this signal, so it was not a crash", where);
        crash_line(&writer, "#");
        log_block(g_report, writer.used);
    }

    __sync_lock_release(&g_crash.in_handler);
}

static bool alt_pool_create()
{
    void* at = nullptr;

    if (sceKernelMmap(nullptr, ALT_POOL_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0, &at) < 0 || !at || at == MAP_FAILED)
        return false;

    g_alt_pool = (uint8_t*)at;

    return true;
}

static void* alt_slot_take()
{
    for (int i = 0; i < ALT_STACK_SLOTS; ++i)
    {
        volatile uint32_t* const word = &g_alt_used[i / ALT_SLOT_BITS];
        const uint32_t bit = 1u << (i % ALT_SLOT_BITS);

        if (!(*word & bit) && !(__sync_fetch_and_or(word, bit) & bit))
            return g_alt_pool + (size_t)i * ALT_STACK_SIZE;
    }

    return nullptr;
}

static bool alt_slot_owned(const void* stack)
{
    return g_alt_pool && (const uint8_t*)stack >= g_alt_pool && (const uint8_t*)stack < g_alt_pool + ALT_POOL_SIZE;
}

static void alt_slot_give(const void* stack)
{
    const size_t index = (size_t)((const uint8_t*)stack - g_alt_pool) / ALT_STACK_SIZE;

    __sync_fetch_and_and(&g_alt_used[index / ALT_SLOT_BITS], ~(1u << (index % ALT_SLOT_BITS)));
}

bool crash_stack_install_current()
{
    if (!crash_stacks_available())
        return false;

    stack_t current;

    if (g_crash.alt_stack(nullptr, &current) == 0 && current.ss_sp && !(current.ss_flags & SS_DISABLE))
        return true;

    void* const memory = alt_slot_take();

    if (!memory)
        return false;

    stack_t stack;

    memset(&stack, 0, sizeof(stack));
    stack.ss_sp = (char*)memory;
    stack.ss_size = ALT_STACK_SIZE;
    stack.ss_flags = 0;

    if (g_crash.alt_stack(&stack, nullptr) != 0)
    {
        alt_slot_give(memory);
        return false;
    }

    __sync_add_and_fetch(&g_crash.stacks_live, 1);

    return true;
}

void crash_stack_release_current()
{
    stack_t current;

    if (!crash_stacks_available() || g_crash.alt_stack(nullptr, &current) != 0)
        return;

    if (!alt_slot_owned(current.ss_sp) || (current.ss_flags & (SS_DISABLE | SS_ONSTACK)))
        return;

    stack_t off;

    memset(&off, 0, sizeof(off));
    off.ss_flags = SS_DISABLE;

    if (g_crash.alt_stack(&off, nullptr) != 0)
        return;

    alt_slot_give(current.ss_sp);
    __sync_sub_and_fetch(&g_crash.stacks_live, 1);
}

int crash_stack_count()
{
    return g_crash.stacks_live;
}

bool crash_stacks_available()
{
    return g_crash.alt_stack && g_alt_pool;
}

size_t crash_stack_pool_bytes()
{
    return g_alt_pool ? ALT_POOL_SIZE : 0;
}

static void* crash_thread_entry(void* user)
{
    crash_start_t start = *(crash_start_t*)user;

    codx_free(user);
    crash_stack_install_current();

    void* const result = start.entry(start.arg);

    crash_stack_release_current();

    return result;
}

int crash_thread_create(crash_thread_create_t create, ScePthread* thread, const ScePthreadAttr* attr, void* (*entry)(void*), void* arg, const char* name)
{
    if (!create)
        return -1;

    crash_start_t* const start = crash_stacks_available() && entry ? (crash_start_t*)codx_malloc(sizeof(crash_start_t)) : nullptr;

    if (!start)
        return create(thread, attr, entry, arg, name);

    start->entry = entry;
    start->arg = arg;

    const int result = create(thread, attr, crash_thread_entry, start, name);

    if (result != 0)
        codx_free(start);

    return result;
}

static void note_text(crash_writer_t* writer, const char* label, uint64_t address)
{
    char text[TEXT_PEEK];

    if (read_text(text, sizeof(text), (uintptr_t)address))
        crash_line(writer, "# %s: %s", label, text);
}

static bool lock_calls()
{
    for (int i = 0; i < CALL_LOCK_TRIES; ++i)
    {
        if (!__sync_lock_test_and_set(&g_call_lock, 1))
            return true;

        sceKernelUsleep(CALL_LOCK_WAIT_US);
    }

    return false;
}

static void report_call(const char* function, const char* meaning, call_kind_t kind, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uintptr_t caller, uintptr_t frame)
{
    char thread[CRASH_THREAD_NAME];
    char where[128];
    const crash_game_t game = game_range();

    if (!lock_calls())
        return;

    modules_collect(&g_modules);
    current_thread_name(thread, sizeof(thread));

    crash_writer_t writer = { g_call_report, sizeof(g_call_report), 0 };
    crash_writer_t* const w = &writer;

    g_call_report[0] = 0;
    crash_line(w, "#");
    crash_line(w, "# A user thread calls %s", function);
    crash_line(w, "#");
    crash_line(w, "# what it means: %s", meaning);
    crash_line(w, "# thread ID: %d", g_crash.thread_id ? g_crash.thread_id() : 0);
    crash_line(w, "# thread name: %s", thread);

    describe(where, sizeof(where), caller, game);
    crash_line(w, "# called from: %016llx  %s", (unsigned long long)caller, where);

    if (kind == CALL_STATUS)
        crash_line(w, "# status: %d", (int)a1);

    if (kind == CALL_STRINGS)
    {
        note_text(w, "message", a1);
        note_text(w, "function", a2);
    }

    if (g_crash.notes)
    {
        crash_snapshot_t snapshot;

        memset(&snapshot, 0, sizeof(snapshot));
        snapshot.thread_id = g_crash.thread_id ? g_crash.thread_id() : 0;
        snapshot.rip = caller;
        snapshot.rbp = frame;
        g_crash.notes(w, snapshot);
    }

    crash_line(w, "#");
    crash_line(w, "# backtrace:");
    crash_backtrace(w, frame, game, g_modules);
    crash_line(w, "#");

    log_block(g_call_report, writer.used);
    __sync_lock_release(&g_call_lock);
}

#define FATAL_DETOUR(slot, function, meaning, kind)                                                                                         \
    static uint64_t slot##_d(HOOK_ARGS)                                                                                                     \
    {                                                                                                                                       \
        report_call(function, meaning, kind, a1, a2, a3, a4, (uintptr_t)__builtin_return_address(0), (uintptr_t)__builtin_frame_address(0)); \
        return ((hook_passthrough_t)slot##_s)(HOOK_FORWARD);                                                                                \
    }

FATAL_DETOUR(abort, "abort()", "the game asked the system library to stop the process", CALL_PLAIN)
FATAL_DETOUR(dinkum_assert, "_Assert()", "an assertion failed", CALL_STRINGS)
FATAL_DETOUR(exit, "exit()", "the game is closing itself", CALL_STATUS)
FATAL_DETOUR(quick_exit, "quick_exit()", "the game is closing itself", CALL_STATUS)
FATAL_DETOUR(immediate_exit, "_Exit()", "the game is closing itself without cleanup", CALL_STATUS)
FATAL_DETOUR(terminate, "std::terminate()", "a C++ error had no handler", CALL_PLAIN)

static void list_add(char* list, size_t size, size_t* used, const char* format, ...) __attribute__((format(printf, 4, 5)));

static void list_add(char* list, size_t size, size_t* used, const char* format, ...)
{
    if (*used + 3 >= size)
        return;

    if (*used)
    {
        list[(*used)++] = ',';
        list[(*used)++] = ' ';
    }

    va_list args;
    va_start(args, format);
    const int wrote = vsnprintf(list + *used, size - *used, format, args);
    va_end(args);

    if (wrote > 0)
        *used += (size_t)wrote < size - *used ? (size_t)wrote : size - *used - 1;

    list[*used] = 0;
}

void crash_note_call(const char* function, const char* meaning, uintptr_t caller, uintptr_t frame)
{
    report_call(function, meaning, CALL_PLAIN, 0, 0, 0, 0, caller, frame);
}

static uint64_t longjmp_d(HOOK_ARGS)
{
    const uintptr_t buffer = (uintptr_t)a1;
    const bool readable_buffer = buffer && readable(buffer, JUMP_CHECKED_BYTES);

    if (!readable_buffer || !((const uint64_t*)buffer)[JUMP_SAVED_RSP] || !((const uint64_t*)buffer)[JUMP_SAVED_RIP])
        report_call("longjmp()",
            readable_buffer ? "a jump back to an error handler that was never set up on this thread (its saved stack is empty), so the game stops at the next instruction"
                            : "a jump through a jump buffer that can't be read, so the game stops at the next instruction",
            CALL_PLAIN, a1, a2, a3, a4, (uintptr_t)__builtin_return_address(0), (uintptr_t)__builtin_frame_address(0));

    return ((hook_passthrough_t)longjmp_s)(HOOK_FORWARD);
}

static void hook_libc_fatals()
{
    const libc_fatal_t fatals[] = {
        { "abort", (const void*)&abort, (void*)abort_d, &abort_s },
        { "_Assert", (const void*)&_Assert, (void*)dinkum_assert_d, &dinkum_assert_s },
        { "longjmp", (const void*)&longjmp, (void*)longjmp_d, &longjmp_s },
        { "exit", (const void*)&exit, (void*)exit_d, &exit_s },
        { "quick_exit", (const void*)&quick_exit, (void*)quick_exit_d, &quick_exit_s },
        { "_Exit", (const void*)&_Exit, (void*)immediate_exit_d, &immediate_exit_s },
        { "std::terminate", (const void*)&std::terminate, (void*)terminate_d, &terminate_s },
    };

    const module_range_t* libc = nullptr;

    for (int i = 0; i < g_modules.count && !libc; ++i)
        if (!strcmp(g_modules.modules[i].name, LIBC_MODULE))
            libc = &g_modules.modules[i];

    if (!libc)
    {
        printf("[crash] %s is not loaded, its fatal calls are not watched\n", LIBC_MODULE);
        return;
    }

    char hooked[512];
    char missing[256];
    size_t hooked_used = 0;
    size_t missing_used = 0;

    hooked[0] = 0;
    missing[0] = 0;

    for (const libc_fatal_t& fatal : fatals)
    {
        const uintptr_t address = import_target((uintptr_t)fatal.import);
        const bool found = address >= libc->text_start && address < libc->text_end;

        if (found && g_symbol_count < SYMBOLS_MAX)
            g_symbol_table[g_symbol_count++] = { fatal.name, (uint64_t)address };

        if (found && hook_function(fatal.name, (uint64_t)address, fatal.detour, fatal.stub))
            list_add(hooked, sizeof(hooked), &hooked_used, "%s (+%llx)", fatal.name, (unsigned long long)(address - libc->text_start));
        else if (found)
            list_add(missing, sizeof(missing), &missing_used, "%s (could not hook)", fatal.name);
        else
            list_add(missing, sizeof(missing), &missing_used, "%s (bound to %llx, not in %s)", fatal.name, (unsigned long long)address, LIBC_MODULE);
    }

    crash_set_symbols(symbol_near);
    printf("[crash] %s calls that stop the game are logged first: %s\n", LIBC_MODULE, hooked_used ? hooked : "none");

    if (missing_used)
        printf("[crash] %s calls not watched: %s\n", LIBC_MODULE, missing);
}

void crash_boot_watch()
{
    if (g_crash.thread_self)
        g_main_thread = g_crash.thread_self();

    if (g_crash.thread_id)
        g_main_id = g_crash.thread_id();

    g_boot_watch = true;
}

void crash_frame_tick()
{
    if (!g_main_thread && g_crash.thread_self)
        g_main_thread = g_crash.thread_self();

    if (!g_main_id && g_crash.thread_id)
        g_main_id = g_crash.thread_id();

    g_frames.count = g_frames.count + 1;

    crash_threads_frame();
}

static void sample_handler(int sig, siginfo_t* info, void* context)
{
    if (sig != g_sample_signal || !context)
        return;

    const orbis_mcontext_t& mc = *(const orbis_mcontext_t*)((const char*)context + MCONTEXT_OFFSET);
    uint64_t frame = mc.rbp;
    int count = 0;

    g_sample.rip = mc.rip;

    while (count < SAMPLE_FRAMES && frame && !(frame & 7) && readable((uintptr_t)frame, 16))
    {
        const uint64_t back = ((const uint64_t*)frame)[1];
        const uint64_t next = ((const uint64_t*)frame)[0];

        if (!back)
            break;

        g_sample.frames[count++] = back;

        if (next <= frame)
            break;

        frame = next;
    }

    g_sample.count = count;
    __sync_synchronize();
    g_sample.ready = 1;
}

static constexpr int EXTRA_THREADS = 4;

static const ScePthread* g_extra_thread[EXTRA_THREADS] = {};
static const char* g_extra_name[EXTRA_THREADS] = {};

void crash_stall_thread(const ScePthread* slot, const char* name)
{
    for (int i = 0; i < EXTRA_THREADS; ++i)
    {
        if (g_extra_thread[i] == slot || !g_extra_thread[i])
        {
            g_extra_thread[i] = slot;
            g_extra_name[i] = name;
            return;
        }
    }
}

static void sample_thread(uint64_t stalled_us, ScePthread thread, const char* name)
{
    g_sample.ready = 0;
    __sync_synchronize();

    const int sent = thread ? (g_thread_kill ? g_thread_kill(thread, g_sample_signal) : -1) : (g_thread_kill ? g_thread_kill(g_main_thread, g_sample_signal) : g_id_kill((long)g_main_id, g_sample_signal));

    if (sent != 0 && thread)
        return;

    if (sent != 0)
    {
        printf("[crash] the main thread could not be sampled during the stall (%s returned %d), stall samples are off\n", g_kill_name, sent);
        g_thread_kill = nullptr;
        g_id_kill = nullptr;
        return;
    }

    for (int i = 0; i < SAMPLE_WAIT_STEPS && !g_sample.ready; ++i)
        sceKernelUsleep(SAMPLE_WAIT_US);

    if (!g_sample.ready)
    {
        printf("[crash] no frame for %llu s, the %s thread did not answer the sample\n", (unsigned long long)(stalled_us / MICROSECONDS), name);
        return;
    }

    const crash_game_t game = game_range();
    char line[SAMPLE_LINE];
    char where[128];
    size_t used = 0;

    if (!crash_where(where, sizeof(where), g_sample.rip, game, g_modules))
        snprintf(where, sizeof(where), "%llx", (unsigned long long)g_sample.rip);

    line[0] = 0;

    for (int i = 0; i < g_sample.count && used + 1 < sizeof(line); ++i)
    {
        char caller[128];

        if (!crash_where(caller, sizeof(caller), g_sample.frames[i], game, g_modules))
            snprintf(caller, sizeof(caller), "%llx", (unsigned long long)g_sample.frames[i]);

        const int wrote = snprintf(line + used, sizeof(line) - used, "%s%s", i ? " < " : "", caller);

        if (wrote <= 0)
            break;

        used += (size_t)wrote < sizeof(line) - used ? (size_t)wrote : sizeof(line) - used - 1;
    }

    printf("[crash] no frame for %llu s, the %s thread is in %s; called from %s\n", (unsigned long long)(stalled_us / MICROSECONDS), name, where, line[0] ? line : "nothing readable");
}

static void watch_frames()
{
    const uint64_t count = g_frames.count;
    const uint64_t now = sceKernelGetProcessTime();

    if (!count)
    {
        if (g_boot_watch && g_boot_samples < BOOT_SAMPLES && ((g_thread_kill && g_main_thread) || (g_id_kill && g_main_id)))
        {
            ++g_boot_samples;
            sample_thread(now, nullptr, "main (booting)");
        }

        return;
    }

    if (count != g_frames.seen)
    {
        if (g_frames.stalled)
            printf("[crash] the main thread finished a frame again after %llu s\n", (unsigned long long)((now - g_frames.since) / MICROSECONDS));

        g_frames.seen = count;
        g_frames.since = now;
        g_frames.stalled = false;
        g_samples_taken = 0;
        g_sample_next = 0;
        return;
    }

    if (g_frames.stalled && ((g_thread_kill && g_main_thread) || (g_id_kill && g_main_id)) && g_samples_taken < SAMPLES_PER_STALL && now - g_frames.since >= SAMPLE_FIRST_US && now >= g_sample_next)
    {
        ++g_samples_taken;
        g_sample_next = now + SAMPLE_EVERY_US;
        sample_thread(now - g_frames.since, nullptr, "main");

        for (int i = 0; i < EXTRA_THREADS && g_extra_thread[i]; ++i)
        {
            const ScePthread thread = *g_extra_thread[i];

            if (thread)
                sample_thread(now - g_frames.since, thread, g_extra_name[i]);
            else
                printf("[crash] no frame for %llu s, no thread is the %s right now\n", (unsigned long long)((now - g_frames.since) / MICROSECONDS), g_extra_name[i]);
        }
    }

    if (!g_frames.stalled && now - g_frames.since >= STALL_US)
    {
        g_frames.stalled = true;
        printf("[crash] the main thread has not finished a frame for %llu s (a long load or a freeze)\n", (unsigned long long)((now - g_frames.since) / MICROSECONDS));
    }
}

static void* keeper(void*)
{
    while (!g_crash.keeper_stop)
    {
        for (int i = 0; i < KEEPER_STEPS && !g_crash.keeper_stop; ++i)
            sceKernelUsleep(KEEPER_STEP_US);

        if (!g_crash.keeper_stop)
        {
            crash_check();
            watch_frames();
        }
    }

    return nullptr;
}

static const char* previous_text(uintptr_t chained, char* where, size_t size)
{
    if (chained <= (uintptr_t)SIG_IGN)
        return "the default";

    describe(where, size, chained, game_range());
    return where;
}

void crash_set_notes(crash_notes_t notes)
{
    g_crash.notes = notes;
}

void crash_set_quiet(crash_filter_t quiet)
{
    g_crash.quiet = quiet;
}

bool crash_frames_started()
{
    return g_frames.count != 0;
}

void crash_set_filter(crash_filter_t filter)
{
    g_crash.filter = filter;
}

void crash_set_watch(crash_watch_t watch)
{
    g_crash.watch = watch;
}

void crash_check()
{
    if (!g_crash.installed || !g_crash.set_action)
        return;

    for (const int sig : SIGNAL_LIST)
    {
        struct sigaction current;

        if (g_crash.set_action(sig, nullptr, &current) != 0 || current.sa_sigaction == handler || current.sa_handler == SIG_IGN)
            continue;

        struct sigaction action;

        memset(&action, 0, sizeof(action));
        action.sa_sigaction = handler;
        action.sa_flags = ACTION_FLAGS;

        if (g_crash.set_action(sig, &action, nullptr) != 0)
            continue;

        char where[128];

        g_crash.previous[sig] = current;
        printf("[crash] something replaced the %s handler (%s), reports are back on and it still runs after each one\n", crash_signal_name(sig), previous_text((uintptr_t)current.sa_handler, where, sizeof(where)));
    }
}

static void* any_symbol(const char* name)
{
    if (void* const kernel = find_kernel_symbol(name))
        return kernel;

    return find_symbol_nth(name, 0);
}

bool crash_install()
{
    if (g_crash.installed)
        return true;

    g_crash.set_action = (set_action_t)resolve_import((const void*)&sigaction, "sigaction");
    g_crash.alt_stack = (alt_stack_t)find_kernel_import((const void*)&sigaltstack);

    for (const char* name : ALT_STACK_NAMES)
        if (!g_crash.alt_stack)
            g_crash.alt_stack = (alt_stack_t)any_symbol(name);

    if (g_crash.alt_stack && !g_alt_pool && !alt_pool_create())
        printf("[crash] emergency stacks are off: %zu MB of direct memory for them could not be mapped\n", ALT_POOL_SIZE >> 20);

    g_crash.thread_self = (thread_self_t)resolve_import((const void*)&scePthreadSelf, "scePthreadSelf");
    g_crash.thread_name = (thread_name_t)resolve_import((const void*)&scePthreadGetname, "scePthreadGetname");
    g_crash.thread_id = (thread_id_t)resolve_import((const void*)&scePthreadGetthreadid, "scePthreadGetthreadid");
    g_crash.process_id = (process_id_t)resolve_import((const void*)&getpid, "getpid");
    g_crash.sandbox_word = (sandbox_word_t)resolve_import((const void*)&sceKernelGetFsSandboxRandomWord, "sceKernelGetFsSandboxRandomWord");

    if (!g_crash.set_action)
    {
        printf("[crash] sigaction is not available, so crashes are not logged\n");
        return false;
    }

    modules_collect(&g_modules);
    read_process_name();

    const bool own_stack = crash_stack_install_current();

    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_sigaction = handler;
    action.sa_flags = ACTION_FLAGS;

    int caught = 0;

    for (const int sig : SIGNAL_LIST)
    {
        if (g_crash.set_action(sig, &action, &g_crash.previous[sig]) != 0)
            continue;

        if (g_crash.previous[sig].sa_handler == SIG_IGN)
        {
            g_crash.set_action(sig, &g_crash.previous[sig], nullptr);
            printf("[crash] %s is ignored by this process, so it is left alone\n", crash_signal_name(sig));
            continue;
        }

        ++caught;
    }

    if (!caught)
    {
        printf("[crash] the signal handlers could not be installed\n");
        return false;
    }

    g_crash.installed = true;

    printf("[crash] crash reports go to this log for %d signals (%d modules listed, thread names %s, emergency stacks %s%s)\n", caught, g_modules.count,
        g_crash.thread_name ? "found" : "missing", !crash_stacks_available() ? "not available" : "available from direct memory",
        crash_stacks_available() && own_stack ? ", this thread has one" : "");

    for (const int sig : SIGNAL_LIST)
    {
        const uintptr_t chained = (uintptr_t)g_crash.previous[sig].sa_handler;

        if (chained > (uintptr_t)SIG_IGN)
        {
            char where[128];

            printf("[crash] %s already had a handler (%s), it still runs after each report\n", crash_signal_name(sig), previous_text(chained, where, sizeof(where)));
        }
    }

    hook_libc_fatals();
    crash_hook_threads();

    if ((g_thread_kill = (thread_kill_t)find_kernel_import((const void*)&pthread_kill)))
        g_kill_name = "pthread_kill";

    for (const char* name : THREAD_KILL_NAMES)
        if (!g_thread_kill && (g_thread_kill = (thread_kill_t)any_symbol(name)))
            g_kill_name = name;

    for (const char* name : ID_KILL_NAMES)
        if (!g_thread_kill && !g_id_kill && (g_id_kill = (id_kill_t)any_symbol(name)))
            g_kill_name = name;

    if (g_thread_kill || g_id_kill)
    {
        struct sigaction sample;

        memset(&sample, 0, sizeof(sample));
        sample.sa_sigaction = sample_handler;
        sample.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;

        for (size_t i = 0; i < sizeof(SAMPLE_SIGNALS) / sizeof(SAMPLE_SIGNALS[0]); ++i)
        {
            const int sig = SAMPLE_SIGNALS[i];
            struct sigaction current;

            if (g_crash.set_action(sig, nullptr, &current) != 0 || (current.sa_handler != SIG_DFL && current.sa_handler != SIG_IGN))
                continue;

            if (g_crash.set_action(sig, &sample, nullptr) == 0)
            {
                g_sample_signal = sig;
                g_sample_signal_name = SAMPLE_SIGNAL_NAMES[i];
                break;
            }
        }

        if (!g_sample_signal)
        {
            g_thread_kill = nullptr;
            g_id_kill = nullptr;
        }
    }

    if (g_thread_kill || g_id_kill)
        printf("[crash] long main thread stalls are sampled (where the main thread is, every %llu s from %llu s on) with %s and %s\n", (unsigned long long)(SAMPLE_EVERY_US / MICROSECONDS),
            (unsigned long long)(SAMPLE_FIRST_US / MICROSECONDS), g_kill_name, g_sample_signal_name);
    else
        printf("[crash] long main thread stalls are not sampled: %s\n", g_kill_name[0] ? "no free signal took the sample handler" : "no thread signal call was found in any loaded module");

    g_crash.keeper_stop = 0;
    g_crash.keeper_running = thread_start(&g_crash.keeper, keeper, "CoD-x Crash", 0, false);

    if (!g_crash.keeper_running)
        printf("[crash] could not start the thread that keeps the handlers installed\n");

    return true;
}

void crash_uninstall()
{
    if (!g_crash.installed)
        return;

    g_crash.keeper_stop = 1;

    if (g_crash.keeper_running)
    {
        scePthreadJoin(g_crash.keeper, nullptr);
        g_crash.keeper_running = false;
    }

    for (const int sig : SIGNAL_LIST)
    {
        struct sigaction current;

        if (g_crash.set_action(sig, nullptr, &current) != 0)
            continue;

        if (current.sa_sigaction == handler)
            g_crash.set_action(sig, &g_crash.previous[sig], nullptr);
        else
            printf("[crash] the %s handler was replaced after ours, it can't be taken out of the chain\n", crash_signal_name(sig));
    }

    g_crash.installed = false;
}
