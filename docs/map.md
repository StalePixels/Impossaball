# The original: Impossaball, 48K tape

`IMPOSBAL.TAP`, 45993 bytes, CRC32 158525A4. Hewson, 1986. All of it is on one tape file, in three blocks. The code of this game is written from this page.

Every address is one of the running game, unless a line says otherwise. Hexadecimal numbers have `0x`.

## From the file to memory

| Block | Data in the file | Loads at | What |
|---|---|---|---|
| `Impossa` | 24:76 | BASIC | loads the two others, then calls 25600 and 64512 |
| `Impossa$` | 125:6912 | 0x4000 | the loading screen, not packed |
| `Impossa.c` | 7062:38930 | 0x6400 | the program |

The program block has three parts:

- 0x6400 to 0x6CFF: an unpacker and the packed play screen. The call of 25600 unpacks it to 0x4000.
- 0x6D00 to 0xFBFF: the game. It runs at 0x5B00 to 0xE9FF.
- 0xFC00: 18 bytes that move the game down by 0x1200 and jump to 0x8000.

So the offset in the file of an address of the running game is 9366 + address - 0x5B00. Nothing is scrambled.

**The packed screen** has two levels of flags. The offsets are from 0x6400 of the loaded block: new bytes at 0x9D, flags at 0x45E, flags of the flags at 0x7B7. One bit of the last list stands for 8 bytes of flags: 1 means that the next flag byte is there, 0 that it is zero. One bit of a flag byte, from bit 0 up, stands for a byte of the screen: 0 takes the next new byte, 1 repeats the byte before. The first byte is always new.

`tools/map/original.py` reads the file by these rules.

## What is where

| Address | What |
|---|---|
| 0x5B00 | the title tune: a count, then one byte for each beat |
| 0x5C00 | a table of bytes with their bits in the other order. No code uses it |
| 0x5D00 | the screen address of each line of the play area |
| 0x5E00 | the font, codes 0x20 to 0x7F, 8 bytes each. Codes 0x21 to 0x2E, 0x3A to 0x3E and 0x73 to 0x7D are parts of the logo, 0x60 to 0x72 parts of the big digits |
| 0x6100 | the levels |
| 0x6A00 | the scroll of each floor line, for speeds 1 to 8 |
| 0x6C00 | the floor lines: 32 lines of 40 bytes, line n with a period of 32 + n pixels. With no scroll the play area starts at byte 9. Three more copies at 0x7100, 0x7600 and 0x7B00 are 2, 4 and 6 pixels to the right |
| 0x81C5 | the edge strip: 8 bytes, a period of 64 pixels |
| 0x8000 | the code, with small tables between the routines |
| 0xA200 | for each shape and each of 8 shifts: the offset of its lines, and its width in bytes |
| 0xA4A0 | the lines of the shapes, an AND byte before each pixel byte |
| 0xE000 | the ball and its shadow: offsets, then lines |
| 0xE600 | the address of the pictures' table, then the picture of each kind of thing, then the table |

### Pictures

A thing's picture is a pile of different lines, and each line repeats some times. That is how one shape gives a long and a short cylinder.

The table at 0xE66A has 7 bytes for each of 64 pictures: how many different lines, the top line on the floor side, the top line on the ceiling side, half of the width, the address of the repeat counts (2 bytes), and the shape. The top line counts from the first of the 128 lines of the play area. A set of 24 bytes at 0xA200 belongs to each shape: 3 for each shift from 0 to 7. Only shift 0 is needed here.

A shape number from 0x10 to 0x1A has a second picture in the next shape. The original shows them in turn, one pass each.

| Pictures | What |
|---|---|
| 0x00 to 0x0F | a cylinder from flat to full, 4 sizes each, that stands on its base |
| 0x10 to 0x1F | the same, fixed at half height |
| 0x20 to 0x27 | the ball of spikes on a stalk |
| 0x28 to 0x2B | the disc |
| 0x2C to 0x2F | the pole |
| 0x30 to 0x3B | the flame, 3 heights in each size |
| 0x3C to 0x3F | the hoop |

The table at 0xE602 gives the picture: 8 bytes for each kind of thing, in pairs for the four depths. The first of a pair stands on the floor or hangs from the ceiling, the second is fixed at half height. 0xFF is no picture.

**The ball** has 18 sizes, 5 to 22 pixels. 0x8677 has two bytes for each: the offset from 0x85DD of its repeat counts, and their number. 0xE000 has the offset of its lines. Sizes from 17 on are 4 bytes wide, the others 2. **Its shadow** has 18 sizes too: heights at 0x86CF, offsets at 0xE024, and no AND bytes.

**The posts** of a gate: the near one at 0x9C25 with 5 lines, repeated by 0x9C75 to 16 lines, 8 times down the picture. The far one at 0x9C7A with 3 lines, repeated by 0x9C92 to 8 lines, 8 times down.

### Texts

A string ends with 13. A byte from 0xC0 on sets the row, one from 0xA0 on the column, one below 0x20 the ink. The strings are at 0x911F to 0x9256, the pause text at 0x9238. The names of the levels are at the 8 addresses at 0x8E4F. The high scores are at 0x8FA4: 5 times 3 bytes of BCD, low byte first, and 3 letters.

A big digit has 4 font codes less 0x60, two above two, at 0x8C66. A byte 0xC0 there is a blank.

## The levels

At 0x6100: the number of levels, 8. Then 8 bytes each for the first segment, the number of segments (4), and the number of cylinders. Then at 0x6119 the offset from 0x6100 of the list of moving things, and at 0x6129 the offset from 0x6169 of each of 32 segments, 2 bytes each.

**A segment** is 256 units long and has 16 lists: 4 depths, 0x08, 0x18, 0x28 and 0x38, the farthest first, and for each depth 4 heights in the order 0x00, 0x10, 0x30, 0x20. A list has a count, and two bytes for each thing: its kind and its place in the segment.

| Kind | What | Touch |
|---|---|---|
| 1 to 3 | a cylinder on its way down | none |
| 4 | cylinder | on its end: it goes down. On its side: solid |
| 5 | spikes | on the head: the ball is lost. Below: solid |
| 6 | disc that has given its bonus | the ball is lost |
| 7 | disc, shown in every second pass | 20 more on the clock, and it becomes a 6 |
| 8 | pole | solid |
| 9, 10, 11 | flame, low to high | the ball is lost |
| 12 | hoop | the ball is lost |

A thing at height 0x00 stands on the floor, 0x30 hangs from the ceiling, and 0x10 and 0x20 are the same at half height.

**Moving things**: a count, then 6 bytes each: the offset of the thing from 0x6100 (2 bytes), the direction at the start (0xFF to the left), the lowest place, the highest place, and the direction now. At the start of a level a thing is at the highest place when it goes left, else at the lowest. It moves 4 units in each pass, and turns at an end.

At the start of a level, kinds 1 to 3 become 4 again, and 6 becomes 7, in all segments. A lost ball changes nothing.

The clock of each level is at 0x93BD in BCD: 300, 500, 500, 300, 500, 600, 600, 600. The colours of each level are three attributes at 0x9DEE: floor, wall, edge.

## Time

The interrupt only ends a HALT. One pass of the main loop has one HALT, so it takes whole frames: 5 in most scenes, sometimes 4, up to 7 in busy ones. The mean is about 5.2. The formula in `src/rules/scene.c`, `pass_frames`, is a fit to the measured times. Everything moves by the pass.

## A pass

In this order:

1. The flash bit changes. The scene is drawn: floor, far post, shadow, things from the far depth to the near one with the ball between them, near post. While the things are drawn, those within 20 units of the ball go in a list, 20 at most, and each flame in view gets the kind of this moment.
2. Every 4 passes the flame goes on: 9, 9, 9, 9, 10, 11, 11, 10.
3. A sound is chosen, the HALT, one note, and the picture goes to the screen.
4. Moving things move. The controls are read.
5. The ball moves, unless it is lost.
6. A cylinder that was hit goes down by one kind, each pass, until it is gone.
7. The clock bonus, the end of a life or a level, the clock, the score.

## The ball

The place along the corridor starts at -48; the corridor starts at 0. The depth is 6 at the wall to 57 at the front and starts at 32. The height is 6 on the floor to 57 at the ceiling.

**Speed.** With a key, the speed along changes by 1 in a pass, up to 6, and that in depth up to 4. With no key it goes back by 1 to 0. Left of -96 the speed along is 6.

**Bounce.** The height follows a table of steps. There are four, for bounce levels 0 to 3, with 6, 10, 14 and 18 steps, at the addresses at 0x8A07. The last step repeats. A push from below starts the table again: with fire down the level first goes up by 1, else down by 1. A push from above goes to the middle of the table. The floor pushes from below and the ceiling from above.

**Stuck.** When the height is the same in 3 passes one after the other, the ball stops along and in depth, and gets a push from the nearer of floor and ceiling.

**Touch.** A thing touches when the distance along and the distance in depth are both under 12, and the sum of their squares is not more than a limit for this kind at this height. The limits are bytes in the tables at 0x96D4, by the ball's height less the thing's height plus 5. A thing from height 0x20 up reads its table from the other end. The tables have 27 steps, 31 for kind 10 and 42 for kind 11.

When the new place touches something, the ball goes there in small steps instead, each the speed divided by the largest of the three speeds (fractions at 0x99DF). It stops at the last free place, with the speed of the last step. Then each thing that it touches acts.

**Solid.** The distances from the ball to the solid things are added up, along and in depth. While the sum of their squares is over 50, both are halved. The result is the new speed, and the keys do nothing until both speeds are 0.

The sides of a thing, from its height: over 0x16 is on top of a cylinder, over -5 is above the lower end, over 0x0A is on the head of spikes that stand, not over 0x06 is on the head of spikes that hang.

## Score, clock, lives

- A point for each 4 units of new ground, 100 for a cylinder.
- The clock starts when the ball is at 0, and goes down by 1 every 5 passes.
- 4 lives. A life more when the score goes from 4xxx to 5xxx, so at 5000, 15000 and so on, up to 9.
- A lost ball gives 20 more on the clock, and the level goes on as it was.
- A clock at 0 ends the ball, and then the game. Each life that is left, 9 at most, gives 200.
- The end of the level is at 1024. With cylinders left, the ball bounces back at speed 6. With none, the level is won 20 passes later, and each unit of the clock gives 10.
- After level 8 comes level 1.

When the ball is lost, it is drawn in the sizes 4 and 8 smaller, then full size once, then not at all. The colours of the play area change places in each of 6 passes, and the life ends after 9.

## Controls

A player chooses with the fire key at the title.

| Fire | Left | Right | To the front | To the wall |
|---|---|---|---|---|
| X | Q | W | L | P |
| M | O | P | S | Q |
| 5 | 1 | 2 | 3 | 4 |
| 0 | 5 | 8 | 6 | 7 |
| Kempston fire | left | right | down | up |

ENTER is pause, and fire goes on. CAPS SHIFT with SPACE goes back to the title. C, H, E, A, T, I, N and G together at the title show the start level, and L changes it.

## Sound

The speaker plays one note in each pass, and nothing else runs meanwhile. A byte below 0x80 is a place in the pitch table at 0x9F88. The pitch is the number of turns of 67 T-states between two changes of the speaker. A note has 323 turns in play and 3000 in the title tune.

- 0x80: noise, 323 turns of 64 T-states, from the refresh register.
- 0x81: 18 changes, each sooner than the last.
- 0x82 and up: bit 4 of 323 bytes from 0x8000, 0x8100 and so on, 60 T-states each.

The 8 sounds of the play are at the addresses at 0x9E26, each a count and its notes. The first is the most important. A sound starts when its cause appears, and only when nothing more important plays.

| Sound | Cause |
|---|---|
| 0 | the ball is lost |
| 1 | the clock starts |
| 2 | the level is won |
| 3 | a cylinder goes down |
| 4 | a disc |
| 5 | a push |
| 6 | a solid thing |
| 7 | the clock goes down |

The title tune has bytes with a pitch in bits 0 to 6 (0x24 is a rest) and a drum in bit 7. Each beat is first the drum or a rest, and then the note. A drum is a rest of 750 turns, noise of 750 and a rest of 1500, of 64 T-states.

## Faults

This game has them too:

- At the front edge the original clears the wrong velocity, so the ball keeps its speed in depth there.
- The extra life comes only from 4xxx to 5xxx. The code for another case can never run.
- When the ball is lost, its third picture is full size again.
- While the ball is lost, the points and the clock bonus of its last pass are given again in each pass.

## In no item

`tools/map/check.py` lists them. All are zeros, but for 120 bytes at 0xE3D0. Those look like a second copy of a part of the touch limits. No code uses them.
