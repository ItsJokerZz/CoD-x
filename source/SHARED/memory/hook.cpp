#include "includes.hpp"

static constexpr size_t MAX_PROLOGUE = 32;
static constexpr size_t DECODE_REACH = 16;
static constexpr size_t STUB_SIZE = 0x1000;
static constexpr int RECORDS_FIRST = 64;
static constexpr int HOOK_SYMBOL_COPIES = 8;
static constexpr int PROT_ALL = PROT_READ | PROT_WRITE | PROT_EXEC;
static constexpr unsigned DRAIN_US = 20000;

static constexpr size_t DISP32_SIZE = 4;
static constexpr size_t REL32_SIZE = 5;
static constexpr size_t ABS64_SIZE = 14;

static constexpr uint8_t OP_NOP = 0x90;
static constexpr uint8_t OP_JMP = 0xE9;
static constexpr uint8_t OP_JMP_SHORT = 0xEB;
static constexpr uint8_t OP_GROUP5 = 0xFF;
static constexpr uint8_t OP_RET = 0xC3;
static constexpr uint8_t OP_RET_IMM = 0xC2;
static constexpr uint8_t OP_INT3 = 0xCC;
static constexpr uint8_t OP_HLT = 0xF4;
static constexpr uint8_t OP_0F = 0x0F;
static constexpr uint8_t OP_0F_UD2 = 0x0B;
static constexpr uint8_t OP_0F_VZEROUPPER = 0x77;
static constexpr uint8_t GROUP5_JMP = 4;
static constexpr uint8_t GROUP5_JMP_FAR = 5;
static constexpr uint8_t MODRM_JMP_RIP = 0x25;

static constexpr uint8_t VEX2 = 0xC5;
static constexpr uint8_t VEX3 = 0xC4;
static constexpr uint8_t EVEX = 0x62;
static constexpr uint32_t VEX_MAP_0F = 1;
static constexpr uint32_t VEX_MAP_0F3A = 3;
static constexpr uint8_t VEX3_MAP_MASK = 0x1F;
static constexpr uint8_t EVEX_MAP_MASK = 0x07;
static constexpr uint8_t MOD_INDIRECT = 0;
static constexpr uint8_t MOD_DISP8 = 1;
static constexpr uint8_t MOD_DISP32 = 2;
static constexpr uint8_t MOD_REGISTER = 3;
static constexpr uint8_t RM_SIB = 4;
static constexpr uint8_t RM_RIP = 5;
static constexpr uint8_t SIB_NO_BASE = 5;

struct insn_shape_t
{
    size_t size;
    size_t disp_at;
    bool   has_disp;
    bool   ends_flow;
};

struct prologue_insn_t
{
    size_t offset;
    size_t size;
    size_t disp_at;
    bool   has_disp;
};

struct prologue_t
{
    prologue_insn_t insns[MAX_PROLOGUE];
    size_t          count;
    size_t          size;
};

struct hook_record_t
{
    uintptr_t target;
    void*     page;
    void**    slot;
};

struct hook_state_t
{
    hook_record_t* records;
    int            count;
    int            capacity;
    volatile int   lock;
};

static hook_state_t g_hooks;

static bool reserve_record()
{
    if (g_hooks.count < g_hooks.capacity)
        return true;

    const int capacity = g_hooks.capacity ? g_hooks.capacity * 2 : RECORDS_FIRST;
    hook_record_t* const grown = (hook_record_t*)codx_realloc(g_hooks.records, (size_t)capacity * sizeof(hook_record_t));

    if (!grown)
        return false;

    g_hooks.records = grown;
    g_hooks.capacity = capacity;

    return true;
}

static bool vex_has_imm8(uint32_t map, uint8_t opcode)
{
    if (map == VEX_MAP_0F3A)
        return true;

    return map == VEX_MAP_0F && ((opcode >= 0x70 && opcode <= 0x73) || opcode == 0xC2 || (opcode >= 0xC4 && opcode <= 0xC6));
}

static insn_shape_t vex_shape(const uint8_t* code)
{
    size_t at;
    uint32_t map;

    if (code[0] == VEX2)
    {
        map = VEX_MAP_0F;
        at = 2;
    }
    else if (code[0] == VEX3)
    {
        map = code[1] & VEX3_MAP_MASK;
        at = 3;
    }
    else if (code[0] == EVEX)
    {
        map = code[1] & EVEX_MAP_MASK;
        at = 4;
    }
    else
        return {};

    insn_shape_t shape = {};
    const uint8_t opcode = code[at++];

    if (map == VEX_MAP_0F && opcode == OP_0F_VZEROUPPER)
    {
        shape.size = at;
        return shape;
    }

    const uint8_t modrm = code[at++];
    const uint8_t mod = modrm >> 6;
    const uint8_t rm = modrm & 7;

    if (mod != MOD_REGISTER)
    {
        if (rm == RM_SIB)
        {
            if (mod == MOD_INDIRECT && (code[at] & 7) == SIB_NO_BASE)
                at += DISP32_SIZE;

            ++at;
        }
        else if (mod == MOD_INDIRECT && rm == RM_RIP)
        {
            shape.has_disp = true;
            shape.disp_at = at;
            at += DISP32_SIZE;
        }

        at += mod == MOD_DISP8 ? sizeof(int8_t) : mod == MOD_DISP32 ? DISP32_SIZE : 0;
    }

    if (vex_has_imm8(map, opcode))
        ++at;

    shape.size = at;
    return shape;
}

static bool ends_flow(const hde64s& decoded)
{
    if (decoded.opcode == OP_0F)
        return decoded.opcode2 == OP_0F_UD2;

    switch (decoded.opcode)
    {
    case OP_RET:
    case OP_RET_IMM:
    case OP_INT3:
    case OP_HLT:
    case OP_JMP:
    case OP_JMP_SHORT:
        return true;
    case OP_GROUP5:
        return decoded.modrm_reg == GROUP5_JMP || decoded.modrm_reg == GROUP5_JMP_FAR;
    }

    return false;
}

static bool legacy_shape(uintptr_t address, size_t offset, insn_shape_t& shape)
{
    const uint8_t* at = (const uint8_t*)(address + offset);
    hde64s decoded;

    shape = {};
    shape.size = hde64_disasm(at, &decoded);

    if ((decoded.flags & F_ERROR) || !shape.size)
    {
        printf("[hook] can't decode 0x%llX+0x%zX: %02X %02X %02X %02X\n", (unsigned long long)address, offset, at[0], at[1], at[2], at[3]);
        return false;
    }

    if ((decoded.flags & F_RELATIVE) && (decoded.flags & F_IMM8))
    {
        printf("[hook] short branch at 0x%llX+0x%zX\n", (unsigned long long)address, offset);
        return false;
    }

    shape.ends_flow = ends_flow(decoded);

    if ((decoded.flags & F_RELATIVE) && (decoded.flags & F_IMM32))
    {
        shape.has_disp = true;
        shape.disp_at = shape.size - DISP32_SIZE;
    }
    else if ((decoded.flags & F_MODRM) && decoded.modrm_mod == MOD_INDIRECT && decoded.modrm_rm == RM_RIP && (decoded.flags & F_DISP32))
    {
        const size_t imm = decoded.flags & F_IMM64 ? sizeof(uint64_t) : decoded.flags & F_IMM32 ? sizeof(uint32_t)
            : decoded.flags & F_IMM16 ? sizeof(uint16_t) : decoded.flags & F_IMM8 ? sizeof(uint8_t) : 0;
        shape.has_disp = true;
        shape.disp_at = shape.size - imm - DISP32_SIZE;
    }

    return true;
}

static bool decode_prologue(uintptr_t address, size_t min_size, prologue_t& prologue)
{
    size_t total = 0;
    prologue.count = 0;
    prologue.size = 0;

    while (total < min_size)
    {
        insn_shape_t shape = vex_shape((const uint8_t*)(address + total));

        if (!shape.size && !legacy_shape(address, total, shape))
            return false;

        if (total + shape.size > MAX_PROLOGUE)
        {
            printf("[hook] prologue at 0x%llX is too long\n", (unsigned long long)address);
            return false;
        }

        if (shape.ends_flow && total + shape.size < min_size)
        {
            printf("[hook] function at 0x%llX ends before the hook fits\n", (unsigned long long)address);
            return false;
        }

        prologue.insns[prologue.count++] = { total, shape.size, shape.has_disp ? total + shape.disp_at : 0, shape.has_disp };
        total += shape.size;
    }

    prologue.size = total;
    return true;
}

static void write_jump(uint8_t* out, uintptr_t at, uintptr_t to, bool absolute)
{
    if (absolute)
    {
        const uint8_t jmp[] = { OP_GROUP5, MODRM_JMP_RIP, 0, 0, 0, 0 };
        memcpy(out, jmp, sizeof(jmp));
        memcpy(out + sizeof(jmp), &to, sizeof(to));
        return;
    }

    const int32_t rel = (int32_t)((int64_t)to - (int64_t)(at + REL32_SIZE));
    out[0] = OP_JMP;
    memcpy(out + 1, &rel, sizeof(rel));
}

static bool within_rel32(uintptr_t from, uintptr_t to)
{
    const int64_t distance = (int64_t)to - (int64_t)from;
    return distance >= INT32_MIN && distance <= INT32_MAX;
}

static bool relocate_prologue(const char* name, uintptr_t target, uint8_t* stub, const prologue_t& prologue)
{
    memcpy(stub, (const void*)target, prologue.size);

    for (size_t i = 0; i < prologue.count; ++i)
    {
        const prologue_insn_t& insn = prologue.insns[i];

        if (!insn.has_disp)
            continue;

        int32_t disp;
        memcpy(&disp, (const void*)(target + insn.disp_at), sizeof(disp));

        const uintptr_t next = (uintptr_t)stub + insn.offset + insn.size;
        const uintptr_t to = (uintptr_t)((int64_t)(target + insn.offset + insn.size) + disp);

        if (to >= target && to < target + prologue.size)
        {
            printf("[hook] %s: +0x%zX refers back into the bytes being replaced\n", name, insn.offset);
            return false;
        }

        if (!within_rel32(next, to))
        {
            printf("[hook] %s: stub too far to relocate +0x%zX\n", name, insn.offset);
            return false;
        }

        const int32_t value = (int32_t)((int64_t)to - (int64_t)next);
        memcpy(stub + insn.disp_at, &value, sizeof(value));
    }

    return true;
}

static bool install_hook(const char* name, uintptr_t target, void* detour, void** stub_slot)
{
    if (!valid_address(target))
    {
        if (target)
            printf("[hook] %s skipped, bad address 0x%llX\n", name, (unsigned long long)target);

        return false;
    }

    if (!readable(target, MAX_PROLOGUE + DECODE_REACH))
    {
        printf("[hook] %s skipped, 0x%llX isn't readable\n", name, (unsigned long long)target);
        return false;
    }

    for (int i = 0; i < g_hooks.count; ++i)
    {
        if (g_hooks.records[i].target == target)
        {
            printf("[hook] %s skipped, 0x%llX is already hooked\n", name, (unsigned long long)target);
            return false;
        }
    }

    if (!reserve_record())
    {
        printf("[hook] %s skipped, no memory to record it\n", name);
        return false;
    }

    prologue_t prologue;

    if (!decode_prologue(target, REL32_SIZE, prologue))
        return false;

    void* page = map_near(target, STUB_SIZE, PROT_ALL);
    const bool absolute = !page;

    if (absolute)
    {
        if (!decode_prologue(target, ABS64_SIZE, prologue))
            return false;

        if (sceKernelMmap(nullptr, STUB_SIZE, PROT_ALL, MAP_PRIVATE | MAP_ANON, -1, 0, &page) < 0 || !page || page == MAP_FAILED)
        {
            printf("[hook] %s: no memory for the stub\n", name);
            return false;
        }
    }

    if (!unprotect((uintptr_t)page, STUB_SIZE))
    {
        printf("[hook] %s: can't make the stub executable\n", name);
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    uint8_t* stub = (uint8_t*)page;
    uint8_t* back = stub + prologue.size;
    uint8_t* bridge = back + ABS64_SIZE;
    const bool direct = within_rel32(target + REL32_SIZE, (uintptr_t)detour);

    if (!absolute && !direct && !within_rel32(target + REL32_SIZE, (uintptr_t)bridge))
    {
        printf("[hook] %s: no rel32 path to the detour\n", name);
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    if (!relocate_prologue(name, target, stub, prologue))
    {
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    write_jump(back, (uintptr_t)back, target + prologue.size, true);
    write_jump(bridge, (uintptr_t)bridge, (uintptr_t)detour, true);

    uint8_t patch[MAX_PROLOGUE];
    memset(patch, OP_NOP, prologue.size);
    write_jump(patch, target, absolute || direct ? (uintptr_t)detour : (uintptr_t)bridge, absolute);

    *stub_slot = stub;

    if (!patch_code(target, patch, prologue.size))
    {
        *stub_slot = nullptr;
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    g_hooks.records[g_hooks.count++] = { target, page, stub_slot };
    return true;
}

static constexpr uint8_t MID_ENTRY[] = {
    0x48, 0x8D, 0xA4, 0x24, 0x78, 0xFF, 0xFF, 0xFF,
    0x9C,
    0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57,
    0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
    0x48, 0x89, 0xE7,
    0x48, 0x89, 0xE5,
    0x48, 0x83, 0xE4, 0xF0,
    0x48, 0x81, 0xEC, 0x00, 0x02, 0x00, 0x00,
    0x48, 0x0F, 0xAE, 0x04, 0x24,
    0x48, 0xB8
};
static constexpr uint8_t MID_CALL[] = {
    0xFF, 0xD0,
    0x48, 0x0F, 0xAE, 0x0C, 0x24,
    0x48, 0x85, 0xC0,
    0x75, 0x0A,
    0x48, 0xB8
};
static constexpr uint8_t MID_EXIT[] = {
    0x48, 0x89, 0x85, 0x80, 0x00, 0x00, 0x00,
    0x48, 0x89, 0xEC,
    0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58,
    0x5F, 0x5E, 0x5D, 0x5B, 0x5A, 0x59, 0x58,
    0x9D,
    0xC2, 0x80, 0x00
};
static void* g_mid_unused_slot = nullptr;

static bool install_mid(const char* name, uintptr_t target, hook_mid_t handler)
{
    if (!valid_address(target) || !readable(target, MAX_PROLOGUE + DECODE_REACH))
    {
        printf("[hook] %s skipped, bad address 0x%llX\n", name, (unsigned long long)target);
        return false;
    }

    for (int i = 0; i < g_hooks.count; ++i)
        if (g_hooks.records[i].target == target)
        {
            printf("[hook] %s skipped, 0x%llX is already hooked\n", name, (unsigned long long)target);
            return false;
        }

    if (!reserve_record())
        return false;

    prologue_t moved;

    if (!decode_prologue(target, REL32_SIZE, moved))
        return false;

    void* page = map_near(target, STUB_SIZE, PROT_ALL);

    if (!page)
    {
        printf("[hook] %s: no stub memory within reach of 0x%llX\n", name, (unsigned long long)target);
        return false;
    }

    if (!unprotect((uintptr_t)page, STUB_SIZE))
    {
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    uint8_t* const stub = (uint8_t*)page;
    size_t at = 0;
    const uintptr_t handler_address = (uintptr_t)handler;

    memcpy(stub + at, MID_ENTRY, sizeof(MID_ENTRY));
    at += sizeof(MID_ENTRY);
    memcpy(stub + at, &handler_address, sizeof(handler_address));
    at += sizeof(handler_address);
    memcpy(stub + at, MID_CALL, sizeof(MID_CALL));
    at += sizeof(MID_CALL);
    const size_t moved_address_at = at;
    at += sizeof(uintptr_t);
    memcpy(stub + at, MID_EXIT, sizeof(MID_EXIT));
    at += sizeof(MID_EXIT);

    const size_t moved_at = at;

    if (!relocate_prologue(name, target, stub + moved_at, moved))
    {
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    at += moved.size;
    write_jump(stub + at, (uintptr_t)(stub + at), target + moved.size, true);

    const uintptr_t moved_address = (uintptr_t)(stub + moved_at);
    memcpy(stub + moved_address_at, &moved_address, sizeof(moved_address));

    uint8_t patch[MAX_PROLOGUE];
    memset(patch, OP_NOP, moved.size);
    write_jump(patch, target, (uintptr_t)stub, false);

    if (!patch_code(target, patch, moved.size))
    {
        sceKernelMunmap(page, STUB_SIZE);
        return false;
    }

    g_hooks.records[g_hooks.count++] = { target, page, &g_mid_unused_slot };
    return true;
}

bool hook_mid(const char* name, uint64_t target, hook_mid_t handler)
{
    if (!name || !handler)
        return false;

    spin_lock(&g_hooks.lock);
    const bool ok = install_mid(name, target, handler);
    spin_unlock(&g_hooks.lock);

    return ok;
}

bool hook_function(const char* name, uint64_t target, void* detour, void** stub_slot)
{
    if (!name || !detour || !stub_slot)
        return false;

    spin_lock(&g_hooks.lock);
    const bool ok = install_hook(name, target, detour, stub_slot);
    spin_unlock(&g_hooks.lock);

    return ok;
}

bool hook_function_checked(const char* name, uint64_t target, const char* expect, void* detour, void** stub_slot)
{
    if (!name || !detour || !stub_slot)
        return false;

    pattern_t pattern;

    if (!pattern_parse(expect, pattern))
    {
        printf("[hook] %s skipped, bad pattern\n", name);
        return false;
    }

    if (!pattern_match((uintptr_t)target, pattern))
    {
        char found[3 * PATTERN_MAX];
        bytes_format((uintptr_t)target, pattern.size, found, sizeof(found));
        printf("[hook] %s at 0x%llX does not match this build, found %s\n", name, (unsigned long long)target, found);
        return false;
    }

    return hook_function(name, target, detour, stub_slot);
}

bool hook_pointer(const char* name, uint64_t slot, void* detour, void** original_slot)
{
    if (!name || !detour || !original_slot)
        return false;

    if (!valid_address(slot) || slot % sizeof(void*) || !readable(slot, sizeof(void*)))
    {
        if (slot)
            printf("[hook] %s skipped, bad address 0x%llX\n", name, (unsigned long long)slot);

        return false;
    }

    void* original;
    memcpy(&original, (const void*)slot, sizeof(original));

    if (original == detour)
    {
        printf("[hook] %s skipped, 0x%llX already points at the detour\n", name, (unsigned long long)slot);
        return false;
    }

    *original_slot = original;

    if (!patch_code(slot, &detour, sizeof(detour)))
    {
        *original_slot = nullptr;
        printf("[hook] %s skipped, the slot at 0x%llX cannot be written\n", name, (unsigned long long)slot);
        return false;
    }

    return true;
}

bool hook_import(const char* name, const void* function, void* detour, void** original_slot)
{
    const uintptr_t slot = import_slot(function);

    if (!slot)
    {
        printf("[hook] %s skipped, none of the game's %d import slots holds 0x%llX (%d still unbound)\n", name, import_slot_count(), (unsigned long long)(uintptr_t)function, import_slots_lazy());
        return false;
    }

    return hook_pointer(name, slot, detour, original_slot);
}

bool hook_kernel_import(const char* name, void* detour, void** original_slot)
{
    void* const kernel = find_kernel_symbol(name);

    if (kernel && import_slot(kernel))
        return hook_import(name, kernel, detour, original_slot);

    int copies = kernel ? 1 : 0;

    for (int index = 0; index < HOOK_SYMBOL_COPIES; ++index)
    {
        void* const address = find_symbol_nth(name, index);

        if (!address)
            break;

        if (address == kernel)
            continue;

        ++copies;

        if (import_slot(address))
            return hook_import(name, address, detour, original_slot);
    }

    if (!copies)
        printf("[hook] %s skipped, no loaded module exports %s\n", name, name);
    else
        printf("[hook] %s skipped, none of the game's %d import slots holds any of the %d copies of %s (%d still unbound)\n", name, import_slot_count(), copies, name,
            import_slots_lazy());

    return false;
}

void hook_release_all()
{
    spin_lock(&g_hooks.lock);

    if (g_hooks.count)
        sceKernelUsleep(DRAIN_US);

    for (int i = 0; i < g_hooks.count; ++i)
    {
        *g_hooks.records[i].slot = nullptr;
        sceKernelMunmap(g_hooks.records[i].page, STUB_SIZE);
    }

    codx_free(g_hooks.records);
    g_hooks.records = nullptr;
    g_hooks.capacity = 0;
    g_hooks.count = 0;
    spin_unlock(&g_hooks.lock);
}
