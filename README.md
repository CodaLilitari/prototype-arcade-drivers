# Prototype arcade drivers

Emulation for arcade prototypes that MAME doesn't run, or not without a missing chip. The games come from the files that preservationists have released, mostly by Dutchman2000 from Atari's own backups. **Bring your own files.** Nothing of the games is in here.

<p align="center">
  <img src="docs/screenshots/elimination-title.png" width="288" alt="Title screen of Elimination">
  <img src="docs/screenshots/elimination-two-players.png" width="288" alt="Elimination: two players look for the things that are not sticky">
  <img src="docs/screenshots/elimination-challenge.png" width="288" alt="Elimination: a challenge round with one item to find">
</p>
<p align="center">
  <img src="docs/screenshots/spacelords-stun.png" width="288" alt="Space Lords: four ships in the corners, one of them with its shield up">
  <img src="docs/screenshots/spacelords-laser.png" width="288" alt="Space Lords: a round with asteroids">
  <img src="docs/screenshots/spacelords-mixed.png" width="288" alt="Space Lords: choosing a power before a round">
</p>
<p align="center">
  <img src="docs/screenshots/packrat-junkyard.png" width="288" alt="Peter Pack Rat in the junkyard, version of June 1984">
  <img src="docs/screenshots/packrat-tree.png" width="288" alt="Peter Pack Rat in the tree with two owls">
</p>
<p align="center">
  <img src="docs/screenshots/garfield-title.png" width="288" alt="Title screen of Garfield's Quest with Jon, Garfield and Odie">
  <img src="docs/screenshots/garfield-park.png" width="288" alt="Garfield, Jon and Odie on a leash in the park">
  <img src="docs/screenshots/garfield-route.png" width="288" alt="Odie's footprints in the park">
</p>

| Game | State |
|---|---|
| **Elimination**, 1985 (Atari Games) | Playable, for one or two players, with new questions. An unreleased quiz game, first called Quink. Its questions and its sound program are missing |
| **Space Lords**, 1985 (Atari Games) | Playable, for one to four players. An unreleased game by Ed Logg in the style of Warlords. The sound and the original lettering are those of Gauntlet, which are optional |
| **Peter Pack Rat**, May 11 and June 1, 1984 (Atari) | Playable, with sound. The first version of the game, for a board that was never released |
| **Garfield's Quest**, August 2, 1984 (Atari) | Garfield walks Odie on a leash through the park and can jump. The sound program and the font for the text aren't in the available files |
| **Chimera Beast**, set 1, 1993 (Jaleco) | Runs without the dump of its protection chip. A small patch for MAME |

They are drivers for [MAME](https://www.mamedev.org/), but not part of it, and MAMEdev has nothing to do with them. Please don't report problems with them there.

## Play on Windows

1. Get `prototypes-windows.zip` from the [releases](../../releases) and unpack it.
2. Put the game files into its `roms` folder, without unpacking them:
   - Elimination: `quink_roms.zip` from [Dutchman2000's thread](https://forums.arcade-museum.com/threads/unknown-atari-arcade-game-quink.558565/). Rename it to `elimination.zip`. It also needs `atarisy1.zip`, which is the BIOS of the System 1 board in MAME.
   - Space Lords: `spacelords (Prototype).zip` from [Dutchman2000's thread](https://forums.arcade-museum.com/threads/atari-games-space-lord-game-from-1985.558799/). Rename it to `spacelords.zip`.
   - Peter Pack Rat: `peterpakt.zip` (June) or `peterpakta.zip` (May) from [Dutchman2000's thread](https://forums.arcade-museum.com/threads/more-atari-games-peter-packrat-prototype-roms.559970/page-3).
   - Garfield's Quest: `garfield_arcade_roms.zip` from the [Internet Archive](https://archive.org/details/AtariGarfieldArcade). It has to be converted once, see below.
3. Start `prototypes.exe` and pick the game.

- **Elimination** can be played with the mouse. Click on "INSERT COIN" and "1 PLAYER" below the picture, and then on the boxes. Pick the version with new questions from the list. The other one is the original, which stops after the choice of the topic.
- **Space Lords** starts with left Alt, which is also the shield. The left and right arrows move the deflector around your ship, and left Ctrl uses the power of the round. Before the first round, it also changes the kind of round: capture, stun, laser or mixed. For more players or a mouse, set the controls in the input menu.
- **Peter Pack Rat** needs two coins. Press 5 twice. The arrows move, left Ctrl jumps and left Alt throws.
- **Garfield's Quest** starts with Button 1 (normally left Ctrl). The arrows move Garfield. Button 2 (normally left Alt) makes him jump. Odie only runs while the arrows point roughly the way he wants to go. In the original program he misses his first turn and runs off the screen. A second set corrects this, see [Odie's route](#odies-route).

Tab opens the input menu.

## Elimination

Two or more of the eight items on the board belong to the same category. Find the other ones before the time runs out. Every find is worth 150 points and gives you more time. A mistake costs one of your five lives. After five boards, there is a challenge round. Its boards have only one item to find, and every find is worth 50 points more than the last one. It ends with the first mistake.

| | Boxes | Start | Coin |
|---|---|---|---|
| **Player 1** | mouse, or Q W E, A D, Z X C | 1 | 5 |
| **Player 2** | keypad: 7 8 9, 4 6, 1 2 3 | 2 (for both) | 5, one more coin |

The original questions are lost, except for the one in the demo. The program has space for 342 categories in five topics and shows how they were stored. The second version in the list has 105 new categories with 1,045 items. They were written for this driver.

You can write your own. Change a copy of `elimination-questions.txt`, which explains the format, and make a set from it:

```sh
python make_questions.py my-questions.txt quink_roms.zip roms/eliminationq.zip
```

There is no sound, because the sound program is missing, too. The start-up test shows errors for the ROMs and then goes on. That is normal for this version.

## Space Lords

You are the red ship at the top left. The computer plays the ships without a player. Keep the comets away from your wall with the deflector and break the walls of the others. The last ship wins the round.

- **Capture:** hold the button to catch a comet with your deflector, and let go to throw it.
- **Stun:** send out waves. A deflector that is hit stands still for a second.
- **Laser:** shoot at the asteroids, which break into smaller ones.
- **Mixed:** pick one of the three with the arrows before the round.

The shield lasts five seconds, and what is left of it is worth points.

The game was made for the board of Gauntlet and uses its sound and its lettering. They aren't in the release. Without them, there is no sound, and a plain font shows the text. If you have `gauntlet.zip` for MAME, copy these three files from it into `spacelords.zip`:

- `136037-104.6p` (lettering)
- `136037-119.16s` and `136037-120.16r` (sound)

The lettering file is only half as long in older versions of the set. MAME mentions it, but it works.

Atari never finished the game. The errors at the start are part of it, and it restarts at the end of a game if the coin option is set to "Free Play". You don't need that option. The game starts without coins.

## Garfield's Quest

**Upgrading from an older version?** Convert the original archive again. Set aside any old `roms/garfield.zip` first. The converter refuses to overwrite files.

Run this from the unpacked Windows release with the original ZIP in the same directory. In a source checkout, the script lives under `tools/`.

```sh
python make_garfield_set.py garfield_arcade_roms.zip roms/garfield.zip
```

The [May 28 four-chip set](https://forums.arcade-museum.com/threads/ataris-garfield-arcade-game-roms.557678/page-7#post-5108771) has the same program as May 25 once interleaved. Its disk image is identical to the May 25 one. Keep those archives separate. The converter needs the original WAVE and PARK graphics, which the May set does not supply together.

The converter enables graphics reads, fills in the missing address for the picture of Odie's leash and replaces two unsupported divisions with a quotient routine. It builds a raw disk and substitutes 64 PARK0 stamps for scrambled title figures. It also draws a simple font for the text, because the original one isn't in the archive. The driver takes the leash and the footprints from the LEASH graphics. Where the hardware had them is inferred from the program and artwork.

### Odie's route

Odie has a route of 48 steps through the park, up to the picnic table. The program has a wrong sign in it. At the third step he runs down, but his next point lies above him, so he misses it and leaves the screen. The footprints on the way up are off for the same reason.

With `--fix-route`, the converter corrects both and makes a second set. It can be in the same folder as the first one.

```sh
python make_garfield_set.py --fix-route garfield_arcade_roms.zip roms/garfieldr.zip
```

In one of the [screenshots of another version](https://forums.arcade-museum.com/threads/ataris-garfield-arcade-game-roms.557678/page-9#post-5165126), the marks of the first six steps are on the ground, so Odie took this turn there.

## Build it yourself

You need what [MAME needs](https://docs.mamedev.org/initialsetup/compilingmame.html).

```sh
git clone --depth 1 --branch mame0289 https://github.com/mamedev/mame.git
python tools/add_to_mame.py mame
cd mame
make SUBTARGET=prototypes SOURCEFILTER=src/mame/prototypes.flt TOOLS=0 -j4
```

For Chimera Beast, use `git apply ../patches/chimerab-without-mcu.patch` and add the line `+chimerab` to `src/mame/prototypes.flt`.

## How sure is this?

There are no schematics for the boards of Peter Pack Rat and Garfield's Quest. What was read from the programs, what was compared and what is a guess is in [docs/packrat-t11.md](docs/packrat-t11.md) and at the top of each driver.

- **Elimination:** MAME emulates the board. How the buttons are connected was read from the program. Which button belongs to which box is certain, because the program marks the box. The two lookup PROMs for the graphics follow from the order in which the program numbers its tiles, and every picture is complete with them. There was no picture of the running game to compare with.
- **Space Lords:** the board is that of Gauntlet, which MAME emulates from the schematics. With the original lettering, the high score table is the same dot for dot as in a [screenshot by Dutchman2000](https://forums.arcade-museum.com/threads/atari-games-space-lord-game-from-1985.558799/). How the four dials are read was worked out from the program, and its own test shows them correctly. Which way they turned is a guess.
- **Peter Pack Rat:** the picture was compared with a screenshot by Dutchman2000 from his own emulation. 150 of 150 random points have the same color. The clocks and the speed of the music are guesses.
- **Garfield's Quest:** the picture was compared with the [screenshots of another version](https://forums.arcade-museum.com/threads/ataris-garfield-arcade-game-roms.557678/page-9#post-5165126) that Dutchman2000 posted. With the letters from his pictures, the instructions and the high scores are the same dot for dot, except for the color of the background. The timing, the color of the footprints and what is drawn in front of what are guesses.

If you know one of these boards, please open an issue.

## Credits

- Dutchman2000 found, rebuilt and released the four Atari games
- Aaron Giles wrote MAME's drivers for Gauntlet, which the one for Space Lords is based on, and for System 1, which runs Elimination
- Aesthetic-Engine wrote the driver for Garfield's Quest that this one is based on, and Aaron Giles the one for Atari System 2 behind it
- Andrei Kiralv, with Red (Claude, by Anthropic), who worked out the Peter Pack Rat board and wrote its driver, the controls of Space Lords and Elimination and what replaces their missing parts, the new questions, the colors, the text and the leash in Garfield's Quest, the changes for the other games and the tools
- Coda (Codex) checked the controls, corrected the coordinate calculations and found the footprints and the error in Odie's route

The code is under the [BSD 3-Clause license](LICENSE), like most of MAME, so it can go there. MAME as a whole is under the GPL, version 2 or later, and so is the program in the releases. The games belong to their owners.
