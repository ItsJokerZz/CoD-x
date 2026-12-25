import argparse
import bisect
import json
import os
import struct
import sys
import time
import zlib
from collections import Counter, defaultdict

HEADER_SIZE = 0x248
MAGIC = b"TAff0000"
SECTION_SIZE = 0x800000
CHUNK_SIZE = 0x381B0
ZLIB_WINDOW_BITS = 12
FILE_TAIL = 0x50
FILE_ALIGN = 0x40
BLOCK_COUNT = 10
BLOCK_NAMES = ["TEMP", "RUNTIME_VIRTUAL", "RUNTIME_PHYSICAL", "DELAY_VIRTUAL", "DELAY_PHYSICAL", "VIRTUAL",
               "PHYSICAL", "STREAMER_RESERVE", "STREAMER", "MEMMAPPED"]
U64 = 0xFFFFFFFFFFFFFFFF
INLINE = U64
INLINE_ALIAS = U64 - 1
OFFSET_MASK = 0x0FFFFFFFFFFFFFFF
COUNT_LIMIT = 1 << 26
STRING_LIMIT = 1 << 20
NAME_LIMIT = 256
LIST_HEADER = 48
LIST_ENTRY = 16
ASSET_LIST_BLOCK = 5
TEMP_BLOCK = 0
TECHSET_TYPE = 8
TECHSET_STRUCT = "MaterialTechniqueSet"
TECHNIQUE_SLOTS = (16, 112)
HEADER_COMPRESSION = 13
HEADER_PLATFORM = 14
HEADER_ENCRYPTED = 15
HEADER_ZONE_SIZE = 0x90
HEADER_EXTERNAL_SIZE = 0x98
HEADER_MEMMAPPED = 0xA0
HEADER_BLOCK_SIZES = 0xA8
HEADER_NAME = 0xF8
HEADER_NAME_SIZE = 0x40
HEADER_SIGNATURE = 0x138
COMPRESSION_ZLIB = 1
PLATFORM_PC = 0
OUT_ZONE_NAME = "core_common-pc"
CORE_ORDER = ["core_common.ff", "core_patch.ff"]
MAP_PREFIXES = ("mp_", "zm_", "cp_")
LANGUAGE_PREFIXES = {"en", "fr", "de", "it", "es", "ru", "pl", "ja", "ko", "zh", "br", "ea", "po", "cz", "ar", "nl",
                     "pt", "tc", "sc", "fj", "ms", "ab", "tw", "cn"}
TABLE_VERSION = 4
STRING_LABEL = "$string"
ALIAS_LABEL = "$alias"
BLOB_LABEL = "$blob"
CELLS_LABEL = "$cells"
LIST_LABEL = "$list"
XANIM_STRUCT = "Asset_xanim"
XANIM_DELTA = "Asset_xanim_F0"
XANIM_DELTA_SIZE = 24
XANIM_NUMFRAMES = 0x20
XANIM_WIDE_FRAMES = 0x100
XANIM_LABEL = "$xanim"


def field_ref(offset, width):
    return {"field": {"base": "self", "offset": offset, "width": width}}


def times(n, offset, width=4):
    return {"op": "mul", "a": {"const": n}, "b": field_ref(offset, width)}


def name_field():
    return {"offset": 0, "kind": "xstring", "rule": "inline_or_offset", "align": 1}


def raw_blob(offset, size_eval, align):
    return {"offset": offset, "kind": "blob", "rule": "nonzero_inline", "size_eval": size_eval, "align": align}


def asset_struct(size, fields):
    return {"size": size, "align": 8, "block": 5, "block_pushed": True, "fields": fields}


EXTRA_ROOTS = {
    "7": {"name": "computeshaderset", "target": "Codx_computeshaderset"},
    "11": {"name": "sound_patch", "target": "Codx_sound_patch"},
    "37": {"name": "type37", "target": "Codx_type37"},
}

EXTRA_TYPES = {
    "Codx_computeshaderset": asset_struct(24, [
        name_field(),
        {"offset": 16, "kind": "inline_array", "rule": "nonzero_inline", "element": "Codx_computeshader_ptr", "element_size": 8,
         "count_eval": field_ref(8, 4), "align": 8},
    ]),
    "Codx_computeshader_ptr": {"size": 8, "fields": [
        {"offset": 0, "kind": "pointer", "rule": "inline_or_offset", "target": "Codx_computeshader", "alloc_align": 8},
    ]},
    "Codx_computeshader": {"size": 464, "align": 8, "fields": [
        name_field(),
        {"offset": 8, "kind": "xstring", "rule": "inline_or_offset", "align": 1},
        {"offset": 16, "kind": "array", "element": "Codx_computeshader_stage", "element_size": 56, "count_eval": {"const": 8}},
    ]},
    "Codx_computeshader_stage": {"size": 56, "fields": [
        raw_blob(8, field_ref(16, 4), 1),
        {"offset": 40, "kind": "inline_array", "rule": "nonzero_inline", "element": "MaterialArgument", "element_size": 16,
         "count_eval": field_ref(36, 4), "align": 8},
    ]},
    "Codx_sound_patch": asset_struct(24, [
        name_field(),
        raw_blob(16, times(4, 8), 4),
    ]),
    "Codx_type37": asset_struct(120, [
        name_field(),
        raw_blob(16, times(156, 8), 4),
        raw_blob(32, times(132, 24), 4),
        raw_blob(48, times(96, 40), 4),
        raw_blob(64, times(68, 56), 4),
        raw_blob(80, times(1176, 72), 4),
        raw_blob(96, times(332, 88), 4),
        raw_blob(112, times(132, 104), 4),
    ]),
}


ALLOC_ALIGN_FIXES = [("Asset_weapon", 24, 8)]


def extend_catalog(catalog):
    for struct_name, offset, align in ALLOC_ALIGN_FIXES:
        for f in catalog["struct_types"].get(struct_name, {}).get("fields", []):
            if f["offset"] == offset and f["kind"] == "pointer":
                f["alloc_align"] = align
    for key, root in EXTRA_ROOTS.items():
        if key not in catalog["asset_roots"]:
            entry = {"alloc_align": 8, "alloc_block": 0, "alias_slot": True, "rule": "asset"}
            entry.update(root)
            catalog["asset_roots"][key] = entry
    for name, s in EXTRA_TYPES.items():
        if name not in catalog["struct_types"]:
            for order, f in enumerate(s["fields"]):
                f.setdefault("order", order)
            catalog["struct_types"][name] = s
    return catalog


class WalkError(Exception):
    pass


def read_zone_file(path):
    with open(path, "rb") as fh:
        raw = fh.read()
    if len(raw) < HEADER_SIZE or raw[:8] != MAGIC:
        raise WalkError("%s is not a TAff0000 fastfile" % path)
    head = {
        "version": struct.unpack_from("<I", raw, 8)[0],
        "server": raw[12],
        "compression": raw[HEADER_COMPRESSION],
        "platform": raw[HEADER_PLATFORM],
        "encrypted": raw[HEADER_ENCRYPTED],
        "size": struct.unpack_from("<Q", raw, HEADER_ZONE_SIZE)[0],
        "external_size": struct.unpack_from("<Q", raw, HEADER_EXTERNAL_SIZE)[0],
        "memmapped_offset": struct.unpack_from("<Q", raw, HEADER_MEMMAPPED)[0],
        "block_size": list(struct.unpack_from("<10Q", raw, HEADER_BLOCK_SIZES)),
        "name": raw[HEADER_NAME:HEADER_NAME + HEADER_NAME_SIZE].split(b"\0")[0].decode("latin1"),
    }
    if head["encrypted"]:
        raise WalkError("%s is encrypted" % path)
    if head["compression"] not in (0, 1, 2):
        raise WalkError("%s uses unsupported compression %d" % (path, head["compression"]))
    pos = HEADER_SIZE
    parts = []
    records = 0
    pads = 0
    while pos + 16 <= len(raw):
        packed, unpacked, aligned, _ = struct.unpack_from("<IIII", raw, pos)
        if not packed and not unpacked and not aligned:
            break
        if not unpacked:
            pads += 1
            pos = (pos + SECTION_SIZE - 1) & ~(SECTION_SIZE - 1)
            continue
        if packed > aligned or pos + 16 + aligned > len(raw):
            raise WalkError("damaged block record at file offset 0x%x" % pos)
        chunk = raw[pos + 16:pos + 16 + packed]
        out = chunk if head["compression"] == 0 else zlib.decompress(chunk)
        if len(out) != unpacked:
            raise WalkError("block at 0x%x inflated to %d bytes, expected %d" % (pos, len(out), unpacked))
        parts.append(out)
        records += 1
        pos += 16 + aligned
    data = b"".join(parts)
    head["records"] = records
    head["pads"] = pads
    head["file_size"] = len(raw)
    return head, raw[:HEADER_SIZE], data


FD_EXT = ".fd"
FD_RECORD = 2 * HEADER_SIZE
FD_RECORD_SIZE = 0x28
VCDIFF_MAGIC = bytes((0xD6, 0xC3, 0xC4, 0x00))
OP_NOOP, OP_ADD, OP_RUN, OP_COPY = 0, 1, 2, 3


def vcdiff_code_table():
    table = [((OP_RUN, 0, 0), (OP_NOOP, 0, 0))]
    for size in [0] + list(range(1, 18)):
        table.append(((OP_ADD, size, 0), (OP_NOOP, 0, 0)))
    for mode in range(9):
        for size in [0] + list(range(4, 19)):
            table.append(((OP_COPY, size, mode), (OP_NOOP, 0, 0)))
    for mode in range(6):
        for add in range(1, 5):
            for copy in range(4, 7):
                table.append(((OP_ADD, add, 0), (OP_COPY, copy, mode)))
    for mode in range(6, 9):
        for add in range(1, 5):
            table.append(((OP_ADD, add, 0), (OP_COPY, 4, mode)))
    for mode in range(9):
        table.append(((OP_COPY, 4, mode), (OP_ADD, 1, 0)))
    if len(table) != 256:
        raise WalkError("VCDIFF code table has %d entries" % len(table))
    return table


VCDIFF_TABLE = vcdiff_code_table()


def vcdiff_varint(data, pos):
    value = 0
    for _ in range(10):
        c = data[pos]
        pos += 1
        value = (value << 7) | (c & 0x7F)
        if c < 0x80:
            return value, pos
    raise WalkError(".fd varint is too long")


def vcdiff_decode(delta, source, size):
    if delta[:4] != VCDIFF_MAGIC or delta[4] & 3:
        raise WalkError(".fd delta is not plain VCDIFF")
    out = bytearray(size)
    p = 5
    produced = 0
    while p < len(delta):
        indicator = delta[p]
        p += 1
        mode = indicator & 3
        seg_size = seg_pos = 0
        if mode == 3:
            raise WalkError(".fd window has both source and target segments")
        if mode:
            seg_size, p = vcdiff_varint(delta, p)
            seg_pos, p = vcdiff_varint(delta, p)
            if mode == 1 and indicator & 4:
                _, p = vcdiff_varint(delta, p)
        delta_length, p = vcdiff_varint(delta, p)
        delta_start = p
        target_length, p = vcdiff_varint(delta, p)
        if delta[p]:
            raise WalkError(".fd window compresses its sections")
        p += 1
        data_length, p = vcdiff_varint(delta, p)
        inst_length, p = vcdiff_varint(delta, p)
        addr_length, p = vcdiff_varint(delta, p)
        data = p
        inst = data + data_length
        addr = inst + inst_length
        inst_end = addr
        addr_end = addr + addr_length
        if addr_end != delta_start + delta_length:
            raise WalkError(".fd window sections do not add up")
        if mode == 1:
            segment = source[seg_pos:seg_pos + seg_size]
        elif mode == 2:
            segment = bytes(out[seg_pos:seg_pos + seg_size])
        else:
            segment = b""
        base = produced
        t = 0
        near = [0, 0, 0, 0]
        same = [0] * 768
        next_near = 0
        while inst < inst_end:
            halves = VCDIFF_TABLE[delta[inst]]
            inst += 1
            for kind, hsize, hmode in halves:
                if kind == OP_NOOP:
                    continue
                n = hsize
                if not n:
                    n, inst = vcdiff_varint(delta, inst)
                if kind == OP_ADD:
                    out[base + t:base + t + n] = delta[data:data + n]
                    data += n
                elif kind == OP_RUN:
                    out[base + t:base + t + n] = bytes([delta[data]]) * n
                    data += 1
                else:
                    here = seg_size + t
                    if hmode == 0:
                        address, addr = vcdiff_varint(delta, addr)
                    elif hmode == 1:
                        v, addr = vcdiff_varint(delta, addr)
                        address = here - v
                    elif hmode < 6:
                        v, addr = vcdiff_varint(delta, addr)
                        address = near[hmode - 2] + v
                    else:
                        address = same[(hmode - 6) * 256 + delta[addr]]
                        addr += 1
                    near[next_near] = address
                    next_near = (next_near + 1) & 3
                    same[address % 768] = address
                    if address < seg_size:
                        out[base + t:base + t + n] = segment[address:address + n]
                    else:
                        start = base + address - seg_size
                        if start + n <= base + t:
                            out[base + t:base + t + n] = out[start:start + n]
                        else:
                            for k in range(n):
                                out[base + t + k] = out[start + k]
                t += n
        if t != target_length:
            raise WalkError(".fd window decoded %d of %d bytes" % (t, target_length))
        p = addr_end
        if indicator & 8:
            p += 4
        produced += target_length
    if produced != size:
        raise WalkError(".fd produced %d bytes, the patched header declares %d" % (produced, size))
    return bytes(out)


def read_zone(path):
    head, raw_header, data = read_zone_file(path)
    delta_path = os.path.splitext(path)[0] + FD_EXT
    if not os.path.isfile(delta_path):
        return head, raw_header, data
    with open(delta_path, "rb") as fh:
        fd = fh.read()
    if len(fd) < FD_RECORD + FD_RECORD_SIZE or fd[HEADER_SIZE:2 * HEADER_SIZE] != raw_header:
        return head, raw_header, data
    delta_at = struct.unpack_from("<Q", fd, FD_RECORD)[0]
    patched_header = fd[:HEADER_SIZE]
    size = struct.unpack_from("<Q", patched_header, HEADER_ZONE_SIZE)[0]
    patched = vcdiff_decode(zlib.decompress(fd[delta_at:]), data, size)
    head = dict(head)
    head["size"] = size
    head["external_size"] = struct.unpack_from("<Q", patched_header, HEADER_EXTERNAL_SIZE)[0]
    head["block_size"] = list(struct.unpack_from("<10Q", patched_header, HEADER_BLOCK_SIZES))
    head["patched_by"] = os.path.basename(delta_path)
    return head, patched_header, patched


class StreamVM(object):
    def __init__(self, data, validate):
        self.data = data
        self.validate = validate
        self.pos = 0
        self.current = 0
        self.cursor = 0
        self.saved = [0] * BLOCK_COUNT
        self.stack = []
        self.delay = []
        self.delay_total = 0
        self.temp_high = 0
        self.file_bytes = [0] * BLOCK_COUNT
        self.string_bytes = 0
        self.strings = 0
        self.alias_slots = defaultdict(set)
        self.string_starts = defaultdict(set)
        self.ranges = defaultdict(list)
        self.places = None
        self.strings_map = None

    def read_file(self, n):
        if n < 0 or self.pos + n > len(self.data):
            raise WalkError("read of %d bytes at stream offset 0x%x runs past the end (0x%x)" % (n, self.pos, len(self.data)))
        out = self.data[self.pos:self.pos + n]
        self.pos += n
        return out

    def note_temp(self):
        if self.current == 0 and self.cursor > self.temp_high:
            self.temp_high = self.cursor

    def push(self, block):
        if block == 9:
            block = self.current
        entry = self.current
        if block != self.current:
            self.saved[self.current] = self.cursor
            self.current = block
            self.cursor = self.saved[block]
            self.saved[block] = 0
        self.stack.append((entry, self.cursor))

    def pop(self):
        if not self.stack:
            raise WalkError("stream stack underflow")
        entry, pos = self.stack.pop()
        if self.current == 0:
            self.cursor = pos
        value = self.cursor
        if entry != self.current:
            self.saved[self.current] = value
            self.current = entry
            self.cursor = self.saved[entry]
            self.saved[entry] = 0

    def alloc(self, align):
        mask = (align or 1) - 1
        self.cursor = (self.cursor + mask) & ~mask
        self.note_temp()
        return (self.current, self.cursor)

    def place(self, where, size, label=None):
        size &= 0xFFFFFFFF
        if self.validate:
            self.ranges[where[0]].append((where[1], where[1] + size))
        if self.places is not None:
            self.places.append((where[0], where[1], size, label))

    def advance(self, n):
        self.cursor += n
        self.note_temp()

    def load_stream(self, at, size):
        size &= 0xFFFFFFFF
        if not at or not size:
            return True, None
        b = self.current
        if b in (0, 5, 6):
            out = self.read_file(size)
            self.file_bytes[b] += size
            self.advance(size)
            return True, out
        if b in (1, 2):
            self.advance(size)
            return False, bytes(size)
        if b in (3, 4):
            self.delay.append(size)
            self.delay_total += size
            self.advance(size)
            return False, None
        if b == 7:
            return False, None
        if b == 8:
            self.advance(size)
            return False, None
        self.advance(size)
        return True, None

    def xstring(self):
        start = self.alloc(1)
        end = self.data.find(b"\0", self.pos)
        if end < 0:
            raise WalkError("string at stream offset 0x%x has no terminator" % self.pos)
        n = end + 1 - self.pos
        if n > STRING_LIMIT:
            raise WalkError("string of %d bytes at stream offset 0x%x" % (n, self.pos))
        text = self.data[self.pos:end]
        self.pos = end + 1
        self.string_bytes += n
        self.strings += 1
        if self.validate:
            self.string_starts[start[0]].add(start[1])
        if self.strings_map is not None and n <= NAME_LIMIT:
            self.strings_map[(start[0] << 60) | start[1]] = text
        self.place(start, n, STRING_LABEL)
        self.advance(n)
        return text

    def insert_pointer(self):
        entry = self.current
        if self.current == 5:
            base = self.cursor
        else:
            self.saved[self.current] = self.cursor
            self.current = 5
            base = self.saved[5]
            self.saved[5] = 0
        slot = (base + 7) & ~7
        self.stack.append((entry, base))
        self.cursor = slot + 8
        self.pop()
        if self.validate:
            self.alias_slots[5].add(slot)
        self.place((5, slot), 8, ALIAS_LABEL)
        return slot

    def positions(self):
        out = list(self.saved)
        out[self.current] = self.cursor
        return out

    def snapshot(self):
        return {"pos": self.pos, "current": self.current, "cursor": self.cursor, "saved": list(self.saved),
                "stack": [[a, b] for a, b in self.stack], "delay": len(self.delay), "delay_bytes": self.delay_total,
                "temp_high": self.temp_high}

    def restore(self, snap):
        self.pos = snap["pos"]
        self.current = snap["current"]
        self.cursor = snap["cursor"]
        self.saved = list(snap["saved"])
        self.stack = [(a, b) for a, b in snap["stack"]]
        self.delay = [0] * snap["delay"]
        self.delay_total = snap["delay_bytes"]
        self.temp_high = snap["temp_high"]


def u_at(data, off, width):
    if off < 0 or off + width > len(data):
        raise WalkError("field read at +0x%x (%d bytes) outside a %d-byte struct" % (off, width, len(data)))
    return int.from_bytes(data[off:off + width], "little")


def signed(value, width):
    bits = 8 * width
    value &= (1 << bits) - 1
    return value - (1 << bits) if value >> (bits - 1) else value


def shift(where, delta):
    if where is None:
        return None
    return (where[0], where[1] + delta)


def shift_pos(spos, delta):
    if spos is None:
        return None
    return spos + delta


def unpack_offset(value):
    v = (value - 1) & U64
    return v >> 60, v & OFFSET_MASK


def pack_offset(block, off):
    return (((block << 60) | off) + 1) & U64


class Walker(object):
    def __init__(self, catalog, head, data, validate=False, record=False):
        self.catalog = catalog
        self.types = catalog["struct_types"]
        self.roots = catalog["asset_roots"]
        self.head = head
        self.validate = validate
        self.record = record
        self.vm = StreamVM(data, validate)
        self.instances = []
        self.context = []
        self.asset_index = None
        self.asset_type = None
        self.asset_counts = Counter()
        self.asset_inline = Counter()
        self.asset_refs = Counter()
        self.type_counts = Counter()
        self.offsets = Counter()
        self.offset_refs = []
        self.offset_bad = []
        self.script_strings = []
        self.script_string_uses = 0
        self.list_info = {}
        self.list_spos = None
        self.slots = None
        self.techset_records = None
        self.techset_rec = None
        self.asset_name = None
        self.techset_name = None
        self.techsets = None
        self.delay_start = None
        self.end_pos = None

    def where(self):
        parts = []
        for name, off, kind in self.context:
            parts.append("%s+0x%x(%s)" % (name, off, kind) if off is not None else name)
        return " / ".join(parts)

    def fail(self, text):
        raise WalkError(text)

    def lookup(self, base):
        if base == "self":
            return self.instances[-1][1]
        for name, data, _, _, _ in reversed(self.instances):
            if name == base:
                return data
        self.fail("no enclosing %s instance for a field reference" % base)

    def eval(self, x):
        if x is None:
            self.fail("missing expression")
        if "const" in x:
            return x["const"] & U64, 8
        if "field" in x:
            f = x["field"]
            data = self.lookup(f["base"])
            if data is None:
                self.fail("field reference into %s, whose bytes were never read" % f["base"])
            return u_at(data, f["offset"], f["width"]), f["width"]
        if "op" in x:
            a, _ = self.eval(x["a"])
            b, _ = self.eval(x["b"])
            op = x["op"]
            if op == "add":
                v = a + b
            elif op == "sub":
                v = a - b
            elif op == "mul":
                v = a * b
            elif op == "shl":
                v = a << (b & 63)
            elif op == "shr":
                v = a >> (b & 63)
            elif op == "and":
                v = a & b
            elif op == "or":
                v = a | b
            elif op == "xor":
                v = a ^ b
            elif op == "div":
                v = a // b if b else 0
            else:
                self.fail("unknown operator %s" % op)
            return v & U64, 8
        if "param" in x:
            for _, _, extra, _, _ in reversed(self.instances):
                if extra is not None and x["param"] in extra:
                    return extra[x["param"]] & U64, 8
            self.fail("parameter %d is not available" % x["param"])
        self.fail("unsupported expression %s" % json.dumps(x))

    def test(self, c):
        if "cmp" in c:
            a, wa = self.eval(c["a"])
            b, wb = self.eval(c["b"])
            op = c["cmp"]
            if op in ("==", "!="):
                mask = (1 << (8 * min(wa, wb))) - 1
                same = (a & mask) == (b & mask)
                return same if op == "==" else not same
            if op.endswith("s"):
                a = signed(a, wa)
                b = signed(b, wb)
            return {"<": a < b, "<=": a <= b, ">": a > b, ">=": a >= b}[op[:-1]]
        if "all" in c:
            return all(self.test(x) for x in c["all"])
        if "any" in c:
            return any(self.test(x) for x in c["any"])
        if "not" in c:
            return not self.test(c["not"])
        self.fail("unsupported condition %s" % json.dumps(c))

    def holds(self, conds):
        for c in conds or []:
            if not self.test(c):
                return False
        return True

    def check_offset(self, value, kind, spos, target=None):
        block, off = unpack_offset(value)
        if block >= BLOCK_COUNT:
            self.fail("slot value 0x%x names block %d" % (value, block))
        if self.validate:
            limit = self.head["block_size"][block]
            if off >= limit:
                self.offset_bad.append((kind, hex(value), self.asset_index, self.where()))
                self.fail("slot value 0x%x is not a valid packed offset (block %d, offset 0x%x, block size 0x%x)" % (
                    value, block, off, limit))
            forward = off >= self.vm.positions()[block]
            self.offset_refs.append((kind, block, off, forward, value, self.asset_index, self.where()))
        if self.record and self.slots is not None:
            if spos is None:
                self.fail("packed offset 0x%x in a struct whose bytes are not in the stream" % value)
            self.slots.append((spos, value, kind, target))

    def validate_offsets(self):
        ranges = {}
        for b, items in self.vm.ranges.items():
            items.sort()
            ranges[b] = ([s for s, e in items], items)
        for kind, block, off, forward, value, index, where in self.offset_refs:
            if kind == "alias":
                ok = off in self.vm.alias_slots.get(block, ())
            elif kind == "string":
                ok = off in self.vm.string_starts.get(block, ())
            else:
                ok = False
                r = ranges.get(block)
                if r:
                    i = bisect.bisect_right(r[0], off) - 1
                    if i >= 0:
                        s, e = r[1][i]
                        ok = s <= off < e or s == off
            tag = ("forward " if forward else "") + ("hit" if ok else "miss")
            self.offsets[(kind, tag)] += 1
            if not ok:
                self.offset_bad.append((kind, hex(value), index, where))

    def resolve_string(self, value):
        if self.vm.strings_map is None:
            return None
        block, off = unpack_offset(value)
        text = self.vm.strings_map.get((block << 60) | off)
        return None if text is None else text

    def read_into(self, size, label, align=None):
        vm = self.vm
        if align is not None:
            vm.alloc(align)
        where = (vm.current, vm.cursor)
        ok, data = vm.load_stream(1, size)
        vm.place(where, size, label)
        if size and (not ok or data is None):
            self.fail("%s in block %d is not visible" % (label, vm.current))
        return data or b""

    def xanim_indices(self, numframes, n):
        self.read_into(2 * n + 2 if numframes >= XANIM_WIDE_FRAMES else n + 1, XANIM_LABEL)

    def xanim_delta(self):
        parts = self.lookup(XANIM_STRUCT)
        numframes = u_at(parts, XANIM_NUMFRAMES, 2)
        delta = self.read_into(XANIM_DELTA_SIZE, XANIM_DELTA)
        self.type_counts[XANIM_DELTA] += 1
        for slot, frame0, step in ((0, 12, None), (8, 4, 4), (16, 8, 8)):
            if not u_at(delta, slot, 8):
                continue
            head = self.read_into(8, XANIM_LABEL, 8)
            n = u_at(head, 0, 2)
            if not n:
                self.read_into(frame0, XANIM_LABEL)
                continue
            if step is None:
                frames = self.read_into(32, XANIM_LABEL)
                self.xanim_indices(numframes, n)
                if u_at(frames, 24, 8):
                    small = head[2]
                    self.read_into((3 if small else 6) * (n + 1), XANIM_LABEL, 1 if small else 4)
            else:
                frames = self.read_into(8, XANIM_LABEL)
                self.xanim_indices(numframes, n)
                if u_at(frames, 0, 8):
                    self.read_into(step * (n + 1), XANIM_LABEL, 4)

    def load_struct(self, name, at, data=None, extra=None, where=None, spos=None):
        if name == XANIM_DELTA and at:
            self.xanim_delta()
            return
        if name == TECHSET_STRUCT and at and self.techset_records is not None and self.techset_rec is None:
            self.record_techset(extra)
            return
        self.load_struct_body(name, at, data, extra, where, spos)

    def record_techset(self, extra):
        vm = self.vm
        rec = {"asset": self.asset_index, "nested": bool(self.instances), "spos": vm.pos, "places": [], "slots": []}
        saved = (vm.places, self.slots, self.script_string_uses, self.type_counts)
        vm.places = rec["places"]
        self.slots = rec["slots"]
        self.script_string_uses = 0
        self.type_counts = Counter()
        self.techset_rec = rec
        try:
            self.load_struct_body(TECHSET_STRUCT, 1, None, extra, None, None)
        finally:
            vm.places, self.slots = saved[0], saved[1]
            types = self.type_counts
            uses = self.script_string_uses
            self.script_string_uses, self.type_counts = saved[2], saved[3]
            self.techset_rec = None
        root = rec["places"][0]
        struct_bytes = self.vm.data[rec["spos"]:rec["spos"] + TECHNIQUE_SLOTS[1]]
        rec.update({"epos": vm.pos, "places": [list(p) for p in rec["places"][1:]], "slots": [list(s) for s in rec["slots"]],
                    "root_block": root[0], "name": text_of(self.techset_name),
                    "stub": not any(struct_bytes[TECHNIQUE_SLOTS[0]:TECHNIQUE_SLOTS[1]]),
                    "script_strings": uses, "types": dict(types)})
        self.techset_records.append(rec)

    def load_struct_body(self, name, at, data, extra, where, spos):
        s = self.types.get(name)
        if s is None:
            self.fail("struct type %s is missing from the catalog" % name)
        if at:
            where = (self.vm.current, self.vm.cursor)
            spos = self.vm.pos if self.vm.current in (0, 5, 6) else None
            ok, data = self.vm.load_stream(1, s["size"])
            self.vm.place(where, s["size"], name)
            if not ok:
                return
            if data is None:
                self.fail("%s was placed in block %d, whose bytes this walker cannot see" % (name, self.vm.current))
        self.type_counts[name] += 1
        self.instances.append((name, data, extra, where, spos))
        pushed = s.get("block_pushed")
        if pushed:
            self.vm.push(s["block"])
        if name == TECHSET_STRUCT:
            self.techset_name = None
        self.fields(name, s, data, where, spos)
        if name == TECHSET_STRUCT and self.techsets is not None:
            stub = not any(data[TECHNIQUE_SLOTS[0]:TECHNIQUE_SLOTS[1]])
            self.techsets.append((self.techset_name, stub, len(self.instances) == 1, self.asset_index))
        if pushed:
            self.vm.pop()
        self.instances.pop()

    def fields(self, name, s, data, where, spos):
        for f in s["fields"]:
            kind = f["kind"]
            if kind in ("side_effect", "script_string"):
                if kind == "script_string" and self.holds(f.get("cond")):
                    self.script_string_uses += 1
                continue
            spec = f
            if f.get("variants"):
                spec = None
                for v in f["variants"]:
                    if self.holds(v.get("cond")):
                        spec = dict(v)
                        spec["offset"] = f["offset"]
                        spec["kind"] = kind
                        break
                if spec is None:
                    continue
            elif not self.holds(f.get("cond")):
                continue
            self.context.append((name, f["offset"], kind))
            self.field(name, spec, data, where, spos)
            self.context.pop()

    def slot_action(self, rule, value):
        if value == 0:
            return None
        if rule == "asset":
            return "inline" if value in (INLINE, INLINE_ALIAS) else "alias"
        if rule in ("inline_or_offset", "inline_or_alias"):
            if value == INLINE:
                return "inline"
            return "alias" if rule == "inline_or_alias" else "offset"
        if rule == "inline_only":
            return "inline" if value == INLINE else "ignored"
        if rule in ("nonzero_inline", "always"):
            return "inline"
        if rule == "offset_only":
            return "offset"
        self.fail("unknown pointer rule %s" % rule)

    def with_push(self, f, fn):
        pb = f.get("push_block")
        if pb is None:
            return fn()
        self.vm.push(pb)
        try:
            return fn()
        finally:
            self.vm.pop()

    def count_of(self, f):
        if f.get("count_eval") is None:
            self.fail("array without a count")
        count = self.eval(f["count_eval"])[0] & 0xFFFFFFFF
        if count > COUNT_LIMIT:
            self.fail("element count %d is not plausible" % count)
        return count

    def note_name(self, owner, off, text):
        if off != 0:
            return
        if len(self.instances) == 1 and self.asset_name is None:
            self.asset_name = text
        if owner == TECHSET_STRUCT:
            self.techset_name = text

    def field(self, owner, f, data, where, spos):
        kind = f["kind"]
        off = f["offset"]
        if kind == "embedded":
            sub = data[off:off + f["size"]]
            if len(sub) != f["size"]:
                self.fail("embedded %s does not fit" % f["target"])
            self.with_push(f, lambda: self.load_struct(f["target"], 0, sub, None, shift(where, off), shift_pos(spos, off)))
            return
        if kind == "array":
            count = self.count_of(f)
            es = f["element_size"]
            if off + count * es > len(data):
                self.fail("embedded array of %d x %d bytes at +0x%x overflows %s" % (count, es, off, owner))

            def run_array():
                for i in range(count):
                    self.load_struct(f["element"], 0, data[off + i * es:off + (i + 1) * es], {1: count},
                                     shift(where, off + i * es), shift_pos(spos, off + i * es))
            self.with_push(f, run_array)
            return
        value = u_at(data, off, 8)
        rule = f.get("rule") or "inline_or_offset"
        action = self.slot_action(rule, value)
        if action is None or action == "ignored":
            return
        if action in ("offset", "alias"):
            if kind == "xstring":
                self.check_offset(value, "string", shift_pos(spos, off))
                self.note_name(owner, off, self.resolve_string(value))
            elif action == "alias":
                self.check_offset(value, "alias", shift_pos(spos, off))
            else:
                self.check_offset(value, "data", shift_pos(spos, off), f.get("target") or f.get("element"))
            if self.validate and f.get("asset") is not None and where is not None:
                self.vm.alias_slots[where[0]].add(where[1] + off)
            return
        if kind == "xstring":
            text = self.with_push(f, self.vm.xstring)
            self.note_name(owner, off, text)
            return
        if kind == "pointer":
            target = f.get("target")
            if target is None:
                self.fail("inline value in an offset-only pointer")
            align = f.get("alloc_align") or self.types[target].get("align") or 1

            def run_pointer():
                self.vm.alloc(align)
                if value == INLINE_ALIAS and f.get("alias_slot"):
                    self.vm.insert_pointer()
                self.load_struct(target, 1)
            self.with_push(f, run_pointer)
            if self.validate and f.get("asset") is not None and where is not None:
                self.vm.alias_slots[where[0]].add(where[1] + off)
            return
        if kind == "inline_array":
            count = self.count_of(f)
            es = f["element_size"]
            elem = f["element"]
            et = self.types.get(elem)
            if et is None:
                self.fail("element type %s is missing" % elem)

            def run_inline_array():
                start = self.vm.alloc(f.get("align") or 1)
                size = self.eval(f["size_eval"])[0] if f.get("size_eval") else count * es
                blob_pos = self.vm.pos
                ok, blob = self.vm.load_stream(1, size)
                self.vm.place(start, size, elem)
                if ok and et["fields"] and size:
                    if blob is None:
                        self.fail("array of %s in block %d is not visible" % (elem, self.vm.current))
                    if count * es > len(blob):
                        self.fail("array of %d x %d bytes does not fit its %d-byte read" % (count, es, len(blob)))
                    in_file = start[0] in (0, 5, 6)
                    for i in range(count):
                        self.load_struct(elem, 0, blob[i * es:(i + 1) * es], {1: count}, (start[0], start[1] + i * es),
                                         blob_pos + i * es if in_file else None)
                elif ok:
                    self.type_counts[elem] += count
            self.with_push(f, run_inline_array)
            return
        if kind == "blob":
            def run_blob():
                start = self.vm.alloc(f.get("align") or 1)
                size = self.eval(f["size_eval"])[0] & 0xFFFFFFFF
                self.vm.load_stream(1, size)
                self.vm.place(start, size, BLOB_LABEL)
            self.with_push(f, run_blob)
            return
        self.fail("unsupported field kind %s" % kind)

    def string_cells(self, count, align):
        vm = self.vm
        start = vm.alloc(align)
        cells_pos = vm.pos
        ok, cells = vm.load_stream(1, 8 * count)
        vm.place(start, 8 * count, CELLS_LABEL)
        out = []
        for i in range(count):
            v = u_at(cells, 8 * i, 8)
            if v == INLINE:
                out.append(vm.xstring().decode("latin1"))
            else:
                if v:
                    self.check_offset(v, "string", cells_pos + 8 * i)
                out.append(None)
        return out

    def walk(self, on_start=None, on_end=None, list_only=False):
        vm = self.vm
        header = vm.read_file(LIST_HEADER)
        string_count, = struct.unpack_from("<I", header, 0)
        strings_ptr, = struct.unpack_from("<Q", header, 8)
        depend_count, = struct.unpack_from("<I", header, 0x10)
        depends_ptr, = struct.unpack_from("<Q", header, 0x18)
        asset_count, = struct.unpack_from("<I", header, 0x20)
        assets_ptr, = struct.unpack_from("<Q", header, 0x28)
        self.list_info = {"strings": string_count, "depends": depend_count, "assets": asset_count}
        vm.push(5)
        vm.push(5)
        if strings_ptr:
            self.context = [("ScriptStringList", None, None)]
            self.script_strings = self.string_cells(string_count, 8)
        vm.pop()
        if depends_ptr:
            self.context = [("DependList", None, None)]
            self.string_cells(depend_count, 4)
        self.context = []
        if assets_ptr:
            start = vm.alloc(8)
            self.list_spos = vm.pos
            ok, entries = vm.load_stream(1, LIST_ENTRY * asset_count)
            vm.place(start, LIST_ENTRY * asset_count, LIST_LABEL)
            self.list_info["asset_list"] = start
            if list_only:
                return
            for i in range(asset_count):
                atype, = struct.unpack_from("<I", entries, LIST_ENTRY * i)
                value, = struct.unpack_from("<Q", entries, LIST_ENTRY * i + 8)
                self.asset_index = i
                self.asset_type = atype
                if on_start:
                    on_start(i)
                self.asset(i, atype, value)
                if self.validate:
                    vm.alias_slots[start[0]].add(start[1] + LIST_ENTRY * i + 8)
                if on_end:
                    on_end(i)
        vm.pop()
        self.asset_index = None
        self.delay_start = vm.pos
        for size in vm.delay:
            vm.read_file(size)
        self.end_pos = vm.pos

    def asset(self, index, atype, value):
        root = self.roots.get(str(atype))
        if root is None:
            self.fail("asset %d has type %d, which the catalog does not cover" % (index, atype))
        self.asset_counts[atype] += 1
        self.asset_name = None
        self.context = [("asset %d %s" % (index, root["name"]), None, None)]
        vm = self.vm
        rule = root.get("rule") or "asset"
        action = self.slot_action(rule, value)
        pushed = root.get("alloc_block") is not None
        if pushed:
            vm.push(root["alloc_block"])
        try:
            if action == "inline":
                self.asset_inline[atype] += 1
                vm.alloc(root["alloc_align"])
                if value == INLINE_ALIAS and root.get("alias_slot"):
                    vm.insert_pointer()
                self.load_struct(root["target"], 1)
            elif action in ("alias", "offset"):
                self.asset_refs[atype] += 1
                entry_pos = None if self.list_spos is None else self.list_spos + LIST_ENTRY * index + 8
                self.check_offset(value, "alias" if action == "alias" else "data", entry_pos)
        finally:
            if pushed:
                vm.pop()
        self.context = []


def type_name(catalog, atype):
    return catalog["asset_roots"].get(str(atype), {}).get("name", str(atype))


def text_of(raw):
    if raw is None:
        return None
    return raw.decode("latin1")


def body_places(places):
    return [tuple(p) for p in places if p[0] != TEMP_BLOCK and p[3] != ALIAS_LABEL]


def catalog_stamp(catalog):
    return "%d/%d/%s" % (len(catalog["struct_types"]), len(catalog["asset_roots"]), TABLE_VERSION)


def zone_table(catalog, path, cache_dir, log):
    st = os.stat(path)
    key = "%s.%d.%d.table.json" % (os.path.basename(path), st.st_size, int(st.st_mtime))
    cache = os.path.join(cache_dir, key) if cache_dir else None
    if cache and os.path.isfile(cache):
        with open(cache) as fh:
            table = json.load(fh)
        if table.get("version") == TABLE_VERSION and table.get("catalog") == catalog_stamp(catalog):
            return table, None
    started = time.time()
    head, header, data = read_zone(path)
    w = Walker(catalog, head, data, record=True)
    w.vm.strings_map = {}
    w.techset_records = []
    assets = []
    state = {}

    def on_start(i):
        state["start"] = w.vm.positions()
        state["spos"] = w.vm.pos

    def on_end(i):
        assets.append({"type": w.asset_type, "spos": state["spos"], "epos": w.vm.pos, "start": state["start"],
                       "end": w.vm.positions()})

    failed = None
    try:
        w.walk(on_start, on_end)
        if w.end_pos != len(data):
            failed = {"index": len(assets), "error": "walk ended at 0x%x of 0x%x" % (w.end_pos, len(data))}
    except WalkError as e:
        failed = {"index": len(assets), "error": str(e), "type": w.asset_type}
    records = [r for r in w.techset_records if r["asset"] is not None and r["asset"] < len(assets)]
    table = {"version": TABLE_VERSION, "catalog": catalog_stamp(catalog), "path": os.path.abspath(path), "zone": head["name"],
             "size": len(data), "asset_count": w.list_info.get("assets", 0), "failed": failed,
             "seconds": time.time() - started, "assets": assets, "techsets": records}
    if cache:
        with open(cache, "w") as fh:
            json.dump(table, fh)
    return table, (head, data)


class ZoneSource(object):
    def __init__(self, catalog, path, cache_dir, log):
        self.catalog = catalog
        self.path = os.path.abspath(path)
        self.label = os.path.basename(path)
        self.table, loaded = zone_table(catalog, path, cache_dir, log)
        self.head, self.data = loaded if loaded else (None, None)
        self.assets = self.table["assets"]
        self.sets = self.table["techsets"]
        self.index = None

    def load(self):
        if self.data is None:
            self.head, _, self.data = read_zone(self.path)
            if len(self.data) != self.table["size"]:
                raise WalkError("%s changed since its asset table was built" % self.path)

    def release(self):
        self.data = None

    def name(self, r):
        return self.sets[r]["name"]

    def defined(self):
        out = {}
        for prefer_nested in (False, True):
            for r, rec in enumerate(self.sets):
                name = rec["name"]
                if rec["nested"] != prefer_nested or not name or name.startswith(",") or rec["stub"] or name in out:
                    continue
                out[name] = r
        return out

    def build_index(self):
        items = []
        for r, rec in enumerate(self.sets):
            spans = [(p[1], p[1] + p[2]) for p in rec["places"] if p[0] == ASSET_LIST_BLOCK]
            if spans:
                items.append((min(s for s, _ in spans), max(e for _, e in spans), r))
        items.sort()
        for k in range(1, len(items)):
            if items[k][0] < items[k - 1][1]:
                raise WalkError("%s: shader sets %s and %s overlap in block 5" % (
                    self.label, self.name(items[k - 1][2]), self.name(items[k][2])))
        self.index = ([s for s, _, _ in items], items)
        per_block = defaultdict(list)
        for i, a in enumerate(self.assets):
            for b in range(1, BLOCK_COUNT):
                s, e = a["start"][b], a["end"][b]
                if e > s:
                    per_block[b].append((s, e, i))
        self.asset_index = {}
        for b, items in per_block.items():
            items.sort()
            self.asset_index[b] = ([s for s, _, _ in items], items)

    def owner_of(self, block, off):
        if self.index is None:
            self.build_index()
        if block == ASSET_LIST_BLOCK:
            k = bisect.bisect_right(self.index[0], off) - 1
            if k >= 0:
                s, e, r = self.index[1][k]
                if s <= off < e:
                    return "set", r
        r = self.asset_index.get(block)
        if r:
            k = bisect.bisect_right(r[0], off) - 1
            if k >= 0:
                s, e, i = r[1][k]
                if s <= off < e:
                    return type_name(self.catalog, self.assets[i]["type"]) + " asset %d" % i, None
        return "unwalked", None

    def detail(self, r):
        rec = self.sets[r]
        return {"places": [tuple(p) for p in rec["places"]], "slots": [tuple(s) for s in rec["slots"]],
                "script_strings": rec["script_strings"], "types": Counter(rec["types"]),
                "blocks": sorted(set(p[0] for p in rec["places"]))}

    def body(self, r):
        rec = self.sets[r]
        return self.data[rec["spos"]:rec["epos"]]

    def where(self, r):
        rec = self.sets[r]
        a = self.assets[rec["asset"]]
        kind = "inline in %s asset %d" % (type_name(self.catalog, a["type"]), rec["asset"]) if rec["nested"] else "asset %d" % rec["asset"]
        return "%s %s" % (self.label, kind)


def scan_map(catalog, path, log):
    head, _, data = read_zone(path)
    w = Walker(catalog, head, data)
    w.vm.strings_map = {}
    w.techsets = []
    w.walk()
    names = {}
    for raw, stub, root, index in w.techsets:
        name = text_of(raw)
        if name is None:
            log("  %s: a techset at asset %s has a name this walker cannot resolve" % (os.path.basename(path), index))
            continue
        if name.startswith(","):
            names.setdefault(name[1:], set()).add("reference asset" if root else "reference")
        elif stub:
            names.setdefault(name, set()).add("material stub (no techniques)")
    log("  %s: %d techset structs, %d named but not shipped" % (os.path.basename(path), len(w.techsets), len(names)))
    return names


def map_files(args):
    out = []
    for p in args:
        if os.path.isdir(p):
            for root, _, files in os.walk(p):
                for f in sorted(files):
                    low = f.lower()
                    if low.endswith(".ff") and low.startswith(MAP_PREFIXES) and not low.startswith("en_"):
                        out.append(os.path.join(root, f))
        else:
            out.append(p)
    return out


def core_zone_order(zone_dir):
    names = sorted(f for f in os.listdir(zone_dir) if f.lower().endswith(".ff"))
    first = [n for n in CORE_ORDER if n in names]
    rest = []
    for n in names:
        if n in first:
            continue
        prefix = n.split("_", 1)[0].lower()
        if prefix in LANGUAGE_PREFIXES and "_" in n:
            continue
        rest.append(n)
    return [os.path.join(zone_dir, n) for n in first + rest]


class RangeMap(object):
    def __init__(self):
        self.exact = {}
        self.exact_size = {}
        self.spans = defaultdict(list)
        self.sorted = None

    def add(self, block, old, size, new):
        key = (block, old)
        if key not in self.exact or (self.exact_size[key] == 0 and size > 0):
            self.exact[key] = new
            self.exact_size[key] = size
        if size > 0:
            self.spans[block].append((old, old + size, new))
        self.sorted = None

    def finish(self):
        self.sorted = {}
        for b, items in self.spans.items():
            items.sort()
            self.sorted[b] = ([s for s, _, _ in items], items)

    def find(self, block, off):
        if self.sorted is None:
            self.finish()
        hit = self.exact.get((block, off))
        if hit is not None:
            return hit
        r = self.sorted.get(block)
        if not r:
            return None
        k = bisect.bisect_right(r[0], off) - 1
        if k < 0:
            return None
        s, e, n = r[1][k]
        if s <= off < e:
            return n + (off - s)
        return None


def pad_record(pos, packed, aligned):
    return struct.pack("<IIII", packed, 0, aligned, pos)


def write_fastfile(path, header, stream):
    out = bytearray(header)
    pos = HEADER_SIZE
    records = 0
    pads = 0
    for at in range(0, len(stream), CHUNK_SIZE):
        chunk = stream[at:at + CHUNK_SIZE]
        comp = zlib.compressobj(9, zlib.DEFLATED, ZLIB_WINDOW_BITS)
        packed = comp.compress(chunk) + comp.flush()
        aligned = (len(packed) + 3) & ~3
        section_end = (pos // SECTION_SIZE + 1) * SECTION_SIZE
        if pos + 16 + aligned + 16 > section_end:
            out += pad_record(pos, len(packed), aligned)
            out += bytes(section_end - len(out))
            pos = section_end
            pads += 1
        out += struct.pack("<IIII", len(packed), len(chunk), aligned, pos)
        out += packed + bytes(aligned - len(packed))
        pos += 16 + aligned
        records += 1
    end = pos
    total = (end + FILE_TAIL + FILE_ALIGN - 1) & ~(FILE_ALIGN - 1)
    out += bytes(total - len(out))
    with open(path, "wb") as fh:
        fh.write(out)
    return records, pads, len(out)


def make_header(template, size, blocks, zone_name=None):
    h = bytearray(template)
    h[HEADER_COMPRESSION] = COMPRESSION_ZLIB
    h[HEADER_PLATFORM] = PLATFORM_PC
    h[HEADER_ENCRYPTED] = 0
    struct.pack_into("<Q", h, HEADER_ZONE_SIZE, size)
    struct.pack_into("<Q", h, HEADER_EXTERNAL_SIZE, 0)
    struct.pack_into("<Q", h, HEADER_MEMMAPPED, 0)
    struct.pack_into("<10Q", h, HEADER_BLOCK_SIZES, *blocks)
    name = (zone_name or OUT_ZONE_NAME).encode("latin1")
    h[HEADER_NAME:HEADER_NAME + HEADER_NAME_SIZE] = name + bytes(HEADER_NAME_SIZE - len(name))
    h[HEADER_SIGNATURE:HEADER_SIZE] = bytes(HEADER_SIZE - HEADER_SIGNATURE)
    return bytes(h)




def collect(sources, chosen, log):
    selected = {}
    queue = []
    for src, i, why in chosen:
        key = (src.label, i)
        if key not in selected:
            selected[key] = (src, i, why)
            queue.append((src, i))
    pulled = []
    problems = []
    while queue:
        src, i = queue.pop()
        d = src.detail(i)
        name = src.name(i)
        if d["script_strings"]:
            problems.append("%s set %s uses %d script strings, which this tool does not carry" % (src.label, name, d["script_strings"]))
        if any(b not in (TEMP_BLOCK, ASSET_LIST_BLOCK) for b in d["blocks"]):
            problems.append("%s set %s places data outside blocks 0 and 5" % (src.label, name))
        for spos, value, kind, target in d["slots"]:
            block, off = unpack_offset(value)
            what, owner = src.owner_of(block, off)
            if what != "set":
                problems.append("%s set %s has a %s pointer into %s data (block %d offset 0x%x)" % (src.label, name, kind, what, block, off))
                continue
            if owner == i:
                continue
            key = (src.label, owner)
            if key in selected:
                continue
            why = "data of %s points into it" % name
            selected[key] = (src, owner, why)
            pulled.append((src, owner, why))
            queue.append((src, owner))
            log("  pulled in %s (%s): %s" % (src.name(owner), src.where(owner), why))
    order = dict((s.label, n) for n, s in enumerate(sources))
    kept = sorted(selected.values(), key=lambda x: (order[x[0].label], x[1]))
    return kept, pulled, problems


def duplicates(kept):
    names = Counter(src.name(i) for src, i, _ in kept)
    return dict((nm, [(src, i) for src, i, _ in kept if src.name(i) == nm]) for nm, n in names.items() if n > 1)


def collect_unique(sources, found, log):
    chosen = dict(found)
    tried = set()
    best = None
    while True:
        picks = [(src, i, "named by the map") for n, (src, i) in chosen.items()]
        kept, pulled, problems = collect(sources, picks, lambda text: None)
        dups = duplicates(kept)
        if best is None or len(dups) < best[0]:
            best = (len(dups), dict(chosen), kept, pulled, problems)
        changed = False
        for nm, copies in dups.items():
            if nm not in chosen:
                continue
            for c in copies:
                key = (nm, c[0].label, c[1])
                if c != chosen[nm] and key not in tried:
                    tried.add(key)
                    chosen[nm] = c
                    changed = True
                    break
        if not changed:
            break
    _, chosen, kept, pulled, problems = best
    for src, i, why in pulled:
        log("  pulled in %s (%s): %s" % (src.name(i), src.where(i), why))
    return chosen, kept, pulled, problems


def assemble(kept):
    n = len(kept)
    header = bytearray(LIST_HEADER)
    struct.pack_into("<I", header, 0x20, n)
    struct.pack_into("<Q", header, 0x28, INLINE if n else 0)
    stream = bytearray(header)
    for _ in kept:
        stream += struct.pack("<IIQ", TECHSET_TYPE, 0, INLINE)
    for src, i, _ in kept:
        stream += src.body(i)
    return stream


def relink(catalog, kept, stream):
    probe_head = {"block_size": [U64] * BLOCK_COUNT}
    w = Walker(catalog, probe_head, bytes(stream), record=True)
    per_asset = {}

    def on_start(j):
        w.vm.places = []
        w.slots = []

    def on_end(j):
        per_asset[j] = (w.vm.places, w.slots)
        w.vm.places = None
        w.slots = None

    w.walk(on_start, on_end)
    if w.end_pos != len(stream):
        raise WalkError("the assembled stream walks to 0x%x of 0x%x" % (w.end_pos, len(stream)))
    maps = defaultdict(RangeMap)
    for j, (src, i, _) in enumerate(kept):
        name = src.name(i)
        old_body = body_places(src.detail(i)["places"])
        new_body = body_places(per_asset[j][0])
        if len(old_body) != len(new_body):
            raise WalkError("%s set %s: %d placements in the source, %d in the new zone" % (src.label, name, len(old_body), len(new_body)))
        rm = maps[src.label]
        for (ob, oo, osz, ol), (nb, no, nsz, nl) in zip(old_body, new_body):
            if ob != nb or osz != nsz or ol != nl:
                raise WalkError("%s set %s: placement differs (%s/%s %d/%d)" % (src.label, name, ol, nl, osz, nsz))
            rm.add(ob, oo, osz, no)
    patched = 0
    misses = []
    patches = {}
    for j, (src, i, _) in enumerate(kept):
        rm = maps[src.label]
        for spos, value, kind, target in per_asset[j][1]:
            block, off = unpack_offset(value)
            new = rm.find(block, off)
            if new is None:
                misses.append("%s set %s: %s pointer to block %d offset 0x%x has no kept target" % (
                    src.label, src.name(i), kind, block, off))
                continue
            struct.pack_into("<Q", stream, spos, pack_offset(block, new))
            patches.setdefault(j, set()).update(range(spos, spos + 8))
            patched += 1
    blocks = w.vm.positions()
    blocks[0] = w.vm.temp_high + LIST_HEADER
    return blocks, patched, misses, patches


def verify(catalog, path, kept, stream, patches):
    head, _, data = read_zone(path)
    result = {"ok": True, "notes": []}
    if data != bytes(stream):
        result["ok"] = False
        result["notes"].append("the fastfile does not decompress to the built stream")
        return result
    if head["size"] != len(data):
        result["ok"] = False
        result["notes"].append("header size 0x%x differs from the stream size 0x%x" % (head["size"], len(data)))
    if head["name"] != OUT_ZONE_NAME or head["platform"] != PLATFORM_PC:
        result["ok"] = False
        result["notes"].append("header name %s platform %d" % (head["name"], head["platform"]))
    w = Walker(catalog, head, data, validate=True)
    w.techsets = []
    try:
        w.walk()
    except WalkError as e:
        result["ok"] = False
        result["notes"].append("walk failed: %s (asset %s)" % (e, w.asset_index))
        return result
    w.validate_offsets()
    pos = w.vm.positions()
    lines = []
    for b in range(BLOCK_COUNT):
        want = head["block_size"][b]
        have = w.vm.temp_high + LIST_HEADER if b == 0 else pos[b]
        same = want == have
        lines.append("    %d %-16s 0x%08x  header 0x%08x  %s" % (b, BLOCK_NAMES[b], have, want, "ok" if same else "DIFF"))
        if not same:
            result["ok"] = False
    result["blocks"] = lines
    if w.end_pos != len(data):
        result["ok"] = False
        result["notes"].append("walk ended at 0x%x of 0x%x" % (w.end_pos, len(data)))
    if w.offset_bad:
        result["ok"] = False
        result["notes"].append("%d packed offsets do not resolve, first: %s" % (len(w.offset_bad), w.offset_bad[0]))
    names = [text_of(t[0]) for t in w.techsets if t[2]]
    want = [src.name(i) for src, i, _ in kept]
    if names != want:
        result["ok"] = False
        result["notes"].append("the walked set names differ from the kept list")
    result["offsets"] = dict(("%s %s" % k, v) for k, v in sorted(w.offsets.items()))
    result["offset_total"] = len(w.offset_refs)
    result["assets"] = sum(w.asset_counts.values())
    result["structs"] = sum(w.type_counts.values())
    at = LIST_HEADER + LIST_ENTRY * len(kept)
    same = 0
    for j, (src, i, _) in enumerate(kept):
        old = src.body(i)
        new = data[at:at + len(old)]
        allowed = patches.get(j, set())
        diff = [k for k in range(len(old)) if old[k] != new[k] and (at + k) not in allowed]
        if len(new) != len(old) or diff:
            result["ok"] = False
            result["notes"].append("%s set %s bytes differ outside pointer slots (%d bytes)" % (src.label, src.name(i), len(diff)))
        else:
            same += 1
        at += len(old)
    if at != len(data):
        result["ok"] = False
        result["notes"].append("0x%x bytes follow the last set" % (len(data) - at))
    result["identical"] = same
    return result


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description="Build core_common-pc.ff: the PC shader sets (techsets) that PC maps name but do not ship.")
    ap.add_argument("--zones", required=True, help="BO3 PC zone folder (core_common.ff, core_patch.ff, ...)")
    ap.add_argument("--out", required=True, help="output fastfile path")
    ap.add_argument("--catalog", default=os.path.join(here, "layouts", "pc_all.json"))
    ap.add_argument("--cache", default=None, help="folder for the walked asset tables (default: the output folder)")
    ap.add_argument("--languages", default="en", help="comma-separated language prefixes that get an empty companion zone, e.g. en,fr")
    ap.add_argument("maps", nargs="+", help="PC map fastfiles or folders of them")
    args = ap.parse_args()
    started = time.time()
    out_dir = os.path.dirname(os.path.abspath(args.out))
    os.makedirs(out_dir, exist_ok=True)
    cache_dir = args.cache or out_dir
    os.makedirs(cache_dir, exist_ok=True)
    log_path = os.path.splitext(os.path.abspath(args.out))[0] + ".log"
    log_fh = open(log_path, "w")

    def log(text):
        print(text)
        sys.stdout.flush()
        log_fh.write(text + "\n")
        log_fh.flush()

    with open(args.catalog) as fh:
        catalog = extend_catalog(json.load(fh))

    maps = map_files(args.maps)
    if not maps:
        log("no map fastfiles given")
        return 2
    log("maps:")
    needed = {}
    for m in maps:
        for name, why in scan_map(catalog, m, log).items():
            needed.setdefault(name, set()).update(why)
    log("needed shader sets: %d" % len(needed))

    sources = []
    found = {}
    walk_notes = []
    for path in core_zone_order(args.zones):
        missing = [n for n in needed if n not in found]
        if not missing:
            break
        try:
            src = ZoneSource(catalog, path, cache_dir, log)
        except (WalkError, zlib.error, OSError) as e:
            log("  %s skipped: %s" % (os.path.basename(path), e))
            continue
        failed = src.table["failed"]
        if failed:
            note = "%s: exact walk stopped at asset %d of %d (%s): %s" % (
                src.label, failed["index"], src.table["asset_count"], type_name(catalog, failed.get("type", -1)), failed["error"])
            walk_notes.append(note)
        defined = src.defined()
        hits = [n for n in missing if n in defined]
        if not hits:
            src.release()
            continue
        src.load()
        log("%s: %d shader sets walked (%d inline in other assets), %d of the %d still missing are here (walk %.1f s%s)" % (
            src.label, len(src.sets), sum(1 for r in src.sets if r["nested"]), len(hits), len(missing), src.table["seconds"],
            ", stopped early" if failed else ""))
        sources.append(src)
        for n in hits:
            found[n] = (src, defined[n])

    for note in walk_notes:
        log("note: %s" % note)
    if not sources:
        log("nothing found, no fastfile written")
        return 1
    found, kept, pulled, problems = collect_unique(sources, found, log)
    for nm, copies in duplicates(kept).items():
        log("note: %s is kept %d times (%s): other kept sets point into each copy, the loader links the first and the rest stay as data" % (
            nm, len(copies), ", ".join(src.where(i) for src, i in copies)))
    for p in problems:
        log("PROBLEM: %s" % p)
    stream = assemble(kept)
    blocks, patched, misses, patches = relink(catalog, kept, stream)
    for m in misses:
        log("PROBLEM: %s" % m)
    with open(os.path.join(args.zones, CORE_ORDER[0]), "rb") as fh:
        template = fh.read(HEADER_SIZE)
    header = make_header(template, len(stream), blocks)
    records, pads, size = write_fastfile(args.out, header, stream)
    result = verify(catalog, args.out, kept, stream, patches)

    empty_stream = assemble([])
    empty_blocks, _, _, _ = relink(catalog, [], empty_stream)
    for lang in [x.strip() for x in args.languages.split(",") if x.strip()]:
        companion = "%s_%s" % (lang, OUT_ZONE_NAME)
        companion_path = os.path.join(out_dir, companion + ".ff")
        write_fastfile(companion_path, make_header(template, len(empty_stream), empty_blocks, companion), empty_stream)
        log("language companion %s written (no assets): the game loads a language zone for every zone it is given" % companion_path)

    log("")
    log("needed shader sets (%d):" % len(needed))
    for n in sorted(needed):
        if n in found:
            src, i = found[n]
            log("  %-46s %s  [%s]" % (n, src.where(i), ", ".join(sorted(needed[n]))))
        else:
            log("  %-46s MISSING  [%s]" % (n, ", ".join(sorted(needed[n]))))
    missing = sorted(n for n in needed if n not in found)
    log("missing: %d%s" % (len(missing), (" (" + ", ".join(missing) + ")") if missing else ""))
    log("pulled in as dependencies: %d" % len(pulled))
    for src, i, why in pulled:
        log("  %s (%s) - %s" % (src.name(i), src.where(i), why))
    structs = Counter()
    for src, i, _ in kept:
        structs.update(src.detail(i)["types"])
    log("kept: %d shader sets; structs %s" % (len(kept), ", ".join("%s %d" % kv for kv in sorted(structs.items()))))
    log("pointers re-linked: %d, unresolved: %d" % (patched, len(misses)))
    log("blocks:")
    for b in range(BLOCK_COUNT):
        if blocks[b]:
            log("  %d %-16s 0x%x" % (b, BLOCK_NAMES[b], blocks[b]))
    log("output: %s" % os.path.abspath(args.out))
    log("  zone name %s, platform PC, zlib, %d bytes decompressed, %d block records, %d section pads, %d bytes on disk" % (
        OUT_ZONE_NAME, len(stream), records, pads, size))
    log("verify: %s" % ("OK" if result["ok"] else "FAILED"))
    for note in result["notes"]:
        log("  %s" % note)
    if "blocks" in result:
        log("  walk: %d assets, %d structs, %d packed offsets (%s)" % (
            result["assets"], result["structs"], result["offset_total"],
            ", ".join("%s=%d" % kv for kv in result["offsets"].items())))
        for line in result["blocks"]:
            log(line)
        log("  kept sets byte-identical to their source apart from re-linked pointers: %d of %d" % (
            result.get("identical", 0), len(kept)))
    log("time: %.1f s" % (time.time() - started))
    log("log: %s" % log_path)
    log_fh.close()
    return 0 if result["ok"] and not problems and not misses else 1


if __name__ == "__main__":
    sys.exit(main())
