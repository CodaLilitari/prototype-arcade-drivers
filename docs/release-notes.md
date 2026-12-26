A program for Windows with the drivers for **Peter Pack Rat** (May 11 and June 1, 1984) and **Garfield's Quest** (August 2, 1984). The games are not included. The [README](../../#play-on-windows) says where to get them and where to put them.

- Peter Pack Rat is playable, with sound. The speed of the music is a guess.
- Garfield's Quest now writes route tiles at the correct coordinates. The driver uses a separate inferred graphics bank for those markings. Button 1 starts, the arrows move Garfield and Button 2 jumps. Text and sound are still missing.

**Reconvert the original `garfield_arcade_roms.zip` for this version.** Keep any existing `garfield.zip` safe. Run `python make_garfield_set.py garfield_arcade_roms.zip roms/garfield.zip` from the extracted release with a free output path. The May 28 archive alone does not contain all the graphics.

Built from MAME 0.289 and the source in this repository. It is under the GPL, version 2 or later, like MAME itself. It isn't made or supported by MAMEdev.
