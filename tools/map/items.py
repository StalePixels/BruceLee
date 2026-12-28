#!/usr/bin/env python3
"""Writes tools/map/map.json: every item of the original, with its place in memory
and in the file. docs/map.md says what they mean.

The tape's main block is packed. So the bytes of an item are in pieces of the
file, with the runs between them: a piece has "run" when five bytes of the file
make `length` equal ones.
"""
import json
import os

from orig import DATA, MEM, ROOT, RUNS, SRC, word

items = []


def pieces(address, length):
    out, a, end = [], address, address + length
    runs = {r[0] + k: r for r in RUNS for k in range(r[1])}
    while a < end:
        if a in runs:
            start, size, offset = runs[a]
            n = min(end, start + size) - a
            out.append({'file': 1, 'offset': offset, 'length': n, 'run': MEM[a]})
            a += n
            continue
        b = a
        while b < end and SRC[b] >= 0 and SRC[b] == SRC[a] + b - a and b not in runs:
            b += 1
        if b == a:                              # not in the file: a poke of the BASIC program
            out.append({'address': '0x%04X' % a, 'length': 1, 'made': MEM[a]})
            a += 1
            continue
        out.append({'file': 1, 'offset': SRC[a], 'length': b - a})
        a = b
    return out


def item(name, kind, first, end, **more):
    items.append(dict({'id': name, 'kind': kind, 'address': '0x%04X' % first, 'length': end - first, 'pieces': pieces(first, end - first)}, **more))


def in_file(name, kind, offset, length, **more):
    items.append(dict({'id': name, 'kind': kind, 'pieces': [{'file': 1, 'offset': offset, 'length': length}]}, **more))


# --- the tape: each block has 2 bytes of length and a flag before it, and a checksum after it
at, names = 0, ('basic', 'screen', 'game', 'blank', 'system')
k = 0
while at < len(DATA):
    n = DATA[at] + 256 * DATA[at + 1]
    header = n == 19
    in_file('tape/%s_%s' % (names[k // 2], 'header' if header else 'frame'), 'frame', at, 3)
    if header:
        in_file('tape/%s_name' % names[k // 2], 'header', at + 3, 17)
    in_file('tape/%s_%s_sum' % (names[k // 2], 'header' if header else 'block'), 'sum', at + 1 + n, 1)
    at += 2 + n
    k += 1
in_file('tape/loader', 'basic', 24, 131, used_by='the ROM')
in_file('loading/screen', 'screen', 180, 6912, width_bytes=32, height=192)
in_file('tape/blank', 'packed', 38891, 12, used_by='an empty screen with white ink')
in_file('tape/system', 'memory', 38928, 1968, address='0x5B00', used_by='system variables and the BASIC program that starts the game')
in_file('tape/unpacker', 'code', 7117, 0x62B0 - 0x60D8, address='0x60D8', used_by='the loader: USR 24830 and USR 24833')

# --- memory
item('memory/leftover', 'unused', 0x62B0, 0x6300)
item('cells/colours', 'colours', 0x6300, 0x6400, used_by='room_load')
item('rooms/table', 'words', 0x6400, 0x6428, points_to='rooms', used_by='room_load')
item('rooms/pad', 'unused', 0x6428, 0x6429)
order = sorted((word(0x6400 + 2 * n), n) for n in range(20))
for (first, n), (end, _) in zip(order, order[1:] + [(0x91A0, 0)]):
    item('rooms/room%02d' % n, 'room', first, end, room=n, used_by='room_load')
item('memory/gap1', 'unused', 0x91A0, 0x9200)
item('title/company', 'cells', 0x9200, 0x92C0, width_bytes=8, height=24, used_by='title_page')
item('memory/work1', 'work', 0x92C0, 0x9300, used_by='the two messages, copied at the start')
item('sound/entries', 'code', 0x9300, 0x9339)
item('sound/noise', 'work', 0x9339, 0x933A)
item('sound/dead', 'tune', 0x933A, 0x9346, used_by='sound of a death')
item('sound/lamp', 'tune', 0x9346, 0x9350, used_by='sound of a lamp')
item('sound/lamp_notes', 'notes', 0x9350, 0x935C)
item('sound/title', 'tune', 0x935C, 0x9384, used_by='the title and the end')
item('sound/phrases', 'phrases', 0x9384, 0x93F0)
item('sound/notes', 'notes', 0x93F0, 0x949E)
item('sound/waves', 'waves', 0x949E, 0x95E2)
item('sound/player', 'code', 0x95E2, 0x9649)
item('sound/waves2', 'waves', 0x9649, 0x9691)
item('memory/gap2', 'unused', 0x9691, 0x9800)
item('cells/shapes', 'font', 0x9800, 0xA000, width_bytes=1, height=8, count=256, used_by='room_draw')
for name, a in (('right', 0xA000), ('left', 0xA800)):
    item('figures/%s' % name, 'font', a, a + 0x800, width_bytes=1, height=8, count=256, used_by='figure_draw')
    item('figures/%s_masks' % name, 'font', a + 0x1000, a + 0x1800, width_bytes=1, height=8, count=256, inverted=True, used_by='figure_draw')
CODE = ((0xC000, 'entry'), (0xC003, 'interrupt'), (0xC085, 'control_read'), (0xC0E5, 0xC10D, 'keys_all', 'bytes'), (0xC10D, 0xC117, 'keys_sticks', 'bytes'),
        (0xC117, 0xC121, 'keys_protek', 'bytes'), (0xC121, 'game_keys'), (0xC16D, 0xC16E, 'pad', 'unused'), (0xC16E, 'room_load'), (0xC2B2, 'clear'),
        (0xC2B8, 0xC2C0, 'cell_put', 'code'), (0xC2C0, 'cell_draw'), (0xC2EC, 'figure_clear'), (0xC366, 'cells_restore'), (0xC3CB, 'figure_draw'), (0xC4B8, 'title_page'),
        (0xC530, 'menu'), (0xC6C3, 'key_wait'), (0xC6EC, 'menu_mark'), (0xC714, 'game_new'), (0xC790, 'game_loop'), (0xC875, 'room_leave'), (0xC8C6, 'page_clear'),
        (0xC908, 'letter'), (0xC93C, 'panel'), (0xC96B, 0xC99B, 'points', 'digits'), (0xC99B, 'points_add'), (0xCA1A, 'life_add'), (0xCA37, 'by_room'),
        (0xCA46, 'life_lost'), (0xCACE, 'message'), (0xCAE2, 'enemy_end'), (0xCB1C, 0xCBBE, 'ninja', 'figure'), (0xCBBE, 0xCCA5, 'yamo', 'figure'),
        (0xCCA5, 0xCD99, 'bruce', 'figure'), (0xCD99, 'states'), (0xD018, 0xD023, 'jump', 'bytes'), (0xD023, 'states2'), (0xD24E, 'figure_step'), (0xD332, 'on_ground'),
        (0xD353, 'free_up'), (0xD371, 'strike'), (0xD405, 'on_ladder'), (0xD43B, 'free_sides'), (0xD4A3, 'place'), (0xD4EC, 'touch_cells'), (0xD586, 0xD587, 'pad2', 'unused'),
        (0xD587, 'touches'), (0xD5BB, 'thing_take'), (0xD60E, 'cell_change'), (0xD675, 'follow'), (0xD7AC, 0xD7D4, 'room_steps', 'words'), (0xD7D4, 0xD7FC, 'room_lamps', 'words'),
        (0xD7FC, 0xD824, 'room_floors', 'words'), (0xD824, 'cells_copy'), (0xD845, 'lamps'), (0xD9D7, 'sparks'), (0xDA51, 0xDA63, 'bursts', 'bytes'), (0xDA63, 'things'),
        (0xDAC9, 0xDACC, 'old_room1', 'unused'), (0xDACC, 'things2'), (0xDAF9, 0xDAFF, 'mover6', 'movers'), (0xDAFF, 'things3'), (0xDBA4, 0xDBB0, 'mover8', 'movers'),
        (0xDBB0, 'things4'), (0xDCBE, 0xDCEE, 'mover15', 'movers'), (0xDCEE, 'things5'), (0xDD07, 0xDD0D, 'mover17', 'movers'), (0xDD0D, 'things6'), (0xDDA8, 'mover'),
        (0xDDFF, 'streams'), (0xDF7A, 'runners'), (0xDFF8, 0xE000, 'pad3', 'unused'))
for k, c in enumerate(CODE):
    first = c[0]
    if len(c) == 4:
        item('game/' + c[2], c[3], first, c[1])
    else:
        item('game/' + c[1], 'code', first, CODE[k + 1][0])
item('title/banner', 'cells', 0xE000, 0xE1B0, width_bytes=18, height=24, used_by='title_page')
item('memory/gap3', 'unused', 0xE1B0, 0xE200)
item('game/start', 'code', 0xE200, 0xE24F)
item('texts/menu', 'text', 0xE24F, 0xE42C, used_by='title_page and menu, at 0xFB00')
item('texts/over', 'text', 0xE42C, 0xE44C, used_by='life_lost')
item('texts/pause', 'text', 0xE44C, 0xE46C, used_by='game_keys, at 0x92C0')
item('texts/end', 'text', 0xE46C, 0xE48C, used_by='room 19, at 0x92E0')
item('texts/panel', 'text', 0xE48C, 0xE4D8, used_by='panel, at 0xFEB2')
item('memory/work2', 'work', 0xE4D8, 0x10000, used_by='the hidden screen and its colours, variables, the stack')

if __name__ == '__main__':
    with open(os.path.join(ROOT, 'tools', 'map', 'map.json'), 'w') as f:
        f.write('[\n' + ',\n'.join(' ' + json.dumps(i) for i in items) + '\n]\n')
    print(len(items), 'items')
