#!/usr/bin/env python3
"""Decodes every item of map.json from the file, and writes it to build/map/.

It stops at an item outside the file, a pointer that leads to no item, or a stream
that does not end where the next item starts. Then it lists the bytes of the file and
of the memory that are in no item.
"""
import json
import os
import sys

from PIL import Image

from orig import DATA, MEM, OUT, ROOT, RUNS

items = json.load(open(os.path.join(ROOT, 'tools', 'map', 'map.json')))
errors = []
memory, file_seen = {}, bytearray(len(DATA))
starts = {int(i['address'], 16): i for i in items if 'address' in i}


def error(i, text):
    errors.append('%s: %s' % (i['id'], text))


def read(i):
    out = bytearray()
    for p in i['pieces']:
        if 'made' in p:
            out.append(p['made'])
            continue
        n = 5 if 'run' in p else p['length']
        if p['offset'] + n > len(DATA):
            sys.exit(i['id'] + ' is outside the file')
        if 'run' in p:
            if DATA[p['offset'] + 2] != p['run']:
                error(i, 'the run at %d is of another byte' % p['offset'])
            out += bytes([p['run']]) * p['length']
            file_seen[p['offset']:p['offset'] + 6] = b'\1' * 6
        else:
            out += DATA[p['offset']:p['offset'] + n]
            file_seen[p['offset']:p['offset'] + n] = b'\1' * n
    return bytes(out)


def png(name, w, h, bit):
    im = Image.new('1', (w, h))
    im.putdata([bit(x, y) for y in range(h) for x in range(w)])
    path = os.path.join(OUT, name + '.png')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def u16(d, a):
    return d[a] | d[a + 1] << 8


def wave_ends(a):
    n = 0
    while MEM[a] | MEM[a + 1] << 8:
        a += 2
        n += 1
        if n > 64:
            return None
    return a + 2


for i in items:
    d, kind = read(i), i['kind']
    if 'address' in i and not i['id'].startswith('tape/'):
        a = int(i['address'], 16)
        if d != bytes(MEM[a:a + len(d)]):
            error(i, 'is not what the unpacker makes')
        for k in range(len(d)):
            if a + k in memory:
                error(i, 'shares 0x%04X with %s' % (a + k, memory[a + k]))
            memory[a + k] = i['id']
    if kind == 'screen':
        png(i['id'], 256, 192, lambda x, y: d[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1)
    elif kind == 'font':
        png(i['id'], 256, 64, lambda x, y: d[(y // 8 * 32 + x // 8) * 8 + (y & 7)] >> (7 - (x & 7)) & 1)
    elif kind == 'cells':
        w = i['width_bytes']
        png(i['id'], 8 * w, i['height'], lambda x, y: d[(y // 8 * w + x // 8) * 8 + (y & 7)] >> (7 - (x & 7)) & 1)
    elif kind == 'text':
        if any(c < 32 or c > 127 for c in d):
            error(i, 'has a byte that is no character')
        with open(os.path.join(OUT, i['id'].replace('/', '_') + '.txt'), 'wb') as f:
            f.write(d)
    elif kind == 'digits':
        if len(d) % 6 or any(not 48 <= c < 58 for c in d):
            error(i, 'is not six digits each')
    elif kind == 'room':
        at, cells = 64, []
        while d[at]:
            n = d[at] & 127
            cells += d[at + 1:at + 1 + n] if d[at] & 128 else [d[at + 1]] * n
            at += 1 + n if d[at] & 128 else 2
        at += 1
        if len(cells) != 32 * 22:
            error(i, 'has %d cells' % len(cells))
        if u16(d, 6) != int(i['address'], 16) + at:
            error(i, 'its list does not start after its cells')
        while d[at] != 0xFF:
            if d[at] & 0x80:
                at += 1
            if d[at] > 31 or not 2 <= d[at + 1] < 24:
                error(i, 'a thing is outside the room')
            at += 3
        if at + 1 != len(d):
            error(i, 'ends %d bytes early' % (len(d) - at - 1))
        for k in range(9):
            r = d[0x12 + 3 * k]
            if r > 19 and r != 0xFF:
                error(i, 'a way out leads to room %d' % r)
        if (u16(d, 0), u16(d, 2)) != (0x9800, 0x6300):
            error(i, 'has other cells')
        png('rooms/%02d' % i['room'], 256, 176, lambda x, y: MEM[0x9800 + 8 * cells[y // 8 * 32 + x // 8] + (y & 7)] >> (7 - (x & 7)) & 1)
    elif kind == 'words' and i.get('points_to'):
        for k in range(0, len(d), 2):
            if not starts.get(u16(d, k), {'id': ''})['id'].startswith(i['points_to']):
                error(i, 'entry %d leads to no item' % (k // 2))
    elif kind == 'words':
        for k in range(0, len(d), 2):
            if not memory.get(u16(d, k), 'game/').startswith('game/'):
                error(i, 'entry %d is no routine' % (k // 2))
    elif kind == 'figure':
        a, end = int(i['address'], 16), int(i['address'], 16) + len(d)
        for state in range(1, 23):
            p = u16(d, 18 + 4 * state)
            w, h = MEM[p], MEM[p + 1]
            if not a <= p < end or not 1 <= w <= 3 or not 1 <= h <= 3 or p + 2 + w * h > end:
                error(i, 'state %d has no shape' % state)
                continue
            for name, base in (('right', 0xA000), ('left', 0xA800)):
                cells = MEM[p + 2:p + 2 + w * h]
                png('%s/%02d_%s' % (i['id'], state, name), 8 * w, 8 * h,
                    lambda x, y: MEM[base + 8 * cells[y // 8 * w + x // 8] + (y & 7)] >> (7 - (x & 7)) & 1)
    elif kind == 'notes':
        for k in range(0, len(d), 6):
            if not wave_ends(u16(d, k)):
                error(i, 'note %d has no wave' % (k // 6))

print(len(items), 'items')


def ranges(missing, form):
    out = []
    for a in missing:
        if out and out[-1][1] == a:
            out[-1][1] = a + 1
        else:
            out.append([a, a + 1])
    return ', '.join(form % (a, b - 1) for a, b in out) or 'none'


print('memory in no item:', ranges([a for a in range(0x62B0, 0x10000) if a not in memory], '%04X-%04X'))
print('bytes of the file in no item:', ranges([a for a in range(len(DATA)) if not file_seen[a]], '%d-%d'))
print('\n'.join(errors) or 'no error')
sys.exit(bool(errors))
