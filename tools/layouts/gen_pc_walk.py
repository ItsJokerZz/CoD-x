import json
import sys

ASSET_TYPES = 128
ZONE_TYPES = 103
BLOCKS = 10
NONE = "PCWALK_NONE"
U64 = 0xFFFFFFFFFFFFFFFF

KINDS = {
    "xstring": "PCWALK_XSTRING",
    "pointer": "PCWALK_POINTER",
    "inline_array": "PCWALK_INLINE_ARRAY",
    "blob": "PCWALK_BLOB",
    "array": "PCWALK_ARRAY",
    "embedded": "PCWALK_EMBEDDED",
    "script_string": "PCWALK_SCRIPT_STRING",
    "side_effect": "PCWALK_SIDE_EFFECT",
}

RULES = {
    "inline_or_offset": "PCWALK_RULE_INLINE_OR_OFFSET",
    "inline_or_alias": "PCWALK_RULE_INLINE_OR_ALIAS",
    "asset": "PCWALK_RULE_ASSET",
    "inline_only": "PCWALK_RULE_INLINE_ONLY",
    "nonzero_inline": "PCWALK_RULE_NONZERO_INLINE",
    "always": "PCWALK_RULE_ALWAYS",
    "offset_only": "PCWALK_RULE_OFFSET_ONLY",
    "read": "PCWALK_RULE_READ",
}

OPS = {
    "add": "PCWALK_OP_ADD",
    "sub": "PCWALK_OP_SUB",
    "mul": "PCWALK_OP_MUL",
    "shl": "PCWALK_OP_SHL",
    "shr": "PCWALK_OP_SHR",
    "and": "PCWALK_OP_AND",
    "or": "PCWALK_OP_OR",
    "xor": "PCWALK_OP_XOR",
    "div": "PCWALK_OP_DIV",
}

TESTS = {
    "==": "PCWALK_TEST_EQ",
    "!=": "PCWALK_TEST_NE",
    "<u": "PCWALK_TEST_LT",
    "<=u": "PCWALK_TEST_LE",
    ">u": "PCWALK_TEST_GT",
    ">=u": "PCWALK_TEST_GE",
    "<s": "PCWALK_TEST_LT_SIGNED",
    "<=s": "PCWALK_TEST_LE_SIGNED",
    ">s": "PCWALK_TEST_GT_SIGNED",
    ">=s": "PCWALK_TEST_GE_SIGNED",
}

NAME_OFFSETS = {9: 0xF8, 22: 0x8, 87: 0x1B0}
NAME_OFFSETS_PS4 = {9: 0x120, 22: 0x8, 87: 0x1B0}
NO_NAME = {19, 24, 25, 26, 96}
WALKED = {"xstring", "pointer", "inline_array", "blob", "array", "embedded"}


class Problem(Exception):
    pass


class Generator(object):
    def __init__(self, catalog):
        self.catalog = catalog
        self.structs = catalog["struct_types"]
        self.order = list(self.structs)
        self.index = dict((name, i) for i, name in enumerate(self.order))
        self.types = []
        self.fields = []
        self.variants = []
        self.exprs = []
        self.tests = []
        self.lists = []
        self.roots = {}
        self.notes = []
        self.registered = {}

    def struct_index(self, name, where):
        if name not in self.index:
            raise Problem("%s: struct type %s is missing from the catalog" % (where, name))
        return self.index[name]

    def expr(self, x, where):
        if x is None:
            raise Problem("%s: missing expression" % where)
        if "const" in x:
            self.exprs.append(("PCWALK_OP_CONST", int(x["const"]) & U64, NONE, NONE, -1, 8))
            return len(self.exprs) - 1
        if "field" in x:
            f = x["field"]
            width = int(f["width"])
            if width not in (1, 2, 4, 8):
                raise Problem("%s: field width %d" % (where, width))
            base = -1 if f["base"] == "self" else self.struct_index(f["base"], where)
            self.exprs.append(("PCWALK_OP_FIELD", int(f["offset"]), NONE, NONE, base, width))
            return len(self.exprs) - 1
        if "param" in x:
            self.exprs.append(("PCWALK_OP_PARAM", int(x["param"]), NONE, NONE, -1, 8))
            return len(self.exprs) - 1
        if "address" in x or "unknown" in x:
            self.exprs.append(("PCWALK_OP_UNSUPPORTED", 0, NONE, NONE, -1, 8))
            return len(self.exprs) - 1
        if "op" in x:
            if x["op"] not in OPS:
                raise Problem("%s: unknown operator %s" % (where, x["op"]))
            a = self.expr(x["a"], where)
            b = self.expr(x["b"], where)
            self.exprs.append((OPS[x["op"]], 0, a, b, -1, 8))
            return len(self.exprs) - 1
        raise Problem("%s: unsupported expression %s" % (where, json.dumps(x)))

    def test(self, c, where):
        if "cmp" in c:
            if c["cmp"] not in TESTS:
                raise Problem("%s: unsupported comparison %s" % (where, c["cmp"]))
            a = self.expr(c["a"], where)
            b = self.expr(c["b"], where)
            self.tests.append((a, b, TESTS[c["cmp"]]))
            return len(self.tests) - 1
        if "all" in c or "any" in c:
            key = "all" if "all" in c else "any"
            first, count = self.test_list(c[key], where)
            self.tests.append((first, count, "PCWALK_TEST_ALL" if key == "all" else "PCWALK_TEST_ANY"))
            return len(self.tests) - 1
        if "not" in c:
            inner = self.test(c["not"], where)
            self.tests.append((inner, 0, "PCWALK_TEST_NOT"))
            return len(self.tests) - 1
        raise Problem("%s: unsupported condition %s" % (where, json.dumps(c)))

    def test_list(self, conds, where):
        items = [self.test(c, where) for c in (conds or [])]
        first = len(self.lists)
        self.lists.extend(items)
        return first, len(items)

    def slot(self, owner, f, spec, where):
        kind = f["kind"]
        if kind not in KINDS:
            raise Problem("%s: unsupported field kind %s" % (where, kind))
        offset = int(f["offset"])
        size = 0
        element_size = 0
        align = 1
        count = NONE
        size_expr = NONE
        target = -1
        asset = -1
        rule = "PCWALK_RULE_INLINE_OR_OFFSET"
        push = spec.get("push_block")
        if push is not None and not 0 <= int(push) < BLOCKS:
            raise Problem("%s: push block %s" % (where, push))
        if kind in ("xstring", "pointer", "inline_array", "blob"):
            name = spec.get("rule") or "inline_or_offset"
            if name not in RULES:
                raise Problem("%s: unknown pointer rule %s" % (where, name))
            rule = RULES[name]
        if spec.get("asset") is not None:
            asset = int(spec["asset"]["type"])
        if kind == "embedded":
            target = self.struct_index(spec["target"], where)
            size = spec.get("size") or self.structs[spec["target"]].get("size")
            if not size:
                raise Problem("%s: embedded %s has no size" % (where, spec["target"]))
            size = int(size)
            if offset + size > int(self.structs[owner]["size"]):
                self.notes.append("%s: embedded %s overflows %s" % (where, spec["target"], owner))
        elif kind == "array":
            target = self.struct_index(spec["element"], where)
            element_size = int(spec["element_size"])
            count = self.expr(spec.get("count_eval"), where) if spec.get("count_eval") is not None else NONE
        elif kind == "inline_array":
            target = self.struct_index(spec["element"], where)
            element_size = int(spec["element_size"])
            count = self.expr(spec.get("count_eval"), where) if spec.get("count_eval") is not None else NONE
            size_expr = self.expr(spec["size_eval"], where) if spec.get("size_eval") is not None else NONE
            align = int(spec.get("align") or 1)
        elif kind == "blob":
            if spec.get("size_eval") is None:
                self.notes.append("%s: blob without a size" % where)
            else:
                size_expr = self.expr(spec["size_eval"], where)
            align = int(spec.get("align") or 1)
        elif kind == "pointer":
            if spec.get("target") is not None:
                target = self.struct_index(spec["target"], where)
                align = int(spec.get("alloc_align") or self.structs[spec["target"]].get("align") or 1)
                if spec.get("size_eval") is not None:
                    size_expr = self.expr(spec["size_eval"], where)
                elif not self.structs[spec["target"]].get("size"):
                    raise Problem("%s: pointer to %s has no size" % (where, spec["target"]))
                if asset >= 0:
                    self.registered.setdefault(spec["target"], set()).add(asset)
        if count == NONE and kind in ("array", "inline_array"):
            self.notes.append("%s: array without a count" % where)
        cond_first, cond_count = self.test_list(spec.get("cond"), where)
        return [offset, size, element_size, align, count, size_expr, cond_first, 0, cond_count, 0, int(f["order"]), target, asset,
                KINDS[kind], rule, -1 if push is None else int(push), 1 if spec.get("alias_slot") else 0]

    def build(self):
        for name in self.order:
            s = self.structs[name]
            first = len(self.fields)
            rows = []
            for f in s["fields"]:
                where = "%s+0x%x(%s)" % (name, int(f["offset"]), f["kind"])
                row = self.slot(name, f, f, where)
                variants = f.get("variants") or []
                if variants:
                    row[7] = len(self.variants)
                    row[9] = len(variants)
                    for i, v in enumerate(variants):
                        self.variants.append(self.slot(name, f, v, "%s variant %d" % (where, i)))
                rows.append(row)
            self.fields.extend(rows)
            push = -1
            if s.get("block_pushed"):
                if s.get("block") is None:
                    raise Problem("%s: pushed block is missing" % name)
                push = int(s["block"])
            self.types.append((name, int(s.get("size") or 0), int(s.get("align") or 0), first, len(rows), push))
        for key, r in self.catalog["asset_roots"].items():
            t = int(key)
            if not 0 <= t < ASSET_TYPES:
                raise Problem("asset root type %d is out of range" % t)
            rule = r.get("rule") or "asset"
            if rule not in RULES:
                raise Problem("asset root %d: unknown pointer rule %s" % (t, rule))
            target = self.struct_index(r["target"], "asset root %d" % t)
            push = r.get("alloc_block")
            self.roots[t] = (r["name"], int(r.get("alloc_align") or 1), target, RULES[rule], -1 if push is None else int(push),
                             1 if r.get("alias_slot") else 0)
            self.registered.setdefault(r["target"], set()).add(t)
        for target, types in sorted(self.registered.items()):
            fields = self.structs[target]["fields"]
            for t in sorted(types):
                if t in NO_NAME:
                    continue
                offset = NAME_OFFSETS.get(t, 0)
                if not any(f["kind"] == "xstring" and int(f["offset"]) == offset for f in fields):
                    self.notes.append("asset type %d (%s): no xstring at the name offset 0x%x" % (t, target, offset))

    def text(self, source, symbol, platform):
        out = ['#include "TITLES/T7/maps/pcwalk.hpp"', ""]
        out.append("static const pcwalk_type_t TYPES[] = {")
        for name, size, align, first, count, push in self.types:
            out.append('    { "%s", %d, %d, %d, %d, %d },' % (name, size, align, first, count, push))
        out.append("};")
        out.append("")
        for label, rows in (("FIELDS", self.fields), ("VARIANTS", self.variants)):
            out.append("static const pcwalk_slot_t %s[] = {" % label)
            if not rows:
                rows = [[0, 0, 0, 1, NONE, NONE, 0, 0, 0, 0, 0, -1, -1, "PCWALK_SIDE_EFFECT", "PCWALK_RULE_INLINE_OR_OFFSET", -1, 0]]
            for row in rows:
                out.append("    { %s }," % ", ".join(str(v) for v in row))
            out.append("};")
            out.append("")
        out.append("static const pcwalk_expr_t EXPRS[] = {")
        for op, value, a, b, base, width in self.exprs or [("PCWALK_OP_CONST", 0, NONE, NONE, -1, 8)]:
            out.append("    { 0x%xull, %s, %s, %d, %s, %d }," % (value, a, b, base, op, width))
        out.append("};")
        out.append("")
        out.append("static const pcwalk_test_t TESTS[] = {")
        for a, b, op in self.tests or [(0, 0, "PCWALK_TEST_ALL")]:
            out.append("    { %d, %d, %s }," % (a, b, op))
        out.append("};")
        out.append("")
        out.append("static const uint32_t LISTS[] = {")
        items = self.lists or [0]
        for i in range(0, len(items), 16):
            out.append("    %s," % ", ".join(str(v) for v in items[i:i + 16]))
        out.append("};")
        out.append("")
        out.append("static const pcwalk_root_t ROOTS[PCWALK_ASSET_TYPES] = {")
        for t in range(ASSET_TYPES):
            r = self.roots.get(t)
            if r is None:
                out.append("    { nullptr, 1, -1, PCWALK_RULE_ASSET, -1, 0 },")
            else:
                out.append('    { "%s", %d, %d, %s, %d, %d },' % r)
        out.append("};")
        out.append("")
        names = [-1 if t in NO_NAME or t >= ZONE_TYPES else NAME_OFFSETS.get(t, 0) for t in range(ASSET_TYPES)]
        out.append("static const int16_t NAMES[PCWALK_ASSET_TYPES] = {")
        for i in range(0, ASSET_TYPES, 16):
            out.append("    %s," % ", ".join(str(v) for v in names[i:i + 16]))
        out.append("};")
        out.append("")
        out.append("const pcwalk_tables_t %s = {" % symbol)
        out.append("    TYPES, FIELDS, VARIANTS, EXPRS, TESTS, LISTS, ROOTS, NAMES,")
        out.append("    %d, %d, %d, %d, %d, %d," % (len(self.types), len(self.fields), len(self.variants), len(self.exprs), len(self.tests),
                                                    len(self.lists)))
        out.append('    "%s",' % source)
        out.append("    %s," % platform)
        out.append("};")
        return "\n".join(out) + "\n"


def main():
    args = [a for a in sys.argv[1:] if a != "--ps4"]
    ps4 = len(args) != len(sys.argv) - 1
    if len(args) != 2:
        print("usage: python -I gen_pc_walk.py [--ps4] <pc_all.json|ps4_all.json> <tables.cpp>")
        return 2
    sys.argv[1:] = args
    if ps4:
        NAME_OFFSETS.clear()
        NAME_OFFSETS.update(NAME_OFFSETS_PS4)
    with open(sys.argv[1], encoding="utf-8") as handle:
        catalog = json.load(handle)
    generator = Generator(catalog)
    try:
        generator.build()
    except Problem as problem:
        print("error: %s" % problem)
        return 1
    label = "ps4_all.json" if ps4 else "pc_all.json"
    source = label + ": %d types, %d fields, %d variants, %d roots" % (len(generator.types), len(generator.fields), len(generator.variants),
                                                                        len(generator.roots))
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as handle:
        handle.write(generator.text(source, "t7_pcwalk_ps4" if ps4 else "t7_pcwalk_pc", "PCWALK_PLATFORM_PS4" if ps4 else "PCWALK_PLATFORM_PC"))
    print("%s; %d expressions, %d tests, %d list entries written to %s" % (source, len(generator.exprs), len(generator.tests),
                                                                         len(generator.lists), sys.argv[2]))
    for note in generator.notes:
        print("note: %s" % note)
    return 0


if __name__ == "__main__":
    sys.exit(main())
