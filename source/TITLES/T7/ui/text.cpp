#include "TITLES/T7/includes.hpp"

using to_string_t = const char* (*)(uint64_t state, uint64_t value, uint64_t length);
using text_width_t = double (*)(const char*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double);

static const uintptr_t TEXT_READS[] = {
    t7_addr::drawing::textLayout_toStringCall,
    t7_addr::drawing::textDrawA_toStringCall,
    t7_addr::drawing::textDrawB_toStringCall
};

static to_string_t g_to_string = nullptr;
static void* textWidth_s = nullptr;

static const char* to_string_or_empty(uint64_t state, uint64_t value, uint64_t length)
{
    const char* text = g_to_string(state, value, length);

    return text ? text : "";
}

static double textWidth_d(const char* text, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    if (!text)
        return 0.0;

    return ((text_width_t)textWidth_s)(text, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

bool t7_text_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    size_t patched = 0;

    g_to_string = (to_string_t)(base + t7_addr::lua::lua_tolstring);

    const bool hooked = HOOK(textWidth, base + t7_addr::drawing::textWidth);

    for (const uintptr_t read : TEXT_READS)
        if (patch_call(base + read, (uintptr_t)&to_string_or_empty))
            ++patched;

    if (!hooked || patched != sizeof(TEXT_READS) / sizeof(TEXT_READS[0]))
        log_warning("text", "Empty menu texts may show a UI error, a patch failed.");

    return hooked && patched == sizeof(TEXT_READS) / sizeof(TEXT_READS[0]);
}
