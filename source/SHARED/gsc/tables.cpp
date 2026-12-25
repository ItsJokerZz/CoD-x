#include "includes.hpp"
#include "SHARED/gsc/tables.hpp"
#include "SHARED/gsc/Console.h"
#include "SHARED/gsc/Names/Rows.h"

static constexpr int OPCODE_BASE = 0x1D;
static constexpr int OFFSET_SHIFT = 10;
static constexpr size_t NAMES_HEADER = 3 * sizeof(uint32_t);

static NameSet g_names;

static bool build_names(const uint8_t* names, const uint8_t* names_end, NameSet* out)
{
    const size_t size = (size_t)(names_end - names);

    if (size < NAMES_HEADER)
        return false;

    uint32_t counts[3];
    memcpy(counts, names, sizeof(counts));

    const size_t total = (size_t)counts[0] + counts[1] + counts[2];

    if (size < NAMES_HEADER + total * sizeof(uint16_t))
        return false;

    NameRow* const rows = (NameRow*)codx_malloc(sizeof(NameRow) * total);

    if (!rows)
        return false;

    const uint8_t* const ids = names + NAMES_HEADER;
    const char* text = (const char*)(ids + total * sizeof(uint16_t));
    const char* const end = (const char*)names_end;

    for (size_t i = 0; i < total; ++i)
    {
        uint16_t id;
        memcpy(&id, ids + i * sizeof(uint16_t), sizeof(id));

        if (text >= end)
        {
            codx_free(rows);
            return false;
        }

        rows[i].id = id;
        rows[i].name = text;
        text += strnlen(text, (size_t)(end - text)) + 1;
    }

    *out = {};
    out->functions = { rows, counts[0] };
    out->methods = { rows + counts[0], counts[1] };
    out->tokens = { rows + counts[0] + counts[1], counts[2] };
    return true;
}

bool iw_gsc_tables_register(Codename title, uint32_t token_strings, const uint8_t* names, const uint8_t* names_end)
{
    GscTitle table;

    table.title = title;
    table.platform = PS4;
    table.mode = Mode::MP;
    table.rows = Ops::Console;
    table.rowCount = sizeof(Ops::Console) / sizeof(Ops::Console[0]);
    table.base = OPCODE_BASE;
    table.names = &g_names;
    table.iw.known = true;
    table.iw.wideStrings = true;
    table.iw.shift = OFFSET_SHIFT;
    table.iw.strings = token_strings;

    if ((g_names.tokens.rows || build_names(names, names_end, &g_names)) && GscRegisterTitle(table))
        return true;

    log_warning("gsc", "the script tables could not be loaded, custom scripts are off");
    return false;
}
