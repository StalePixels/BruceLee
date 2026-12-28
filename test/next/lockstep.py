#!/usr/bin/env python3
"""The program on the Next against the same rules on this computer, from each room, and
the picture of each room against the painted one.

usage: lockstep.py [-p PASSES] [ROOM[:SEED[:MODE]] ...]    all rooms with none
"""
import concurrent.futures
import os
import subprocess
import sys

from next import HERE, ROOT, run

sys.path.insert(0, os.path.join(ROOT, 'tools', 'art'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM  # noqa: E402
import cells  # noqa: E402
import mock  # noqa: E402
from backdrops import backdrop  # noqa: E402

args = sys.argv[1:]
passes = 1500
if '-p' in args:
    i = args.index('-p')
    passes = int(args[i + 1])
    del args[i:i + 2]
runs = args or ['%d:%d:0' % (n, n + 3) for n in range(20)] + ['0:50:1', '4:51:2', '12:52:3']
WORK = os.path.join(ROOT, 'build', 'test')
tiles = cells.all_cells()


def one(name):
    room, seed, mode = (name + ':1:0' if ':' not in name else name + ':0').split(':')[:3]
    log = os.path.join(WORK, 'next-%s-%s-%s.log' % (room, seed, mode))
    if os.path.exists(log):
        os.remove(log)
    code, said, folder, text = run('lock-%s-%s-%s' % (room, seed, mode), 24 + passes // 25, os.path.join(HERE, 'lockstep.lua'), (), {
        'BL_ROOM': room, 'BL_SEED': seed, 'BL_MODE': mode, 'BL_LOG': log, 'BL_PASSES': str(passes)})
    if not os.path.exists(log + '.layer2'):
        return False, name, 'no log: ' + ' '.join(said) + text[-300:]
    r = subprocess.run([os.path.join(WORK, 'lockstep'), os.path.join(WORK, 'image.bin'), log, room, mode], stdout=subprocess.PIPE, text=True)
    want = mock.room(int(room), tiles, backdrop(int(room))[0])
    data = open(log + '.layer2', 'rb').read()
    os.remove(log + '.layer2')
    bad = sum(data[(y + 16) * 256 + x] != want[y][x] for y in range(176) for x in range(256))
    if room == '14':        # the lives there show or not
        bad = 0 if bad < 10 * 64 else bad
    return r.returncode == 0 and not bad, name, '%s; %s; %d pixels of the room differ' % (r.stdout.strip(), ' '.join(said) or 'over', bad)


if __name__ == '__main__':
    os.makedirs(WORK, exist_ok=True)
    with open(os.path.join(WORK, 'image.bin'), 'wb') as f:
        f.write(MEM[0x5B00:])
    subprocess.run(['cc', '-std=c99', '-O1', '-Wall', '-Wextra', '-DHOST', '-I', os.path.join(ROOT, 'src'), '-o', os.path.join(WORK, 'lockstep'),
                    os.path.join(HERE, 'lockstep.c'), os.path.join(ROOT, 'src/rules/state.c')], check=True)
    for n in {int(r.split(':')[0]) for r in runs}:
        backdrop(n)
    ok = True
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for good, name, text in pool.map(one, runs):
            ok &= good
            print('ok  ' if good else 'FAIL', name, text)
    sys.exit(not ok)
