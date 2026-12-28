#!/usr/bin/env python3
"""Runs the program on the emulated Next, from NextZXOS on a clone of the SD card.

usage: next.py NAME SECONDS CODE.lua [LINE ...]
       CODE.lua runs in every frame; next.lua says what it can use. The lines go in the
       scenario of pinesy-harness, such as "snap 20".

Needs PINESY_HARNESS, and PINESY_HARNESS_IMAGES for the clone. BUILD_TYPE is debug
or release (release when it is not set). The log and the pictures go to build/test/next/NAME.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def run(name, seconds, code, lines=(), env=None):
    for v in ('PINESY_HARNESS', 'PINESY_HARNESS_IMAGES'):
        if v not in os.environ:
            sys.exit(v + ' is not set. See test/README.md')
    kind = os.environ.get('BUILD_TYPE', 'release')
    out = os.path.join(ROOT, 'build', 'test', 'next')
    os.makedirs(out, exist_ok=True)
    scn = os.path.join(out, name + '.scn')
    with open(scn, 'w') as f:
        f.write('\n'.join((
            'put %s/build/%s/BruceLee.nex /bruce/bruce.nex' % (ROOT, kind),
            'put %s/original/BRUCELEE.TAP /bruce/BRUCELEE.TAP' % ROOT,
            'autostart .cd "/bruce"', 'autostart .nexload bruce.nex',
            'no-network', 'mame -nothrottle', 'seconds %d' % seconds, 'timeout %d' % (150 + 2 * seconds), *lines, '')))
    # on a busy Mac the emulator can hang before its first line: try again
    for _ in range(2):
        p = subprocess.run([sys.executable, os.path.join(os.environ['PINESY_HARNESS'], 'run.py'), scn],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=dict(
                               os.environ, PINESY_HARNESS_RUNS=out, PINESY_HARNESS_PROBE=os.path.join(HERE, 'next.lua'),
                               BL_CODE=os.path.abspath(code), BL_MAP='%s/build/%s/tmp/BruceLee.map' % (ROOT, kind), **(env or {})))
        folder = os.path.realpath(os.path.join(out, name, 'latest'))
        log = open(os.path.join(folder, 'mame.log'), errors='replace').read() if os.path.exists(folder) else p.stdout
        if log:
            break
    return p.returncode, [m.group(1) for m in re.finditer(r'^bl: (.*)$', log, re.M)], folder, p.stdout + (
        '\n'.join(x for x in log.splitlines() if 'rror' in x))


if __name__ == '__main__':
    code, said, folder, text = run(sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4:])
    print('\n'.join(said))
    if code:
        print(text[-1500:])
    print(folder)
    sys.exit(code)
