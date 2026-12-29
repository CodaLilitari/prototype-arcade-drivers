A program for Windows with the drivers for **Peter Pack Rat** (May 11 and June 1, 1984) and **Garfield's Quest** (August 2, 1984). The games are not included. The [README](../../#play-on-windows) says where to get them and where to put them.

**New in Garfield's Quest:**

- **Odie is on his leash.** It was missing because the address of its picture is empty in the released program. The converter fills it in.
- **The colors are right.** The park is green, and Jon, Garfield and Odie are shaded instead of black or blue.
- **The text can be read,** in a simple stand-in font: instructions, credits and high scores.
- **Odie can walk his whole route.** The original program has a wrong sign, so he misses his first turn and runs off the screen. The converter can make a second set that corrects this: `python make_garfield_set.py --fix-route garfield_arcade_roms.zip roms/garfieldr.zip`

**Convert the original `garfield_arcade_roms.zip` again for this version.** Move your old `garfield.zip` away first, then run `python make_garfield_set.py garfield_arcade_roms.zip roms/garfield.zip` in the unpacked folder.

How to play:

- Garfield's Quest: Button 1 starts, the arrows move Garfield and Button 2 jumps. There is no sound.
- Peter Pack Rat is playable, with sound. The speed of the music is a guess.

Built from MAME 0.289 and the source in this repository. It is under the GPL, version 2 or later, like MAME itself. It isn't made or supported by MAMEdev.
