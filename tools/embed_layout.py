import json
import os
import re
import sys

ALIGN = 16
SLOT = re.compile(r'EMBED_(TEXT|FILE)\(\s*(\w+)\s*,\s*"([^"]+)"\s*\)')
EXTRA = {"TEXT": 1, "FILE": 0}
LIST = re.compile(r'#define (\w+)\(X\)((?:[^\n]*\\\n)*[^\n]*)')
ENTRY = re.compile(r'X\(([^()]*)\)')
ARGUMENT = re.compile(r'\s*("(?:[^"\\]|\\.)*"|[^,]+?)\s*(?:,|$)')
MAKER = re.compile(r'#define (\w+)\(([^)]*)\)\s*EMBED_(TEXT|FILE|RODATA)\(\s*(\w*)##(\w+)\s*,\s*"([^"]*)"\s*(\w+)\s*(?:"([^"]*)")?\s*\)')
DATA_PATH = re.compile(r'"(source/data/[^"]+\.\w+)"')


def align(value):
    return (value + ALIGN - 1) & ~(ALIGN - 1)


def touch_changed(project, used, record):
    before = {}
    if os.path.exists(record):
        with open(record, encoding="utf-8") as handle:
            before = json.load(handle)

    now = {}
    for source, paths in used.items():
        states = {}
        for path in sorted(paths):
            full = os.path.join(project, path)
            if os.path.isfile(full):
                state = os.stat(full)
                states[path] = [state.st_size, state.st_mtime_ns]
        if states:
            now[source] = states

    for source, states in now.items():
        if before.get(source) != states:
            os.utime(os.path.join(project, source))
            print("embed_layout: %s is compiled again, its built-in files changed" % source)

    os.makedirs(os.path.dirname(record), exist_ok=True)
    with open(record, "w", encoding="utf-8", newline="\n") as handle:
        json.dump(now, handle, indent=1, sort_keys=True)


def main():
    project, out = sys.argv[1], sys.argv[2]
    source = os.path.join(project, "source")
    titles = {name for name in os.listdir(os.path.join(source, "TITLES")) if os.path.isdir(os.path.join(source, "TITLES", name))}

    slots = []
    used_files = {}
    for folder, dirs, names in os.walk(source):
        dirs.sort()
        for name in sorted(names):
            if not name.endswith(".cpp"):
                continue
            source_name = name
            with open(os.path.join(folder, name), encoding="utf-8", errors="ignore") as handle:
                text = handle.read()
                found = SLOT.findall(text)
                lists = {name: [[part.strip('"') for part in ARGUMENT.findall(entry) if part] for entry in ENTRY.findall(body)] for name, body in LIST.findall(text)}
                for maker, params, kind, prefix, symbol_param, before, path_param, after in MAKER.findall(text):
                    names = [param.strip() for param in params.split(",")]
                    if symbol_param not in names or path_param not in names:
                        continue
                    for name, entries in lists.items():
                        if re.search(r'\b%s\(\s*%s\s*\)' % (name, maker), text):
                            found += [(kind, prefix + entry[names.index(symbol_param)], before + entry[names.index(path_param)] + after) for entry in entries if len(entry) >= len(names)]
                paths = {path for _, _, path in found} | set(DATA_PATH.findall(text))
                if paths:
                    used_files[os.path.relpath(os.path.join(folder, source_name), project).replace(os.sep, "/")] = paths
                for kind, symbol, path in found:
                    if kind not in EXTRA:
                        continue
                    size = os.path.getsize(os.path.join(project, path)) + EXTRA[kind]
                    parts = path.split("/")
                    group = parts[2] if len(parts) > 3 and parts[0] == "source" and parts[1] == "data" and parts[2] in titles else ""
                    slots.append((group, symbol, size, kind))

    touch_changed(project, used_files, os.path.join(os.path.dirname(out), "embed_files.json"))

    offsets = {}
    shared = 0
    for group, symbol, size, _ in slots:
        if not group:
            offsets[symbol] = shared
            shared = align(shared + size)

    largest = 0
    ends = {}
    for title in sorted(titles):
        used = shared
        for group, symbol, size, _ in slots:
            if group == title:
                offsets[symbol] = used
                used = align(used + size)
        ends[title] = used
        largest = max(largest, used)

    total = max(largest, shared, ALIGN)
    lines = [
        "__asm__(",
        '    ".pushsection .bss\\n"',
        '    ".balign %d\\n"' % ALIGN,
        '    ".global codx_embed_overlay\\n.hidden codx_embed_overlay\\n"',
        '    "codx_embed_overlay:\\n"',
        '    ".zero %d\\n"' % total,
        '    ".popsection\\n"',
    ]
    for group, symbol, size, kind in slots:
        lines.append('    ".global %s\\n.hidden %s\\n.set %s, codx_embed_overlay + %d\\n"' % (symbol, symbol, symbol, offsets[symbol]))
        if kind == "FILE":
            end = symbol + "_end"
            lines.append('    ".global %s\\n.hidden %s\\n.set %s, codx_embed_overlay + %d\\n"' % (end, end, end, offsets[symbol] + size))
    lines.append(");")
    for title in sorted(titles):
        lines.append('extern "C" uint8_t __codx_title_end_%s[] __attribute__((visibility("hidden")));' % title)
    lines.append("static constexpr size_t EMBED_OVERLAY_SIZE = %d;" % total)
    lines.append("static const embed_title_t EMBED_TITLES[] = {")
    for title in sorted(titles):
        lines.append('    { "%s", %d, __codx_title_end_%s },' % (title, ends[title], title))
    lines.append("};")
    text = "\n".join(lines) + "\n"

    os.makedirs(os.path.dirname(out), exist_ok=True)
    if os.path.exists(out):
        with open(out, encoding="utf-8") as handle:
            if handle.read() == text:
                print("embed_layout: %d slots, %d bytes, unchanged" % (len(slots), total))
                return
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    print("embed_layout: %d slots, %d bytes (shared %d)" % (len(slots), total, shared))


if __name__ == "__main__":
    main()
