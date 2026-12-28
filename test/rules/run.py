#!/usr/bin/env python3
"""Compares src/rules/ with the original: the whole state, at each pass.

usage: run.py [-k] [-p PASSES] [ROOM[:SEED[:MODE]] ...]
       with no room: every room as the start, and the other modes
       -k  uses the logs of the original that are there
       MODE is bit 0 two players, bit 1 a player for Yamo, bit 2 no sound, bit 3 from lamp to lamp

The original runs in MAME (original.sh, which needs BRUCELEE_ROMS).
"""
import concurrent.futures
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
WORK = os.path.join(ROOT, 'build', 'test')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM  # noqa: E402

args = sys.argv[1:]
keep = '-k' in args
if keep:
    args.remove('-k')
passes = 3000
if '-p' in args:
    i = args.index('-p')
    passes = int(args[i + 1])
    del args[i:i + 2]
runs = args or ['%d:%d:0' % (n, n + 1) for n in range(20)] + ['0:31:1', '7:32:2', '4:33:4', '12:34:7', '14:35:3', '10:36:2'] + ['%d:%d:8' % (n, n + 41) for n in range(19)]
image = os.path.join(WORK, 'image.bin')


def run(name):
    room, seed, mode = (name + ':1:0' if ':' not in name else name + ':0').split(':')[:3]
    log = os.path.join(WORK, '%s-%s-%s.log' % (room, seed, mode))
    if not keep or not os.path.exists(log):
        subprocess.run([os.path.join(HERE, 'original.sh'), log], env=dict(
            os.environ, BL_IMAGE=image, BL_ROOM=room, BL_SEED=seed, BL_MODE=mode, BL_PASSES=str(passes)))
    r = subprocess.run([os.path.join(WORK, 'host'), image, log, room, mode], stdout=subprocess.PIPE, text=True)
    return r.returncode == 0 and ', 0 passes' not in r.stdout, name, r.stdout


if __name__ == '__main__':
    if not keep and 'BRUCELEE_ROMS' not in os.environ:
        sys.exit('BRUCELEE_ROMS is not set: the folder with MAME\'s ROM set "spectrum"')
    os.makedirs(WORK, exist_ok=True)
    with open(image, 'wb') as f:
        f.write(MEM[0x5B00:])
    subprocess.run(['cc', '-std=c99', '-O1', '-Wall', '-Wextra', '-DHOST', '-I', os.path.join(ROOT, 'src'), '-o',
                    os.path.join(WORK, 'host'), os.path.join(HERE, 'host.c'), os.path.join(ROOT, 'src/rules/state.c')], check=True)
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        results = list(pool.map(run, runs))
    for ok, name, text in results:
        print('ok  ' if ok else 'FAIL', name, '\n     '.join(text.strip().splitlines()[:12]))
    sys.exit(not all(r[0] for r in results))
