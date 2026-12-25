#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"

using dvar_find_t = uintptr_t (*)(const char* name);

static constexpr int CHAIN_LIMIT = 4096;
static constexpr int COMMAND_LIMIT = 4096;
static constexpr size_t COMMAND_NAME = 8;
static constexpr size_t DOMAIN_COUNT = 0x0;
static constexpr size_t DOMAIN_MAX = 0x4;
static constexpr size_t DOMAIN_STRINGS = 0x8;
static constexpr size_t DOMAIN_MAX64 = 0x8;
static constexpr float COLOR_BYTE = 1.0f / 255.0f;
static constexpr float FLOAT_LIMIT = 3.402823466e+38f;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static const char* readable_text(const char* text)
{
    return text && readable((uintptr_t)text, 1) ? text : nullptr;
}

uintptr_t iw_dvar_find(const char* name)
{
    if (!name || !name[0])
        return 0;

    const uintptr_t dvar = ((dvar_find_t)(base() + g_iw->Dvar_FindVar))(name);

    return dvar && readable(dvar, IW_DVAR_SIZE) ? dvar : 0;
}

size_t iw_dvar_flags_at()
{
    return g_iw->dvar_hashed ? IW_DVAR_HASHED_FLAGS : IW_DVAR_FLAGS;
}

size_t iw_dvar_type_at()
{
    return g_iw->dvar_hashed ? IW_DVAR_HASHED_TYPE : IW_DVAR_TYPE;
}

const char* iw_dvar_name(uintptr_t dvar)
{
    if (g_iw->dvar_name)
        return g_iw->dvar_name(dvar);

    return readable_text(*(const char* const*)(dvar + IW_DVAR_NAME));
}

static int8_t dvar_type(uintptr_t dvar)
{
    return *(const int8_t*)(dvar + iw_dvar_type_at());
}

static const char* enum_name(uintptr_t domain, int32_t index)
{
    const int32_t count = *(const int32_t*)(domain + DOMAIN_COUNT);
    const uintptr_t names = *(const uintptr_t*)(domain + DOMAIN_STRINGS);

    if (index < 0 || index >= count || !names || !readable(names + (uintptr_t)index * sizeof(uintptr_t), sizeof(uintptr_t)))
        return nullptr;

    return readable_text(((const char* const*)names)[index]);
}

bool dvar_value_text(int8_t type, uintptr_t value, uintptr_t domain, char* out, size_t size)
{
    const float* const f = (const float*)value;

    switch (type)
    {
    case IW_DVAR_BOOL:
        snprintf(out, size, "%d", *(const uint8_t*)value ? 1 : 0);
        return true;
    case IW_DVAR_FLOAT:
        snprintf(out, size, "%g", (double)f[0]);
        return true;
    case IW_DVAR_VEC2:
        snprintf(out, size, "%g %g", (double)f[0], (double)f[1]);
        return true;
    case IW_DVAR_VEC3:
        snprintf(out, size, "%g %g %g", (double)f[0], (double)f[1], (double)f[2]);
        return true;
    case IW_DVAR_VEC4:
        snprintf(out, size, "%g %g %g %g", (double)f[0], (double)f[1], (double)f[2], (double)f[3]);
        return true;
    case IW_DVAR_INT:
        snprintf(out, size, "%i", (int)*(const int32_t*)value);
        return true;
    case IW_DVAR_ENUM:
    {
        const int32_t index = *(const int32_t*)value;
        const char* const name = enum_name(domain, index);

        if (name)
            snprintf(out, size, "%s", name);
        else
            snprintf(out, size, "%i", (int)index);

        return true;
    }
    case IW_DVAR_STRING:
    {
        const char* const text = readable_text(*(const char* const*)value);

        snprintf(out, size, "%s", text ? text : "");
        return true;
    }
    case IW_DVAR_COLOR:
    {
        const uint8_t* const bytes = (const uint8_t*)value;

        snprintf(out, size, "%g %g %g %g", (double)(bytes[0] * COLOR_BYTE), (double)(bytes[1] * COLOR_BYTE), (double)(bytes[2] * COLOR_BYTE), (double)(bytes[3] * COLOR_BYTE));
        return true;
    }
    case IW_DVAR_RGB:
    {
        const uint8_t* const bytes = (const uint8_t*)value;

        snprintf(out, size, "%g %g %g", (double)(bytes[0] * COLOR_BYTE), (double)(bytes[1] * COLOR_BYTE), (double)(bytes[2] * COLOR_BYTE));
        return true;
    }
    case DVAR_INT64:
        snprintf(out, size, "%lli", (long long)*(const int64_t*)value);
        return true;
    case DVAR_UINT64:
        snprintf(out, size, "%llu", (unsigned long long)*(const uint64_t*)value);
        return true;
    default:
        return false;
    }
}

bool iw_dvar_text(uintptr_t dvar, size_t slot, char* out, size_t size)
{
    if (!size)
        return false;

    out[0] = 0;

    if (!dvar)
        return false;

    if (g_iw->dvar_text && g_iw->dvar_text(dvar, slot, out, size))
        return true;

    return dvar_value_text(dvar_type(dvar), dvar + slot, dvar + IW_DVAR_DOMAIN_MIN, out, size);
}

bool iw_dvar_on(const char* name, bool fallback)
{
    char text[CONSOLE_INSPECT_VALUE];

    if (!iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, text, sizeof(text)))
        return fallback;

    return parse_bool_or(text, fallback);
}

static void float_domain(char* out, size_t size, float low, float high, int components)
{
    if (components)
    {
        if (low == -FLOAT_LIMIT && high == FLOAT_LIMIT)
            snprintf(out, size, "Domain is any %iD vector", components);
        else if (low == -FLOAT_LIMIT)
            snprintf(out, size, "Domain is any %iD vector with components %g or smaller", components, (double)high);
        else if (high == FLOAT_LIMIT)
            snprintf(out, size, "Domain is any %iD vector with components %g or bigger", components, (double)low);
        else
            snprintf(out, size, "Domain is any %iD vector with components from %g to %g", components, (double)low, (double)high);

        return;
    }

    if (low == -FLOAT_LIMIT && high == FLOAT_LIMIT)
        snprintf(out, size, "Domain is any number");
    else if (low == -FLOAT_LIMIT)
        snprintf(out, size, "Domain is any number %g or smaller", (double)high);
    else if (high == FLOAT_LIMIT)
        snprintf(out, size, "Domain is any number %g or bigger", (double)low);
    else
        snprintf(out, size, "Domain is any number from %g to %g", (double)low, (double)high);
}

void dvar_domain_text(int8_t type, uintptr_t domain, char* out, size_t size)
{
    const float low = *(const float*)domain;
    const float high = *(const float*)(domain + DOMAIN_MAX);
    const int32_t int_low = *(const int32_t*)domain;
    const int32_t int_high = *(const int32_t*)(domain + DOMAIN_MAX);

    out[0] = 0;

    switch (type)
    {
    case IW_DVAR_BOOL:
        snprintf(out, size, "Domain is 0 or 1");
        break;
    case IW_DVAR_FLOAT:
        float_domain(out, size, low, high, 0);
        break;
    case IW_DVAR_VEC2:
        float_domain(out, size, low, high, 2);
        break;
    case IW_DVAR_VEC3:
        float_domain(out, size, low, high, 3);
        break;
    case IW_DVAR_VEC4:
        float_domain(out, size, low, high, 4);
        break;
    case IW_DVAR_INT:
        if (int_low == INT32_MIN && int_high == INT32_MAX)
            snprintf(out, size, "Domain is any integer");
        else if (int_low == INT32_MIN)
            snprintf(out, size, "Domain is any integer %i or smaller", (int)int_high);
        else if (int_high == INT32_MAX)
            snprintf(out, size, "Domain is any integer %i or bigger", (int)int_low);
        else
            snprintf(out, size, "Domain is any integer from %i to %i", (int)int_low, (int)int_high);
        break;
    case IW_DVAR_ENUM:
    {
        const int32_t count = *(const int32_t*)(domain + DOMAIN_COUNT);
        size_t used = (size_t)snprintf(out, size, "Domain is one of the following:");

        for (int32_t i = 0; i < count && used < size; ++i)
        {
            const char* const name = enum_name(domain, i);
            const int wrote = snprintf(out + used, size - used, "\n  %2i: %s", (int)i, name ? name : "");

            if (wrote <= 0 || (size_t)wrote >= size - used)
                break;

            used += (size_t)wrote;
        }

        break;
    }
    case IW_DVAR_STRING:
        snprintf(out, size, "Domain is any text");
        break;
    case IW_DVAR_COLOR:
        snprintf(out, size, "Domain is any 4-component color, in RGBA format");
        break;
    case IW_DVAR_RGB:
        snprintf(out, size, "Domain is any 3-component color, in RGB format");
        break;
    case DVAR_INT64:
    {
        const int64_t wide_low = *(const int64_t*)domain;
        const int64_t wide_high = *(const int64_t*)(domain + DOMAIN_MAX64);

        if (wide_low == INT64_MIN && wide_high == INT64_MAX)
            snprintf(out, size, "Domain is any integer");
        else if (wide_low == INT64_MIN)
            snprintf(out, size, "Domain is any integer %lli or smaller", (long long)wide_high);
        else if (wide_high == INT64_MAX)
            snprintf(out, size, "Domain is any integer %lli or bigger", (long long)wide_low);
        else
            snprintf(out, size, "Domain is any integer from %lli to %lli", (long long)wide_low, (long long)wide_high);
        break;
    }
    case DVAR_UINT64:
    {
        const uint64_t wide_low = *(const uint64_t*)domain;
        const uint64_t wide_high = *(const uint64_t*)(domain + DOMAIN_MAX64);

        if (!wide_low && wide_high == UINT64_MAX)
            snprintf(out, size, "Domain is any integer");
        else if (!wide_low)
            snprintf(out, size, "Domain is any integer %llu or smaller", (unsigned long long)wide_high);
        else if (wide_high == UINT64_MAX)
            snprintf(out, size, "Domain is any integer %llu or bigger", (unsigned long long)wide_low);
        else
            snprintf(out, size, "Domain is any integer from %llu to %llu", (unsigned long long)wide_low, (unsigned long long)wide_high);
        break;
    }
    default:
        break;
    }
}

bool iw_dvar_describe(const char* name, console_detail_t* out)
{
    const uintptr_t dvar = iw_dvar_find(name);

    if (!dvar)
        return false;

    iw_dvar_text(dvar, IW_DVAR_CURRENT, out->value, sizeof(out->value));
    iw_dvar_text(dvar, IW_DVAR_LATCHED, out->latched, sizeof(out->latched));
    iw_dvar_text(dvar, IW_DVAR_RESET, out->reset, sizeof(out->reset));
    out->has_latched = strcmp(out->value, out->latched) != 0;
    dvar_domain_text(dvar_type(dvar), dvar + IW_DVAR_DOMAIN_MIN, out->domain, sizeof(out->domain));

    return true;
}

void iw_dvar_each(void (*each)(const char* name, void* user), void* user)
{
    const uintptr_t table = base() + g_iw->dvarHashTable;

    for (int bucket = 0; bucket < g_iw->dvar_hash_buckets; ++bucket)
    {
        uintptr_t dvar = *(const uintptr_t*)(table + (uintptr_t)bucket * sizeof(uintptr_t));

        for (int guard = 0; dvar && guard < CHAIN_LIMIT && readable(dvar, IW_DVAR_SIZE); ++guard)
        {
            const char* const name = iw_dvar_name(dvar);

            if (name && name[0])
                each(name, user);

            dvar = *(const uintptr_t*)(dvar + IW_DVAR_NEXT);
        }
    }
}

void iw_command_each(void (*each)(const char* name, void* user), void* user)
{
    uintptr_t command = *(const uintptr_t*)(base() + g_iw->cmd_functions);

    for (int guard = 0; command && guard < COMMAND_LIMIT && readable(command, COMMAND_NAME + sizeof(uintptr_t)); ++guard)
    {
        const char* const name = readable_text(*(const char* const*)(command + COMMAND_NAME));

        if (name && name[0])
            each(name, user);

        command = *(const uintptr_t*)command;
    }
}

struct command_search_t
{
    const char* name;
    bool        found;
};

static void match_command(const char* name, void* user)
{
    command_search_t* const search = (command_search_t*)user;

    if (!search->found && !strcasecmp(name, search->name))
        search->found = true;
}

bool iw_command_exists(const char* name)
{
    command_search_t search = { name, false };

    iw_command_each(match_command, &search);

    return search.found;
}
