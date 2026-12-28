#!/usr/bin/env python3
"""The sprites in each frame of random games: pixels, places and the way between them.

usage: figures.py [ROOM ...]    rooms 0, 4, 7, 12 and 16 with none
"""
import concurrent.futures
import os
import sys

from next import HERE, ROOT, run

sys.path.insert(0, os.path.join(ROOT, 'tools', 'art'))
import figures  # noqa: E402

NAMES = ('ninja', 'yamo', 'bruce')
HALF = (2, 5, 7, 10, 15)
painted = {}


def picture(name, state, left):
    """32 x 32 colours, as the four patterns have them."""
    key = name, state, left
    if key not in painted:
        # the poses that no table of figures.py has are those of another state with the same cells
        w, h, cells = figures.shape(name, state)
        same = state if state in figures.POSES[name] else next(s for s in figures.POSES[name] if figures.shape(name, s)[2] == cells)
        p = figures.paint(name, same, left)
        painted[key] = [[p[y][x] if y < 8 * h and x < 8 * w else 3 for x in range(32)] for y in range(32)]
    return painted[key]


def one(room):
    log = os.path.join(ROOT, 'build', 'test', 'figures-%s.log' % room)
    code, said, folder, text = run('figures-%s' % room, 60, os.path.join(HERE, 'figures.lua'), (), {
        'BL_ROOM': str(room), 'BL_SEED': str(int(room) + 70), 'BL_MODE': '0', 'BL_LOG': log, 'BL_PASSES': '900'})
    if not os.path.exists(log + '.sprites'):
        return False, room, 'no log ' + text[-300:]
    patterns, last, errors, frames, largest, seen, still = {}, [None] * 3, [], 0, 0, set(), [0] * 3
    for line in open(log + '.sprites'):
        t = line.split()
        if t[0] == 'P':
            patterns[int(t[1])] = bytes.fromhex(t[2])
            continue
        frames += 1
        if not any(int(t[3][10 * k + 6:10 * k + 8], 16) & 0x80 for k in range(12)):
            last = [None] * 3           # a new room is not ready yet, or nobody is there
            continue
        f, a, here = bytes.fromhex(t[2]), bytes.fromhex(t[3]), int(t[1])
        for n in range(3):
            r = f[18 * n:18 * n + 18]
            s = a[20 * (2 - n):20 * (2 - n) + 20]
            state, left = r[2], r[3] & 1
            shown = [s[5 * k:5 * k + 5] for k in range(4)]
            if not state:
                if any(q[3] & 0x80 for q in shown):
                    still[n] += 1       # after a fall the last picture stays for 50 frames, as in the original
                if not r[10]:
                    last[n] = None
                continue
            if still[n] % 50:
                errors.append('frame %d: %s stayed for %d frames' % (frames, NAMES[n], still[n]))
            still[n] = 0
            seen.add((n, state))
            w, h, _ = figures.shape(NAMES[n], state)
            want = picture(NAMES[n], state, left)
            x0 = shown[0][0] + 256 * (shown[0][2] & 1) - 32
            y0 = shown[0][1] - 32
            for k, q in enumerate(shown):
                on = not (k & 1 and w < 3) and not (k & 2 and h < 3)
                if bool(q[3] & 0x80) != on:
                    errors.append('frame %d: part %d of %s state %d' % (frames, k, NAMES[n], state))
                    continue
                if not on:
                    continue
                if (q[0] + 256 * (q[2] & 1) - 32, q[1] - 32) != (x0 + 16 * (k & 1), y0 + 8 * (k & 2)) or q[2] >> 4 != n:
                    errors.append('frame %d: part %d of %s is in another place' % (frames, k, NAMES[n]))
                p = patterns.get((q[3] & 63) * 2 + (q[4] >> 6 & 1), b'')
                got = [v for b in p for v in (b >> 4, b & 15)]
                if got != [want[8 * (k & 2) + y][16 * (k & 1) + x] for y in range(16) for x in range(16)]:
                    errors.append('frame %d: the pixels of %s state %d, part %d' % (frames, NAMES[n], state, k))
            half = 4 if state in HALF else 0
            d = 8 * w - 16 - half if left else half
            to = 8 * r[6] + d, 8 * r[7] + r[4]
            body = x0 + d, y0
            far = max(abs(to[0] - body[0]), abs(to[1] - body[1]))
            if far > 20:
                errors.append('frame %d: %s state %d is %d pixels from its place' % (frames, NAMES[n], state, far))
            if last[n] and last[n][0] == here and last[n][2] == h:
                step = abs(body[0] - last[n][1][0])
                largest = max(largest, step)
                if step > 8:
                    errors.append('frame %d: %s jumps %d pixels in state %d' % (frames, NAMES[n], step, state))
            last[n] = here, body, h
    return not errors and frames > 300, room, '%d frames, %d states, at most %d pixels in a frame. %s' % (
        frames, len(seen), largest, '%d errors: %s' % (len(errors), '; '.join(errors[:6])) if errors else 'No error')


if __name__ == '__main__':
    ok = True
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for good, name, text in pool.map(one, sys.argv[1:] or ['0', '4', '7', '12', '16']):
            ok &= good
            print('ok  ' if good else 'FAIL', 'room', name, text)
    sys.exit(not ok)
