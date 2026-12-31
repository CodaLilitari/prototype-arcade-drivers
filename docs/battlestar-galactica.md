# Battlestar Galactica

Atari's unreleased conversion kit for *Fire Fox*, build of July 24, 1984. There is no driver in this repository yet. These are the results of the tests from December 2026, for whoever continues.

## The program

- The files are `bsgalac.zip` from [Dutchman2000's thread](https://forums.arcade-museum.com/threads/atari-battlestar-galactica-1984-fire-fox-conversion-kit-%E2%80%93-proper-roms-built-from-the-original-source.569251/). Only the chips 8B, 7B, 6B and 4A are new. The rest is MAME's `firefox` set.
- It runs on MAME's `firefox` machine without any change. The self-test reports the four new chips as errors, which is normal.
- The mission sets the number of waves: 3,000 miles have one, 6,000 two and 9,000 three. Only the third wave has the landing.
- Hits aren't in the program, so there is no bonus fuel. With normal play, the fuel ran out in the second wave. For a test of the landing, set the wave counter at $0256 to 2.

## The disc

The disc isn't dumped, but there is a [video of the whole disc](https://www.youtube.com/watch?v=hoUwU6dqSsQ) by ScottithGames. Picture number D is frame D + 1 of the 480p version, counted from 0. [Dave Spicer's video](https://www.youtube.com/watch?v=nTqaEFGlDAU) shows an earlier set of the program with the same recording.

| Pictures | Content | Versions | Length of a piece |
|---|---|---|---|
| 60 to 2,610 | Trailer for the attract mode | 1 | |
| 2,611 to 8,250 | Space battle | 4 | 30 |
| 8,251 to 13,050 | Landing. The first four versions roll | 8 | 10 |
| 13,051 to 13,620 | "Docking complete", launch, descent. Not used by the program | 1 | |
| 13,621 to 20,820 | Flight over the planet | 8 | 10 |
| 20,851 and 20,852 | Signatures of the team | | |

The versions are interleaved, like in *Fire Fox*. Counted from 0, piece P of version V starts at first picture + (P × number of versions + V) × length.

The mission select, the first flight, the last part of a wave and the whole second wave still use the picture numbers of *Fire Fox*, so they show something that doesn't fit.

## A disc file for MAME

`chdman createld` makes a disc file from an uncompressed YUY2 video. For the picture numbers, it needs 524 lines per frame, with the number as a Philips code (0xF80000 + five decimal digits) in lines 17 and 18 of the first field, counted from 0. The tests used raw frames of 704 × 480 at line 44 and column 8 instead, with a changed `laserdsc.cpp`.

An upscaler can clean up the compression of the video. In a test with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), the small model `realesr-animevideov3` gave clean edges and no more flicker than the original. The big model `realesrgan-x4plus` invents textures and flickers.
