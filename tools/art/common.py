"""The palettes, and the original's pixels, for the programs that paint."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
from orig import MEM, word  # noqa: E402,F401

CLEAR = 227
RAMPS = {}
PALETTE = [0x000] * 256     # RRRGGGBBB


def ramp(name, first, *colours):
    """Colours as three digits, 0 to 7 for red, green and blue."""
    RAMPS[name] = (first, len(colours))
    for n, c in enumerate(colours):
        PALETTE[first + n] = int(c[0]) << 6 | int(c[1]) << 3 | int(c[2])


# Layer 2: 0 to 127 the cells of all rooms.
ramp('steel', 0, '000', '111', '222', '334', '445', '556', '667', '777')
ramp('stone', 8, '111', '222', '332', '443', '554', '665', '776', '777')
ramp('brick', 16, '100', '200', '310', '410', '521', '632', '743', '754')
ramp('roof', 24, '100', '200', '300', '500', '610', '720', '731', '753')
ramp('jade', 32, '010', '020', '031', '042', '152', '263', '374', '576')
ramp('teal', 40, '011', '012', '022', '133', '244', '355', '466', '577')
ramp('plum', 48, '101', '202', '303', '314', '425', '536', '647', '757')
ramp('gold', 56, '110', '210', '320', '430', '540', '651', '762', '775')
ramp('wood', 64, '100', '210', '310', '421', '531', '642', '753', '764')
ramp('leaf', 72, '010', '020', '120', '130', '240', '350', '461', '572')
ramp('blue', 80, '001', '002', '013', '014', '125', '236', '347', '567')
ramp('skin', 88, '200', '310', '421', '532', '643', '754', '765', '776')
ramp('slate', 96, '112', '112', '223', '223')
ramp('snow', 100, '445', '556', '667', '777')
ramp('sky', 104, '224', '325', '425', '435', '535', '534', '644', '643', '753', '752', '763', '764')
ramp('dim', 116, '012', '013', '123', '223')
ramp('glow', 120, '300', '510', '620', '730', '741', '752', '763', '776')
# 128 to 191 the backdrop of the room. 192 on: colours that move.
ramp('stream', 192, '013', '024', '035', '146', '257', '367', '477', '677')
ramp('spark', 200, '016', '137', '257', '377', '577', '777', '775', '763')
ramp('hoard', 208, '320', '430', '540', '651', '762', '774', '776', '651')
ramp('text', 216, '520', '630', '740', '750', '761', '772', '774', '777')
SKY = RAMPS['sky'][0]


def at(name, level):
    first, n = RAMPS[name]
    return first + max(0, min(n - 1, int(level)))


def bits(address, w, h):
    """Rows of 0 and 1 from a plain picture, w bytes wide."""
    return [[MEM[address + y * w + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(8 * w)] for y in range(h)]


def nxp(colours):
    """Two bytes for each: RRRGGGBB, then the low bit of blue."""
    return b''.join(bytes((c >> 1, c & 1)) for c in colours)


def rgb(c):
    return tuple(v * 255 // 7 for v in (c >> 6 & 7, c >> 3 & 7, c & 7))
