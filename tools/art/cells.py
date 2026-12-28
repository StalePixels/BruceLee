"""Paints the 256 cells of the rooms: 8 x 8 pixels each, one byte for a pixel.

It takes the shapes from the original. A pixel has the material of its colour
or of its cell, and the light comes from the top left.
"""
from common import CLEAR, MEM, SKY, at

GFX, COLOURS = 0x9800, 0x6300
INKS = {0: 'steel', 1: 'blue', 2: 'roof', 3: 'plum', 4: 'jade', 5: 'teal', 6: 'gold', 7: 'stone'}


def codes(*parts):
    out = set()
    for p in parts:
        out |= set(range(p[0], p[1] + 1)) if isinstance(p, tuple) else {p}
    return out


# The cells with another material than their colour says.
INK = {}
for material, which in {
        'steel': codes((0x00, 0x03), (0x71, 0x74)),
        'spark': codes(0x04, 0x05, (0x08, 0x0F), 0x17),
        'glow': codes(0x06, 0x07, (0x10, 0x16), 0x8B, 0xD5),
        'stream': codes(0x1A, 0x1B),
        'wood': codes(0x18, 0x19, 0x1C, 0x1D, 0x1E, (0x2A, 0x2F), 0x7C, 0x7D),
        'gold': codes((0x4B, 0x4E), (0x51, 0x56)),
        'leaf': codes((0x5D, 0x5F), 0x65, 0x66, 0x67, 0x68, 0x69, 0x6B, 0x6E, 0x6F, 0x90),
        'skin': codes((0xB2, 0xBF), (0xC0, 0xCA), (0xCE, 0xD0), 0xD1, 0xD2, 0xD6, (0xD9, 0xDC), (0xE1, 0xE9)),
}.items():
    for c in which:
        INK[c] = material
for c in codes((0xCB, 0xCD), 0xD3, 0xD4, 0xD7, 0xD8, (0xDD, 0xDF), (0xEA, 0xEC), 0xEE, 0xEF):
    INK[c] = 'skin'
for c in codes((0xB7, 0xB7), 0xBB):
    INK[c] = 'blue'

# Solid cells: where the original has black there is the same material in the dark.
SOLID = codes(0x28, 0x29, (0x33, 0x37), 0x3E, 0x3F, 0x40, 0x43, 0x59, 0x5A, (0x61, 0x64), 0x6A, 0x6C, 0x6D, 0x70, 0x90, 0x91, 0x92,
              0x1A, 0x1B, 0x41, 0x4F, 0x50, 0x95, (0x98, 0xA2), 0xA8, 0xA9, 0xED, 0x7E, 0x7F, 0x8A, 0x22)
SKIES = codes(0x25, 0x7A, 0x7B, (0x80, 0x89))
FRIEZE = codes(0x75, 0x76, 0x77)


def neighbours(p, x, y):
    """The same pixel one up and one left, and one down and one right. A cell
    goes on in itself, because most of them stand in rows."""
    return p[(y - 1) & 7][(x - 1) & 7], p[(y + 1) & 7][(x + 1) & 7], p[(y - 1) & 7][x], p[y][(x - 1) & 7], p[(y + 1) & 7][x], p[y][(x + 1) & 7]


def shade(p, x, y, base):
    """The level of a pixel: an edge to the light is brighter, and one away from it darker."""
    me = p[y][x]
    ul, dr, u, left, d, right = neighbours(p, x, y)
    level = base
    if u != me or left != me:
        level += 1
    if u != me and left != me:
        level += 1
    if d != me or right != me:
        level -= 1
    if d != me and right != me:
        level -= 1
    return level


def paint(code):
    a = GFX + 8 * code
    p = [[MEM[a + y] >> (7 - x) & 1 for x in range(8)] for y in range(8)]
    colour = MEM[COLOURS + code]
    ink, paper = colour & 7, colour >> 3 & 7
    out = [[CLEAR] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            on = p[y][x]
            if code in SKIES:
                here = ink if on else paper
                out[y][x] = SKY if here == 5 else at('slate', 2) if here == 0 else at('snow', shade(p, x, y, 2))
                continue
            if on:
                if code in FRIEZE:
                    out[y][x] = at('blue', 1)
                    continue
                name = INK.get(code, INKS[ink])
                level = shade(p, x, y, 5)
                if ink == 0:
                    level = 1 if code in (0x7E, 0x7F) else 0
                    name = 'stone'
                if 0x71 <= code <= 0x74:
                    level = 7 if level > 4 else 6
                if code in (0x1A, 0x1B):
                    level = (3 * x + 5 * y + code) & 7
                if paper == 5 and ink == 6 or code in (0x23, 0x24, 0x22):
                    name, level = 'hoard', (3 * x + 5 * y + code) & 7
                out[y][x] = at(name, level)
            elif paper:
                name = INKS[paper]
                level = shade(p, x, y, 4)
                if code == 0x44:
                    name = 'brick'
                elif code in FRIEZE:
                    name = 'blue'
                elif paper == 5:                        # the chamber with the hoard
                    name, level = 'dim', (y >> 1)
                elif paper == 7:
                    level += 1
                out[y][x] = at(name, level)
            elif code in SOLID:
                name = INK.get(code, INKS[ink])
                level = 1
                if p[(y - 1) & 7][x] or p[y][(x - 1) & 7]:
                    level = 0
                if code in (0x1A, 0x1B):            # only the foam moves: its colours turn
                    name, level = 'blue', 3 if (x + y) & 4 else 2
                if code in (0x35, 0x36, 0x37):
                    name, level = 'slate', 0
                if code in (0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F, 0xA0, 0xA1):
                    level = 2
                out[y][x] = at(name, level)
            elif 0x71 <= code <= 0x74:                  # a disc: dark inside, open outside
                dx = x + (8 if code in (0x72, 0x74) else 0) - 7.5
                dy = y + (8 if code in (0x73, 0x74) else 0) - 7.5
                if dx * dx + dy * dy < 60:
                    out[y][x] = at('steel', 1)
    if code == 0x44:                                    # the joints of the bricks
        for y in range(8):
            for x in range(8):
                if p[y][x]:
                    out[y][x] = at('brick', 1)
    if code == 0x59 or code == 0x40:                    # a lit top edge
        for x in range(8):
            if p[0][x]:
                out[0][x] = at('plum' if code == 0x59 else 'roof', 6)
    if code == 0x78:                                    # a red carpet on gold
        for y in range(8):
            for x in range(8):
                out[y][x] = at('roof', 5 - y) if p[y][x] else at('gold', 6 - (y >> 1) - (x == 7))
    return out


def all_cells():
    return [paint(c) for c in range(256)]
