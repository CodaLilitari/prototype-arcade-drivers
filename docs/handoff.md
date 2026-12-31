# Handoff

State on December 31, 2026, release v0.5.0.

## What is here

| Driver | File | State |
|---|---|---|
| Elimination | `elimination.cpp`, `elimination.ipp`, `layout/elimination.lay` | Playable with new questions. Uses the class of MAME's `atarisy1.cpp` |
| Battlestar Galactica | `bsgalac.cpp`, `tools/makedisc.cpp`, `tools/upscale_sound.py` | Runs from the trailer to the landing, see [battlestar-galactica.md](battlestar-galactica.md) |
| Space Lords | `spacelords.cpp` | Playable. Shortened copy of MAME's `gauntlet.cpp` |
| Peter Pack Rat (T-11) | `packrat_t11.cpp` | Playable, see [packrat-t11.md](packrat-t11.md) |
| Garfield's Quest | `garfield.cpp` | Runs, no sound program. The set is made with `tools/make_garfield_set.py` |
| Chimera Beast | `patches/chimerab-without-mcu.patch` | Patch for MAME, not in the release |

## Changing something

1. `python tools/add_to_mame.py PATH_TO_MAME` copies the drivers into the source of MAME 0.289 and writes the list of games to `src/mame/prototypes.flt`. A new driver goes into `DRIVERS` in this script, and its other files into `OTHERS`.
2. Build with the command in the README. After a new file or layout, add `REGENIE=1`.
3. `./prototypes -validate NAME` for every game, then a real game from the coin to the high scores.
4. The questions of Elimination are in `tools/elimination-questions.txt`. After a change, run `python tools/make_questions.py --header tools/elimination-questions.txt > mame/src/mame/atari/elimination.ipp`.
5. The coin programs of Space Lords and Elimination come from `tools/make_coin_program.py`.

For a release, write `docs/release-notes.md` and start the workflow "Windows program" with the version. It takes about 25 minutes, builds the program, validates the games and makes the release.

## Open

- Elimination: the four sound commands ($30, $33, $42 and $55) do nothing. The original sound program is lost.
- Garfield's Quest: timing, footprint color and drawing order are guesses, and there is no sound.
- Peter Pack Rat: the clocks and the speed of the music are guesses.
- Battlestar Galactica, Atari's conversion kit for Fire Fox, is in v0.5.0. `makedisc` was tested on Linux with the whole video. Its options `--upscale` and `--sound` and `upscale_sound.py` were only tested with stand-ins for Real-ESRGAN and FlashSR.

No game files, fonts or BIOS files belong in this repository.
