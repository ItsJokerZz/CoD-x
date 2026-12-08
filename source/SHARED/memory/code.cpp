#include "includes.hpp"

static constexpr size_t REL32_SIZE = 5;
static constexpr size_t DISP32_SIZE = 4;
static constexpr size_t THUNK_SIZE = 6;
static constexpr uint8_t OP_CALL = 0xE8;
static constexpr uint8_t OP_JMP = 0xE9;
static constexpr uint8_t OP_GROUP5 = 0xFF;
static constexpr uint8_t MODRM_JMP_RIP = 0x25;
static constexpr uint8_t OP_PUSH_IMM32 = 0x68;
static constexpr size_t PLT_ENTRY = 16;
static constexpr size_t PLT_PUSH_AT = 6;
static constexpr size_t PLT_JMP_AT = 11;
static constexpr int PLT_SLOTS_MAX = 8192;

static uintptr_t g_plt_slots[PLT_SLOTS_MAX];
static int g_plt_count = -1;

static bool in_range(uintptr_t address, size_t size, uintptr_t start, uintptr_t end)
{
    return start && address >= start && address + size >= address && address + size <= end;
}

bool in_module(uintptr_t address, size_t size)
{
    return get_base_address() && in_range(address, size, g_execStart, g_moduleEnd);
}

bool in_exec(uintptr_t address, size_t size)
{
    return get_base_address() && in_range(address, size, g_execStart, g_execEnd);
}

uintptr_t rel32_target(uintptr_t insn)
{
    if (!readable(insn, REL32_SIZE))
        return 0;

    const uint8_t* code = (const uint8_t*)insn;

    if (code[0] != OP_CALL && code[0] != OP_JMP)
        return 0;

    return rip_target(insn, 1, REL32_SIZE);
}

uintptr_t rip_target(uintptr_t insn, size_t disp_at, size_t length)
{
    if (!readable(insn + disp_at, DISP32_SIZE))
        return 0;

    int32_t disp;
    memcpy(&disp, (const void*)(insn + disp_at), sizeof(disp));
    return (uintptr_t)((int64_t)(insn + length) + disp);
}

uintptr_t thunk_slot(uintptr_t thunk)
{
    if (!readable(thunk, THUNK_SIZE))
        return 0;

    const uint8_t* code = (const uint8_t*)thunk;

    if (code[0] != OP_GROUP5 || code[1] != MODRM_JMP_RIP)
        return 0;

    return rip_target(thunk, 2, THUNK_SIZE);
}

uintptr_t thunk_target(uintptr_t thunk)
{
    const uintptr_t slot = thunk_slot(thunk);

    if (!slot || !readable(slot, sizeof(uintptr_t)))
        return 0;

    return *(const uintptr_t*)slot;
}

uintptr_t import_target(uintptr_t import)
{
    SceKernelVirtualQueryInfo info;

    if (sceKernelVirtualQuery((void*)&import_target, 0, &info, sizeof(info)) < 0)
        return 0;

    const uintptr_t start = (uintptr_t)info.start;
    const uintptr_t end = (uintptr_t)info.end;

    if (import >= start && import + THUNK_SIZE <= end)
        import = thunk_target(import);

    return (import >= start && import < end) ? 0 : import;
}

static bool plt_entry(const uint8_t* code)
{
    return code[0] == OP_GROUP5 && code[1] == MODRM_JMP_RIP && code[PLT_PUSH_AT] == OP_PUSH_IMM32 && code[PLT_JMP_AT] == OP_JMP;
}

static void plt_collect()
{
    g_plt_count = 0;

    if (!get_base_address() || g_execEnd <= g_execStart)
        return;

    const uintptr_t start = (g_execStart + PLT_ENTRY - 1) & ~(uintptr_t)(PLT_ENTRY - 1);

    for (uintptr_t at = start; at + PLT_ENTRY <= g_execEnd && g_plt_count < PLT_SLOTS_MAX; at += PLT_ENTRY)
    {
        if (!plt_entry((const uint8_t*)at))
            continue;

        const uintptr_t slot = rip_target(at, 2, THUNK_SIZE);

        if (slot % sizeof(uintptr_t) == 0 && in_module(slot, sizeof(uintptr_t)) && !in_exec(slot, sizeof(uintptr_t)))
            g_plt_slots[g_plt_count++] = slot;
    }
}

int import_slot_count()
{
    if (g_plt_count < 0)
        plt_collect();

    return g_plt_count;
}

uintptr_t import_slot(const void* function)
{
    if (!function || import_slot_count() <= 0)
        return 0;

    for (int i = 0; i < g_plt_count; ++i)
        if (readable(g_plt_slots[i], sizeof(uintptr_t)) && *(const uintptr_t*)g_plt_slots[i] == (uintptr_t)function)
            return g_plt_slots[i];

    return 0;
}

int import_slots_lazy()
{
    int lazy = 0;

    for (int i = 0; i < import_slot_count(); ++i)
        if (readable(g_plt_slots[i], sizeof(uintptr_t)) && in_exec(*(const uintptr_t*)g_plt_slots[i], 1))
            ++lazy;

    return lazy;
}

void* resolve_import(const void* stub, const char* name)
{
    const uintptr_t target = import_target((uintptr_t)stub);

    if (target >= USER_ADDRESS_MIN && target < USER_ADDRESS_END)
        return (void*)target;

    return find_kernel_symbol(name);
}
