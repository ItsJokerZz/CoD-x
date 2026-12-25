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
static int g_sample_signal = 0;
static constexpr uint64_t SAMPLE_FIRST_US = 15ull * 1000 * 1000;
static constexpr uint64_t SAMPLE_EVERY_US = 10ull * 1000 * 1000;
static constexpr int SAMPLE_FRAMES = 12;
static constexpr int SAMPLES_PER_STALL = 8;
static constexpr int SAMPLE_WAIT_STEPS = 50;
static constexpr unsigned SAMPLE_WAIT_US = 2000;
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

static constexpr int WORKERS_MAX = 8;
static constexpr char WORKER_PREFIX[] = "jobqueue";

struct worker_entry_t
{
    ScePthread thread;
    char       name[32];
};

static worker_entry_t g_workers[WORKERS_MAX] = {};
static int g_worker_count = 0;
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

static bool alt_pool_direct()
{
    off_t start = 0;
    size_t free_size = 0;
    off_t physical = 0;

    if (sceKernelAvailableDirectMemorySize(0, sceKernelGetDirectMemorySize(), ALT_STACK_SIZE, &start, &free_size) < 0 || free_size < ALT_POOL_SIZE)
        return false;

    if (sceKernelAllocateDirectMemory(start, start + (off_t)free_size, ALT_POOL_SIZE, ALT_STACK_SIZE, SCE_KERNEL_WB_ONION, &physical) < 0)
        return false;

    void* at = nullptr;

    if (sceKernelMapDirectMemory(&at, ALT_POOL_SIZE, SCE_KERNEL_PROT_CPU_RW, 0, physical, ALT_STACK_SIZE) < 0 || !at)
    {
        sceKernelReleaseDirectMemory(physical, ALT_POOL_SIZE);
        return false;
    }

    g_alt_pool = (uint8_t*)at;

    return true;
}

static bool alt_pool_create()
{
    if (g_game == game::T7)
        return alt_pool_direct();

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

static void add_worker(ScePthread thread, const char* name)
{
    if (g_worker_count >= WORKERS_MAX)
        return;

    str_copy(g_workers[g_worker_count].name, sizeof(g_workers[0].name), name);
    g_workers[g_worker_count].thread = thread;
    ++g_worker_count;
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
    else if (name && !strncmp(name, WORKER_PREFIX, sizeof(WORKER_PREFIX) - 1))
        add_worker(*thread, name);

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
        log_warning("crash", "%s is not loaded, its fatal calls are not watched", LIBC_MODULE);
        return;
    }

    char missing[256];
    size_t missing_used = 0;

    missing[0] = 0;

    for (const libc_fatal_t& fatal : fatals)
    {
        const uintptr_t address = import_target((uintptr_t)fatal.import);
        const bool found = address >= libc->text_start && address < libc->text_end;

        if (found && g_symbol_count < SYMBOLS_MAX)
            g_symbol_table[g_symbol_count++] = { fatal.name, (uint64_t)address };

        if (found && hook_function(fatal.name, (uint64_t)address, fatal.detour, fatal.stub))
            continue;

        list_add(missing, sizeof(missing), &missing_used, "%s (%s)", fatal.name, found ? "could not hook" : "not bound to libc");
    }

    crash_set_symbols(symbol_near);

    if (missing_used)
        log_warning("crash", "%s calls not watched: %s", LIBC_MODULE, missing);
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

static void sample_thread_locked(uint64_t stalled_us, ScePthread thread, const char* name)
{
    g_sample.ready = 0;
    __sync_synchronize();

    const int sent = thread ? (g_thread_kill ? g_thread_kill(thread, g_sample_signal) : -1) : (g_thread_kill ? g_thread_kill(g_main_thread, g_sample_signal) : g_id_kill((long)g_main_id, g_sample_signal));

    if (sent != 0 && thread)
        return;

    if (sent != 0)
    {
        log_warning("crash", "the main thread could not be sampled during the stall (%s returned %d), stall samples are off", g_kill_name, sent);
        g_thread_kill = nullptr;
        g_id_kill = nullptr;
        return;
    }

    for (int i = 0; i < SAMPLE_WAIT_STEPS && !g_sample.ready; ++i)
        sceKernelUsleep(SAMPLE_WAIT_US);

    if (!g_sample.ready)
    {
        log_warning("crash", "no frame for %llu s, the %s thread did not answer the sample", (unsigned long long)(stalled_us / MICROSECONDS), name);
        return;
    }

    const crash_game_t game = game_range();
    char where[128];

    if (!crash_where(where, sizeof(where), g_sample.rip, game, g_modules))
        snprintf(where, sizeof(where), "%llx", (unsigned long long)g_sample.rip);

    log_info("crash", "no frame for %llu s, the %s thread is in %s", (unsigned long long)(stalled_us / MICROSECONDS), name, where);

    if (!g_sample.count)
        log_info("crash", "  called from nothing readable");

    for (int i = 0; i < g_sample.count; ++i)
    {
        char caller[128];

        if (!crash_where(caller, sizeof(caller), g_sample.frames[i], game, g_modules))
            snprintf(caller, sizeof(caller), "%llx", (unsigned long long)g_sample.frames[i]);

        log_info("crash", "  called from %s", caller);
    }
}

static constexpr uint64_t SLOW_FRAME_US = 50 * 1000;
static constexpr uint64_t SLOW_FRAME_LIMIT_US = 1000 * 1000;
static constexpr unsigned PROFILE_STEP_US = 4 * 1000;
static constexpr uint64_t PROFILE_GAP_US = 12 * 1000;
static constexpr uint64_t PROFILE_REPORT_US = 10ull * 1000 * 1000;
static constexpr int PROFILE_SPOTS = 64;
static constexpr int PROFILE_DEPTH = 5;
static constexpr int PROFILE_PRINT = 8;
static constexpr unsigned PROFILE_WAIT_STEPS = 50;
static constexpr unsigned PROFILE_WAIT_US = 200;

struct profile_spot_t
{
    const char* thread;
    uint64_t    at[PROFILE_DEPTH];
    int         depth;
    uint32_t    hits;
};

static profile_spot_t g_spots[PROFILE_SPOTS];
static int g_spot_count = 0;
static uint32_t g_spot_other = 0;
static uint32_t g_slow_frames = 0;
static uint32_t g_all_frames = 0;
static uint64_t g_slowest_us = 0;
static volatile int g_sample_lock = 0;
static ScePthread g_profiler;
static bool g_profiler_running = false;

static bool grab_sample(ScePthread thread, uint64_t* at, int* depth)
{
    spin_lock(&g_sample_lock);

    g_sample.ready = 0;
    __sync_synchronize();

    const int sent = thread ? (g_thread_kill ? g_thread_kill(thread, g_sample_signal) : -1)
                            : (g_thread_kill ? g_thread_kill(g_main_thread, g_sample_signal) : (g_id_kill ? g_id_kill((long)g_main_id, g_sample_signal) : -1));
    bool got = false;

    if (sent == 0)
    {
        for (unsigned i = 0; i < PROFILE_WAIT_STEPS && !g_sample.ready; ++i)
            sceKernelUsleep(PROFILE_WAIT_US);

        if (g_sample.ready)
        {
            at[0] = g_sample.rip;
            *depth = 1;

            for (int i = 0; i < g_sample.count && *depth < PROFILE_DEPTH; ++i)
                at[(*depth)++] = g_sample.frames[i];

            got = true;
        }
    }

    spin_unlock(&g_sample_lock);
    return got;
}

static void profile_record(const char* thread, const uint64_t* at, int depth)
{
    for (int i = 0; i < g_spot_count; ++i)
    {
        profile_spot_t& spot = g_spots[i];

        if (spot.thread == thread && spot.depth == depth && !memcmp(spot.at, at, sizeof(uint64_t) * (size_t)depth))
        {
            ++spot.hits;
            return;
        }
    }

    if (g_spot_count >= PROFILE_SPOTS)
    {
        ++g_spot_other;
        return;
    }

    profile_spot_t& spot = g_spots[g_spot_count++];

    spot.thread = thread;
    memcpy(spot.at, at, sizeof(uint64_t) * (size_t)depth);
    spot.depth = depth;
    spot.hits = 1;
}

static void profile_take()
{
    uint64_t at[PROFILE_DEPTH];
    int depth = 0;

    if (grab_sample(nullptr, at, &depth))
        profile_record("main", at, depth);

    for (int i = 0; i < EXTRA_THREADS && g_extra_thread[i]; ++i)
    {
        const ScePthread thread = *g_extra_thread[i];

        if (thread && g_thread_kill && grab_sample(thread, at, &depth))
            profile_record(g_extra_name[i], at, depth);
    }
}

static void profile_report(uint64_t span_us)
{
    if (g_slow_frames)
    {
        log_info("frames", "%u of %u frame(s) in the last %llu s took over %llu ms (the slowest %llu ms); where the threads were during them:", g_slow_frames, g_all_frames,
            (unsigned long long)(span_us / MICROSECONDS), (unsigned long long)(SLOW_FRAME_US / 1000), (unsigned long long)(g_slowest_us / 1000));

        const crash_game_t game = game_range();

        for (int printed = 0; printed < PROFILE_PRINT; ++printed)
        {
            int best = -1;

            for (int i = 0; i < g_spot_count; ++i)
                if (g_spots[i].hits && (best < 0 || g_spots[i].hits > g_spots[best].hits))
                    best = i;

            if (best < 0)
                break;

            profile_spot_t& spot = g_spots[best];
            char line[640];
            size_t used = (size_t)snprintf(line, sizeof(line), "[frames]   %s, %u sample(s):", spot.thread, spot.hits);

            for (int i = 0; i < spot.depth && used < sizeof(line); ++i)
            {
                char where[128];

                if (!crash_where(where, sizeof(where), spot.at[i], game, g_modules))
                    snprintf(where, sizeof(where), "%llx", (unsigned long long)spot.at[i]);

                used += (size_t)snprintf(line + used, sizeof(line) - used, "%s %s", i ? " <-" : "", where);
            }

            log_info("game", "%s", line);
            spot.hits = 0;
        }

        if (g_spot_other)
            log_info("frames", "  %u more sample(s) at other places", g_spot_other);
    }

    g_spot_count = 0;
    g_spot_other = 0;
    g_slow_frames = 0;
    g_all_frames = 0;
    g_slowest_us = 0;
}

static void* profiler(void*)
{
    uint64_t seen = g_frames.count;
    uint64_t started = sceKernelGetProcessTime();
    uint64_t previous_us = SLOW_FRAME_LIMIT_US;
    uint64_t last_sample = 0;
    uint64_t report_at = started;

    while (!g_crash.keeper_stop)
    {
        sceKernelUsleep(PROFILE_STEP_US);

        const uint64_t now = sceKernelGetProcessTime();
        const uint64_t count = g_frames.count;

        if (count != seen)
        {
            const uint64_t took = now - started;

            if (previous_us < SLOW_FRAME_LIMIT_US && took < SLOW_FRAME_LIMIT_US)
            {
                ++g_all_frames;

                if (took >= SLOW_FRAME_US)
                {
                    ++g_slow_frames;

                    if (took > g_slowest_us)
                        g_slowest_us = took;
                }
            }

            g_all_frames += (uint32_t)(count - seen - 1);
            previous_us = took;
            seen = count;
            started = now;
        }
        else if (count && previous_us < SLOW_FRAME_US * 2 && now - started >= SLOW_FRAME_US && now - started < SLOW_FRAME_LIMIT_US && now - last_sample >= PROFILE_GAP_US &&
                 (g_thread_kill || g_id_kill))
        {
            last_sample = now;
            profile_take();
        }

        if (now - report_at >= PROFILE_REPORT_US)
        {
            profile_report(now - report_at);
            report_at = now;
        }
    }

    return nullptr;
}

static void sample_thread(uint64_t stalled_us, ScePthread thread, const char* name)
{
    spin_lock(&g_sample_lock);
    sample_thread_locked(stalled_us, thread, name);
    spin_unlock(&g_sample_lock);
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
            log_info("crash", "the main thread finished a frame again after %llu s", (unsigned long long)((now - g_frames.since) / MICROSECONDS));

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
                log_info("crash", "no frame for %llu s, no thread is the %s right now", (unsigned long long)((now - g_frames.since) / MICROSECONDS), g_extra_name[i]);
        }

        for (int i = 0; i < g_worker_count; ++i)
            sample_thread(now - g_frames.since, g_workers[i].thread, g_workers[i].name);
    }

    if (!g_frames.stalled && now - g_frames.since >= STALL_US)
    {
        g_frames.stalled = true;
        log_warning("crash", "the main thread has not finished a frame for %llu s (a long load or a freeze)", (unsigned long long)((now - g_frames.since) / MICROSECONDS));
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

uint64_t crash_frame_age()
{
    const uint64_t since = g_frames.since;
    const uint64_t now = sceKernelGetProcessTime();

    return g_frames.count && since && g_frames.count == g_frames.seen && now > since ? now - since : 0;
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
        log_info("crash", "something replaced the %s handler (%s), reports are back on and it still runs after each one", crash_signal_name(sig), previous_text((uintptr_t)current.sa_handler, where, sizeof(where)));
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
        log_warning("crash", "emergency stacks are off: %zu MB of direct memory for them could not be mapped", ALT_POOL_SIZE >> 20);

    g_crash.thread_self = (thread_self_t)resolve_import((const void*)&scePthreadSelf, "scePthreadSelf");
    g_crash.thread_name = (thread_name_t)resolve_import((const void*)&scePthreadGetname, "scePthreadGetname");
    g_crash.thread_id = (thread_id_t)resolve_import((const void*)&scePthreadGetthreadid, "scePthreadGetthreadid");
    g_crash.process_id = (process_id_t)resolve_import((const void*)&getpid, "getpid");
    g_crash.sandbox_word = (sandbox_word_t)resolve_import((const void*)&sceKernelGetFsSandboxRandomWord, "sceKernelGetFsSandboxRandomWord");

    if (!g_crash.set_action)
    {
        log_warning("crash", "sigaction is not available, so crashes are not logged");
        return false;
    }

    modules_collect(&g_modules);
    read_process_name();

    crash_stack_install_current();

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
            log_warning("crash", "%s is ignored by this process, so it is left alone", crash_signal_name(sig));
            continue;
        }

        ++caught;
    }

    if (!caught)
    {
        log_warning("crash", "the signal handlers could not be installed");
        return false;
    }

    g_crash.installed = true;

    log_info("crash", "crash reports are on for %d signals", caught);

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
                break;
            }
        }

        if (!g_sample_signal)
        {
            g_thread_kill = nullptr;
            g_id_kill = nullptr;
        }
    }

    if (!g_thread_kill && !g_id_kill)
        log_warning("crash", "long main thread stalls are not sampled: %s", g_kill_name[0] ? "no free signal took the sample handler" : "no thread signal call was found in any loaded module");

    g_crash.keeper_stop = 0;
    g_crash.keeper_running = thread_start(&g_crash.keeper, keeper, "CoD-x Crash", 0, false);

    if (g_thread_kill || g_id_kill)
        g_profiler_running = thread_start(&g_profiler, profiler, "CoD-x Frames", 0, false);

    if (!g_crash.keeper_running)
        log_warning("crash", "could not start the thread that keeps the handlers installed");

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

    if (g_profiler_running)
    {
        scePthreadJoin(g_profiler, nullptr);
        g_profiler_running = false;
    }

    for (const int sig : SIGNAL_LIST)
    {
        struct sigaction current;

        if (g_crash.set_action(sig, nullptr, &current) != 0)
            continue;

        if (current.sa_sigaction == handler)
            g_crash.set_action(sig, &g_crash.previous[sig], nullptr);
        else
            log_warning("crash", "the %s handler was replaced after ours, it can't be taken out of the chain", crash_signal_name(sig));
    }

    g_crash.installed = false;
}
