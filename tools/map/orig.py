"""The original's memory as the game starts, with the file offset of every byte.

MEM is the 64K. SRC has the offset in the file of each address that holds a
byte of the file as it is, and -1 for the others: what a run made, and what is
empty. RUNS has the runs, as (address, length, offset of the five bytes).

The tape has a screen, the game at 0x60D8, packed, a packed empty screen, and a
last block at 0x4050. unpack() is the original's own: it reads and writes
downwards. A literal byte is itself. The bytes LOW HIGH VALUE 37 ED CB, read
from the last one, are a run of VALUE.
"""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build', 'map')
FILE = os.path.join(ROOT, 'original', 'BRUCELEE.TAP')

with open(FILE, 'rb') as f:
    DATA = f.read()
MEM = bytearray(65536)
SRC = [-1] * 65536
RUNS = []


def copy(start, offset, size):
    MEM[start:start + size] = DATA[offset:offset + size]
    SRC[start:start + size] = range(offset, offset + size)


def unpack(first, end, to):
    """The bytes first <= address < end go to the addresses below `to`. Gives the lowest."""
    at, to = end - 1, to - 1
    memory, places = bytes(MEM), list(SRC)
    while at >= first:
        if memory[at] == 0xCB and memory[at - 1] == 0xED and memory[at - 2] == 0x37:
            size = memory[at - 5] | memory[at - 4] << 8
            MEM[to - size + 1:to + 1] = bytes([memory[at - 3]]) * size
            SRC[to - size + 1:to + 1] = [-1] * size
            RUNS.append((to - size + 1, size, places[at - 5]))
            at, to = at - 6, to - size
        else:
            MEM[to], SRC[to] = memory[at], places[at]
            at, to = at - 1, to - 1
    return to + 1


def word(a):
    return MEM[a] | MEM[a + 1] << 8


copy(0x60D8, 7117, 31749)
FIRST = unpack(word(0x60EF), word(0x60F7), 0x10000)
copy(0x4000, 38891, 12)
unpack(0x4000, 0x4000 + word(0x60F5), 0x5B00)
copy(0x4050, 38928, 1968)
copy(0x4000, 7117 + 0x6247 - 0x60D8, 0x4F)
os.makedirs(OUT, exist_ok=True)

copy(0x5B00, 38928, 1968)
MEM[0x4000:0x5B00] = bytes(0x1800) + b'\x07' * 0x300
SRC[0x4000:0x5B00] = [-1] * 0x1B00

# The snapshot is from inside the LOAD of the game's own BASIC program. That
# program then does POKE 56008,201 and RANDOMIZE USR 57856.
MEM[56008], SRC[56008] = 201, -1
START = 57856
