#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/errors.hpp"
#include "SHARED/game/fastfiles.hpp"

using com_error_t = void (*)(int code, const char* format, ...);
using sys_error_t = void (*)(const char* format, ...);

static constexpr size_t ERROR_TEXT = 1024;
static constexpr char ZONE_MISSING[] = "MENU_CONTENT_NOT_AVAILABLE";

static void* Com_Error_s = nullptr;
static void* Sys_Error_s = nullptr;

static void Com_Error_d(int code, const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    if (!strcmp(text, ZONE_MISSING))
        output_zone_failed(iw_fastfile_current());

    log_error("game", "Com_Error: %s (code %d, from +0x%llX)", text, code, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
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

    log_error("game", "Sys_Error: %s (from +0x%llX)", text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    log_flush();
    ((sys_error_t)Sys_Error_s)("%s", text);
}

bool iw_errors_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    const bool com = HOOK(Com_Error, base + g_iw->Com_Error);
    const bool sys = HOOK(Sys_Error, base + g_iw->Sys_Error);

    if (!com || !sys)
        log_warning("game", "game errors are not logged, the error functions could not be hooked");

    return com && sys;
}
