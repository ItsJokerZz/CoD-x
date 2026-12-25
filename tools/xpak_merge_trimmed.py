import argparse
import os
import sys

from xpak_extract import BYTES_PER_MB, XPAK_EXT, Xpak, verify_trimmed, write_trimmed


def main():
    ap = argparse.ArgumentParser(description="Merge several xpak_extract.py output folders into one trimmed set: every item any of them holds is written again "
                                             "from the full PC source xpak of the same name.")
    ap.add_argument("--zones", required=True, help="BO3 PC zone folder with the full shared xpaks")
    ap.add_argument("--out", required=True, help="output folder")
    ap.add_argument("folders", nargs="+", help="xpak_extract.py output folders")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    keys_by_name = {}
    for folder in args.folders:
        for name in os.listdir(folder):
            if name.lower().endswith(XPAK_EXT):
                keys_by_name.setdefault(name, set()).update(Xpak(os.path.join(folder, name)).entries)
    total = 0
    problems = []
    for name in sorted(keys_by_name):
        source = Xpak(os.path.join(args.zones, name))
        keys = keys_by_name[name] & set(source.entries)
        out_path = os.path.join(args.out, name)
        size, _ = write_trimmed(source, keys, out_path)
        bad = verify_trimmed(source, keys, out_path)
        problems.extend("%s: %s" % (name, p) for p in bad)
        total += size
        print("%-28s %6d items, %.1f MB%s" % (name, len(keys), size / BYTES_PER_MB, "" if not bad else ", VERIFY FAILED"), flush=True)
    print("merged %d xpaks, %.1f MB" % (len(keys_by_name), total / BYTES_PER_MB))
    for p in problems:
        print("PROBLEM: %s" % p)
    print("verify: %s" % ("OK" if not problems else "FAILED"))
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
