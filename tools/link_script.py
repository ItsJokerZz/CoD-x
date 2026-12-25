import os
import struct
import subprocess
import sys

ANCHOR = "    .bss :\n"
TEXT_ANCHOR = "    .text :\n    {\n"
FINI = "    .fini :\n    {\n        FILL (0x90909090)\n        KEEP (*(.fini .fini.*))\n    }\n"
STAY_ALIGN = 0x4000
TITLE_ALIGN = 0x4000
TITLE_SECTION = ".bss.codx_title_"
BATCH = 64
EMBED_SECTION = b"codx_embed"
EMBED_RECORD = 24
EMBED_SIZE_AT = 8
EMBED_PATH_AT = 16


def symbol_tables(objdump, objects):
    files = []
    for folder, _, names in os.walk(objects):
        files += [os.path.join(folder, name) for name in sorted(names) if name.endswith(".o")]
    tables = {}
    for start in range(0, len(files), BATCH):
        batch = files[start:start + BATCH]
        text = subprocess.run([objdump, "-t"] + batch, capture_output=True, text=True).stdout
        current = None
        for line in text.splitlines():
            line = line.rstrip("\r")
            if ":     file format" in line:
                current = line.split(":     file format")[0].strip()
                tables[current] = []
            elif current and line[:1] in "0123456789abcdef" and len(line.split()) >= 4:
                tables[current].append(line)
    return tables


def embed_records(path):
    with open(path, "rb") as handle:
        data = handle.read()
    if EMBED_SECTION not in data:
        return []

    table, = struct.unpack_from("<Q", data, 40)
    size, count, names_index = struct.unpack_from("<HHH", data, 58)
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, table + size * index) for index in range(count)]
    names_at = sections[names_index][4]

    def name_of(section):
        start = names_at + section[0]
        return data[start:data.index(b"\0", start)]

    embed = next((index for index, section in enumerate(sections) if name_of(section) == EMBED_SECTION), None)
    if embed is None:
        return []

    records = []
    for section in sections:
        if section[1] != 4 or section[7] != embed:
            continue
        symbols = sections[section[6]]
        for at in range(section[4], section[4] + section[5], 24):
            place, info, addend = struct.unpack_from("<QQq", data, at)
            if place % EMBED_RECORD != EMBED_PATH_AT:
                continue
            _, _, _, home, value, _ = struct.unpack_from("<IBBHQQ", data, symbols[4] + 24 * (info >> 32))
            start = sections[home][4] + value + addend
            text = data[start:data.index(b"\0", start)].decode("utf-8")
            size_at = sections[embed][4] + place - EMBED_PATH_AT + EMBED_SIZE_AT
            records.append((text, struct.unpack_from("<Q", data, size_at)[0]))
    return records


def check_embeds(project, objects):
    problems = []
    count = 0
    for folder, _, names in os.walk(objects):
        for name in sorted(names):
            if not name.endswith(".o"):
                continue
            path = os.path.join(folder, name)
            for text, size in embed_records(path):
                count += 1
                full = os.path.join(project, text)
                real = os.path.getsize(full) if os.path.isfile(full) else -1
                if real != size:
                    problems.append("%s was compiled with %s at %d bytes, it has %d now" % (path, text, size, real))
    if not count:
        problems.append("no built-in files were found in the object files")
    return problems


def owner_of(path, titles):
    parts = os.path.normpath(path).split(os.sep)
    for index, part in enumerate(parts[:-1]):
        if part == "TITLES" and parts[index + 1] in titles:
            return parts[index + 1]
    return ""


def check_titles(objdump, objects, titles):
    tables = symbol_tables(objdump, objects)
    owners = {}
    problems = []
    for path, lines in tables.items():
        title = owner_of(path, titles)
        for line in lines:
            if TITLE_SECTION not in line:
                continue
            flags = line[17:24]
            name = line.split()[-1]
            section_title = line.split(TITLE_SECTION)[1].split()[0]
            if "w" in flags or "u" in flags[:1]:
                problems.append("%s: shared copy of %s is in the %s static area" % (path, name, section_title))
            if section_title != title:
                problems.append("%s: %s is in the %s static area but the file is not in TITLES/%s" % (path, name, section_title, section_title))
            if " g " in line:
                owners[name] = section_title
    for path, lines in tables.items():
        title = owner_of(path, titles)
        for line in lines:
            if "*UND*" in line:
                name = line.split()[-1]
                if name in owners and owners[name] != title:
                    problems.append("%s uses %s, which lives in the %s static area" % (path, name, owners[name]))
    return problems


def main():
    project, objects, out = sys.argv[1], sys.argv[2], sys.argv[3]
    linker = os.path.join(os.environ["SCE_ORBIS_SDK_DIR"], "host_tools", "bin", "orbis-ld.exe")
    titles = sorted(name for name in os.listdir(os.path.join(project, "source", "TITLES")) if os.path.isdir(os.path.join(project, "source", "TITLES", name)))

    sample = None
    for folder, _, names in os.walk(objects):
        for name in names:
            if name.endswith(".o"):
                sample = os.path.join(folder, name)
                break
        if sample:
            break
    if not sample:
        sys.exit("link_script: no object files in %s" % objects)

    problems = check_titles(os.path.join(os.path.dirname(linker), "orbis-objdump.exe"), objects, set(titles))
    if problems:
        for problem in problems[:40]:
            print("link_script: error: " + problem)
        sys.exit("link_script: %d title static memory problem(s), titles share one area so only a title's own files may use it" % len(problems))

    problems = check_embeds(project, objects)
    if problems:
        for problem in problems[:40]:
            print("link_script: error: " + problem)
        sys.exit("link_script: %d built-in file(s) are out of date in the compiled code" % len(problems))

    default = out + ".default"
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    subprocess.run([linker, "--extract-script=" + default, "--oformat=prx", "-o", default + ".prx", sample], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not os.path.exists(default):
        sys.exit("link_script: orbis-ld did not write its default script")

    with open(default, encoding="utf-8") as handle:
        text = handle.read().replace("\r\n", "\n")
    os.remove(default)
    if os.path.exists(default + ".prx"):
        os.remove(default + ".prx")

    if text.count(ANCHOR) != 1:
        sys.exit("link_script: the default script has no single .bss section to place titles before")

    for anchor in (TEXT_ANCHOR, FINI):
        if text.count(anchor) != 1:
            sys.exit("link_script: the default script changed, it has %d of %r" % (text.count(anchor), anchor.strip().splitlines()[0]))

    stay = ["    .codx_stay :", "    {", "        FILL (0x90909090)", "        KEEP (*(.text.codx_stay))", "        . = ALIGN (0x%X);" % STAY_ALIGN, "        __codx_stay_end = .;", "    }", ""]
    text = text.replace(FINI, "")
    text = text.replace(TEXT_ANCHOR, FINI + "\n".join(stay) + TEXT_ANCHOR)

    sizes = ["SIZEOF (.codx_title_%s)" % title for title in titles]
    largest = sizes[0]
    for size in sizes[1:]:
        largest = "MAX (%s, %s)" % (largest, size)

    block = ["    . = ALIGN (0x%X);" % TITLE_ALIGN, "    __codx_title_bss = .;"]
    for title in titles:
        block.append("    .codx_title_%s __codx_title_bss (NOLOAD) : { *(.bss.codx_title_%s) __codx_title_end_%s = .; }" % (title, title, title))
    block.append("    . = __codx_title_bss + %s;" % largest)
    block.append("")

    text = text.replace(ANCHOR, "\n".join(block) + "\n" + ANCHOR)

    if os.path.exists(out):
        with open(out, encoding="utf-8") as handle:
            if handle.read() == text:
                print("link_script: %d titles share one static memory area, unchanged" % len(titles))
                return
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    print("link_script: %d titles share one static memory area" % len(titles))


if __name__ == "__main__":
    main()
