#!/usr/bin/env python3
"""Decodes every item of map.json from the tape and stops at the first that is wrong. Pictures and
texts go to build/map/items/. It ends with the ranges of the file that are in no item."""
import json
import os
import sys

from PIL import Image

import original as o

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(o.ROOT, 'build', 'map', 'items')
PAIR = [(0x9C75, 5, 16), (0x9C92, 3, 8)]


def fail(text):
    sys.exit('check: ' + text)


def save(name, rows):
    im = Image.new('L', (max(len(r) for r in rows), len(rows)), 90)
    im.putdata([{0: 90, 1: 255, 2: 0}[v] for r in rows for v in (r + [0] * im.width)[:im.width]])
    im.resize((im.width * 4, im.height * 4), 0).save(os.path.join(OUT, name.replace('/', '-') + '.png'))


def main():
    os.makedirs(OUT, exist_ok=True)
    items = json.load(open(os.path.join(HERE, 'map.json')))
    starts = {i.get('address'): i for i in items}
    names, covered = set(), bytearray(len(o.data))
    texts = []
    for i in items:
        name, kind, piece = i['id'], i['kind'], i['pieces'][0]
        at, n = piece['offset'], piece['length']
        if name in names: fail(name + ' is there twice')
        names.add(name)
        if n <= 0 or at + n > len(o.data): fail(name + ' is outside the file')
        for k in range(at, at + n):
            if covered[k] and kind not in ('lines', 'table'): fail('%s: byte %d is in another item too' % (name, k))
            covered[k] = 1
        a = int(i['address'], 16) if 'address' in i else None
        if a is not None and o.place(a) != at: fail(name + ': address and offset differ')
        if kind == 'header':
            size = o.data[at] | o.data[at + 1] << 8
            sum_ = 0
            for b in o.data[at + 2:at + 2 + size]: sum_ ^= b
            if size != 19 or o.data[at + 2] or sum_: fail(name + ' is no header')
        elif kind == 'lines':
            w = i['width_bytes']
            step = w * (2 if i.get('masked') else 1)
            if n % step: fail(name + ' does not end with a line')
            rows = [o.cells(a + y, w) if i.get('masked') else
                    [o.byte(a + y + c) >> k & 1 for c in range(w) for k in range(7, -1, -1)] for y in range(0, n, step)]
            if i.get('masked') and any(o.byte(a + k) & o.byte(a + k + 1) for k in range(0, n, 2)):
                print('note:', name, 'has set bits outside its mask')
            save(name, rows)
        elif kind == 'thing':
            repeat, count, shape = o.word(a + 4), o.byte(a), o.byte(a + 6)
            if '0x%04X' % repeat not in starts: fail(name + ': its repeats are no item')
            for s in (0, 1) if i['other'] else (0,):
                if '0x%04X' % (0xA4A0 + o.word(0xA200 + 24 * (shape + s))) not in starts: fail(name + ': its lines are no item')
                rows, top, below, _ = o.thing((a - o.THINGS) // 7, s)
                if top + len(rows) > 128 or below + len(rows) > 129: fail(name + ' is outside the play area')
                save(name + '_' + str(s), rows)
        elif kind == 'font':
            save(name, [sum((o.glyph(0x20 + r * 32 + c)[y] for c in range(32)), []) for r in range(3) for y in range(8)])
        elif kind == 'floor':
            for row in range(32):
                line = o.floor_row(row)
                bits = [o.byte(a + 40 * row + c) >> k & 1 for c in range(40) for k in range(7, -1, -1)]
                if any(bits[72 + x] != line[x % (32 + row)] for x in range(248)): fail('floor row %d has another period' % row)
            save(name, [[o.byte(a + 40 * r + c) >> k & 1 for c in range(40) for k in range(7, -1, -1)] for r in range(32)])
        elif kind == 'post':
            save(name, o.post(name.endswith('near')))
        elif kind in ('screen', 'packed'):
            s = o.data[125:125 + 6912] if kind == 'screen' else o.unpack_panel()[0]
            if len(s) != 6912: fail(name + ' is no screen')
            save(name if kind == 'screen' else 'panel', [[p[0] for p in r] for r in o.screen_pixels(s)])
        elif kind == 'levels':
            heads = 0x6100
            count, last = o.byte(heads), 0
            segments = [0x6169 + o.word(0x6129 + 2 * s) for s in range(32)]
            for s, p in enumerate(segments):
                for _ in range(16):
                    for k in range(o.byte(p)):
                        if not 4 <= o.byte(p + 1 + 2 * k) <= 12: fail('segment %d has a thing of kind %d' % (s, o.byte(p + 1 + 2 * k)))
                    p += 1 + 2 * o.byte(p)
                if s < 31 and p != segments[s + 1]: fail('segment %d does not end where the next one starts' % s)
                last = p
            if o.byte(last) != 0xFF: fail('the segments have no end')
            for l in range(count):
                need = o.byte(0x6111 + l)
                have, first = 0, o.byte(0x6101 + l)
                for p in segments[first:first + o.byte(0x6109 + l)]:
                    for _ in range(16):
                        have += sum(o.byte(p + 1 + 2 * k) == 4 for k in range(o.byte(p)))
                        p += 1 + 2 * o.byte(p)
                if have != need: fail('level %d has %d cylinders and asks for %d' % (l + 1, have, need))
                p = heads + o.word(0x6119 + 2 * l)
                for k in range(o.byte(p)):
                    q = p + 1 + 6 * k
                    thing = heads + o.word(q)
                    if not 4 <= o.byte(thing) <= 12: fail('mover %d of level %d leads to no thing' % (k, l + 1))
                last = max(last, p + 6 * o.byte(p))
            print('levels: the things and the movers end at 0x%04X' % last)
        elif kind == 'sounds':
            end = 0
            for s in range(8):
                p = o.word(a + 2 * s)
                end = max(end, p + o.byte(p))
                if not a <= p <= a + n: fail('sound %d is outside' % s)
                texts.append('sound %d: %s' % (s, ' '.join('%02x' % o.byte(p + 1 + k) for k in range(o.byte(p)))))
            if end != a + n - 1: fail('the last sound ends at 0x%04X' % end)
        elif kind == 'tune':
            if o.byte(a) != n - 1: fail('the tune has another length')
        elif kind == 'texts':
            p = a + (16 if name == 'text/names' else 0)
            while p < a + n and o.byte(p):
                s = ''
                while o.byte(p) != 13:
                    c = o.byte(p)
                    s += chr(c) if 32 <= c < 127 else '<%02x>' % c
                    p += 1
                    if p >= a + n: break
                texts.append('%s: %s' % (name, s))
                p += 1
    open(os.path.join(OUT, 'texts.txt'), 'w').write('\n'.join(texts) + '\n')
    print(len(items), 'items are right. In no item:')
    k = 0
    while k < len(covered):
        if covered[k]:
            k += 1
            continue
        e = k
        while e < len(covered) and not covered[e]: e += 1
        where = '0x%04X' % (k - o.RUN_AT + o.RUN) if o.RUN_AT <= k < o.RUN_AT + o.RUN_LEN else 'offset %d' % k
        print('  %5d bytes at %s: %s' % (e - k, where, 'zeros' if not any(o.data[k:e]) else o.data[k:min(e, k + 24)].hex(' ')))
        k = e


if __name__ == '__main__':
    main()
