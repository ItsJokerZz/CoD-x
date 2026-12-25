#include "TITLES/T7/includes.hpp"

using to_string_t = const char* (*)(uintptr_t state, uint64_t value, uint64_t* length);

static constexpr int UI_ERRORS_MAX = 20;

static uintptr_t g_base = 0;
static volatile int g_ui_errors = 0;
static void* Lua_UiError_s = nullptr;

static uint32_t ui_error_number(const char* text)
{
    uint64_t hash = 5381;

    for (const signed char* at = (const signed char*)text; at && *at; ++at)
        hash = hash * 33 + (uint64_t)(int64_t)*at;

    return (uint32_t)hash % 100000u;
}

static void log_lines(const char* message)
{
    char line[400];
    size_t used = 0;

    for (const char* at = message;; ++at)
    {
        if (*at == '\n' || *at == 0)
        {
            line[used] = 0;

            if (used)
                log_info("lua", "  %s", line);

            used = 0;

            if (!*at)
                break;
        }
        else if (used + 1 < sizeof(line))
        {
            line[used++] = *at;
        }
    }
}

static uint64_t Lua_UiError_d(HOOK_ARGS)
{
    const char* message = nullptr;

    if (a1 && readable(a1 + LUA_STATE_TOP, LUA_STATE_BASE + sizeof(uint64_t) - LUA_STATE_TOP))
    {
        const uint64_t base = *(const uint64_t*)(a1 + LUA_STATE_BASE);
        const uint64_t top = *(const uint64_t*)(a1 + LUA_STATE_TOP);

        if (top >= base + 16)
            message = ((to_string_t)(g_base + t7_addr::lua::lua_tolstring))((uintptr_t)a1, top - 16, nullptr);
    }

    const int count = __sync_add_and_fetch(&g_ui_errors, 1);

    if (count <= UI_ERRORS_MAX)
    {
        const bool frontend = a1 == *(const uint64_t*)(g_base + t7_addr::lua::luaState);

        log_error("lua", "%s Error %u, last Lua file loaded: %s", frontend ? "UI" : "LobbyVM", ui_error_number(message ? message : ""), t7_lua_last_file());

        if (message)
        {
            log_lines(message);
            t7_lua_explain(message);
        }

        if (count == UI_ERRORS_MAX)
            log_warning("lua", "%d UI errors, the rest are not logged", UI_ERRORS_MAX);
    }

    return ((hook_passthrough_t)Lua_UiError_s)(HOOK_FORWARD);
}

void t7_lua_errors_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(Lua_UiError, g_base + t7_addr::lua::Lua_UiError))
        log_error("lua", "UI errors are not logged, the hook failed");
}
