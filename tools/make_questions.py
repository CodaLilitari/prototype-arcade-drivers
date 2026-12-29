#!/usr/bin/env python3
"""Puts your own questions into Elimination.

Usage: make_questions.py QUESTIONS.txt quink_roms.zip roms/eliminationq.zip

elimination-questions.txt has the questions of the driver and explains the format. Change a copy
of it, or write new ones. "quink_roms.zip" is the archive from Dutchman2000's thread. The result is
the set "eliminationq". MAME says that its checksum is wrong, because it has other questions.

  make_questions.py --header QUESTIONS.txt    prints the questions for the source of the driver
"""
import pathlib
import re
import struct
import sys
import zipfile

BASE, END = 0x18000, 0x20000        # where the program expects the questions
TOPICS = ["FAME", "POP CULTURE", "IMAGINATION", "SCIENCE AND NATURE", "GENERAL KNOWLEDGE"]
TABLES = [0x18000, 0x18130, 0x18254, 0x18348, 0x18444]      # pointers to the categories of each topic
COUNTS = [76, 73, 61, 63, 69]
NAMES = ["PROGRAM.BIN", "ELIMOUT.PL0", "ELIMOUT.PL1", "ELIMOUT.PL2", "ELIMOUT.PL3"]


def read(path):
    topics, topic = {}, None
    for number, line in enumerate(pathlib.Path(path).read_text(encoding="utf-8-sig").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if not line.isascii():
            sys.exit(f"line {number}: only plain English letters are possible: {line}")
        if line.startswith("=="):
            topic = topics.setdefault(line[2:].strip(), [])
            continue
        match = re.match(r"^([^=\[]+?)\s*(?:\[(\w+)\])?\s*=\s*(.+)$", line)
        if not match or topic is None:
            sys.exit(f"line {number}: not a category: {line}")
        items = [x.strip() for x in match.group(3).split("|")]
        for text in [match.group(1)] + items:
            words = text.split()
            if not words or max(map(len, words)) > 13 or len(words) > 6:
                sys.exit(f"line {number}: doesn't fit into a box: {text}")
        if len(items) < 7 or len(set(items)) != len(items):
            sys.exit(f"line {number}: a category needs at least 7 different items")
        topic.append((match.group(1), match.group(2), items))
    return topics


def build(topics):
    if sorted(topics) != sorted(TOPICS):
        sys.exit("The topics must be " + ", ".join(TOPICS))
    data = bytearray(b"\xff" * (END - BASE))
    pos = TABLES[-1] + 4 * COUNTS[-1]
    for topic, table, count in zip(TOPICS, TABLES, COUNTS):
        groups, group_of, pointers = {}, {}, []
        for title, letter, items in topics[topic]:
            group = groups.setdefault(letter or title, len(groups) + 1)
            for item in items:
                if group_of.setdefault(item, group) != group:
                    sys.exit(f'{topic}: "{item}" is in two categories. Give both the same letter')
            record = title.encode() + bytes([0, 256 - group, 3, len(items)])
            record += b"".join(item.encode() + b"\0" for item in items) + b"\0"
            if pos + len(record) > END:
                sys.exit("Too many questions")
            data[pos - BASE:pos - BASE + len(record)] = record
            pointers.append(pos)
            pos += len(record)
        if len(groups) < 8 or len(pointers) > count:
            sys.exit(f"{topic}: needs at least 8 groups and at most {count} categories")
        for i in range(count):      # the program picks from all of them, so they repeat
            struct.pack_into(">I", data, table - BASE + 4 * i, pointers[i % len(pointers)])
    return bytes(data[:pos - BASE])


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--header":
        data = build(read(sys.argv[2]))
        data += b"\xff" * (len(data) % 2)
        print("// license:BSD-3-Clause\n// copyright-holders:Andrei Kiralv\n"
              "// The questions of tools/elimination-questions.txt. Made with tools/make_questions.py --header\n"
              "static const uint8_t f_questions[] =\n{")
        print(",\n".join("\t" + ", ".join("0x%02x" % x for x in data[i:i + 16]) for i in range(0, len(data), 16)))
        print("};")
        return
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    topics = read(sys.argv[1])
    data = build(topics)
    out = pathlib.Path(sys.argv[3])
    if out.exists():
        sys.exit(f"{out} is already there. Move it away first")
    with zipfile.ZipFile(sys.argv[2]) as source:
        files = {n.split("/")[-1].upper(): n for n in source.namelist()}
        if any(n not in files for n in NAMES):
            sys.exit(f"{sys.argv[2]} isn't the archive with {', '.join(NAMES)}")
        files = {n: source.read(files[n]) for n in NAMES}
    program = bytearray(files["PROGRAM.BIN"])
    start = BASE - 0x10000          # the program begins at $10000
    program[start:start + len(data)] = data
    files["PROGRAM.BIN"] = bytes(program)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as result:
        for name, content in files.items():
            result.writestr(name.lower(), content)
    print(f"{out}: {sum(map(len, topics.values()))} categories with {sum(len(c[2]) for t in topics.values() for c in t)} items")


if __name__ == "__main__":
    main()
