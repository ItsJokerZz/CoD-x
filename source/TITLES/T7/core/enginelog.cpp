#include "TITLES/T7/includes.hpp"

extern "C"
{
    __attribute__((visibility("hidden"), used)) void* codx_print_s = nullptr;
    __attribute__((visibility("hidden"), used)) void codx_print_log(const char* fmt, int level, int channel, void* ap, uintptr_t caller);
}

static constexpr char ENGINE_UNKNOWN_COMMAND[] = "Unknown command";
static char g_last_engine_line[LINES_LEN] = {};

static void engine_console_line(const char* fmt, void* ap)
{
    if (!fmt || !ap)
        return;

    char text[LINES_LEN];
    va_list list;

    memcpy(&list, ap, sizeof(list));
    vsnprintf(text, sizeof(text), fmt, list);

    size_t length = strlen(text);

    while (length && (text[length - 1] == '\n' || text[length - 1] == '\r' || text[length - 1] == ' '))
        text[--length] = 0;

    for (size_t i = 0; i < length; ++i)
        if (text[i] == '\n' || text[i] == '\r')
            text[i] = ' ';

    if (!length || !strcmp(text, g_last_engine_line))
        return;

    str_copy(g_last_engine_line, sizeof(g_last_engine_line), text);

    char shown[LINES_LEN];
    const bool plain = text[0] == '^' || !strncmp(text, ENGINE_UNKNOWN_COMMAND, sizeof(ENGINE_UNKNOWN_COMMAND) - 1);
    bool named = false;

    for (const char* at = text; *at && !named; ++at)
        named = !strncasecmp(at, "error", 5);

    snprintf(shown, sizeof(shown), "%s%s", plain ? "" : named ? CONSOLE_ERROR_COLOR : CONSOLE_ERROR_PREFIX, text);
    overlay_add_line_channel(shown, plain ? OVERLAY_CHANNEL_DONTFILTER : OVERLAY_CHANNEL_ERROR);
}

extern "C" void codx_print_log(const char* fmt, int level, int channel, void* ap, uintptr_t caller)
{
    engine_console_line(fmt, ap);
    log_engine_print(fmt, level, channel, ap);
    const uint64_t offset = (uint64_t)(caller - (uintptr_t)get_base_address());

    log_strict("engine", "raised from eboot+%llx", (unsigned long long)offset);

    if (offset == t7_addr::maps::Scr_ImportErrorReturn && t7_usermaps_linking_script())
        log_strict("engine", "while linking %s", t7_usermaps_linking_script());
}

extern "C" __attribute__((naked)) void codx_print_d()
{
    __asm__ volatile(
        "push %rbp\n\t"
        "mov %rsp, %rbp\n\t"
        "sub $0xE0, %rsp\n\t"
        "mov %rdi, 0(%rsp)\n\t"
        "mov %rsi, 8(%rsp)\n\t"
        "mov %rdx, 16(%rsp)\n\t"
        "mov %rcx, 24(%rsp)\n\t"
        "mov %r8, 32(%rsp)\n\t"
        "mov %r9, 40(%rsp)\n\t"
        "movups %xmm0, 48(%rsp)\n\t"
        "movups %xmm1, 64(%rsp)\n\t"
        "movups %xmm2, 80(%rsp)\n\t"
        "movups %xmm3, 96(%rsp)\n\t"
        "movups %xmm4, 112(%rsp)\n\t"
        "movups %xmm5, 128(%rsp)\n\t"
        "movups %xmm6, 144(%rsp)\n\t"
        "movups %xmm7, 160(%rsp)\n\t"
        "mov %rax, 208(%rsp)\n\t"
        "movl $32, 176(%rsp)\n\t"
        "movl $48, 180(%rsp)\n\t"
        "lea 16(%rbp), %rax\n\t"
        "mov %rax, 184(%rsp)\n\t"
        "mov %rsp, 192(%rsp)\n\t"
        "mov 24(%rsp), %rdi\n\t"
        "mov 16(%rsp), %esi\n\t"
        "mov 0(%rsp), %edx\n\t"
        "lea 176(%rsp), %rcx\n\t"
        "mov 8(%rbp), %r8\n\t"
        "call codx_print_log\n\t"
        "mov 0(%rsp), %rdi\n\t"
        "mov 8(%rsp), %rsi\n\t"
        "mov 16(%rsp), %rdx\n\t"
        "mov 24(%rsp), %rcx\n\t"
        "mov 32(%rsp), %r8\n\t"
        "mov 40(%rsp), %r9\n\t"
        "movups 48(%rsp), %xmm0\n\t"
        "movups 64(%rsp), %xmm1\n\t"
        "movups 80(%rsp), %xmm2\n\t"
        "movups 96(%rsp), %xmm3\n\t"
        "movups 112(%rsp), %xmm4\n\t"
        "movups 128(%rsp), %xmm5\n\t"
        "movups 144(%rsp), %xmm6\n\t"
        "movups 160(%rsp), %xmm7\n\t"
        "mov 208(%rsp), %rax\n\t"
        "mov %rbp, %rsp\n\t"
        "pop %rbp\n\t"
        "jmp *codx_print_s(%rip)\n\t");
}

bool t7_enginelog_install()
{
    return HOOK(codx_print, game_offset(t7_addr::console::Com_Error));
}
