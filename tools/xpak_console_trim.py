import argparse
import os
import pickle
import re
import sys

from xpak_extract import BYTES_PER_MB, XPAK_EXT, Xpak, verify_trimmed, write_trimmed

TAG_SHIFT = 61
SHAPE = ("format", "width", "height", "levels")


def identity(key, text):
    fields = {}
    size = 0
    for line in text.split(b"\n"):
        if b":" not in line:
            continue
        k, v = line.split(b":", 1)
        k = k.strip()
        v = v.strip()
        if k.startswith(b"size") and len(k) > 4:
            digits = re.match(rb"\d*", v).group(0)
            size += int(digits) if digits else 0
        elif k not in fields:
            fields[k] = v
    if b"name" not in fields or b"type" not in fields:
        return None
    return (fields[b"type"], fields[b"name"], key >> TAG_SHIFT, size, tuple(fields.get(s.encode()) for s in SHAPE))


IMAGE_TYPE = b"image"


def lowered_part(ident, top_part, min_width):
    if not min_width or ident[0] != IMAGE_TYPE:
        return False
    width = ident[4][1]
    if not width or not width.isdigit() or int(width) < min_width:
        return False
    parts = top_part.get(ident[1], ())
    return len(parts) >= 2 and ident[2] == max(parts)


def main():
    ap = argparse.ArgumentParser(description="Drop the items the console already streams under the same type, name, part, size and shape from trimmed PC xpaks; "
                                             "CoD-x maps those PC keys to the console's own items, so shipping them again only costs space.")
    ap.add_argument("--console", required=True, help="pickle of console item identities (console_names.py)")
    ap.add_argument("--out", required=True, help="output folder")
    ap.add_argument("--top-part-min-width", type=int, default=0,
                    help="also leave out the top streamed part of images at least this wide; the game then shows their next detail level (0 = keep every part)")
    ap.add_argument("--zones", default=None, help="BO3 PC zone folder; with it, an image's parts are counted from the full PC xpak of the same name")
    ap.add_argument("folder", help="folder of trimmed PC xpaks (xpak_extract.py output)")
    args = ap.parse_args()
    console = pickle.load(open(args.console, "rb"))
    os.makedirs(args.out, exist_ok=True)
    kept_total = dropped_total = lowered_total = 0
    lowered_bytes = 0
    size_total = 0
    problems = []
    for name in sorted(os.listdir(args.folder)):
        if not name.lower().endswith(XPAK_EXT):
            continue
        x = Xpak(os.path.join(args.folder, name))
        records = x.load_records()
        texts = dict(records)
        top_part = {}
        full_path = os.path.join(args.zones, name) if args.zones else None
        part_records = Xpak(full_path).load_records() if full_path and os.path.isfile(full_path) else records
        for key, text in part_records:
            ident = identity(key, text)
            if ident is not None and ident[0] == IMAGE_TYPE:
                top_part.setdefault(ident[1], set()).add(ident[2])
        keep = set()
        dropped = 0
        lowered = 0
        for key in x.entries:
            ident = identity(key, texts.get(key, b""))
            if ident is not None and ident in console:
                dropped += 1
            elif ident is not None and lowered_part(ident, top_part, args.top_part_min_width):
                lowered += 1
                lowered_bytes += x.entries[key][1]
            else:
                keep.add(key)
        kept_total += len(keep)
        dropped_total += dropped
        lowered_total += lowered
        if not keep:
            print("%-28s all %d items are on the console, file left out" % (name, dropped))
            continue
        out_path = os.path.join(args.out, name)
        size, records = write_trimmed(x, keep, out_path)
        bad = verify_trimmed(x, keep, out_path)
        problems.extend("%s: %s" % (name, p) for p in bad)
        size_total += size
        print("%-28s kept %6d, on the console %6d, %.1f MB%s" % (name, len(keep), dropped, size / BYTES_PER_MB, "" if not bad else ", VERIFY FAILED"))
    print("kept %d items, left out %d the console already has, %.1f MB written" % (kept_total, dropped_total, size_total / BYTES_PER_MB))
    if args.top_part_min_width:
        print("left out %d top image parts (images %d+ wide), %.1f MB" % (lowered_total, args.top_part_min_width, lowered_bytes / BYTES_PER_MB))
    for p in problems:
        print("PROBLEM: %s" % p)
    print("verify: %s" % ("OK" if not problems else "FAILED"))
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
