#include "TITLES/T7/includes.hpp"
#include "SHARED/gsc/Titles.h"
#include "SHARED/gsc/compile.hpp"
#include "TITLES/T7/gsc/compile.hpp"
#include "TITLES/T7/maps/gsc.hpp"

EMBED_FILE(t7_gsc_opcodes, "source/data/T7/gsc_opcodes.bin");

static OpValue* g_values = nullptr;
static size_t g_value_count = 0;

static bool register_tables()
{
    if (GscFindTitle(Codename::T7, PS4, Mode::MP))
        return true;

    const size_t bytes = (size_t)(t7_gsc_opcodes_end - t7_gsc_opcodes);
    const size_t count = bytes / 4;

    if (!count)
        return false;

    g_values = (OpValue*)codx_malloc(count * sizeof(OpValue));

    if (!g_values)
        return false;

    for (size_t i = 0; i < count; ++i)
    {
        const unsigned char* const row = t7_gsc_opcodes + i * 4;
        const uint16_t op = (uint16_t)(row[2] | (row[3] << 8));

        if (op >= (uint16_t)Op::Count)
        {
            codx_free(g_values);
            g_values = nullptr;
            return false;
        }

        g_values[i].id = (uint16_t)(row[0] | (row[1] << 8));
        g_values[i].op = (Op)op;
    }

    g_value_count = count;

    GscTitle title;

    title.title = Codename::T7;
    title.platform = PS4;
    title.mode = Mode::MP;
    title.values = g_values;
    title.valueCount = g_value_count;
    title.base = g_values[0].id;

    return GscRegisterTitle(title);
}

bool t7_gsc_compile(const char* name, const char* source, size_t length, uint8_t** out, size_t* out_size, char* error, size_t error_size)
{
    *out = nullptr;
    *out_size = 0;

    if (!register_tables())
    {
        snprintf(error, error_size, "%s: the BO3 script tables could not be set up", name);
        return false;
    }

    gsc_output_t compiled = {};

    if (!gsc_compile(name, source, length, &compiled, error, error_size))
        return false;

    codx_free(compiled.stack);
    *out = compiled.bytecode;
    *out_size = compiled.bytecode_size;
    return *out != nullptr && *out_size != 0;
}

bool t7_gsc_from_pc(uint8_t* buffer, size_t size, char* error, size_t error_size)
{
    return t7_gsc_convert(&t7_gsc_tables, buffer, size, error, error_size);
}
