#include "TITLES/T7/includes.hpp"

extern "C"
{
    __attribute__((visibility("hidden"), used)) volatile uint8_t codx_usercmd_pc = 0;
    __attribute__((visibility("hidden"), used)) void* codx_usercmd_full_s = nullptr;
    __attribute__((visibility("hidden"), used)) void* codx_usercmd_quick_s = nullptr;
    __attribute__((visibility("hidden"), used)) volatile uint8_t codx_host_usercmd_pc = 0;
    __attribute__((visibility("hidden"), used)) void* codx_host_usercmd_full_s = nullptr;
    __attribute__((visibility("hidden"), used)) void* codx_host_usercmd_quick_s = nullptr;
    __attribute__((visibility("hidden"), used)) void* codx_host_read_field = nullptr;
}

static void* SV_UserMove_s = nullptr;

#define CODX_USERCMD_ZERO_BIT                \
    "push %rax\n\t"                          \
    "push %rcx\n\t"                          \
    "push %rdx\n\t"                          \
    "push %r8\n\t"                           \
    "lea 0xE0(%rsp), %r8\n\t"                \
    "movl 0x1C(%r8), %eax\n\t"               \
    "cmpl 0x18(%r8), %eax\n\t"               \
    "jge 3f\n\t"                             \
    "movl 0x28(%r8), %ecx\n\t"               \
    "testb $7, %cl\n\t"                      \
    "jnz 2f\n\t"                             \
    "movq 0x8(%r8), %rdx\n\t"                \
    "movslq %eax, %rcx\n\t"                  \
    "movb $0, (%rdx,%rcx)\n\t"               \
    "leal 0(,%rax,8), %ecx\n\t"              \
    "incl %eax\n\t"                          \
    "movl %eax, 0x1C(%r8)\n\t"               \
    "2:\n\t"                                 \
    "incl %ecx\n\t"                          \
    "movl %ecx, 0x28(%r8)\n\t"               \
    "jmp 4f\n\t"                             \
    "3:\n\t"                                 \
    "movl $1, (%r8)\n\t"                     \
    "4:\n\t"                                 \
    "pop %r8\n\t"                            \
    "pop %rdx\n\t"                           \
    "pop %rcx\n\t"                           \
    "pop %rax\n\t"

#define CODX_HOST_SKIP_PC_FIELD              \
    "push %rax\n\t"                          \
    "push %rcx\n\t"                          \
    "push %rdx\n\t"                          \
    "push %rsi\n\t"                          \
    "push %rdi\n\t"                          \
    "push %r8\n\t"                           \
    "push %r9\n\t"                           \
    "push %r10\n\t"                          \
    "push %r11\n\t"                          \
    "sub $8, %rsp\n\t"                       \
    "mov %r15, %rdi\n\t"                     \
    "xor %esi, %esi\n\t"                     \
    "xor %edx, %edx\n\t"                     \
    "call *codx_host_read_field(%rip)\n\t"   \
    "add $8, %rsp\n\t"                       \
    "pop %r11\n\t"                           \
    "pop %r10\n\t"                           \
    "pop %r9\n\t"                            \
    "pop %r8\n\t"                            \
    "pop %rdi\n\t"                           \
    "pop %rsi\n\t"                           \
    "pop %rdx\n\t"                           \
    "pop %rcx\n\t"                           \
    "pop %rax\n\t"

extern "C" __attribute__((naked)) void codx_usercmd_full_d()
{
    __asm__ volatile(
        "cmpb $0, codx_usercmd_pc(%rip)\n\t"
        "je 1f\n\t"
        CODX_USERCMD_ZERO_BIT
        "movl 0xDC(%rsp), %esi\n\t"
        "1:\n\t"
        "jmp *codx_usercmd_full_s(%rip)\n\t");
}

extern "C" __attribute__((naked)) void codx_usercmd_quick_d()
{
    __asm__ volatile(
        "cmpb $0, codx_usercmd_pc(%rip)\n\t"
        "je 1f\n\t"
        CODX_USERCMD_ZERO_BIT
        "movl 0xDC(%rsp), %edi\n\t"
        "1:\n\t"
        "jmp *codx_usercmd_quick_s(%rip)\n\t");
}

extern "C" __attribute__((naked)) void codx_host_usercmd_full_d()
{
    __asm__ volatile(
        "cmpb $0, codx_host_usercmd_pc(%rip)\n\t"
        "je 1f\n\t"
        CODX_HOST_SKIP_PC_FIELD
        "1:\n\t"
        "jmp *codx_host_usercmd_full_s(%rip)\n\t");
}

extern "C" __attribute__((naked)) void codx_host_usercmd_quick_d()
{
    __asm__ volatile(
        "cmpb $0, codx_host_usercmd_pc(%rip)\n\t"
        "je 1f\n\t"
        CODX_HOST_SKIP_PC_FIELD
        "1:\n\t"
        "jmp *codx_host_usercmd_quick_s(%rip)\n\t");
}

static uint64_t SV_UserMove_d(HOOK_ARGS)
{
    codx_host_usercmd_pc = t7_host_pc_usercmds((const uint8_t*)a1) ? 1 : 0;

    const uint64_t result = ((hook_passthrough_t)SV_UserMove_s)(HOOK_FORWARD);

    codx_host_usercmd_pc = 0;

    return result;
}

void t7_usercmd_pc_format(bool on)
{
    codx_usercmd_pc = on ? 1 : 0;
}

bool t7_usercmd_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool full = HOOK(codx_usercmd_full, base + t7_addr::client::CL_WritePacket_fullField68);
    const bool quick = HOOK(codx_usercmd_quick, base + t7_addr::client::CL_WritePacket_quickField68);

    if (!full || !quick)
        log_warning("usercmd", "Moving on PC servers may not work, a hook failed.");

    return full && quick;
}

bool t7_usercmd_host_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    codx_host_read_field = (void*)(base + t7_addr::server::MSG_ReadDeltaKeyShort);

    const bool full = HOOK(codx_host_usercmd_full, base + t7_addr::server::SV_UserMove_fullField68);
    const bool quick = HOOK(codx_host_usercmd_quick, base + t7_addr::server::SV_UserMove_quickField68);
    const bool entry = full && quick && HOOK(SV_UserMove, base + t7_addr::server::SV_UserMove);

    if (!entry)
        log_warning("usercmd", "PC players may not be able to move in your match, a hook failed.");

    return entry;
}
