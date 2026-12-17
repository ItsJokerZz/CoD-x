#include "TITLES/IW6/includes.hpp"

using com_error_t = void (*)(int code, const char* format, ...);
using sys_error_t = void (*)(const char* format, ...);

static constexpr size_t ERROR_TEXT = 1024;

static void* Com_Error_s = nullptr;
static void* Sys_Error_s = nullptr;

static void Com_Error_d(int code, const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Com_Error code %d: %s (from +0x%llX)\n", code, text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    log_flush();
    ((com_error_t)Com_Error_s)(code, "%s", text);
}

static void Sys_Error_d(const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Sys_Error: %s (from +0x%llX)\n", text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    log_flush();
    ((sys_error_t)Sys_Error_s)("%s", text);
}

bool iw6_errors_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    const bool com = HOOK(Com_Error, base + iw6_addr::console::Com_Error);
    const bool sys = HOOK(Sys_Error, base + iw6_addr::console::Sys_Error);

    if (!com || !sys)
        printf("[game] game error logging could not be hooked (Com_Error %s, Sys_Error %s)\n", com ? "on" : "FAILED", sys ? "on" : "FAILED");

    return com && sys;
}
