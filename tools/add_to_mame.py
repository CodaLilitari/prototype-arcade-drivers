#!/usr/bin/env python3
"""Copies the drivers of this repository into a copy of the MAME source.

Usage: add_to_mame.py PATH_TO_MAME
Made for MAME 0.289. It can be run again after a change.
"""
import pathlib
import shutil
import sys

DRIVERS = {"atari/packrat_t11.cpp": ["peterpakt", "peterpakta"], "atari/garfield.cpp": ["garfield", "garfieldr"],
           "atari/spacelords.cpp": ["spacelords"]}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    here = pathlib.Path(__file__).resolve().parent.parent / "mame" / "src" / "mame"
    there = pathlib.Path(sys.argv[1]) / "src" / "mame"
    listing = there / "mame.lst"
    if not listing.is_file():
        sys.exit("No MAME source in " + sys.argv[1])
    text = listing.read_text(encoding="utf-8")
    for driver, games in DRIVERS.items():
        shutil.copyfile(here / driver, there / driver)
        heading = "@source:" + driver + "\n"
        if heading not in text:
            text = text.rstrip("\n") + "\n\n" + heading
        for game in reversed(games):
            if "\n" + game + "\n" not in text:
                text = text.replace(heading, heading + game + "\n")
        print(driver)
    listing.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
