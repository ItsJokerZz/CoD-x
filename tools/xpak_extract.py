import argparse
import os
import struct
import sys
import time
import zlib
from collections import Counter, defaultdict

from core_extract import HEADER_SIZE, WalkError, read_zone

XPAK_MAGIC = b"KAPI"
XPAK_EXT = ".xpak"
FASTFILE_EXT = ".ff"
WALKED_MAGIC = b"PCWZ"
WALKED_PREFIX = 16
XPAK_HEADER_SIZE = 0x78
FILE_SIZE_AT = 0x10
SECTION_AT = 0x18
SECTION_SIZE = 24
SECTION_DATA = 0
SECTION_HASHES = 1
SECTION_KEYS = 2
SECTION_INDEX = 3
SECTION_COUNT = 4
HASH_ENTRY_SIZE = 24
INDEX_HEADER_SIZE = 16
KEY_SIZE = 8
KEY_TAG_SHIFT = 61
IMAGE_PART_TAGS = 4
TYPE_FIELD = b"type: "
KEY_PHASES = 8
ENTRY_ALIGN_MIN = 0x80
ENTRY_ALIGN_MAX = 0x10000
SECTION_ALIGN = 0x8000
ENTRY_FILL = 0x93
SECTION_FILL = 0xA7
COPY_CHUNK = 0x400000
READ_WINDOW = 0x8000
READ_CHUNK = 0x100000
BLOCK_HEADER_SIZE = 0x80
BLOCK_COMMANDS_AT = 8
COMMAND_SIZE = 4
COMMAND_LENGTH_MASK = 0xFFFFFF
BYTES_PER_MB = 1024.0 * 1024.0


def align_up(value, align):
    return (value + align - 1) & ~(align - 1)


def entry_align(offset):
    align = ENTRY_ALIGN_MAX
    while align > ENTRY_ALIGN_MIN and offset % align:
        align >>= 1
    return align


def entry_offset(position, base, source_at, length):
    if length + READ_WINDOW <= READ_CHUNK:
        return align_up(position, entry_align(base + source_at))
    phase = (base + source_at) % READ_WINDOW
    offset = align_up(base + position - phase, READ_WINDOW) + phase - base
    return offset if offset >= position else offset + READ_WINDOW


def block_starts(fh, at, length):
    starts = []
    pos = 0
    while pos < length:
        fh.seek(at + pos)
        header = fh.read(BLOCK_HEADER_SIZE)
        if len(header) < BLOCK_HEADER_SIZE:
            return None
        count = struct.unpack_from("<I", header, 0)[0]
        starts.append(at + pos)
        size = BLOCK_HEADER_SIZE + sum(struct.unpack_from("<I", header, BLOCK_COMMANDS_AT + COMMAND_SIZE * c)[0] & COMMAND_LENGTH_MASK
                                       for c in range(count))
        pos += size
        if pos < length:
            pos = align_up(at + pos, BLOCK_HEADER_SIZE) - at
    return starts


def chunk_problems(path, base, entries):
    problems = []
    with open(path, "rb") as fh:
        for key, (offset, length) in entries.items():
            at = base + offset
            start = at & ~(READ_WINDOW - 1)
            if at - start + length <= READ_CHUNK:
                continue
            starts = block_starts(fh, at, length)
            if starts is None:
                problems.append("item %016x has a damaged block chain" % key)
                continue
            known = set(starts)
            boundary = start + READ_CHUNK
            while boundary < at + length:
                if boundary not in known:
                    problems.append("item %016x: no block starts at the engine's 1 MB read boundary 0x%x" % (key, boundary))
                    break
                boundary += READ_CHUNK
    return problems


def kind_of(key, text):
    tag = key >> KEY_TAG_SHIFT
    for line in (text or b"").split(b"\n"):
        if line.startswith(TYPE_FIELD):
            kind = line[len(TYPE_FIELD):].strip().decode("latin1")
            return "%s part %d" % (kind, tag) if tag < IMAGE_PART_TAGS else kind
    return "image part %d" % tag if tag < IMAGE_PART_TAGS else "tag %d item" % tag


class Xpak(object):
    def __init__(self, path):
        self.path = path
        self.name = os.path.basename(path)
        with open(path, "rb") as fh:
            self.header = fh.read(XPAK_HEADER_SIZE)
            if len(self.header) < XPAK_HEADER_SIZE or self.header[:len(XPAK_MAGIC)] != XPAK_MAGIC:
                raise WalkError("%s is not an xpak (KAPI)" % path)
            self.sections = [struct.unpack_from("<3Q", self.header, SECTION_AT + SECTION_SIZE * s) for s in range(SECTION_COUNT)]
            count, offset, size = self.sections[SECTION_HASHES]
            if count * HASH_ENTRY_SIZE != size:
                raise WalkError("%s: hash table size mismatch" % path)
            fh.seek(offset)
            raw = fh.read(size)
        self.entries = {}
        for i in range(count):
            key, at, length = struct.unpack_from("<3Q", raw, i * HASH_ENTRY_SIZE)
            self.entries[key] = (at, length)
        self.records = None

    def data_offset(self):
        return self.sections[SECTION_DATA][1]

    def load_records(self):
        if self.records is not None:
            return self.records
        _, offset, size = self.sections[SECTION_INDEX]
        with open(self.path, "rb") as fh:
            fh.seek(offset)
            raw = fh.read(size)
        records = []
        at = 0
        while at + INDEX_HEADER_SIZE <= len(raw):
            key, length = struct.unpack_from("<QQ", raw, at)
            if length > len(raw) - at - INDEX_HEADER_SIZE:
                break
            if key:
                records.append((key, raw[at + INDEX_HEADER_SIZE:at + INDEX_HEADER_SIZE + length]))
            at += INDEX_HEADER_SIZE + length
        self.records = records
        return records


def zone_data(path):
    with open(path, "rb") as fh:
        magic = fh.read(len(WALKED_MAGIC))
    if magic == WALKED_MAGIC:
        with open(path, "rb") as fh:
            raw = fh.read()
        return raw[WALKED_PREFIX + HEADER_SIZE:]
    _, _, data = read_zone(path)
    return data


def zone_files(args):
    out = []
    for p in args:
        if os.path.isdir(p):
            for root, _, files in os.walk(p):
                for f in sorted(files):
                    if f.lower().endswith(FASTFILE_EXT):
                        out.append(os.path.join(root, f))
        else:
            out.append(p)
    return out


def zone_stem(path):
    return os.path.splitext(os.path.basename(path))[0].lower()


def own_xpaks(zones, zone_dir):
    found = {}
    for path in zones:
        stem = zone_stem(path)
        for folder in (os.path.dirname(os.path.abspath(path)), zone_dir):
            candidate = os.path.join(folder, stem + XPAK_EXT)
            if os.path.isfile(candidate):
                found.setdefault(stem, candidate)
    return found


def scan_keys(data, wanted):
    hits = set()
    view = memoryview(data)
    for phase in range(KEY_PHASES):
        end = phase + (len(data) - phase) // KEY_SIZE * KEY_SIZE
        if end <= phase:
            continue
        hits |= wanted.intersection(view[phase:end].cast("Q"))
    view.release()
    return hits


def write_trimmed(source, keys, out_path, every_record=False):
    order = sorted(keys, key=lambda k: source.entries[k][0])
    base = source.data_offset()
    table = []
    with open(source.path, "rb") as src, open(out_path, "wb") as out:
        out.write(b"\0" * base)
        position = 0
        for key in order:
            at, length = source.entries[key]
            offset = entry_offset(position, base, at, length)
            if offset > position:
                out.write(bytes([ENTRY_FILL]) * (offset - position))
            src.seek(base + at)
            left = length
            while left:
                chunk = src.read(min(left, COPY_CHUNK))
                if not chunk:
                    raise WalkError("%s: item %016x runs past the end of the file" % (source.name, key))
                out.write(chunk)
                left -= len(chunk)
            table.append((key, offset, length))
            position = offset + length

        def pad(cursor):
            target = align_up(cursor, SECTION_ALIGN)
            if target > cursor:
                out.write(bytes([SECTION_FILL]) * (target - cursor))
            return target

        data = (len(table), base, position)
        cursor = pad(base + position)
        table.sort()
        out.write(b"".join(struct.pack("<3Q", *row) for row in table))
        hashes = (len(table), cursor, len(table) * HASH_ENTRY_SIZE)
        cursor = pad(cursor + hashes[2])

        kept = set(keys)
        records = [r for r in source.load_records() if every_record or r[0] in kept]
        keys_section = (0, cursor, 0)
        if source.sections[SECTION_KEYS][0]:
            listed = sorted(set(k for k, _ in records))
            out.write(b"".join(struct.pack("<Q", k) for k in listed))
            keys_section = (len(listed), cursor, len(listed) * KEY_SIZE)
            cursor = pad(cursor + keys_section[2])

        blob_start = cursor
        for key, text in records:
            out.write(struct.pack("<QQ", key, len(text)))
            out.write(text)
            cursor += INDEX_HEADER_SIZE + len(text)
        index = (len(records), blob_start, cursor - blob_start)
        end = pad(cursor)

        header = bytearray(source.header)
        struct.pack_into("<Q", header, FILE_SIZE_AT, end)
        for s, values in enumerate((data, hashes, keys_section, index)):
            struct.pack_into("<3Q", header, SECTION_AT + SECTION_SIZE * s, *values)
        out.seek(0)
        out.write(bytes(header))
    return end, len(records)


def write_merged(items, out_path):
    first = items[0][0]
    base = first.data_offset()
    order = sorted(items, key=lambda item: (item[0].path, item[0].entries[item[1]][0]))
    table = []
    records = []
    with open(out_path, "wb") as out:
        out.write(b"\0" * base)
        position = 0
        handles = {}
        for source, key in order:
            src = handles.get(source.path)
            if src is None:
                src = handles[source.path] = open(source.path, "rb")
            at, length = source.entries[key]
            source_base = source.data_offset()
            offset = entry_offset(position, base, source_base + at - base, length)
            if offset > position:
                out.write(bytes([ENTRY_FILL]) * (offset - position))
            src.seek(source_base + at)
            left = length
            while left:
                chunk = src.read(min(left, COPY_CHUNK))
                if not chunk:
                    raise WalkError("%s: item %016x runs past the end of the file" % (source.name, key))
                out.write(chunk)
                left -= len(chunk)
            table.append((key, offset, length))
            position = offset + length
        for src in handles.values():
            src.close()

        def pad(cursor):
            target = align_up(cursor, SECTION_ALIGN)
            if target > cursor:
                out.write(bytes([SECTION_FILL]) * (target - cursor))
            return target

        data = (len(table), base, position)
        cursor = pad(base + position)
        table.sort()
        out.write(b"".join(struct.pack("<3Q", *row) for row in table))
        hashes = (len(table), cursor, len(table) * HASH_ENTRY_SIZE)
        cursor = pad(cursor + hashes[2])

        wanted = {}
        for source, key in items:
            wanted.setdefault(source.path, (source, set()))[1].add(key)
        for source, keys in wanted.values():
            records.extend(r for r in source.load_records() if r[0] in keys)
        keys_section = (0, cursor, 0)
        if any(source.sections[SECTION_KEYS][0] for source, _ in wanted.values()):
            listed = sorted(set(k for k, _ in records))
            out.write(b"".join(struct.pack("<Q", k) for k in listed))
            keys_section = (len(listed), cursor, len(listed) * KEY_SIZE)
            cursor = pad(cursor + keys_section[2])

        blob_start = cursor
        for key, text in records:
            out.write(struct.pack("<QQ", key, len(text)))
            out.write(text)
            cursor += INDEX_HEADER_SIZE + len(text)
        index = (len(records), blob_start, cursor - blob_start)
        end = pad(cursor)

        header = bytearray(first.header)
        struct.pack_into("<Q", header, FILE_SIZE_AT, end)
        for s, values in enumerate((data, hashes, keys_section, index)):
            struct.pack_into("<3Q", header, SECTION_AT + SECTION_SIZE * s, *values)
        out.seek(0)
        out.write(bytes(header))
    return end, len(records)


def verify_merged(items, out_path):
    merged = Xpak(out_path)
    problems = []
    if set(merged.entries) != set(key for _, key in items) or len(merged.entries) != len(items):
        problems.append("the hash table holds %d keys, %d were written" % (len(merged.entries), len(items)))
    with open(out_path, "rb") as b:
        for source, key in items:
            if key not in merged.entries:
                continue
            at, length = source.entries[key]
            new_at, new_length = merged.entries[key]
            with open(source.path, "rb") as a:
                a.seek(source.data_offset() + at)
                original = a.read(length)
            b.seek(merged.data_offset() + new_at)
            if new_length != length or zlib.crc32(original) != zlib.crc32(b.read(new_length)):
                problems.append("item %016x differs from %s" % (key, source.name))
    problems.extend(chunk_problems(out_path, merged.data_offset(), merged.entries))
    return problems


def verify_trimmed(source, keys, out_path):
    trimmed = Xpak(out_path)
    problems = []
    if set(trimmed.entries) != set(keys):
        problems.append("the hash table holds %d keys, %d were written" % (len(trimmed.entries), len(keys)))
    with open(source.path, "rb") as a, open(out_path, "rb") as b:
        for key in keys:
            at, length = source.entries[key]
            if key not in trimmed.entries:
                continue
            new_at, new_length = trimmed.entries[key]
            a.seek(source.data_offset() + at)
            b.seek(trimmed.data_offset() + new_at)
            if new_length != length or zlib.crc32(a.read(length)) != zlib.crc32(b.read(new_length)):
                problems.append("item %016x differs from %s" % (key, source.name))
    problems.extend(chunk_problems(out_path, trimmed.data_offset(), trimmed.entries))
    return problems


def main():
    ap = argparse.ArgumentParser(description="Write trimmed copies of the BO3 PC shared xpaks that hold only the streamed items the given PC zones name "
                                             "but do not ship. The copies keep the PC file names, so CoD-x reads a trimmed set and the full files the same way.")
    ap.add_argument("--zones", required=True, help="BO3 PC zone folder (initial.xpak, zm_initial.xpak, base.xpak, ...)")
    ap.add_argument("--out", required=True, help="output folder for the trimmed xpaks (upload it as /data/CoD-x/T7/zone)")
    ap.add_argument("inputs", nargs="+", help="PC fastfiles or folders of them (usermaps folders, zm_levelcommon.ff, mp_common.ff, ...)")
    args = ap.parse_args()
    started = time.time()
    os.makedirs(args.out, exist_ok=True)
    log_path = os.path.join(os.path.abspath(args.out), "xpak_extract.log")
    log_fh = open(log_path, "w")

    def log(text):
        print(text)
        sys.stdout.flush()
        log_fh.write(text + "\n")
        log_fh.flush()

    zones = zone_files(args.inputs)
    if not zones:
        log("no fastfiles given")
        return 2
    owners = own_xpaks(zones, args.zones)
    own_paths = set(os.path.normcase(os.path.abspath(p)) for p in owners.values())

    sources = []
    for f in sorted(os.listdir(args.zones)):
        path = os.path.join(args.zones, f)
        if not f.lower().endswith(XPAK_EXT) or os.path.normcase(os.path.abspath(path)) in own_paths:
            continue
        try:
            x = Xpak(path)
        except (WalkError, OSError) as e:
            log("  %s skipped: %s" % (f, e))
            continue
        if x.entries:
            sources.append(x)
    owner_of = {}
    for x in sources:
        for key in x.entries:
            owner_of.setdefault(key, x)
    log("PC sources: %d xpaks in %s with %d distinct items (%.1f s)" % (len(sources), args.zones, len(owner_of), time.time() - started))

    wanted_keys = set(owner_of)
    needed = {}
    unknown_records = {}
    for path in zones:
        stem = zone_stem(path)
        try:
            data = zone_data(path)
        except (WalkError, zlib.error, OSError) as e:
            log("  %s skipped: %s" % (os.path.basename(path), e))
            continue
        own = Xpak(owners[stem]) if stem in owners else None
        hits = scan_keys(data, wanted_keys)
        own_hits = scan_keys(data, set(own.entries)) if own else set()
        hits -= own_hits
        del data
        external = 0
        unknown = set()
        if own:
            for key, _ in own.load_records():
                if key not in own.entries:
                    external += 1
                    if key not in owner_of:
                        unknown.add(key)
        for key in hits:
            needed.setdefault(key, set()).add(stem)
        if unknown:
            unknown_records[stem] = unknown
        log("  %s: %d streamed items in PC sources, %d in its own xpak%s" % (
            os.path.basename(path), len(hits), len(own_hits),
            ("; its xpak index names %d items stored elsewhere, %d of them in no PC source" % (external, len(unknown))) if own else " (no own xpak)"))

    by_source = defaultdict(set)
    for key in needed:
        by_source[owner_of[key]].add(key)

    total_out = 0
    total_full = 0
    all_kinds = Counter()
    problems = []
    log("")
    log("trimmed xpaks:")
    for x in sorted(by_source, key=lambda s: s.name):
        keys = by_source[x]
        out_path = os.path.join(args.out, x.name)
        size, records = write_trimmed(x, keys, out_path)
        bad = verify_trimmed(x, keys, out_path)
        problems.extend("%s: %s" % (x.name, p) for p in bad)
        texts = dict(x.load_records())
        kinds = Counter(kind_of(k, texts.get(k)) for k in keys)
        for k in keys:
            all_kinds[kind_of(k, texts.get(k))] += 1
        payload = sum(x.entries[k][1] for k in keys)
        full = os.path.getsize(x.path)
        total_out += size
        total_full += full
        log("  %-28s %6d items (%s), %d index records, %.1f MB of item data, %.1f MB on disk (full file %.1f MB)%s" % (
            x.name, len(keys), ", ".join("%s %d" % kv for kv in sorted(kinds.items())), records, payload / BYTES_PER_MB, size / BYTES_PER_MB,
            full / BYTES_PER_MB, "" if not bad else ", VERIFY FAILED"))

    all_full = sum(os.path.getsize(x.path) for x in sources)
    log("")
    log("zones: %d, items needed from PC sources: %d (%s)" % (len(zones), len(needed), ", ".join("%s %d" % kv for kv in sorted(all_kinds.items()))))
    log("written: %d xpaks, %.1f MB (the same files in full: %.1f MB; every PC source: %.1f MB)" % (
        len(by_source), total_out / BYTES_PER_MB, total_full / BYTES_PER_MB, all_full / BYTES_PER_MB))
    for stem, keys in sorted(unknown_records.items()):
        log("in no PC source (%s): %s" % (stem, ", ".join("%016x" % k for k in sorted(keys))))
    for p in problems:
        log("PROBLEM: %s" % p)
    log("verify: %s" % ("OK" if not problems else "FAILED"))
    log("output: %s" % os.path.abspath(args.out))
    log("time: %.1f s" % (time.time() - started))
    log_fh.close()
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
