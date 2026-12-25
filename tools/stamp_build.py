import hashlib
import os
import re
import sys

root = sys.argv[1] if len(sys.argv) > 1 else "."
header = os.path.join(root, "source", "headers", "SHARED", "core", "build.hpp")
source = os.path.join(root, "source")

SKIP_FOLDERS = ("data/T7/zone",)
SKIP = (".zip",)

digest = hashlib.sha1()
for folder, dirs, files in os.walk(source):
    dirs[:] = sorted(name for name in dirs if os.path.relpath(os.path.join(folder, name), source).replace("\\", "/") not in SKIP_FOLDERS)
    for name in sorted(files):
        path = os.path.join(folder, name)
        if name.endswith(SKIP) or os.path.samefile(path, header):
            continue
        relative = os.path.relpath(path, source).replace("\\", "/")
        digest.update(relative.encode("utf-8") + b"\0")
        with open(path, "rb") as handle:
            digest.update(handle.read().replace(b"\r\n", b"\n"))
        digest.update(b"\0")

short = digest.hexdigest()[:7]

with open(header, "r", encoding="utf-8", newline="") as handle:
    text = handle.read()

hash_match = re.search(r'#define CODX_HASH "([0-9a-f]*)"', text)
build_match = re.search(r"#define CODX_BUILD (\d+)", text)
if not hash_match or not build_match:
    sys.exit("stamp_build: CODX_HASH or CODX_BUILD missing from build.hpp")

if hash_match.group(1) == short:
    print("stamp_build: build %s %s unchanged" % (build_match.group(1), short))
    sys.exit(0)

build = int(build_match.group(1)) + 1
text = text.replace(hash_match.group(0), '#define CODX_HASH "%s"' % short)
text = text.replace(build_match.group(0), "#define CODX_BUILD %d" % build)

with open(header, "w", encoding="utf-8", newline="") as handle:
    handle.write(text)

print("stamp_build: build %d %s" % (build, short))
