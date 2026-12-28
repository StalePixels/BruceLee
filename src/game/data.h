/* Where things are in data/game.bin, and the colours that the program uses.
 * tools/art/data.py writes it. */
#ifndef DATA_H
#define DATA_H

#define DATA_SIZE    114688UL
#define DATA_PAGES   14
#define P_ALL        0x0000
#define P_SPRITES    0x0200
#define P_ROOMS      0x0260
#define P_FONT       0x0CE0
#define P_PLACES     0x0FE0
#define C_STEEL      0
#define C_SKY        104
#define C_DIM        116
#define C_GLOW       120
#define C_STREAM     192
#define C_SPARK      200
#define C_HOARD      208
#define C_TEXT       216
#define C_SLATE      96

#endif
