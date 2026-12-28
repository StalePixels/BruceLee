# The original: `BRUCELEE.TAP`

This is the map of the player's file: what is in it, where, and how the original game behaves. `tools/map/map.json` has every item with its place in the file, and `tools/map/check.py` decodes them all. The engine in `src/` is written from this page.

Addresses are those of the original while it runs. A cell is 8 x 8 pixels.

## From the tape to memory

| Block | What it is |
|---|---|
| `Bruce Lee` | the BASIC loader |
| `Bruce Lee` + `SCREEN$` | the loading screen, 6912 bytes at offset 180 of the file |
| `bruce lee3` | the game, packed, for 0x60D8. It starts with the unpacker |
| `bruce lee2` | an empty screen, packed |
| `bruce lee1` | 0x5B00 to 0x62AF: system variables and a BASIC program. The tape loads it to 0x4050 |

The tape is a copy of the memory of a running machine. `USR 24830` unpacks the game, and `USR 24833` puts the last block in place and goes on inside the ROM's `LOAD`. The small BASIC program there then puts 201 at 56008 (0xDAC8) and starts the game at 57856 (0xE200). The byte at 0xDAC8 in the file is not used.

**Packed form.** The unpacker reads the block from its last byte to its first, and writes memory from 0xFFFF down. A byte is itself. Six bytes `low high value 37 ED CB`, with the last one read first, are a run of `value`. The word at 0x60EF is the first address of the packed data, and the word at 0x60F7 the address after it.

## Data

| Address | Item |
|---|---|
| 0x6300 | the colour of each of the 256 cells |
| 0x6400 | the addresses of the 20 rooms |
| 0x6429 to 0x919F | the rooms |
| 0x9200 | the company's sign, 8 x 3 cells |
| 0x9300 to 0x9690 | the sounds and their player |
| 0x9800 | the shapes of the 256 cells |
| 0xA000, 0xA800 | the cells of the figures, to the right and to the left. Set bits are white |
| 0xB000, 0xB800 | their masks. A set bit is open |
| 0xC96B | points, six digits each |
| 0xCB1C, 0xCBBE, 0xCCA5 | the ninja, Yamo and Bruce: a record, a table of the states, and their shapes |
| 0xE000 | the banner of the title, 18 x 3 cells. The start copies it to 0x5B50 |
| 0xE24F to 0xE4D7 | all texts. The start copies them to 0xFB00, 0x92C0 and 0xFEB2 |

The letters are those of the Spectrum's ROM, from 0x3D00. The Next's ROM has the same.

### A room

64 bytes, then the cells, then the list of things.

| Offset | What it is |
|---|---|
| 0, 2 | the addresses of the shapes and the colours of cells |
| 6 | the address of the list |
| 8, 0x2D | where Bruce starts again: x, y, side. The first when he was at row 0x12 or below, else the second. Side: bit 0 is the way he looks, bit 7 says that no enemy comes |
| 11 | the border |
| 12, 13 | player 1 and player 2 were here |
| 14, 15 | the ways out by x + 1: up to the first number, up to the second, and beyond |
| 16, 17 | the same by y |
| 0x12 | 9 ways out, three for each part of y: room, x, y. Room 0xFF is a death |
| 0x30 | 3 running flames: row, first x, last x, wait. Row 0 is none |

The cells are 22 rows of 32, from row 2 of the screen. A count below 0x80 repeats the next byte. A count from 0x80 on, less 0x80, copies that many bytes. 0 ends them.

A thing in the list has a byte 0x80 + a bit for each player who did not take it yet, then x, y and code for each of its cells. 0xFF ends the list. The cells below a thing show when it is gone.

Codes of cells: 0 to 0x0F kill, 0x10 to 0x16 are lamps, 0x17 is a floor that sparks, 0x18 to 0x1F are ladders, streams and steps (a figure can climb them and stand on them), 0x20 to 0x3F are only seen, and 0x40 and up are solid.

### A figure

| Offset | What it is |
|---|---|
| 0, 1 | passes to the next step, and passes for each step: 4 for the ninja, 5 for Yamo, 3 for Bruce |
| 2 | the state |
| 3 | bit 0: it looks to the left |
| 4 | pixels below its row |
| 5 | colour |
| 6, 7 | x and y of its top left cell |
| 8, 9 | the part of the screen to restore |
| 10 | dying: 0, or a count to 0x64 |
| 11 | its input: 1 right, 2 left, 4 down, 8 up, 0x10 fire |
| 12, 13 | steps of a jump or a fall, and steps of a run |
| 14 | harm |
| 15 | the state from before its death |
| 16 | steps until an enemy comes again |
| 17 | the harm of the last hit by Bruce |
| 18 + 4n | state n: the address of its shape, and of its routine |

A shape is a width and a height in cells, and the codes of its cells.

### Sounds

A sound is a list of phrases, a phrase a list of notes. A note is the address of its wave, how often the wave repeats, and a pause. A wave is a list of times: after each of them the speaker changes. A word of 0 ends each list. A time `n` is 26n + 92 T-states, and a wave ends with 100 more. A pause `n` is 26n.

| Sound | Data | Length |
|---|---|---|
| title and end | 0x935C | 15.56 s, and a key stops it |
| Bruce dies | 0x933A | 0.51 s. The game stands still |
| a lamp | 0x9346 | 0.03 s |
| a hit | made: 11 random changes, a little longer each time from 0xF5 loops of 13 T-states down to 1 | 0.01 s |
| a step of Bruce | the speaker changes once | |

## Time

The interrupt counts, and the main loop uses one count for each pass. A pass is one frame, 50 in a second, in every room. A figure takes a step each time that its wait is over.

In a pass: the streams, flames and other things of the room, then a step of the ninja, Yamo and Bruce. In a pass in which the streams move, no figure takes its step. Then the ends: Bruce is dead, an enemy is below the room, Bruce is out of the room.

The original stands still during a sound, and interrupts in that time are lost.

## The states

`free` below means that there is no solid cell on that side. `ground` is a solid cell, a ladder or a stream under any cell of the shape. A ladder holds a figure when a row of its shape has two ladder cells, or all but one.

| State | What it does |
|---|---|
| 1 stand | goes on by its input. Up and a side: turns and walks. No ground: 14 on a ladder, else 17 |
| 2, 3 walk | 2 moves one cell, 3 counts the steps of the run. Fire and the same side, after two steps: 4. Up and the side, with room above: 10 |
| 4, 5 kick | 4 hits with 8, 5 moves a cell, at most 3 times. A hit ends it |
| 6, 7 thrown | slides back, lies for 20 passes, and then stands, or dies when the harm is enough |
| 8 lie | while the input is down |
| 9, 10 jump | ten steps at the heights of the table at 0xD018, a cell further in every second step |
| 11, 22 punch | 22 hits with 9, and 11 is the arm that stays for 15 passes |
| 12, 18 | gets ready to jump up, then 13 |
| 13 hop | up along the same table. In its third step it can take a ladder |
| 14, 15 climb | half a cell for each step. 15 is half way to the side |
| 16 pray | the last room |
| 17 fall | 2 pixels every 2 passes |
| 19 struck | with harm below 10: a cell back, 20. Else 21, and it is thrown |

The ninja has only stand, walk, the punch, falls and what a hit does. A figure that is thrown to the left moves a cell in the first step. To the right it stays, because its shape gets wider.

**A hit** reaches a figure in the same row or one row higher, 1 or 2 cells ahead (0 or 1 to the left). The harm is 8 for a kick and 9 for a punch, and double when the one who hits is not the ninja. The struck figure turns to face the hit.

**The end of a figure**: harm of 0x35, or 0x23 for the ninja. A dead enemy comes again after 0x32 steps at the place where Bruce would start again, and in a new room after 0x28, or 0x0A after the game was won once.

**Dying** counts from 1 to 0x64, and every two passes the figure shows or not. For Bruce it starts at 0x4B when the sound is on.

## The enemies

An enemy that walks or stands wants, in this order:

1. In Bruce's row: fire at a distance of 2 cells, a kick at 4 cells, else the way to Bruce. When it looks the wrong way it turns, and waits 0x32 passes.
2. In another row: Yamo climbs up when Bruce is more than one row higher and there is a ladder. With one chance in 4, an enemy hits the other enemy that is 2 cells from it. Else it walks, and turns at a wall.

On a ladder Yamo goes up until he is in Bruce's row.

As the second player, Yamo has the player's input. After 0x600 frames without one, the rules above lead him again.

## Points and falls

| Points | For |
|---|---|
| 50 | Bruce lands exactly on an enemy |
| 75, 100 | a hit with a foot, with a fist |
| 125 | a lamp |
| 200, 450 | the end of the ninja, of Yamo, by Bruce's last hit |
| 2000 | a room for the first time, not the first and the last |
| 3000 | the lamp of the wizard |

One player starts with 04 falls, two players have 09. A fall more comes when the first two digits `d u` of the score change, u is not 0, and d + u - 1 is 3, 6 or 9.

## The rooms

| Room | What happens there |
|---|---|
| 0, 1, 2 | 21 lamps in all open the ground in room 1. A light burns by the way from 2 when the lamp in room 4 was taken |
| 3 | a stream |
| 4 | a stream. The lamp at the top right opens the gate in room 2. In the lower part, 2 and 4 lamps open two gates |
| 5 | all 8 lamps open the gate on the left. The floors spark |
| 6 | 5 and 10 lamps above open two gates, 2 below open one in room 7. A flame runs along the green floor |
| 7 | three streams. The lamps open gates here |
| 8 | ten streams in steps, and a flame. A lamp above turns the streams down, one on the right turns them up |
| 9 | 2 lamps open the ground. Two bars over the way change places at 0x40 and 0xC0 of 256 passes |
| 10, 12, 13, 14 | 3, 3, 2 + 2 and 2 lamps open gates. The floors spark |
| 11 | a stream. Bruce falls out of the room between x 8 and 0x1A at row 0x0D |
| 13, 14 | room 13 lights the extra falls in room 14. Bruce gets one for each pass at x 0x1A, row 0x11 or below, five in all |
| 15 | 8 flames on the green floors |
| 17 | a flame |
| 18 | the wizard throws fire: from (0x10, 8) down a row in each pass, to the side where Bruce is, every 30 passes. The lamp ends him: 255 frames of flashes, then room 19 |
| 19 | the end: the message, the tune, and the game starts again in room 0 with the score |

**Streams.** Two bytes: the wait to the next step, and the speed in 6 bits with the way in bit 7 and bit 6 for getting faster. The wait is speed / 4 + 6. The speed goes from 0x3F to 0 and back, and the way changes at the slow end. A step moves the picture and what is in the stream by 2 pixels. On the way up, the stream carries only the first figure that it finds, in the order ninja, Yamo, Bruce.

**Sparks.** A figure on cell 0x17 starts a flash of 0x37 passes. The flash itself kills from pass 0x14 to 0x31. Six can burn at once.

**Running flames.** They change every 4 frames between two pictures, and move a cell in every second change.

## Controls

An input counts when two frames in a row have the same. Keyboard: 8 half rows, with the table of 40 bytes at 0xC0E5 for what each key does. Q up, A down, O left, P right, and Z, X, C, V, B, N, M for fire. Protek: 5, 6, 7, 8 and 0. Kempston. Interface 2: both sticks for one player, or one for each.

CAPS SHIFT with SPACE starts again, ENTER stops the game until the next ENTER, and SYMBOL SHIFT switches the sound.
