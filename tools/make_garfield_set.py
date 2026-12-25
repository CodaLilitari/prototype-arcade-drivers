#!/usr/bin/env python3
"""Makes the garfield.zip that the driver in this repository loads.

Usage: make_garfield_set.py garfield_arcade_roms.zip [garfield.zip]

The input is Dutchman2000's release (https://archive.org/details/AtariGarfieldArcade).
The program in it stops before it loads any graphics and crashes when the player
moves. This script applies the changes that make it run, and puts the graphics on a
disk image where the program looks for them. Nothing of the game is in this file.
"""
import sys
import zipfile
import zlib

# address, bytes that must be there, bytes to write
PATCHES = [
    # The T-11 has no DIV instruction. Call a small routine instead
    (0xA830, "17720004", "f709fc54"),
    (0xA83E, "17720004", "f709ee54"),
    (0xFD30, "ff" * 14, "4010c000c04500ff006200628700"),
    # One kind of object has no picture. Give it an empty one
    (0xDB24, "0000", "20fd"),
    (0xFD20, "ffffffff", "00000000"),
    # The lists of the graphics to load begin with an end mark. Skip it
    (0xFCB8, "c2fccefce2fcf6fc", "c4fcd0fce4fcf8fc"),
]
DISK = [("wave%d.bin" % i, 0x60000 + i * 0x8000) for i in range(4)] + [("park%d.bin" % i, 0x80000 + i * 0x8000) for i in range(4)]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    files = {}
    with zipfile.ZipFile(sys.argv[1]) as source:
        for info in source.infolist():
            files[info.filename.replace("\\", "/").rsplit("/", 1)[-1].lower()] = source.read(info)
    missing = [n for n in ["gmain1.bin", "gmain2.bin"] + [n for n, _ in DISK] if n not in files]
    if missing:
        sys.exit("Not in this file: " + ", ".join(missing))

    program = bytearray(files["gmain1.bin"] + files["gmain2.bin"])
    for address, old, new in PATCHES:
        start, old, new = address - 0x8000, bytes.fromhex(old), bytes.fromhex(new)
        if program[start:start + len(old)] != old:
            sys.exit("This is a different version of the program (at %04X)." % address)
        program[start:start + len(new)] = new

    disk = bytearray(0xA0000)
    for name, start in DISK:
        disk[start:start + len(files[name])] = files[name]
    # The figures in wave0 are from another version than the program and come out
    # scrambled on the title screen. The first 64 pictures of park0 fit
    disk[0x60000:0x62000] = files["park0.bin"][:0x2000]

    parts = {
        "garfield_n1.bin": program[0x0000:0x4000:2], "garfield_l1.bin": program[0x0001:0x4000:2],
        "garfield_j1.bin": program[0x4000:0x8000:2], "garfield_h1.bin": program[0x4001:0x8000:2],
        "disk.raw": disk,
    }
    target = sys.argv[2] if len(sys.argv) > 2 else "garfield.zip"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as result:
        for name, data in parts.items():
            result.writestr(name, bytes(data))
            print("%-16s %08x" % (name, zlib.crc32(bytes(data))))
    print("Wrote " + target)


if __name__ == "__main__":
    main()
