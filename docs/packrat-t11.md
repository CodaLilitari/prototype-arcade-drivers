# Peter Pack Rat on the T-11 board

The map of the hardware is at the top of [packrat_t11.cpp](../mame/src/mame/atari/packrat_t11.cpp). This is how it was found and what isn't known.

## Read from the programs
- The memory map, the interrupts and the port between the two processors
- The four POKEYs. The sound program uses `18E0`, `18D0`, `18B0` and `1870`, so each chip answers when one address bit is low
- `3C00`: for each scene the program loads two lists that say which of 16 sprite colors wins when two sprites overlap

## Compared
Dutchman2000 posted a screenshot of the demo from his own emulation. The same moment was rendered here and compared:
- Colors are `III RRR GGG BBB`: each part times (I + 1) / 8. All 30 colors in the picture came out the same
- The bits of a sprite color run from high to low, and the background has the low half of each byte first
- 150 of 150 random points had the same color

A video of his shows that the sprite colors are all visible over the background. So the table at `3C00` is only used here where two sprites overlap.

## Not known
- What selects the second list at `3C00`. The driver always uses the first
- The clocks, and the rate of the sound interrupt (240 Hz here), which sets the speed of the music
- The option switches
- What the outputs at `3400` to `3407` do. They may be lamps or coin counters

## May 11 and June 1
Only one instruction is different, at `E38A`:

| | |
|---|---|
| May 11 | `MOVB #1,0128` |
| June 1 | `CLRB 0128` |

`0128` picks the line with the price. May always shows "2 COINS 1 PLAY" and June "1 COIN 1 PLAY". The sound program counts the coins, and it is the same in both: one coin is half a credit. The new instruction is one word shorter, so everything behind it moved by two bytes. That is why thousands of bytes differ when the files are compared.
