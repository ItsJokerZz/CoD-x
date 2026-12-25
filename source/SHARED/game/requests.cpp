#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/game/requests.hpp"

static constexpr int32_t OWNED_PER_DVAR = 20;
static constexpr size_t OWNED_TEXT = 256;
static constexpr size_t OWNED_NAME = 64;

void iw_request_publish(const char* name, const char* value)
{
    if (iw_dvar_find(name))
    {
        iw_set_dvar(name, value);
        return;
    }

    char text[IW_REQUEST_TEXT];

    if (snprintf(text, sizeof(text), "set %s \"%s\"\n", name, value) < (int)sizeof(text))
        iw_cbuf_add(text);
}

bool iw_request_take(uintptr_t* handle, const char* name, char* value, size_t size)
{
    if (!*handle)
        *handle = iw_dvar_find(name);

    if (!*handle || !iw_dvar_text(*handle, IW_DVAR_CURRENT, value, size) || !value[0])
        return false;

    iw_set_dvar(name, "");
    return true;
}

void iw_request_publish_owned(const char* format, const uint32_t* owned, int32_t count, int32_t* chunks)
{
    char name[OWNED_NAME];
    char value[OWNED_TEXT];
    const int32_t used_chunks = (count + OWNED_PER_DVAR - 1) / OWNED_PER_DVAR;

    for (int32_t chunk = 0; chunk < used_chunks; ++chunk)
    {
        const int32_t first = chunk * OWNED_PER_DVAR;
        size_t used = 0;
        value[0] = 0;

        for (int32_t i = first; i < count && i < first + OWNED_PER_DVAR; ++i)
            used += snprintf(value + used, sizeof(value) - used, "%s%x", used ? " " : "", owned[i]);

        snprintf(name, sizeof(name), format, chunk);
        iw_request_publish(name, value);
    }

    for (int32_t chunk = used_chunks; chunk < *chunks; ++chunk)
    {
        snprintf(name, sizeof(name), format, chunk);
        iw_request_publish(name, "");
    }

    *chunks = used_chunks;
}
