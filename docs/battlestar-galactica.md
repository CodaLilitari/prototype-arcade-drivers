# Battlestar Galactica

Atari's unreleased conversion kit for *Fire Fox*, build of July 24, 1984. The driver is `bsgalac.cpp`. These are the results of the tests from December 2026.

## The program

- The files are `bsgalac.zip` from [Dutchman2000's thread](https://forums.arcade-museum.com/threads/atari-battlestar-galactica-1984-fire-fox-conversion-kit-%E2%80%93-proper-roms-built-from-the-original-source.569251/). Only the chips 8B, 7B, 6B and 4A are new. The rest is MAME's `firefox` set.
- It runs on MAME's `firefox` machine without any change. The self-test reports the four new chips as errors, which is normal.
- The mission sets the number of waves: 3,000 miles have one, 6,000 two, 9,000 three, and "PRO" has four, or eight with the setting "Pro Limit". The third wave has the landing. From the second wave on, the yoke has to be pulled at "TAKE OFF", or the ship crashes.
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

## The disc file

`tools/makedisc.cpp` writes a disc file for MAME directly from the video, with ffmpeg:

- **First picture:** the cuts of the video are compared with the picture numbers of the pieces. For the 480p version of the video, picture 1 is frame 2.
- **Numbers:** they go into the metadata "AVLD", as code 0xF80000 + five decimal digits for the first field of each picture. MAME's player finds them there.
- **Sound:** it is 64.3 ms late in the video. The music over the planet shows it, because it is cut into the same pieces. All eight versions have the same music, so the sound repeats after 10 pictures, except in the first piece of a group.
- **Length:** the disc file has 45,000 pictures. The program asks for numbers up to 44,071 that belong to the disc of Fire Fox. Without them, the player would search forever. They are black after the end of the video.
- **Size:** with `--double` and `--upscale`, the pictures are 1408 x 960.

## Memory

| Address | Content |
|---|---|
| $6F | State of the game. 8 is a flight, below 7 there is no mission |
| $76 | Mission: 0 to 2 for 3,000 to 9,000 miles, 3 for PRO |
| $CB | Number of the scene |
| $D8 | First picture of the scene |
| $ED | Fuel, 160 at the start |
| $0256 | Wave, counted from 0 |

## Upscaling

In a test with [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), the small model `realesr-animevideov3` gave clean edges and no more flicker than the original. The big model `realesrgan-x4plus` invents textures and flickers.
