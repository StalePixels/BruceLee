#!/usr/bin/env python3
"""How long a pass of the original takes, in each room, at its real speed.

usage: time.py [ROOM ...]
"""
import concurrent.futures
import os
import subprocess
import sys

from run import HERE, MEM, WORK


def run(n):
    log = os.path.join(WORK, 'time-%d.log' % n)
    subprocess.run([os.path.join(HERE, 'original.sh'), log], env=dict(
        os.environ, BL_REAL='1', BL_IMAGE=os.path.join(WORK, 'image.bin'), BL_ROOM=str(n), BL_SEED=str(n + 1), BL_PASSES='1200'))
    then, steps = None, []
    for line in open(log):
        if line[0] == 'P':
            now = float(line.split()[2])
            if then is not None:
                steps.append((now - then) / (69888 / 3.5e6))
            then = now
        elif line[0] == 'R':
            then = None
    steps.sort()
    play = [s for s in steps if s < 8]
    return 'room %2d: %4d passes, %.3f frames each, 9 of 10 below %.2f, %d with a sound that stops all' % (
        n, len(steps), sum(play) / len(play), play[len(play) * 9 // 10], len(steps) - len(play))


if __name__ == '__main__':
    os.makedirs(WORK, exist_ok=True)
    with open(os.path.join(WORK, 'image.bin'), 'wb') as f:
        f.write(MEM[0x5B00:])
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        for line in pool.map(run, [int(a) for a in sys.argv[1:]] or range(20)):
            print(line)
