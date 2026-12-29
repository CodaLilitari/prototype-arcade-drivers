#!/usr/bin/env python3
"""Makes the garfield.zip that the driver in this repository loads.

Usage: make_garfield_set.py [--fix-route] garfield_arcade_roms.zip [garfield.zip]

The input is Dutchman2000's release (https://archive.org/details/AtariGarfieldArcade).
The program in it stops before it loads any graphics and crashes when the player
moves. This script applies the changes that make it run, and puts the graphics on a
disk image where the program looks for them. The release has no font for the text, so
the script draws a simple one. Nothing of the game is in this file.

With --fix-route, Odie takes the turns on his route through the park. The program has
the wrong sign there: his third point lies further up, but he runs down. He misses it
and leaves the screen. This changes how the game plays, so it makes a set of its own,
garfieldr.zip.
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
    # Odie's leash. The routine at 9DE2 builds its picture in memory at 089C,
    # but the list of pictures for this object has an empty address
    (0xDB24, "0000", "9c08"),
    # The title screen has a leash, too, but nothing builds its picture. Put an
    # end mark there at the start:
    # JSR PC,8094 (the call that was here) / MOV #FFFF,@#089C / RTS PC
    (0x800E, "8400", "107d"),
    (0xFD20, "ff" * 12, "f7097083df15ffff9c088700"),
    # Skip the first end mark in each list to enable experimental disk reads.
    (0xFCB8, "c2fccefce2fcf6fc", "c4fcd0fce4fcf8fc"),
]
# Odie's route is a list of 48 directions at FBCE. The table at C068 has four numbers for
# each: across and down for his next point, and across and down for the footprints. Down
# is positive there, but his height counts upwards. The routine that moves him takes that
# into account (NEG at A968), the two that place the point and the footprints don't.
# Found by Coda, who also tested all 48 steps.
ROUTE_FIX = [
    (0xA902, "3760", "37e0"),  # next point: ADD R0,@#08C8 -> SUB
] + [(0xC06B + 4 * direction, "ff", "01") for direction in (1, 2, 3, 4, 14, 15, 16)]  # footprints on the way up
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


# A plain 8x8 font, drawn for this script. The original one isn't in the release
LETTERS = {
    "A": "3c66667e66666600", "B": "7c66667c66667c00", "C": "3c66606060663c00", "D": "786c6666666c7800",
    "E": "7e60607c60607e00", "F": "7e60607c60606000", "G": "3c66606e66663e00", "H": "6666667e66666600",
    "I": "3c18181818183c00", "J": "0606060606663c00", "K": "666c7870786c6600", "L": "6060606060607e00",
    "M": "c6eefed6c6c6c600", "N": "66767e7e6e666600", "O": "3c66666666663c00", "P": "7c66667c60606000",
    "Q": "3c6666666a6c3600", "R": "7c66667c6c666600", "S": "3c66603c06663c00", "T": "7e18181818183c00",
    "U": "6666666666663c00", "V": "66666666663c1800", "W": "c6c6c6d6feeec600", "X": "66663c183c666600",
    "Y": "6666663c18181800", "Z": "7e060c1830607e00", " ": "0000000000000000", "!": "6060606060006000",
    ":": "0060600000606000", "?": "3c66060c18001800", "0": "3c666e7666663c00", "1": "1838181818183c00",
    "2": "3c66060c18307e00", "3": "3c66061c06663c00", "4": "0c1c2c4c7e0c0c00", "5": "7e607c0606663c00",
    "6": "3c66607c66663c00", "7": "7e060c1818303000", "8": "3c66663c66663c00", "9": "3c66663e06663c00",
}
COPYRIGHT = "3c4299a1a199423c"
LARGE = "ABCDEFGHIJKLMNOPQRSTUVWXYZ !:?0123456789"  # order of the table in the program
SMALL = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def make_font(program):
    """Characters of 8x8 dots, two bits each. The program puts four together for a large letter."""
    font = bytearray(0x4000)

    def put(code, rows):
        for y, row in enumerate(rows):
            font[code * 16 + y * 2] = row & 0xf0
            font[code * 16 + y * 2 + 1] = row << 4 & 0xf0

    def double(half):
        return sum(3 << 2 * bit for bit in range(4) if half >> bit & 1)

    for index, letter in enumerate(LARGE):
        rows = bytes.fromhex(LETTERS[letter])
        for part, code in enumerate(program[0x55B0 + index * 4:0x55B4 + index * 4]):
            if code and not any(font[code * 16:code * 16 + 16]):
                half = [row >> (0 if part & 1 else 4) & 15 for row in rows[part // 2 * 4:part // 2 * 4 + 4]]
                put(code, [double(h) for h in half for _ in range(2)])
    for index, letter in enumerate(SMALL):
        put(0xD0 + index, bytes.fromhex(LETTERS[letter]))
    put(0x86, bytes.fromhex(COPYRIGHT))
    return font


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
    args = [arg for arg in sys.argv[1:] if arg != "--fix-route"]
    fix_route = len(args) < len(sys.argv) - 1
    if len(args) not in (1, 2) or args[0].startswith("-"):
        sys.exit(__doc__)
    target = Path(args[1] if len(args) == 2 else "garfieldr.zip" if fix_route else "garfield.zip")
    if fix_route and target.name != "garfieldr.zip":
        sys.exit("The set with the corrected route has to be called garfieldr.zip.")
    if target.exists():
        sys.exit(f"{target} already exists. Keep your original files and choose an unused output path.")
    with zipfile.ZipFile(args[0]) as source:
        files = read_banks(source)

    program = bytearray(files["gmain1.bin"] + files["gmain2.bin"])
    for address, old, new in PATCHES + (ROUTE_FIX if fix_route else []):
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
        "disk.raw": disk, "garfield_alpha.bin": make_font(program),
        "leash.bin": files["leash.bin"],
    }
    with zipfile.ZipFile(target, "x", zipfile.ZIP_DEFLATED) as result:
        for name, data in parts.items():
            result.writestr(name, bytes(data))
            print("%-16s %08x" % (name, zlib.crc32(bytes(data))))
    print("Wrote", target)


if __name__ == "__main__":
    main()
