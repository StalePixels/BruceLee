"""Paints the three figures: 256 cells to the right and 256 to the left, 8 x 8
pixels each, with 16 colours for each figure.

The shapes and the outlines come from the original. A set pixel is white there.
What the original has black inside a figure is a face, a chest or hair. Each
pose has boxes with the materials of its parts, for the figure that looks to
the right. The left one is the same from the other side.
"""
from common import MEM, word

RIGHT, LEFT, MASKS = 0xA000, 0xA800, 0x1000
CLEAR = 3
FIGURES = {'ninja': 0xCB1C, 'yamo': 0xCBBE, 'bruce': 0xCCA5}
# 16 colours, as red, green and blue. Entry 3 is not seen.
COLOURS = {
    'bruce': ['001', '112', '223', '707', '421', '632', '754', '765', '530', '640', '760', '774', '210', '321', '700', '777'],
    'ninja': ['001', '012', '113', '707', '225', '336', '447', '567', '445', '666', '777', '632', '754', '500', '710', '730'],
    'yamo': ['001', '100', '211', '707', '421', '532', '643', '754', '765', '020', '041', '152', '363', '310', '630', '777'],
}
# A material: the colours of a set pixel from dark to light, then the colour of a black one inside.
MATERIALS = {
    'bruce': {'hair': ((1, 1, 2, 2), 6), 'skin': ((4, 5, 6, 7), 5), 'suit': ((8, 9, 10, 11), 8), 'chest': ((5, 6, 7, 7), 9),
              'shoe': ((14, 14, 15, 15), 0), 'back': ((9, 10, 10, 11), 8)},
    'ninja': {'cloth': ((4, 5, 6, 7), 2), 'steel': ((8, 9, 10, 10), 8), 'eyes': ((11, 12, 12, 12), 0), 'sash': ((13, 13, 14, 15), 13),
              'legs': ((2, 4, 5, 6), 1)},
    'yamo': {'head': ((5, 6, 7, 8), 1), 'skin': ((5, 6, 7, 8), 4), 'trunks': ((9, 10, 11, 12), 14), 'feet': ((4, 5, 6, 7), 4),
             'hair': ((1, 2, 2, 13), 1)},
}
# state: boxes x0, y0, x1, y1, material. The first that has the pixel counts.
S = 'skin'
BRUCE = {
    1: [(0, 0, 10, 9, 'hair'), (0, 9, 16, 16, 'chest'), (0, 23, 16, 24, 'shoe'), (0, 16, 16, 24, 'suit')],
    2: [(0, 0, 16, 11, 'hair'), (0, 11, 16, 17, 'chest'), (0, 23, 16, 24, 'shoe'), (0, 17, 16, 24, 'suit')],
    3: [(0, 0, 16, 11, 'hair'), (0, 11, 16, 17, 'chest'), (0, 23, 16, 24, 'shoe'), (0, 17, 16, 24, 'suit')],
    4: [(0, 0, 8, 9, 'hair'), (0, 9, 7, 16, 'chest'), (8, 6, 12, 10, 'chest'), (18, 9, 24, 14, 'shoe'), (0, 0, 24, 16, 'suit')],
    5: [(0, 0, 11, 8, 'hair'), (0, 9, 8, 16, 'chest'), (9, 6, 13, 10, 'chest'), (20, 9, 24, 14, 'shoe'), (0, 0, 24, 16, 'suit')],
    6: [(0, 0, 8, 8, 'hair'), (0, 8, 8, 16, 'chest'), (18, 12, 24, 16, 'shoe'), (0, 0, 24, 16, 'suit')],
    7: [(0, 0, 11, 7, 'hair'), (0, 8, 9, 16, 'chest'), (20, 12, 24, 16, 'shoe'), (0, 0, 24, 16, 'suit')],
    8: [(15, 0, 24, 8, 'hair'), (9, 0, 15, 8, 'chest'), (0, 0, 9, 8, 'suit')],
    9: [(0, 0, 16, 7, 'hair'), (0, 7, 16, 11, 'chest'), (0, 16, 7, 19, 'shoe'), (0, 11, 16, 24, 'suit')],
    10: [(0, 0, 24, 7, 'hair'), (0, 7, 24, 11, 'chest'), (0, 16, 7, 19, 'shoe'), (0, 11, 24, 24, 'suit')],
    11: [(0, 0, 16, 9, 'hair'), (0, 9, 24, 15, 'chest'), (0, 23, 24, 24, 'shoe'), (0, 15, 24, 24, 'suit')],
    12: [(4, 4, 12, 13, 'hair'), (0, 7, 16, 16, 'chest'), (0, 16, 16, 24, 'suit')],
    13: [(5, 0, 11, 7, 'hair'), (0, 0, 16, 10, S), (0, 19, 16, 21, 'shoe'), (0, 10, 16, 24, 'suit')],
    14: [(3, 0, 10, 8, 'hair'), (0, 0, 16, 13, S), (0, 19, 16, 21, 'shoe'), (0, 23, 16, 24, 'shoe'), (0, 13, 16, 24, 'suit')],
    15: [(3, 0, 12, 8, 'hair'), (0, 0, 24, 13, S), (0, 19, 24, 21, 'shoe'), (0, 23, 24, 24, 'shoe'), (0, 13, 24, 24, 'suit')],
    16: [(0, 0, 10, 9, 'hair'), (0, 9, 16, 15, 'chest'), (0, 23, 16, 24, 'shoe'), (0, 15, 16, 24, 'suit')],
}
NINJA = {
    1: [(0, 0, 3, 22, 'steel'), (5, 10, 11, 12, 'eyes'), (4, 16, 12, 18, 'sash'), (0, 18, 16, 24, 'legs'), (0, 0, 16, 24, 'cloth')],
    2: [(9, 11, 16, 13, 'eyes'), (0, 5, 9, 17, 'steel'), (9, 5, 15, 8, 'steel'), (9, 16, 16, 18, 'sash'), (0, 18, 16, 24, 'legs'), (0, 0, 16, 24, 'cloth')],
    3: [(7, 11, 12, 13, 'eyes'), (0, 4, 6, 17, 'steel'), (6, 4, 12, 8, 'steel'), (4, 16, 13, 18, 'sash'), (0, 18, 16, 24, 'legs'), (0, 0, 16, 24, 'cloth')],
    6: [(1, 9, 6, 11, 'eyes'), (8, 11, 16, 16, 'legs'), (0, 0, 16, 16, 'cloth')],
    7: [(2, 9, 7, 11, 'eyes'), (9, 11, 24, 16, 'legs'), (0, 0, 24, 16, 'cloth')],
    11: [(7, 10, 12, 12, 'eyes'), (16, 9, 24, 15, 'steel'), (5, 16, 12, 18, 'sash'), (0, 18, 24, 24, 'legs'), (0, 0, 24, 24, 'cloth')],
}
YAMO = {
    1: [(0, 0, 8, 9, 'head'), (0, 0, 16, 11, 'head'), (0, 17, 16, 22, 'trunks'), (0, 22, 16, 24, 'feet'), (0, 0, 16, 24, S)],
    4: [(0, 0, 13, 8, 'head'), (9, 9, 17, 16, 'trunks'), (0, 0, 24, 16, S)],
    5: [(0, 0, 14, 8, 'head'), (10, 9, 18, 16, 'trunks'), (0, 0, 24, 16, S)],
    6: [(0, 0, 13, 8, 'head'), (7, 11, 16, 16, 'trunks'), (0, 0, 24, 16, S)],
    7: [(0, 0, 14, 8, 'head'), (8, 11, 17, 16, 'trunks'), (0, 0, 24, 16, S)],
    9: [(0, 0, 16, 7, 'head'), (3, 14, 16, 19, 'trunks'), (0, 0, 16, 24, S)],
    10: [(0, 0, 24, 7, 'head'), (3, 14, 24, 19, 'trunks'), (0, 0, 24, 24, S)],
    13: [(4, 0, 12, 8, 'head'), (0, 13, 16, 19, 'trunks'), (0, 19, 16, 24, 'feet'), (0, 0, 16, 24, S)],
    14: [(3, 0, 14, 10, 'head'), (0, 16, 16, 21, 'trunks'), (0, 0, 16, 24, S)],
    15: [(3, 0, 17, 10, 'head'), (0, 16, 24, 21, 'trunks'), (0, 0, 24, 24, S)],
}
YAMO[2] = YAMO[3] = YAMO[12] = YAMO[1]
YAMO[11] = [(0, 0, 16, 9, 'head')] + [(0, 17, 24, 22, 'trunks'), (0, 22, 24, 24, 'feet'), (0, 0, 24, 24, S)]
POSES = {'bruce': BRUCE, 'ninja': NINJA, 'yamo': YAMO}


def shape(name, state):
    """(width and height in cells, the codes of the cells)"""
    a = word(FIGURES[name] + 18 + 4 * state)
    w, h = MEM[a], MEM[a + 1]
    return w, h, MEM[a + 2:a + 2 + w * h]


def pixels(name, state, left):
    """Rows of 0 for what is open, 1 for black and 2 for white."""
    w, h, cells = shape(name, state)
    out = [[0] * (8 * w) for _ in range(8 * h)]
    for i, c in enumerate(cells):
        a = (LEFT if left else RIGHT) + 8 * c
        for y in range(8):
            for x in range(8):
                bit = 0x80 >> x
                out[i // w * 8 + y][i % w * 8 + x] = 2 if MEM[a + y] & bit else 0 if MEM[a + MASKS + y] & bit else 1
    return out


def paint(name, state, left):
    p = pixels(name, state, left)
    h, w = len(p), len(p[0])
    boxes, materials = POSES[name][state], MATERIALS[name]

    def look(x, y):
        return p[y][x] if 0 <= x < w and 0 <= y < h else 0

    out = [[CLEAR] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            v = p[y][x]
            if not v:
                continue
            bx = w - 1 - x if left else x
            kind = next((b[4] for b in boxes if b[0] <= bx < b[2] and b[1] <= y < b[3]), boxes[-1][4])
            tones, inside = materials[kind]
            if v == 1:
                edge = any(not look(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                out[y][x] = 0 if edge else inside
                continue
            level = 2
            if look(x, y - 1) != 2 or look(x - 1, y) != 2:
                level += 1
            if look(x, y + 1) != 2 or look(x + 1, y) != 2:
                level -= 1
            if look(x - 1, y) == 2 and look(x + 1, y) != 2 and look(x + 2, y) == 0:
                level -= 1
            out[y][x] = tones[max(0, min(3, level))]
    return out


def all_figures():
    """Two lists of 256 cells of 8 rows of 8 colours: to the right, and to the left."""
    sets = [[[[CLEAR] * 8 for _ in range(8)] for _ in range(256)] for _ in (0, 1)]
    for left in (0, 1):
        for name, poses in POSES.items():
            for state in poses:
                w, h, cells = shape(name, state)
                done = paint(name, state, left)
                for i, c in enumerate(cells):
                    sets[left][c] = [row[i % w * 8:i % w * 8 + 8] for row in done[i // w * 8:i // w * 8 + 8]]
    return sets


def colours(name):
    return [int(c[0]) << 6 | int(c[1]) << 3 | int(c[2]) for c in COLOURS[name]]


if __name__ == '__main__':
    import os
    from PIL import Image
    from common import ROOT, rgb
    Z = 6
    im = Image.new('RGB', (16 * (24 * Z + 4), 6 * (24 * Z + 4)), (40, 50, 80))
    for f, (name, poses) in enumerate(POSES.items()):
        pal = colours(name)
        for i, state in enumerate(sorted(poses)):
            for left in (0, 1):
                for y, row in enumerate(paint(name, state, left)):
                    for x, v in enumerate(row):
                        if v != CLEAR:
                            im.paste(rgb(pal[v]), (i * (24 * Z + 4) + x * Z, (2 * f + left) * (24 * Z + 4) + y * Z,
                                                   i * (24 * Z + 4) + x * Z + Z, (2 * f + left) * (24 * Z + 4) + y * Z + Z))
    im.save(os.path.join(ROOT, 'build', 'art', 'figures.png'))
