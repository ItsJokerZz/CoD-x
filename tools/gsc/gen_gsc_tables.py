import json
import os
import sys

FORMATS = ["", "u8", "u16", "u32", "switch", "u64", "vec", "u8_u32", "u8_u64", "endswitch", "locals"]
KINDS = ["gsc_function", "gsc_method", "csc_function", "csc_method"]
NO_PS4 = 0xFFFF


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    opcodes = json.load(open(os.path.join(here, "gsc_opcodes.json"), encoding="utf-8"))
    builtins = json.load(open(os.path.join(here, "ps4_builtins.json"), encoding="utf-8"))
    out_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "source", "TITLES", "T7", "maps", "gsc_tables.cpp")

    ops = []
    op_index = {}
    pc_values = {}
    for op in opcodes["ops"]:
        name = op["name"]
        operands = op.get("operands") or ""
        if operands not in FORMATS:
            raise SystemExit("unknown operand format %r" % operands)
        if name not in op_index:
            op_index[name] = len(ops)
            ops.append([name, operands, NO_PS4])
        index = op_index[name]
        ops[index][1] = operands
        for value in op["pc_v1c_values"]:
            pc_values[int(value)] = index
        if op["ps4_values"]:
            ops[index][2] = min(int(v) for v in op["ps4_values"])

    lines = ['#include "TITLES/T7/maps/gsc.hpp"', ""]
    lines.append("static const gsc_op_t OPS[] = {")
    for name, operands, ps4 in ops:
        lines.append("    { %s, %d, 0x%04X }," % (c_string(name), FORMATS.index(operands), ps4))
    lines.append("};")
    lines.append("")
    lines.append("static const gsc_pc_value_t PC_VALUES[] = {")
    for value in sorted(pc_values):
        lines.append("    { 0x%04X, %d }," % (value, pc_values[value]))
    lines.append("};")
    lines.append("")

    for kind in KINDS:
        table = {}
        for key, pair in builtins[kind].items():
            table[int(key, 16)] = (int(pair[0]), int(pair[1]))
        lines.append("static const gsc_builtin_t %s[] = {" % kind.upper())
        for hash_value in sorted(table):
            low, high = table[hash_value]
            lines.append("    { 0x%08Xu, %d, %d }," % (hash_value, low, high))
        lines.append("};")
        lines.append("")

    pc_only = {}
    for key, entry in builtins["pc_only"].items():
        ranges = []
        plugin = entry.get("plugin", {})
        for kind in KINDS:
            if kind in plugin:
                ranges.append((1, int(plugin[kind][0]), int(plugin[kind][1])))
            else:
                ranges.append((0, 0, 0))
        pc_only[int(key, 16)] = (entry["name"], ranges)
    lines.append("static const gsc_pc_only_t PC_ONLY[] = {")
    for hash_value in sorted(pc_only):
        name, ranges = pc_only[hash_value]
        cells = ", ".join("{ %s, %d, %d }" % ("true" if has else "false", low, high) for has, low, high in ranges)
        lines.append("    { 0x%08Xu, %s, { %s } }," % (hash_value, c_string(name), cells))
    lines.append("};")
    lines.append("")

    lines.append("const gsc_tables_t t7_gsc_tables = {")
    lines.append("    OPS, sizeof(OPS) / sizeof(OPS[0]),")
    lines.append("    PC_VALUES, sizeof(PC_VALUES) / sizeof(PC_VALUES[0]),")
    lines.append("    { " + ", ".join(kind.upper() for kind in KINDS) + " },")
    lines.append("    { " + ", ".join("sizeof(%s) / sizeof(%s[0])" % (kind.upper(), kind.upper()) for kind in KINDS) + " },")
    lines.append("    PC_ONLY, sizeof(PC_ONLY) / sizeof(PC_ONLY[0]),")
    lines.append("};")

    with open(out_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")
    print("%s: %d ops, %d PC values, %s builtins, %d PC-only" % (out_path, len(ops), len(pc_values),
        "/".join(str(len(builtins[k])) for k in KINDS), len(pc_only)))


if __name__ == "__main__":
    main()
