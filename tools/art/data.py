#!/usr/bin/env python3
"""Writes data/game.bin and src/game/data.h: what the program has of its own.

    page 0      palettes, room for the letters, and where each packed picture is
    page 1      the masks of the two title pictures
    pages 2, 3  the masks of the 256 cells
    pages 4, 5  the masks of the figures' cells: to the right, to the left
    page 6 on   the backdrops, packed with zx7: 6 pages of Layer 2 for each

A mask is our picture XOR the same picture of the original in a plain form: a
byte of 0x00 or 0xFF for each pixel, and for a figure 4 bits, 0 or 15. So it has
nothing to see without the original. The backdrops are ours.
"""
import os
import subprocess

from common import MEM, PALETTE, ROOT, RAMPS, at, bits, nxp, rgb
import backdrops
import cells
import figures

PAGE = 8192
WORK = os.path.join(ROOT, 'build', 'art', 'zx7')
IMAGE = 'z88dk/z88dk:latest'
TITLES = ((0xE000, 18, 3), (0x9200, 8, 3))
HEADER = 'P_ALL', 'P_SPRITES', 'P_ROOMS', 'P_FONT', 'P_PLACES'


def plain(address):
    return bytes(0xFF if MEM[address + y] >> (7 - x) & 1 else 0 for y in range(8) for x in range(8))


def xor(a, b):
    return bytes(p ^ q for p, q in zip(a, b))


def title(address, w, h, colour):
    """The mask of a picture in cells, one cell after the other."""
    n, out = w * h, bytearray()
    p = [[MEM[address + 8 * (y // 8 * w + x // 8) + (y & 7)] >> (7 - (x & 7)) & 1 for x in range(8 * w)] for y in range(8 * h)]
    painted = [[colour(p, x, y) for x in range(8 * w)] for y in range(8 * h)]
    for i in range(n):
        ours = bytes(painted[i // w * 8 + y][i % w * 8 + x] for y in range(8) for x in range(8))
        out += xor(ours, plain(address + 8 * i))
    return bytes(out)


def look(p, x, y):
    return p[y][x] if 0 <= y < len(p) and 0 <= x < len(p[0]) else 0


def banner(p, x, y):
    if p[y][x]:
        top = not look(p, x, y - 1) or not look(p, x - 1, y)
        return at('glow', 7 - y // 4) if not top else at('text', 7 - y // 6)
    if look(p, x - 1, y - 1) or look(p, x - 1, y) or look(p, x, y - 1):
        return at('roof', 0)
    return 227


def company(p, x, y):
    return at('gold', 7 - y // 4) if p[y][x] else at('blue', 1)


def nibbles(rows):
    return bytes(rows[y][x] << 4 | rows[y][x + 1] for y in range(8) for x in range(0, 8, 2))


def four(address):
    """The plain form of a cell of a figure: 4 bits for each pixel."""
    return bytes((0xF0 if MEM[address + y] >> (7 - x) & 1 else 0) | (0x0F if MEM[address + y] >> (6 - x) & 1 else 0)
                 for y in range(8) for x in range(0, 8, 2))


def strip():
    """The 16 rows above a room: a bar for the text with a line of gold."""
    rows = []
    for y in range(16):
        v = at('steel', 0) if y < 14 else at('gold', 5 if y == 14 else 2)
        rows.append([v] * 256)
    return rows


def pack(pictures):
    """zx7 of each 8K part of each picture, 256 x 192."""
    os.makedirs(WORK, exist_ok=True)
    names, new = [], []
    for n, rows in enumerate(pictures):
        whole = bytes(v for row in rows for v in row)
        for k in range(6):
            name = '%02d_%d' % (n, k)
            part, path = whole[k * PAGE:(k + 1) * PAGE], os.path.join(WORK, name)
            names.append(name)
            if os.path.exists(path + '.zx7') and open(path, 'rb').read() == part:
                continue
            with open(path, 'wb') as f:
                f.write(part)
            new.append(name)
    if new:
        subprocess.run(['docker', 'run', '--rm', '-v', WORK + ':/w', '-w', '/w', IMAGE, 'sh', '-c',
                        'printf "%s\\n" ' + ' '.join(new) + " | xargs -P 6 -I{} z88dk-zx7 -f {} {}.zx7 > /dev/null"], check=True)
    return [open(os.path.join(WORK, name + '.zx7'), 'rb').read() for name in names]


def main():
    rooms = [backdrops.backdrop(n) for n in range(20)]
    menu_rows, menu_colours = backdrops.menu()
    pictures = [strip() + rows for rows, _ in rooms] + [menu_rows]
    streams = pack(pictures)

    first = bytearray()
    places = {}
    places['P_ALL'] = len(first)
    first += nxp(PALETTE)
    places['P_SPRITES'] = len(first)
    for name in ('ninja', 'yamo', 'bruce'):
        first += nxp(figures.colours(name))
    places['P_ROOMS'] = len(first)
    for _, colours in rooms + [(0, menu_colours)]:
        first += nxp(colours)
    places['P_FONT'] = len(first)
    first += bytes(96 * 8)                      # the program puts the letters of the ROM here
    places['P_PLACES'] = len(first)
    big = bytearray()
    for s in streams:
        first += bytes((6 + len(big) // PAGE, len(big) & 255, len(big) % PAGE >> 8))
        big += s
    first += bytes(PAGE - len(first))

    second = title(*TITLES[0], banner) + title(*TITLES[1], company)
    second += bytes(PAGE - len(second))
    third = b''.join(xor(bytes(v for row in cells.paint(c) for v in row), plain(0x9800 + 8 * c)) for c in range(256))
    posed = {c for name, poses in figures.POSES.items() for state in poses for c in figures.shape(name, state)[2]}
    fourth = b''
    for left, done in enumerate(figures.all_figures()):
        for c in range(256):                    # a cell that no pose has gets no mask
            fourth += xor(nibbles(done[c]), four((0xA800 if left else 0xA000) + 8 * c)) if c in posed else bytes(32)
    big += bytes(-len(big) % PAGE)
    whole = bytes(first) + second + third + fourth + bytes(big)
    with open(os.path.join(ROOT, 'data', 'game.bin'), 'wb') as f:
        f.write(whole)
    with open(os.path.join(ROOT, 'src', 'game', 'data.h'), 'w') as f:
        f.write('/* Where things are in data/game.bin, and the colours that the program uses.\n'
                ' * tools/art/data.py writes it. */\n#ifndef DATA_H\n#define DATA_H\n\n')
        f.write('#define DATA_SIZE    %dUL\n#define DATA_PAGES   %d\n' % (len(whole), len(whole) // PAGE))
        for k in HEADER:
            f.write('#define %-12s 0x%04X\n' % (k, places[k]))
        for name in ('steel', 'sky', 'dim', 'glow', 'stream', 'spark', 'hoard', 'text', 'slate'):
            f.write('#define C_%-10s %d\n' % (name.upper(), RAMPS[name][0]))
        f.write('\n#endif\n')
    print(len(whole), 'bytes,', len(whole) // PAGE, 'pages, the backdrops', sum(map(len, streams)))


if __name__ == '__main__':
    main()
