#pragma once

#include "Op.h"
#include "../Titles.h"

struct OpTable {
    const OpRow*   rows       = nullptr;
    size_t         rowCount   = 0;
    int            base       = -1;
    const OpValue* values     = nullptr;
    size_t         valueCount = 0;
};

template <size_t N>
constexpr OpTable MakeOpTable(const OpRow (&rows)[N], int base)
{
    return { rows, N, base };
}

template <size_t N>
constexpr OpTable MakeOpTable(const OpValue (&values)[N])
{
    return { nullptr, 0, values[0].id, values, N };
}

inline OpTable GetOpTable(Codename c, Platform p, Mode m = Mode::MP)
{
    const GscTitle* const title = GscFindTitle(c, p, m);

    if (!title)
        return {};

    return { title->rows, title->rowCount, title->base, title->values, title->valueCount };
}

inline constexpr int OpEnd(const OpTable& table)
{
    return table.valueCount ? table.values[table.valueCount - 1].id + 1 : 256;
}

inline constexpr Op OpSlot(Codename c, Op op)
{
    if ((OpSet::SinceIW8 & OpSet::TitleBit(c)) == 0)
        return op;
    if (op == Op::GetBuiltinFunction)
        return Op::GetBuiltinMethod;
    if (op == Op::GetBuiltinMethod)
        return Op::GetBuiltinFunction;

    return op;
}

inline constexpr Op OpIn(const OpRow& row, Codename c, Platform p, Mode m)
{
    if ((row.titles & OpSet::TitleBit(c)) == 0 || (row.platforms & p) == 0 || (row.modes & ModeBit(m)) == 0)
        return Op::Count;

    return OpSlot(c, row.op);
}

inline int OpId(Codename c, Platform p, Op op, Mode m = Mode::MP)
{
    const OpTable table = GetOpTable(c, p, m);
    int id = table.base;

    for (size_t i = 0; i < table.valueCount; i++)
        if (table.values[i].op == op)
            return table.values[i].id;

    for (size_t i = 0; i < table.rowCount; i++) {
        const Op found = OpIn(table.rows[i], c, p, m);
        if (found == Op::Count)
            continue;
        if (found == op)
            return id;

        id++;
    }

    return -1;
}

inline Op OpAt(Codename c, Platform p, int id, Mode m = Mode::MP)
{
    const OpTable table = GetOpTable(c, p, m);
    int next = table.base;

    for (size_t i = 0; i < table.valueCount; i++)
        if (table.values[i].id == id)
            return table.values[i].op;

    for (size_t i = 0; i < table.rowCount; i++) {
        const Op found = OpIn(table.rows[i], c, p, m);
        if (found != Op::Count && next++ == id)
            return found;
    }

    return Op::Count;
}

inline bool HasOpcodes(Codename c, Platform p, Mode m = Mode::MP)
{
    return OpAt(c, p, GetOpTable(c, p, m).base, m) != Op::Count;
}

inline constexpr const char* OpName(Op op)
{
    return op < Op::Count ? g_opNames[(size_t)op] : "?";
}
