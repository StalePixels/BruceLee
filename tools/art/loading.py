"""Paints the loading screen over the original's: art/loading/screen.png.

The colours of the original say what a place is: sky, sea, grass, letters. The
faces are white there, with dots for the shadows. Here the number of set pixels
round a pixel gives the tone of the skin.
"""
import os
import sys

from PIL import Image

from common import ROOT, rgb
from orig import DATA

SCREEN = DATA[180:180 + 6912]
OUT = os.path.join(ROOT, 'art', 'loading', 'screen.png')
pal = [0] * 256
_next = [1]


def ramp(*cs):
    first = _next[0]
    for c in cs:
        pal[_next[0]] = int(c[0]) << 6 | int(c[1]) << 3 | int(c[2])
        _next[0] += 1
    return first, len(cs)


NIGHT = ramp('001', '001', '011', '012', '102', '112')
FLAME = ramp('775', '772', '761', '750', '740', '730', '620', '510', '400', '300')
BARS = ramp('751', '740', '630', '520', '410')
CREAM = ramp('776', '775', '774', '764', '753', '752')
RED = ramp('720', '610', '600', '500', '400', '300')
SKIN = ramp('100', '200', '310', '320', '421', '531', '532', '643', '753', '754', '765', '776')
SKY = ramp('235', '335', '435', '534', '643', '752', '763')
SUN = ramp('764', '774', '776')
SNOW = ramp('446', '557', '667', '777')
SEA = ramp('001', '012', '013', '024', '035', '146', '257')
GRASS = ramp('010', '020', '021', '031', '041', '141', '152', '252', '362')
WATER = ramp('012', '023', '134', '245', '356', '467')
WOOD = ramp('210', '321', '431', '542', '653')
GOLD = ramp('210', '320', '430', '540', '651', '762')
STONE = ramp('111', '222', '333', '444', '555', '665')
INK = ramp('000', '100', '110', '011', '001')


def bit(x, y):
    if not (0 <= x < 256 and 0 <= y < 192):
        return 0
    return SCREEN[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1


def cell(x, y):
    a = SCREEN[6144 + (y >> 3) * 32 + (x >> 3)]
    return a & 7, a >> 3 & 7, a >> 6 & 1


def colour(x, y):
    if not (0 <= x < 256 and 0 <= y < 192):
        return 0
    ink, paper, _ = cell(x, y)
    return ink if bit(x, y) else paper


def pick(r, v):
    return r[0] + max(0, min(r[1] - 1, int(v)))


def part(x, y, y0, y1, r):
    return pick(r, (y - y0) * r[1] / (y1 - y0))


def edge(x, y, c):
    """-1 to 1: more light on edges to the top left."""
    v = 0
    if colour(x - 1, y) != c or colour(x, y - 1) != c:
        v += 1
    if colour(x + 1, y) != c or colour(x, y + 1) != c:
        v -= 1
    return v


def density(x, y, c):
    n = s = 0
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            k = 2 if not dx or not dy else 1
            n += k
            s += k * (colour(x + dx, y + dy) == c)
    return s / n


def paint(x, y):
    c = colour(x, y)
    if y < 36:
        if c == 2:
            return part(x, y, 7, 30, FLAME)
        if c == 7:
            return pick(BARS, (y - 17) // 3 if x < 104 else (y - 17) // 3)
        if colour(x - 1, y - 1) == 2 or colour(x - 2, y - 2) == 2:
            return pick(RED, 5)
        return pick(NIGHT, y // 12)
    if x < 100:
        if 40 <= y < 120 and 8 <= x < 96:
            if c == 2:
                return pick(RED, 1 + (y - 40) % 24 / 6 - edge(x, y, 2))
            if colour(x - 1, y - 1) == 2 and c == 6:
                return pick(CREAM, 5)
            return part(x, y, 40, 120, (CREAM[0] + 1, 4))
        if y >= 168 and c in (2, 6):
            return pick(RED, (y - 168) / 4 + 1) if c == 2 else pick(CREAM, (y - 168) / 4 + 1)
        if c:
            return pick(CREAM, 3 + edge(x, y, c))
        return pick(NIGHT, y // 40)
    if not (104 <= x < 234 and 40 <= y < 184):
        return pick(NIGHT, y // 40)
    # the picture
    if c == 0:
        ink, paper, _ = cell(x, y)
        other = paper if ink == 0 else ink
        return INK[0] + {7: 1, 4: 2, 5: 3, 1: 4}.get(other, 0)
    if c == 7:
        if 127 <= x < 138 and y < 104:
            return pick(WOOD, 3 + edge(x, y, c))
        if x >= 190 and y < 72:
            return pick(SNOW, 2 + edge(x, y, c))
        if x >= 192 and 72 <= y < 88:
            return pick(STONE, 3 + edge(x, y, c))
        if x < 116 and 128 <= y < 144:
            return pick(STONE, 4 + edge(x, y, c))
        dark = 0 if cell(x, y)[2] else 2
        far = 1 if x > 184 or y > 176 else 0
        return pick(SKIN, 3 + density(x, y, 7) * 8 - dark - far)
    if c == 5:
        if y < 72:
            return part(x, y, 40, 64, SKY)
        return pick(WATER, 2 + (y - 128) / 16 + edge(x, y, c))
    if c == 1:
        if y < 104:
            return pick(SEA, 5 - (y - 56) / 12 + edge(x, y, c))
        return pick(STONE, 1)
    if c == 6:
        if x > 180:
            return pick(SUN, 1 + edge(x, y, c))
        return pick(GOLD, 4 + edge(x, y, c))
    if c == 2:
        return pick(RED, 1 - edge(x, y, c))
    if c == 4:
        if x < 140 and y < 132:
            return pick(STONE, 3 + edge(x, y, c))
        return pick(GRASS, 7 - (y - 70) / 26 + edge(x, y, c) + (cell(x, y)[2] - 1))
    return pick(SNOW, 3)


im = Image.new('P', (256, 192))
im.putpalette([v for n in range(256) for v in (rgb(pal[n]) if n != 227 else (255, 0, 255))])
im.putdata([paint(x, y) for y in range(192) for x in range(256)])
os.makedirs(os.path.dirname(OUT), exist_ok=True)
im.save(OUT)
im.convert('RGB').resize((1024, 768), 0).save(os.path.join(ROOT, 'build', 'art', 'loading.png'))
sys.exit(0)
