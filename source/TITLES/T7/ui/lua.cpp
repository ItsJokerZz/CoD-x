#include "TITLES/T7/includes.hpp"

using load_t = int32_t (*)(uintptr_t state, uintptr_t compiler, uintptr_t reader, void* buffer, const char* chunk);
using pcall_t = int32_t (*)(uintptr_t state, int32_t arguments, int32_t results, int32_t handler);
using grow_t = void (*)(uintptr_t table, uintptr_t state, uint64_t count);
using to_string_t = const char* (*)(uintptr_t state, uint64_t value, uint64_t* length);

struct hks_buffer_t
{
    const char* data;
    uint64_t    size;
};

static constexpr size_t STATE_GLOBAL = 16;
static constexpr size_t STATE_STACK_LAST = 88;
static constexpr size_t STATE_STACK = 96;
static constexpr size_t GLOBAL_SHARING = 472;
static constexpr size_t GLOBAL_COMPILER = 1384;
static constexpr int32_t SHARING_ON = 1;
static constexpr int32_t SHARING_OFF = 0;
static bool g_sharing_off_works = true;
static constexpr int32_t UI_LOCK = 53;
static constexpr size_t TLS_LOCK_DEPTHS = 576;
static constexpr int FRAMES_PER_TRY = 10;
static constexpr char LOG_DVAR[] = "codx_lua_log";
static constexpr char WARNING_MARK = '!';
static constexpr char REPLY_MARK = '>';
static constexpr char MENUS_DVAR[] = "codx_menus_hidden";
static constexpr int ERRORS_MAX = 12;

static uintptr_t g_base = 0;
static int g_frames = 0;
static int g_errors = 0;

bool t7_lua_try_lock()
{
    int32_t* const depth = (int32_t*)(thread_pointer() - TLS_LOCK_DEPTHS + 4 * (uint64_t)UI_LOCK);

    if (*depth > 0)
    {
        ++*depth;
        return true;
    }

    volatile int32_t* const word = (volatile int32_t*)(g_base + t7_addr::lua::luaLockWords + 4 * (uintptr_t)UI_LOCK);

    if (!__sync_bool_compare_and_swap(word, 0, 1))
        return false;

    *depth = 1;

    return true;
}

void t7_lua_unlock()
{
    int32_t* const depth = (int32_t*)(thread_pointer() - TLS_LOCK_DEPTHS + 4 * (uint64_t)UI_LOCK);

    if (--*depth == 0)
        *(volatile int32_t*)(g_base + t7_addr::lua::luaLockWords + 4 * (uintptr_t)UI_LOCK) = 0;
}

uintptr_t t7_lua_state()
{
    if (!g_base)
        return 0;

    const uintptr_t state = *(const uintptr_t*)(g_base + t7_addr::lua::luaState);

    if (!(*(const uint8_t*)(g_base + t7_addr::lua::luaUiReady) & 1) || !state || state == (uintptr_t)-1)
        return 0;

    return state;
}

static constexpr char CHUNK_MISSING[] = "codx_chunk_missing";

static void lua_failed(uintptr_t state, uint64_t top_offset, const char* chunk, const char* what)
{
    const uint64_t stack = *(const uint64_t*)(state + STATE_STACK);
    const uint64_t top = *(const uint64_t*)(state + LUA_STATE_TOP);
    const char* message = nullptr;

    if (top >= stack + top_offset + 16)
        message = ((to_string_t)(g_base + t7_addr::lua::lua_tolstring))(state, top - 16, nullptr);

    if (g_errors < ERRORS_MAX)
    {
        ++g_errors;
        log_error("lua", "%s %s failed: %s", chunk, what, message ? message : "(no message)");
        t7_lua_explain(message);
    }

    *(uint64_t*)(state + LUA_STATE_TOP) = stack + top_offset;
}

bool t7_lua_exec(const char* source, const char* chunk)
{
    return t7_lua_exec_on(t7_lua_state(), source, chunk);
}

static bool lua_exec(uintptr_t state, const char* source, const char* chunk, bool* missing)
{
    const uintptr_t global = state ? *(const uintptr_t*)(state + STATE_GLOBAL) : 0;

    if (!state || !global || !source)
        return false;

    if (*(const uint64_t*)(state + LUA_STATE_TOP) + 32 > *(const uint64_t*)(state + STATE_STACK_LAST))
        ((grow_t)(g_base + t7_addr::lua::Lua_GrowStack))(state + 24, state, 2);

    const uint64_t top_offset = *(const uint64_t*)(state + LUA_STATE_TOP) - *(const uint64_t*)(state + STATE_STACK);
    hks_buffer_t buffer = { source, strlen(source) };
    int32_t* const sharing = (int32_t*)(global + GLOBAL_SHARING);
    const int32_t sharing_was = *sharing;

    *sharing = g_sharing_off_works ? SHARING_OFF : SHARING_ON;

    int32_t loaded = ((load_t)(g_base + t7_addr::lua::Hks_Load))(state, global + GLOBAL_COMPILER, g_base + t7_addr::lua::Hks_BufferReader, &buffer, chunk);

    if (loaded != 0 && g_sharing_off_works)
    {
        *(uint64_t*)(state + LUA_STATE_TOP) = *(const uint64_t*)(state + STATE_STACK) + top_offset;
        g_sharing_off_works = false;
        log_warning("lua", "compiling without bytecode sharing was refused, sharing is on again");
        buffer = { source, strlen(source) };
        *sharing = SHARING_ON;
        loaded = ((load_t)(g_base + t7_addr::lua::Hks_Load))(state, global + GLOBAL_COMPILER, g_base + t7_addr::lua::Hks_BufferReader, &buffer, chunk);
    }

    *sharing = sharing_was;

    if (loaded != 0)
    {
        lua_failed(state, top_offset, chunk, "compile");
        return false;
    }

    if (((pcall_t)(g_base + t7_addr::lua::Lua_Pcall))(state, 0, missing ? 1 : 0, 0) != 0)
    {
        lua_failed(state, top_offset, chunk, "run");
        return false;
    }

    if (missing)
    {
        const char* const answer = ((to_string_t)(g_base + t7_addr::lua::lua_tolstring))(state, *(const uint64_t*)(state + LUA_STATE_TOP) - 16, nullptr);

        *missing = answer && !strcmp(answer, CHUNK_MISSING);
        *(uint64_t*)(state + LUA_STATE_TOP) = *(const uint64_t*)(state + STATE_STACK) + top_offset;
    }

    return true;
}

bool t7_lua_exec_on(uintptr_t state, const char* source, const char* chunk)
{
    return lua_exec(state, source, chunk, nullptr);
}

static constexpr int CACHED_MAX = 16;
static constexpr size_t CACHED_CHUNK = 96;
static constexpr char CACHED_HEAD[] = "local __codx_c = rawget(_G, \"CoDxChunks\") if __codx_c == nil then __codx_c = {} rawset(_G, \"CoDxChunks\", __codx_c) end local __codx_f = function(...) ";
static constexpr char CACHED_TAIL[] = "\nend __codx_c[\"%08x\"] = __codx_f return __codx_f(...)";
static constexpr char CACHED_STUB[] = "local __codx_c = rawget(_G, \"CoDxChunks\") local __codx_f = __codx_c and __codx_c[\"%08x\"] if __codx_f == nil then return \"codx_chunk_missing\" end __codx_f()";

struct cached_chunk_t
{
    char      chunk[CACHED_CHUNK];
    uint32_t  hash;
    uintptr_t state;
};

static cached_chunk_t g_cached[CACHED_MAX] = {};

static uint32_t text_hash(const char* text, uint32_t hash)
{
    for (const uint8_t* c = (const uint8_t*)text; *c; ++c)
        hash = (hash ^ *c) * 16777619u;

    return hash;
}

static cached_chunk_t* cached_slot(const char* chunk)
{
    cached_chunk_t* empty = nullptr;

    for (cached_chunk_t& slot : g_cached)
    {
        if (slot.chunk[0] && !strcmp(slot.chunk, chunk))
            return &slot;

        if (!slot.chunk[0] && !empty)
            empty = &slot;
    }

    if (empty)
    {
        str_copy(empty->chunk, sizeof(empty->chunk), chunk);
        empty->state = 0;
    }

    return empty;
}

bool t7_lua_exec_cached(const char* source, const char* chunk)
{
    const uintptr_t state = t7_lua_state();

    if (!state || !source)
        return false;

    const uint32_t hash = text_hash(source, text_hash(chunk, 2166136261u));
    cached_chunk_t* const slot = cached_slot(chunk);

    if (!slot)
        return t7_lua_exec(source, chunk);

    if (slot->state == state && slot->hash == hash)
    {
        char stub[sizeof(CACHED_STUB) + 16];

        snprintf(stub, sizeof(stub), CACHED_STUB, hash);
        bool missing = false;

        if (!lua_exec(state, stub, chunk, &missing))
            return false;

        if (!missing)
            return true;

        slot->state = 0;
    }

    const size_t length = strlen(source);
    const size_t size = sizeof(CACHED_HEAD) + length + sizeof(CACHED_TAIL) + 16;
    char* const wrapped = (char*)codx_malloc(size);

    if (!wrapped)
        return t7_lua_exec(source, chunk);

    memcpy(wrapped, CACHED_HEAD, sizeof(CACHED_HEAD) - 1);
    memcpy(wrapped + sizeof(CACHED_HEAD) - 1, source, length);
    snprintf(wrapped + sizeof(CACHED_HEAD) - 1 + length, size - (sizeof(CACHED_HEAD) - 1 + length), CACHED_TAIL, hash);

    const bool ran = t7_lua_exec(wrapped, chunk);

    codx_free(wrapped);

    if (ran)
    {
        slot->state = state;
        slot->hash = hash;
    }

    return ran;
}

void t7_lua_drain_log()
{
    const uintptr_t dvar = t7_dvar_find(LOG_DVAR);
    const char* text = dvar ? t7_dvar_string(dvar) : nullptr;

    if (!text || !text[0])
        return;

    char lines[1100];

    snprintf(lines, sizeof(lines), "%s", text);
    t7_dvar_set(LOG_DVAR, "");

    for (char* line = lines; line && *line;)
    {
        char* next = strchr(line, '\n');

        if (next)
            *next++ = 0;

        if (*line == WARNING_MARK)
            log_warning("lua", "%s", line + 1);
        else if (*line == REPLY_MARK)
        {
            const console_reply_t reply;

            log_info("lua", "%s", line + 1);
        }
        else
            log_info("lua", "%s", line);

        line = next;
    }
}

bool t7_lua_install()
{
    static constexpr uint8_t JMP_SHORT = 0xEB;
    static constexpr uint32_t REGISTER_LIMIT = 250;

    g_base = (uintptr_t)get_base_address();

    t7_lua_errors_install();
    t7_lua_files_install();
    t7_custom_menus_install();
    t7_loading_movie_install();

    if (!patch_value<uint8_t>(g_base + t7_addr::lua::Parser_LocalVarLimitBranch, JMP_SHORT))
        log_warning("lua", "could not patch the Lua compiler's local variable limit");

    for (const uintptr_t immediate : t7_addr::lua::Code_RegisterLimitImmediates)
        if (!patch_value<uint32_t>(g_base + immediate, REGISTER_LIMIT))
            log_warning("lua", "could not patch the Lua compiler's register limit");

    return true;
}

bool t7_lua_dvar(const char* name, const char* value)
{
    if (!g_base || !t7_dvar_find(name))
        return false;

    t7_dvar_set(name, value);

    return true;
}

bool t7_lua_menus(bool show)
{
    return t7_lua_dvar(MENUS_DVAR, show ? "0" : "1");
}

bool t7_lua_locked(void (*call)(void*), void* context)
{
    if (!g_base || !t7_lua_state() || !t7_lua_try_lock())
        return false;

    call(context);
    t7_lua_unlock();
    t7_lua_drain_log();

    return true;
}

bool t7_lua_run(const char* source)
{
    if (!g_base || !source || !t7_lua_state() || !t7_lua_try_lock())
        return false;

    const bool ran = t7_lua_exec(source, "@codx/run");

    t7_lua_unlock();
    t7_lua_drain_log();

    return ran;
}

bool t7_lua_run_cached(const char* source, const char* chunk)
{
    if (!g_base || !source || !chunk || !t7_lua_state() || !t7_lua_try_lock())
        return false;

    const bool ran = t7_lua_exec_cached(source, chunk);

    t7_lua_unlock();
    t7_lua_drain_log();

    return ran;
}

static constexpr size_t GLOBAL_ALLOCATOR = 176;
static constexpr size_t ALLOCATOR_USED = 24;
static constexpr uint64_t MB = 1024 * 1024;

static constexpr uint64_t COLLECT_GAP_US = 1000ull * 1000;
static constexpr uint64_t COLLECT_URGENT_GAP_US = 250ull * 1000;
static constexpr uint64_t COLLECT_GROWTH = 24 * MB;
static uint64_t g_collect_after = 0;
static uint64_t g_collect_left = 0;

static uint64_t memory_used(uintptr_t state)
{
    if (!readable(state + STATE_GLOBAL, sizeof(uint64_t)))
        return 0;

    const uintptr_t global = *(const uintptr_t*)(state + STATE_GLOBAL);

    if (!global || !readable(global + GLOBAL_ALLOCATOR, sizeof(uint64_t)))
        return 0;

    const uintptr_t allocator = *(const uintptr_t*)(global + GLOBAL_ALLOCATOR);

    if (!allocator || !readable(allocator + ALLOCATOR_USED, sizeof(uint64_t)))
        return 0;

    return *(const uint64_t*)(allocator + ALLOCATOR_USED);
}

static void trim_memory(uintptr_t state)
{
    const uint64_t pool = t7_lui_pool_bytes();
    const uint64_t urgent = pool / 8 * 7;
    uint64_t collect_at = pool / 2;

    if (g_collect_left + COLLECT_GROWTH > collect_at)
        collect_at = g_collect_left + COLLECT_GROWTH;

    if (collect_at > urgent)
        collect_at = urgent;

    const uint64_t before = memory_used(state);
    const uint64_t now = sceKernelGetProcessTime();

    if (!pool || before < collect_at || now < g_collect_after || !t7_lua_try_lock())
        return;

    g_collect_after = now + (before >= urgent ? COLLECT_URGENT_GAP_US : COLLECT_GAP_US);

    const bool ran = t7_lua_exec("if type(collectgarbage) == \"function\" then collectgarbage(\"collect\") end", "@codx/collect");

    t7_lua_unlock();

    if (ran)
        g_collect_left = memory_used(state);
}

static constexpr char UI_FRAME_DVAR[] = "codx_ui_frame";
static uintptr_t g_ui_frame_dvar = 0;
static int32_t g_ui_frame = 0;

static void publish_ui_frame()
{
    if (!g_ui_frame_dvar)
    {
        g_ui_frame_dvar = t7_dvar_find(UI_FRAME_DVAR);

        if (!g_ui_frame_dvar)
        {
            t7_dvar_set(UI_FRAME_DVAR, "0");
            g_ui_frame_dvar = t7_dvar_find(UI_FRAME_DVAR);
        }

        if (!g_ui_frame_dvar)
            return;
    }

    g_ui_frame = g_ui_frame >= INT32_MAX - 1 ? 1 : g_ui_frame + 1;
    t7_dvar_set_int(g_ui_frame_dvar, g_ui_frame);
}

void t7_lua_frame()
{
    if (!g_base)
        return;

    t7_motd_day_frame();
    publish_ui_frame();

    if (const uintptr_t live = t7_lua_state())
        trim_memory(live);

    t7_intro_skip_poll();

    if (++g_frames % FRAMES_PER_TRY)
        return;

    const uintptr_t state = t7_lua_state();

    if (!state)
        return;

    t7_lua_drain_log();
    t7_lua_scripts_frame(state);
}
