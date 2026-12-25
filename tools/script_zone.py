import argparse
import json
import os
import struct
import sys

from core_extract import (HEADER_SIZE, INLINE, LIST_HEADER, WalkError, Walker, extend_catalog, make_header, read_zone, write_fastfile,
                          zone_table)

SCRIPT_TYPE = 54
SCRIPT_STRUCT = 24
SCRIPT_LENGTH_AT = 8
SCRIPT_PAD_AT = 12


def script_body(data, asset):
    body = data[asset["spos"]:asset["epos"]]
    length = struct.unpack_from("<I", body, SCRIPT_LENGTH_AT)[0]
    if struct.unpack_from("<Q", body, 0)[0] != INLINE:
        raise WalkError("a script name is not stored inline")
    name_end = body.index(b"\0", SCRIPT_STRUCT)
    name = body[SCRIPT_STRUCT:name_end].decode("latin1")
    code = body[name_end + 1:name_end + 1 + length + 1]
    if len(code) != length + 1:
        raise WalkError("%s: the script buffer is cut short" % name)
    return name, length, code, body[SCRIPT_PAD_AT:SCRIPT_PAD_AT + 4]


def build_stream(scripts):
    stream = bytearray(LIST_HEADER)
    struct.pack_into("<I", stream, 0x20, len(scripts))
    struct.pack_into("<Q", stream, 0x28, INLINE if scripts else 0)
    for _ in scripts:
        stream += struct.pack("<IIQ", SCRIPT_TYPE, 0, INLINE)
    for name, length, code, pad in scripts:
        stream += struct.pack("<QI", INLINE, length) + pad + struct.pack("<Q", INLINE)
        stream += name.encode("latin1") + b"\0" + code
    return stream


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description="Write a PC fastfile that holds only the named scripts of a PC zone, so CoD-x can give PC maps "
                                             "the PC copy of a script the console's own zone has in an older form.")
    ap.add_argument("--source", required=True, help="PC fastfile the scripts come from (e.g. zm_patch.ff)")
    ap.add_argument("--out", required=True, help="output fastfile path; its stem is the zone name")
    ap.add_argument("--catalog", default=os.path.join(here, "layouts", "pc_all.json"))
    ap.add_argument("--cache", default=None, help="folder for the walked asset table")
    ap.add_argument("scripts", nargs="+", help="script asset names, e.g. scripts/zm/_zm_bgb.gsc")
    args = ap.parse_args()
    with open(args.catalog) as fh:
        catalog = extend_catalog(json.load(fh))
    out_dir = os.path.dirname(os.path.abspath(args.out))
    os.makedirs(out_dir, exist_ok=True)
    table, _ = zone_table(catalog, args.source, args.cache or out_dir, print)
    if table["failed"]:
        print("walk of %s stopped: %s" % (args.source, table["failed"]))
        return 1
    _, _, data = read_zone(args.source)
    found = {}
    for asset in table["assets"]:
        if asset["type"] == SCRIPT_TYPE:
            name, length, code, pad = script_body(data, asset)
            found[name.lower()] = (name, length, code, pad)
    picked = []
    for wanted in args.scripts:
        if wanted.lower() not in found:
            print("not in %s: %s" % (args.source, wanted))
            return 1
        picked.append(found[wanted.lower()])
    stream = build_stream(picked)
    walker = Walker(catalog, {"block_size": [2 ** 64 - 1] * 10}, bytes(stream), record=True)
    walker.walk()
    if walker.end_pos != len(stream):
        print("the built stream walks to 0x%x of 0x%x" % (walker.end_pos, len(stream)))
        return 1
    blocks = walker.vm.positions()
    blocks[0] = walker.vm.temp_high + LIST_HEADER
    with open(args.source, "rb") as fh:
        template = fh.read(HEADER_SIZE)
    zone_name = os.path.splitext(os.path.basename(args.out))[0]
    header = make_header(template, len(stream), blocks, zone_name)
    write_fastfile(args.out, header, stream)
    head, _, back = read_zone(args.out)
    ok = back == bytes(stream) and head["size"] == len(stream)
    check = Walker(catalog, head, back, validate=True)
    check.techsets = []
    check.walk()
    for name, length, _, _ in picked:
        print("  %s (%d bytes)" % (name, length))
    print("zone %s: %d script(s), %d bytes decompressed, %d bytes on disk; verify %s" % (
        zone_name, len(picked), len(stream), os.path.getsize(args.out), "OK" if ok and check.end_pos == len(back) else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
