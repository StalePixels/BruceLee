#!/usr/bin/env python3
"""The program as a player gets it, with its keys from the title to the end of a game.

usage: whole.py
"""
import os
import sys

from next import HERE, run

code, said, folder, text = run('whole', 110, os.path.join(HERE, 'whole.lua'), ('snap 12 14.5 17 19',))
print('\n'.join(said) or text[-800:])
print(folder)
sys.exit(not said or said[-1] != 'DONE' or any('FAIL' in s for s in said))
