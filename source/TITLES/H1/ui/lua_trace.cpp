#include "TITLES/H1/includes.hpp"

static constexpr size_t STATE_CALLS = 24;
static constexpr size_t STATE_CALL_TOP = 40;
static constexpr size_t STATE_PC_TOP = 48;
static constexpr size_t STATE_PC_HOOK = 56;
static constexpr size_t STATE_HOOK_CALL = 64;
static constexpr size_t STATE_TOP = 72;
static constexpr size_t STATE_BASE = 80;
static constexpr size_t CALL_SIZE = 24;
static constexpr size_t CALL_PC = 8;
static constexpr size_t SLOT_SIZE = 16;
static constexpr size_t SLOT_VALUE = 8;
static constexpr size_t CLOSURE_PROTO = 16;
static constexpr size_t PROTO_PARAMS = 20;
static constexpr size_t PROTO_CODE_SIZE = 24;
static constexpr size_t PROTO_CODE = 32;
static constexpr size_t PROTO_CHILD_COUNT = 56;
static constexpr size_t PROTO_CHILDREN = 64;
static constexpr size_t STRING_TEXT = 20;
static constexpr size_t LOADER_DEPTH = 104;
static constexpr size_t LOADER_NAME = 112;
static constexpr uint32_t TYPE_MASK = 0xF;
static constexpr uint32_t TYPE_NIL = 0;
static constexpr uint32_t TYPE_BOOLEAN = 1;
static constexpr uint32_t TYPE_LIGHTUSERDATA = 2;
static constexpr uint32_t TYPE_NUMBER = 3;
static constexpr uint32_t TYPE_STRING = 4;
static constexpr uint32_t TYPE_TABLE = 5;
static constexpr uint32_t TYPE_LUA_FUNCTION = 9;
static constexpr uint32_t TYPE_C_FUNCTION = 10;
static constexpr size_t MAX_CHUNKS = 512;
static constexpr size_t CHUNK_NAME = 96;
static constexpr int MAX_FRAMES = 12;
static constexpr size_t MAX_SLOTS = 8;
static constexpr int MAX_DEPTH = 10;
static constexpr int MAX_CHILDREN = 4096;

struct lua_chunk_t
{
    uintptr_t proto;
    char name[CHUNK_NAME];
};

static lua_chunk_t g_chunks[MAX_CHUNKS];
static size_t g_chunk_next = 0;
static uintptr_t g_base = 0;

static void* Lua_LoadFunction_s = nullptr;
static void* luaL_traceback_s = nullptr;

static bool readable(uintptr_t address)
{
    return address >= 0x10000 && !(address & 7) && readable(address, 0x48);
}

static void record_chunk(uintptr_t proto, const char* name)
{
    if (!proto)
        return;

    for (lua_chunk_t& chunk : g_chunks)
    {
        if (chunk.proto == proto)
        {
            str_copy(chunk.name, sizeof(chunk.name), name && name[0] ? name : "?");
            return;
        }
    }

    lua_chunk_t& chunk = g_chunks[g_chunk_next];
    g_chunk_next = (g_chunk_next + 1) % MAX_CHUNKS;
    chunk.proto = proto;
    str_copy(chunk.name, sizeof(chunk.name), name && name[0] ? name : "?");
}

static uint64_t Lua_LoadFunction_d(HOOK_ARGS)
{
    const bool root = readable(a1) && *(const uint32_t*)(a1 + LOADER_DEPTH) == 0;
    const uint64_t result = ((hook_passthrough_t)Lua_LoadFunction_s)(HOOK_FORWARD);

    if (root && result)
        record_chunk((uintptr_t)a2, *(const char* const*)(a1 + LOADER_NAME));

    return result;
}

static bool find_path(uintptr_t proto, uintptr_t target, int depth, char* path, size_t size)
{
    if (proto == target)
        return true;

    if (depth >= MAX_DEPTH || !readable(proto))
        return false;

    const int count = *(const int32_t*)(proto + PROTO_CHILD_COUNT);
    const uintptr_t children = *(const uintptr_t*)(proto + PROTO_CHILDREN);

    if (count <= 0 || count > MAX_CHILDREN || !readable(children) || !readable(children, (size_t)count * sizeof(uintptr_t)))
        return false;

    const size_t length = strlen(path);

    for (int index = 0; index < count; ++index)
    {
        snprintf(path + length, size - length, ".%d", index);

        if (find_path(*(const uintptr_t*)(children + (size_t)index * sizeof(uintptr_t)), target, depth + 1, path, size))
            return true;
    }

    path[length] = 0;
    return false;
}

static const char* name_proto(uintptr_t proto, char* path, size_t size)
{
    for (const lua_chunk_t& chunk : g_chunks)
    {
        if (!chunk.proto)
            continue;

        str_copy(path, size, "root");

        if (find_path(chunk.proto, proto, 0, path, size))
            return chunk.name;
    }

    snprintf(path, size, "proto %llX", (unsigned long long)proto);
    return "unknown file";
}

static void describe_slot(uintptr_t slot, char* out, size_t size)
{
    const uint32_t type = *(const uint32_t*)slot & TYPE_MASK;
    const uintptr_t value = *(const uintptr_t*)(slot + SLOT_VALUE);

    switch (type)
    {
    case TYPE_NIL:
        snprintf(out, size, "nil");
        break;
    case TYPE_BOOLEAN:
        snprintf(out, size, "%s", *(const int32_t*)(slot + SLOT_VALUE) ? "true" : "false");
        break;
    case TYPE_NUMBER:
        snprintf(out, size, "%g", (double)*(const float*)(slot + SLOT_VALUE));
        break;
    case TYPE_STRING:
        if (readable(value) && readable(value + STRING_TEXT, 41))
            snprintf(out, size, "\"%.40s\"", (const char*)(value + STRING_TEXT));
        else
            snprintf(out, size, "string");
        break;
    case TYPE_TABLE:
        snprintf(out, size, "table");
        break;
    case TYPE_LUA_FUNCTION:
        snprintf(out, size, "function");
        break;
    case TYPE_C_FUNCTION:
        snprintf(out, size, "C function");
        break;
    case TYPE_LIGHTUSERDATA:
        snprintf(out, size, "lightuserdata");
        break;
    default:
        snprintf(out, size, "type %u", type);
        break;
    }
}

static uintptr_t frame_base(uintptr_t state, int index, int top)
{
    if (index == top)
        return *(const uintptr_t*)(state + STATE_BASE);

    return *(const uintptr_t*)(*(const uintptr_t*)(state + STATE_CALLS) + (size_t)(index + 1) * CALL_SIZE);
}

static uintptr_t frame_pc(uintptr_t state, int index, int top)
{
    if (index == top)
        return *(const uintptr_t*)(state + STATE_PC_TOP);

    if (index == *(const int32_t*)(state + STATE_HOOK_CALL))
        return *(const uintptr_t*)(state + STATE_PC_HOOK);

    return *(const uintptr_t*)(*(const uintptr_t*)(state + STATE_CALLS) + (size_t)(index + 1) * CALL_SIZE + CALL_PC);
}

static void log_frames(uintptr_t state)
{
    if (!readable(state) || !readable(*(const uintptr_t*)(state + STATE_CALLS)))
        return;

    const int top = (int)((*(const uintptr_t*)(state + STATE_CALL_TOP) - *(const uintptr_t*)(state + STATE_CALLS)) / CALL_SIZE);
    int shown = 0;

    printf("[lua] frames at the error, newest first:\n");

    for (int index = top; index >= 0 && shown < MAX_FRAMES; --index, ++shown)
    {
        const uintptr_t base = frame_base(state, index, top);

        if (!readable(base))
            break;

        const uintptr_t function = base - SLOT_SIZE;
        const uint32_t type = *(const uint32_t*)function & TYPE_MASK;

        if (type != TYPE_LUA_FUNCTION)
        {
            printf("[lua]   #%d %s\n", shown, type == TYPE_C_FUNCTION ? "[C]" : "(not a function)");
            continue;
        }

        const uintptr_t closure = *(const uintptr_t*)(function + SLOT_VALUE);
        const uintptr_t proto = readable(closure) ? *(const uintptr_t*)(closure + CLOSURE_PROTO) : 0;

        if (!readable(proto))
        {
            printf("[lua]   #%d Lua function without a prototype\n", shown);
            continue;
        }

        char path[128];
        const char* const file = name_proto(proto, path, sizeof(path));
        const uintptr_t code = *(const uintptr_t*)(proto + PROTO_CODE);
        const int32_t size = *(const int32_t*)(proto + PROTO_CODE_SIZE);
        const uintptr_t pc = frame_pc(state, index, top);
        const long long instruction = code && pc >= code ? (long long)((pc - code) / sizeof(uint32_t)) - 1 : -1;
        const uintptr_t end = index == top ? *(const uintptr_t*)(state + STATE_TOP) : frame_base(state, index + 1, top) - SLOT_SIZE;
        char slots[512] = "";
        size_t used = 0;

        for (size_t slot = 0; slot < MAX_SLOTS && base + (slot + 1) * SLOT_SIZE <= end && used < sizeof(slots); ++slot)
        {
            char text[64];

            describe_slot(base + slot * SLOT_SIZE, text, sizeof(text));
            used += (size_t)snprintf(slots + used, sizeof(slots) - used, "%sr%zu=%s", slot ? " " : "", slot, text);
        }

        printf("[lua]   #%d %s %s at instruction %lld of %d, %u params%s%s\n", shown, file, path, instruction, size, *(const uint8_t*)(proto + PROTO_PARAMS), slots[0] ? " | " : "", slots);
    }
}

static uint64_t luaL_traceback_d(HOOK_ARGS)
{
    log_frames((uintptr_t)a2);
    return ((hook_passthrough_t)luaL_traceback_s)(HOOK_FORWARD);
}

bool h1_lua_trace_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool load = HOOK(Lua_LoadFunction, g_base + h1_addr::lua::Lua_LoadFunction);
    const bool trace = HOOK(luaL_traceback, g_base + h1_addr::lua::luaL_traceback);

    if (!load || !trace)
        printf("[lua] detailed Lua error frames are off (file names %s, frames %s)\n", load ? "on" : "FAILED", trace ? "on" : "FAILED");

    return load && trace;
}
