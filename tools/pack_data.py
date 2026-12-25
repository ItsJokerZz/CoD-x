import lzma
import os
import struct
import sys

SKIP = (".gsc", ".lzma", ".zip")
SKIP_FOLDERS = ("T7/emblems", "T7/zone")
SKIP_FILES = ("T7/assets/checkerboard.png", "T7/assets/t7_icon_blackmarket_promo_watermelon_small.png")


def main():
    root, out = sys.argv[1], sys.argv[2]
    files = []
    for folder, _, names in os.walk(root):
        relative = os.path.relpath(folder, root).replace(os.sep, "/")
        if any(relative == skipped or relative.startswith(skipped + "/") for skipped in SKIP_FOLDERS):
            continue
        for name in sorted(names):
            if name.endswith(SKIP) or (relative + "/" + name) in SKIP_FILES:
                continue
            path = os.path.join(folder, name).replace(os.sep, "/")
            files.append(path)
    files.sort()

    blobs = [open(path, "rb").read() for path in files]
    index = bytearray(struct.pack("<I", len(files)))
    names = [path.encode("utf-8") for path in files]
    header_size = 4 + sum(10 + len(name) for name in names)
    offset = header_size
    for name, blob in zip(names, blobs):
        index += struct.pack("<HII", len(name), offset, len(blob)) + name
        offset += len(blob)
    raw = bytes(index) + b"".join(blobs)

    packed = lzma.compress(raw, format=lzma.FORMAT_ALONE, preset=9 | lzma.PRESET_EXTREME)
    data = b"CXPK" + struct.pack("<I", len(raw)) + packed

    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    if os.path.exists(out) and open(out, "rb").read() == data:
        return
    open(out, "wb").write(data)
    print("pack: %d files, %d bytes packed to %d" % (len(files), len(raw), len(data)))


main()
