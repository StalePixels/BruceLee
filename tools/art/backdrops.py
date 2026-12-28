"""Draws what is far behind each room. It is all ours: nothing of it comes from
the original. A backdrop is 256 x 176, darker and with less contrast than what
stands before it, with 64 colours of its own at 128 to 191.
"""
import math
import random

W, H = 256, 176
FIRST = 128


class Canvas:
    def __init__(self):
        self.p = [[FIRST] * W for _ in range(H)]
        self.colours = []

    def ramp(self, *colours):
        """Adds colours and returns the index of the first."""
        first = FIRST + len(self.colours)
        self.colours += [int(c[0]) << 6 | int(c[1]) << 3 | int(c[2]) for c in colours]
        assert len(self.colours) <= 64
        return first

    def put(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.p[y][x] = c

    def box(self, x0, y0, x1, y1, c):
        for y in range(max(0, y0), min(H, y1)):
            for x in range(max(0, x0), min(W, x1)):
                self.p[y][x] = c

    def bands(self, y0, y1, first, n):
        """From colour `first` to first + n - 1, with an edge of two rows that go into each other."""
        for y in range(y0, y1):
            v = (y - y0) * n / (y1 - y0)
            for x in range(W):
                k = int(v)
                if v - k > .8 and (x + y) & 1:
                    k += 1
                self.put(x, y, first + min(k, n - 1))


def ridge(rnd, y, size, step=1.0):
    """A line of hills: a height for each x."""
    waves = [(rnd.uniform(.4, 1) / k, rnd.uniform(0, 6.3), k * step) for k in (1, 2, 3, 5, 8, 13)]
    return [int(y + size * sum(a * math.sin(p + x * f * 6.283 / 256) for a, p, f in waves) / 2) for x in range(W)]


def pine(c, x, y, h, colour, light):
    for i in range(h):
        half = (i % 5) * .6 + i * .28
        for dx in range(-int(half), int(half) + 1):
            c.put(x + dx, y - h + i, light if dx < -half / 2 and i % 5 > 2 else colour)
    c.box(x, y, x + 1, y + 2, colour)


def pagoda(c, x, y, floors, size, wall, roof, light, lamp):
    """Stands on row y, with its middle at x."""
    for k in range(floors):
        half = size - k * 3
        top = y - 13
        c.box(x - half + 3, top + 5, x + half - 2, y, wall)
        for wx in range(x - half + 6, x + half - 5, 6):
            c.box(wx, top + 7, wx + 2, y - 2, lamp)
        for i in range(5):
            reach = half - 3 + i * 2 - (4 - i) // 2
            for xx in range(x - reach, x + reach + 1):
                c.put(xx, top + i, light if i == 0 else roof)
        c.put(x - half - 5, top + 3, roof)
        c.put(x + half + 5, top + 3, roof)
        y = top
    c.box(x, y - 8, x + 1, y, light)


def valley(n):
    """Outside, at dusk: hills one behind the other, with mist between them."""
    c, rnd = Canvas(), random.Random(100 + n)
    far = c.ramp('223', '223', '224', '234', '334', '335', '345')
    hill = c.ramp('112', '122', '123', '112', '011', '012')
    dark = c.ramp('001', '011', '111')
    lamp = c.ramp('642')
    c.bands(0, 100, far, 7)
    for i, (y, size) in enumerate(((66, 18), (92, 14), (118, 12))):
        line = ridge(rnd, y, size, 1 + i * .5)
        for x in range(W):
            for yy in range(max(0, line[x]), H):
                deep = yy - line[x]
                c.put(x, yy, hill + (2 - i) if deep < 1 + (x & 1) else (hill + 1 if i == 0 and deep < 26 else hill if i == 0 else hill + 4 + (deep < 12 and i == 1) if i == 1 else dark + 1))
        if i == 1 and n != 9:
            px = {0: 150, 1: 60, 2: 105}.get(n, 128)
            pagoda(c, px, line[px] + 4, 4, 17, dark + 1, dark, hill + 2, lamp)
        for _ in range(16 if i else 0):
            x = rnd.randrange(W)
            pine(c, x, line[x] + 3, rnd.randrange(9, 16) + 6 * (i - 1), dark + (i == 1), hill + 4)
    for y in range(150, H):
        for x in range(W):
            if (y - 150) > 12 * ((x * 7 + y * 3) % 5 == 0):
                c.put(x, y, dark)
    return c


def rock(c, rnd, rows, first, n):
    """A rock face: facets with an edge of light on top."""
    seeds = [(rnd.randrange(-10, W + 10), rnd.randrange(-10, H + 10), rnd.randrange(n)) for _ in range(150)]
    grid = {}
    for s in seeds:
        grid.setdefault((s[0] // 32, s[1] // 32), []).append(s)
    which = []
    for y in range(H):
        row = []
        for x in range(W):
            best = None
            for gy in range(y // 32 - 1, y // 32 + 2):
                for gx in range(x // 32 - 1, x // 32 + 2):
                    for s in grid.get((gx, gy), ()):
                        d = (s[0] - x) ** 2 + 2.2 * (s[1] - y) ** 2
                        if best is None or d < best[0]:
                            best = d, s
            row.append(best[1] if best else seeds[0])
        which.append(row)
    for y in range(rows[0], rows[1]):
        for x in range(W):
            s = which[y][x]
            v = s[2]
            if y and which[y - 1][x] is not s:
                v += 1
            elif y < H - 1 and which[y + 1][x] is not s:
                v = 0
            c.put(x, y, first + min(v, n))


def cave(n, tint):
    """Under the ground: rock, spikes of stone, and a hall that opens far away."""
    c, rnd = Canvas(), random.Random(200 + n)
    tints = {'blue': ('001', '011', '012', '112', '122'), 'green': ('000', '010', '011', '021', '121'),
             'red': ('000', '100', '101', '201', '211')}
    far = c.ramp({'blue': '012', 'green': '012', 'red': '102'}[tint], {'blue': '013', 'green': '022', 'red': '202'}[tint],
                 {'blue': '123', 'green': '122', 'red': '203'}[tint])
    face = c.ramp(*tints[tint])
    rock(c, rnd, (0, H), face, 3)
    for _ in range(2 + n % 2):
        cx, cy, rx, ry = rnd.randrange(40, 216), rnd.randrange(50, 130), rnd.randrange(34, 60), rnd.randrange(24, 40)
        for y in range(H):
            for x in range(W):
                d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 + .12 * math.sin(x * .4) + .1 * math.sin(y * .7 + x * .2)
                if d < 1:
                    c.put(x, y, far + (0 if d > .8 else 1 if d > .35 else 2))
        for k in range(5):
            x = cx - rx + 10 + rnd.randrange(2 * rx - 20)
            for down in (0, 1):
                size = rnd.randrange(8, 22)
                for i in range(size):
                    half = (size - i) // 5
                    y = cy - ry + i if down else cy + ry - i
                    for xx in range(x - half, x + half + 1):
                        c.put(xx, y, face + (2 if xx < x else 1))
    return c


def hall(n, tint):
    """Inside the palace: pillars, beams, and screens with a light behind them."""
    c, rnd = Canvas(), random.Random(300 + n)
    wall = c.ramp(*{'warm': ('100', '110', '210', '211'), 'cool': ('001', '011', '012', '112'), 'wine': ('100', '101', '201', '202')}[tint])
    post = c.ramp(*{'warm': ('100', '200', '310', '321'), 'cool': ('001', '012', '113', '223'), 'wine': ('100', '200', '301', '312')}[tint])
    glow = c.ramp(*{'warm': ('210', '321', '431'), 'cool': ('012', '123', '234'), 'wine': ('201', '312', '422')}[tint])
    c.box(0, 0, W, H, wall + 1)
    for y in range(0, H, 8):
        for x in range(W):
            if (x + (y & 8) * 2) % 32 == 0:
                c.box(x, y, x + 1, y + 8, wall)
        c.box(0, y, W, y + 1, wall)
    step = 64
    shift = rnd.randrange(0, 40)
    for bay in range(-1, 5):
        x0 = bay * step + shift
        for level in range(3):                      # a round window or a screen in each bay
            y0 = 10 + level * 56
            kind = rnd.randrange(3)
            if kind == 0:
                for y in range(-17, 18):
                    for x in range(-17, 18):
                        d = x * x + y * y
                        if d < 300:
                            c.put(x0 + 36 + x, y0 + 22 + y, glow + (0 if d > 250 or x % 9 == 0 or y % 9 == 0 else 2 if d < 90 else 1))
            elif kind == 1:
                c.box(x0 + 16, y0 + 2, x0 + 56, y0 + 40, glow)
                for sy in range(4):
                    for sx in range(5):
                        c.box(x0 + 17 + sx * 8, y0 + 3 + sy * 9, x0 + 24 + sx * 8, y0 + 11 + sy * 9, glow + (2 if 0 < sx < 4 and 0 < sy < 3 else 1))
            else:                                   # a scroll, with a brush stroke
                c.box(x0 + 26, y0 + 2, x0 + 46, y0 + 42, glow + 1)
                c.box(x0 + 24, y0, x0 + 48, y0 + 3, post + 2)
                c.box(x0 + 24, y0 + 41, x0 + 48, y0 + 44, post + 2)
                for i in range(26):
                    x = x0 + 36 + int(6 * math.sin(i * .5 + n))
                    c.box(x, y0 + 8 + i, x + 3 - i % 2, y0 + 9 + i, wall)
        for i, v in enumerate((0, 2, 3, 2, 2, 1, 1, 0)):
            c.box(x0 + i, 0, x0 + i + 1, H, post + v)
    for y in (0, 56, 112):
        for i, v in enumerate((0, 3, 2, 1, 0)):
            c.box(0, y + i, W, y + i + 1, post + v)
    return c


def night(n):
    """The court outside, at night: stars, a large moon, roofs far away."""
    c, rnd = Canvas(), random.Random(400 + n)
    sky = c.ramp('001', '001', '002', '012', '013', '113', '213', '313')
    moon = c.ramp('554', '665', '775')
    star = c.ramp('335', '557')
    roof = c.ramp('000', '001', '011', '112')
    lamp = c.ramp('530')
    c.bands(0, H, sky, 8)
    for _ in range(90):
        c.put(rnd.randrange(W), rnd.randrange(110), star + (rnd.random() < .2))
    mx, my = (212, 42) if n == 16 else (56, 40)
    for y in range(-20, 21):
        for x in range(-20, 21):
            d = x * x + y * y
            if d < 390:
                c.put(mx + x, my + y, moon + (0 if (x - 5) ** 2 + (y - 4) ** 2 < 30 or (x + 8) ** 2 + (y + 5) ** 2 < 16 else 1 if x > 6 or d > 330 else 2))
    line = ridge(rnd, 120, 12)
    for x in range(W):
        c.box(x, line[x], x + 1, H, roof + 2)
        c.put(x, line[x], roof + 3)
    for x, f in ((34, 5), (128, 3), (222, 4)):
        pagoda(c, x, 150, f, 22, roof + 1, roof, roof + 3, lamp)
    c.box(0, 148, W, H, roof + 1)
    return c


def temple(n):
    """The hall of the wizard: rows of pillars, and a sun of gold on the wall."""
    c = Canvas()
    dark = c.ramp('100', '101', '200', '201', '301')
    gold = c.ramp('310', '420', '530')
    post = c.ramp('100', '200', '300', '410')
    c.bands(0, H, dark, 5)
    for y in range(-70, 71):
        for x in range(-70, 71):
            d = math.hypot(x, y)
            a = math.atan2(y, x)
            if 34 < d < 66 and math.sin(a * 16) > .3:
                c.put(128 + x, 48 + y, gold + (0 if d > 48 else 1))
            elif 28 < d < 32:
                c.put(128 + x, 48 + y, gold + 2)
    for x0 in (4, 236):
        for i, v in enumerate((0, 1, 2, 3, 3, 2, 2, 1, 1, 1, 0, 0)):
            c.box(x0 + i, 0, x0 + i + 1, H, post + v)
    return c


KINDS = {0: (valley,), 1: (valley,), 2: (valley,), 9: (valley,),
         3: (cave, 'blue'), 4: (cave, 'green'), 5: (hall, 'cool'), 6: (cave, 'green'), 7: (cave, 'blue'), 8: (cave, 'red'),
         10: (hall, 'warm'), 11: (cave, 'red'), 12: (hall, 'wine'), 13: (hall, 'warm'), 14: (hall, 'cool'), 15: (hall, 'wine'),
         16: (night,), 17: (hall, 'cool'), 18: (temple,), 19: (night,)}
_made = {}


def backdrop(n):
    """(rows of indexes, 64 colours) of room n."""
    if n not in _made:
        kind = KINDS[n]
        c = kind[0](n, *kind[1:])
        _made[n] = c.p, c.colours + [0] * (64 - len(c.colours))
    return _made[n]


def menu():
    """Behind the menu and the first page: a red sun, hills, and a temple gate. 256 x 192."""
    global H
    H = 192
    c, rnd = Canvas(), random.Random(7)
    sky = c.ramp('001', '101', '102', '202', '302', '401', '510', '620')
    sun = c.ramp('300', '400', '410', '510', '520')
    hill = c.ramp('201', '101', '001', '000')
    edge = c.ramp('302', '202')
    c.bands(0, 150, sky, 8)
    for y in range(-46, 47):
        for x in range(-46, 47):
            if x * x + y * y < 2100 and not (y > 14 and (y - 14) % 8 < (y - 6) // 8):
                c.put(128 + x, 96 + y, sun + min(4, max(0, (30 - y) // 15)))
    for i, (y, size) in enumerate(((132, 16), (150, 12), (168, 8))):
        line = ridge(rnd, y, size, 1 + .4 * i)
        for x in range(W):
            c.box(x, line[x], x + 1, H, hill + 1 + i)
            if i < 2:
                c.put(x, line[x], edge + i)
        if i == 1:
            for x in range(6, W, 13):
                pine(c, x + rnd.randrange(8), line[x] + 4, rnd.randrange(10, 22), hill + 3, hill + 1)
            pagoda(c, 40, line[40] + 4, 5, 20, hill + 3, hill + 3, hill, sun)
            pagoda(c, 218, line[218] + 4, 4, 18, hill + 3, hill + 3, hill, sun)
    H = 176
    return c.p, c.colours + [0] * (64 - len(c.colours))
