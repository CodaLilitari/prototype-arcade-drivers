#!/usr/bin/env python3
"""Makes the garfield.zip that the driver in this repository loads.

Usage: make_garfield_set.py garfield_arcade_roms.zip [garfield.zip]

The input is Dutchman2000's release (https://archive.org/details/AtariGarfieldArcade).
The program in it stops before it loads any graphics and crashes when the player
moves. This script applies the changes that make it run, and puts the graphics on a
disk image where the program looks for them. Nothing of the game is in this file.
"""
import sys
from pathlib import Path
import zipfile
import zlib

# address, bytes that must be there, bytes to write
PATCHES = [
    # Both sites clear R0, divide R0:R1 by 1024 and use only the quotient.
    # MOV R1,R0 / SWAB R0 / BIC #$FF00,R0 / ASR R0 / ASR R0 / RTS PC.
    # This is specific to these callers. It does not compute the remainder
    # or preserve DIV flags. ASR R0 is octal 006200 (little-endian 80 0C).
    (0xA830, "17720004", "f709fc54"),
    (0xA83E, "17720004", "f709ee54"),
    (0xFD30, "ff" * 14, "4010c000c04500ff800c800c8700"),
    # One kind of object has no picture. Give it an empty one
    (0xDB24, "0000", "20fd"),
    (0xFD20, "ffffffff", "00000000"),
    # Skip the first end mark in each list to enable experimental disk reads.
    (0xFCB8, "c2fccefce2fcf6fc", "c4fcd0fce4fcf8fc"),
]
DISK = [("wave%d.bin" % i, 0x60000 + i * 0x8000) for i in range(4)] + [("park%d.bin" % i, 0x80000 + i * 0x8000) for i in range(4)]


# The disk image needs all eight original graphics banks. The later
# four-chip release has a different layout and lacks the WAVE banks.
EXPECTED = {
    "leash.bin": (0x4000, 0xf517c9a9),
    "gmain1.bin": (0x4000, 0xfd5e9e2e), "gmain2.bin": (0x4000, 0x92876477),
    "park0.bin": (0x8000, 0xb96977cd), "park1.bin": (0x8000, 0x4401d046),
    "park2.bin": (0x8000, 0x67514167), "park3.bin": (0x8000, 0x3660d1d9),
    "wave0.bin": (0x8000, 0x8ee5a47c), "wave1.bin": (0x8000, 0xe9dc23f1),
    "wave2.bin": (0x8000, 0x23c4f134), "wave3.bin": (0x8000, 0x95e4d89c),
}


def read_banks(source):
    files = {}
    for info in source.infolist():
        name = info.filename.replace("\\", "/").rsplit("/", 1)[-1].lower()
        if name not in EXPECTED:
            continue
        if name in files:
            sys.exit("Duplicate input bank: " + name)
        if (info.file_size, info.CRC) != EXPECTED[name]:
            sys.exit("Unexpected size or CRC for " + name + ". Use the original garfield_arcade_roms.zip.")
        files[name] = source.read(info)
    missing = sorted(EXPECTED.keys() - files.keys())
    if missing:
        sys.exit("Use garfield_arcade_roms.zip with the original program and graphics. Missing: " + ", ".join(missing))
    return files


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    target = Path(sys.argv[2] if len(sys.argv) == 3 else "garfield.zip")
    if target.exists():
        sys.exit(f"{target} already exists. Keep your original files and choose an unused output path.")
    with zipfile.ZipFile(sys.argv[1]) as source:
        files = read_banks(source)

    program = bytearray(files["gmain1.bin"] + files["gmain2.bin"])
    for address, old, new in PATCHES:
        start, old, new = address - 0x8000, bytes.fromhex(old), bytes.fromhex(new)
        if program[start:start + len(old)] != old:
            sys.exit("This is a different version of the program (at %04X)." % address)
        program[start:start + len(new)] = new

    disk = bytearray(0xA0000)
    for name, start in DISK:
        disk[start:start + len(files[name])] = files[name]
    # WAVE0 gives scrambled title figures with this program. Substitute
    # 64 PARK0 stamps for display. The intended pairing is unknown.
    disk[0x60000:0x62000] = files["park0.bin"][:0x2000]

    parts = {
        "garfield_n1.bin": program[0x0000:0x4000:2], "garfield_l1.bin": program[0x0001:0x4000:2],
        "garfield_j1.bin": program[0x4000:0x8000:2], "garfield_h1.bin": program[0x4001:0x8000:2],
        "disk.raw": disk,
        "leash.bin": files["leash.bin"],
    }
    with zipfile.ZipFile(target, "x", zipfile.ZIP_DEFLATED) as result:
        for name, data in parts.items():
            result.writestr(name, bytes(data))
            print("%-16s %08x" % (name, zlib.crc32(bytes(data))))
    print("Wrote", target)


if __name__ == "__main__":
    main()
