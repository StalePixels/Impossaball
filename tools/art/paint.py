#!/usr/bin/env python3
"""Paints the game's pictures over the original's shapes, and writes

  data/art.bin        the masks and the palettes, for the end of the NEX
  src/front/art.h     sizes and places in it, and the tiles of each picture
  build/art/*.png     sheets to look at, the original beside the new one

A mask is the painted value XOR the original's pixel, so data/art.bin shows
nothing of the original without the tape. The values of an original pixel: in a
sprite 0 background, 15 ink, 10 paper; in a tile 15 and 0; in the panel 255 and 0.
src/front/load.c has the same rules.

Needs original/IMPOSBAL.TAP and Pillow."""
import math
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import original as o  # noqa: E402

BALLS, SHADOWS, FAR, NEAR, PICS = 80, 98, 116, 117, 118


def clamp(v, lo=0, hi=7):
    return max(lo, min(hi, v))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def colour(c):
    """Three levels, 0 to 7, as a palette entry of two bytes."""
    r, g, b = (int(clamp(v) + 0.5) for v in c)
    v = r << 6 | g << 3 | b
    if v >> 1 == 0xE3:                      # the transparent colour of Layer 2
        v = 6 << 6 | 0 << 3 | 6
    return bytes([v >> 1, v & 1])


def rgb(entry):
    v = entry[0] << 1 | entry[1] & 1
    return tuple(((v >> s) & 7) * 255 // 7 for s in (6, 3, 0))


def ramp(stops, n):
    """n colours along a line of stops."""
    out = []
    for i in range(n):
        t = i * (len(stops) - 1) / max(1, n - 1)
        k = min(int(t), len(stops) - 2)
        out.append(mix(stops[k], stops[k + 1], t - k))
    return out


# --- sprite palettes: 16 entries each, 0 is transparent ----------------------

K = (0, 0, 0)
SPRITES = {
    # 1-8 the body from dark to light, 9-12 the top, 13 the outline, 14 grooves, 15 shine
    'cylinder': [K] + ramp([(0, 1, 2), (1, 4, 5), (5, 7, 7)], 8) + ramp([(3, 5, 6), (7, 7, 7)], 4) + [(0, 0, 1), (0, 2, 3), (7, 7, 7)],
    # 1-4 the stalk, 5-8 the head, 9-12 the spikes
    'spikes': [K] + ramp([(1, 1, 2), (6, 6, 7)], 4) + ramp([(3, 0, 0), (7, 2, 1)], 4) + ramp([(6, 3, 0), (7, 7, 3)], 4) + [(1, 0, 0), (2, 2, 3), (7, 7, 7)],
    'disc': [K] + ramp([(3, 1, 0), (7, 4, 0), (7, 7, 2), (7, 7, 7)], 12) + [(2, 0, 0), (7, 5, 0), (7, 7, 7)],
    'pole': [K] + ramp([(2, 1, 0), (6, 3, 1), (7, 6, 4)], 12) + [(1, 0, 0), (3, 1, 0), (7, 7, 6)],
    'flame': [K] + ramp([(7, 2, 0), (7, 5, 0), (7, 7, 2), (7, 7, 7)], 12) + [(4, 0, 0), (7, 1, 0), (7, 7, 7)],
    'hoop': [K] + ramp([(3, 0, 4), (7, 1, 6), (7, 5, 7)], 12) + [(1, 0, 2), (5, 0, 5), (7, 7, 7)],
    # 1-13 from the dark side to the light
    'ball': [K] + ramp([(1, 1, 3), (3, 3, 5), (5, 5, 6), (6, 6, 7), (7, 7, 7)], 13) + [(0, 0, 1), (7, 7, 7)],
    'shadow': [K] + [(0, 0, 1)] * 15,
    'post': [K] + ramp([(1, 1, 2), (3, 4, 5), (7, 7, 7)], 12) + [(0, 0, 1), (2, 2, 3), (7, 7, 7)],
}
GROUPS = list(SPRITES)


def kind(n):
    if n < 0x20: return 'cylinder'
    if n < 0x28: return 'spikes'
    if n < 0x2C: return 'disc'
    if n < 0x30: return 'pole'
    if n < 0x3C: return 'flame'
    if n < 0x40: return 'hoop'
    if n < BALLS: return kind(n - 16)
    if n < SHADOWS: return 'ball'
    return 'shadow' if n < FAR else 'post'


def plain(n):
    if n < 64: return o.thing(n)[0]
    if n < BALLS: return o.thing(n - 16, 1)[0]
    if n < SHADOWS: return o.ball(n - BALLS)
    if n < FAR: return o.shadow(n - SHADOWS)
    rows = o.post(n == NEAR)
    return rows if n == NEAR else rows * 2


def spans(rows):
    """The first and the last solid pixel of each row."""
    out = []
    for r in rows:
        xs = [x for x, v in enumerate(r) if v]
        out.append((xs[0], xs[-1]) if xs else (0, 0))
    return out


def round_shade(x, a, b, n):
    """A round thing lit from the left: 0 to n - 1."""
    t = (x - a + 0.5) / (b - a + 1)
    return int(clamp((1 - abs(t - 0.32) / 0.68) ** 0.8 * n if t > 0.32 else (0.45 + 0.55 * t / 0.32) * n, 0, n - 1))


def paint(n):
    """The picture as rows of values 0 to 15. The outline stays."""
    rows, k = plain(n), kind(n)
    h, w = len(rows), len(rows[0])
    edge = spans(rows)
    left, right = min(a for a, _ in edge), max(b for _, b in edge)
    out = [[0] * w for _ in rows]
    solid = lambda x, y: 0 <= x < w and 0 <= y < h and rows[y][x] != 0
    for y, r in enumerate(rows):
        a, b = edge[y]
        for x, v in enumerate(r):
            if not v:
                continue
            outline = not (solid(x - 1, y) and solid(x + 1, y) and solid(x, y - 1) and solid(x, y + 1))
            side = x in (a, b)
            if k == 'cylinder':
                top = 0 if n >= 16 else [5, 5, 7, 9][n & 3]
                in_top = y < top - 1 and ((x - (left + right) / 2) / ((right - left) / 2 + .5)) ** 2 + ((y - (top - 2) / 2) / (top / 2)) ** 2 <= 1.02
                if in_top:
                    c = 9 + int(clamp((y + 1) * 4 / top, 0, 3))
                    if outline: c = 9
                else:
                    c = 1 + round_shade(x, left, right, 8)
                    if v == 1 and not side: c = max(1, c - 3)
                    if side: c = 13
                    if y == h - 1 and n < 16: c = 13
            elif k == 'spikes':
                head = [10, 11, 13, 13][n & 3]
                mid, my = (left + right) / 2, head / 2 - .5
                if y < head:
                    d = math.hypot(x - mid, y - my) / (head / 2)
                    c = (9 + int(clamp(3 - d * 2.2, 0, 3))) if v == 1 else 5 + int(clamp(3.5 - (x - mid + y - my) * .7, 0, 3))
                    if v == 1 and d > .8: c = 12
                else:
                    c = 13 if side else 1 + round_shade(x, a, b, 4)
            elif k == 'disc':
                mid, my = (left + right) / 2, (h - 1) / 2
                d = math.hypot((x - mid) / ((right - left) / 2 + .5), (y - my) / (h / 2))
                c = 13 if outline and y > my else 1 + int(clamp(11 - d * 10, 0, 11))
            elif k == 'pole':
                c = 13 if side else 1 + round_shade(x, a, b, 12)
            elif k == 'flame':
                c = 14 if v == 1 else 1 + int(clamp(11 - 8 * y / h - abs(x - (a + b) / 2) * 6 / (b - a + 1) + 1, 0, 11))
                if side: c = 14 if y % 4 else 1
            elif k == 'hoop':
                c = 1 + int(clamp(10 - 9 * y / h - (x - left) * 3 / w + 1, 0, 11)) if v == 2 else (13 if x > (left + right) / 2 else 12)
            elif k == 'ball':
                mid, my, rad = (left + right) / 2, (h - 1) / 2, h / 2
                dx, dy = (x - mid) / rad, (y - my) / rad
                z = math.sqrt(max(0, 1 - dx * dx - dy * dy))
                light = -.45 * dx - .6 * dy + .66 * z
                c = 1 + int(clamp(light * 12.5 + .5, 0, 12))
                if h > 9 and (dx + .38) ** 2 + (dy + .42) ** 2 < .035: c = 15
                if light < .05 and dy > .5 and h > 9: c = 3          # light from the floor
            elif k == 'shadow':
                c = 1
            else:
                c = 13 if x == right else 15 if x == left else 11 - int((x - left) * 6 / (right - left + 1)) if v == 1 else 3
            out[y][x] = c
    return out


PLAIN4 = [0, 15, 10]


def sprite_tiles():
    """All 16x16 tiles in a row, with the size of each picture in tiles."""
    tiles, table = [], []
    for n in range(PICS):
        a, p = paint(n), plain(n)
        h, w = len(a), len(a[0])
        used = max(max((x for x, v in enumerate(r) if v), default=0) for r in p) + 1
        cols, rows = (used + 15) // 16, (h + 15) // 16
        table.append((len(tiles), cols, rows, GROUPS.index(kind(n))))
        for ty in range(rows):
            for tx in range(cols):
                t = []
                for y in range(16):
                    for x in range(16):
                        yy, xx = ty * 16 + y, tx * 16 + x
                        ok = yy < h and xx < w
                        t.append((a[yy][xx], PLAIN4[p[yy][xx]]) if ok else (0, 0))
                tiles.append(t)
    return tiles, table


# --- the tilemap: font, logo, sides of the frame ------------------------------
# 0 is the background of a letter, 1-8 a letter from its top row to its last,
# 15 is transparent.

def text_at(address):
    """A string of the original: (colour changes, codes) up to its 13."""
    out = []
    while o.byte(address) != 13:
        out.append(o.byte(address))
        address += 1
    return out


def logo_cells():
    """The title's cells: (column, row, code, attribute), from its string."""
    cells, row, col, attr = [], 0, 0, 0
    for c in text_at(0x911F):
        if c >= 0xC0: row = c - 0xC0
        elif c >= 0xA0: col = c - 0xA0
        elif c < 0x20: attr = 0x40 | c
        else:
            cells.append((col, row, c, 0 if attr == 0x48 else attr))
            col += 1
    return cells


def tiles_8():
    """(value, plain) for each pixel of each tile, in the order of the loader."""
    out = []
    for code in range(0x20, 0x80):
        g = o.glyph(code)
        t = []
        for y in range(8):
            for x in range(8):
                on = g[y][x]
                under = y and x and g[y - 1][x - 1]
                t.append(((1 + y) if on else 9 if under else 0, 15 if on else 0))
        out.append(t)
    logo = logo_cells()
    x0, y0 = min(c[0] for c in logo), min(c[1] for c in logo)
    big = {}
    for col, row, code, attr in logo:
        for y, r in enumerate(o.glyph(code)):
            for x, on in enumerate(r):
                big[(col - x0) * 8 + x, (row - y0) * 8 + y] = (on, attr)
    w, h = (max(c[0] for c in logo) - x0 + 1) * 8, (max(c[1] for c in logo) - y0 + 1) * 8
    for col, row, code, attr in logo:
        t = []
        for y in range(8):
            for x in range(8):
                px, py = (col - x0) * 8 + x, (row - y0) * 8 + y
                on, at = big[px, py]
                ink = lambda qx, qy: big.get((qx, qy), (0, 0))[0]
                if at & 0x38 or at == 0:            # letters cut out of a red bar, or the bar
                    v = 1 + int(clamp(py * 8 / h, 0, 7)) if on else 9 + int(clamp(py * 4 / h, 0, 3))
                else:                               # the ends and the lines under it
                    v = 13 if on else 0
                t.append((v, 15 if on else 0))
        out.append(t)
    return out, logo


FRAME_INDEX = {}


def side_tiles(panel, scr):
    """Columns 0 and 31 of the panel beside the play area, as 16-colour tiles."""
    out = []
    for col in (0, 31):
        for row in range(1, 19):
            t = []
            for y in range(8):
                for x in range(8):
                    v = panel[row * 8 + y][col * 8 + x]
                    k = FRAME_INDEX.setdefault(v, len(FRAME_INDEX))
                    t.append((k, 15 if scr[row * 8 + y][col * 8 + x][0] else 0))
            out.append(t)
    assert len(FRAME_INDEX) <= 15, len(FRAME_INDEX)
    return out


TEXT_COLOURS = {  # the ramps of the Spectrum's colours, top row to last
    1: [(2, 3, 7), (0, 1, 7), (0, 0, 5)], 2: [(7, 4, 3), (7, 1, 0), (5, 0, 0)],
    3: [(7, 5, 7), (7, 1, 7), (4, 0, 5)], 4: [(5, 7, 4), (1, 7, 1), (0, 4, 0)],
    5: [(6, 7, 7), (1, 7, 7), (0, 4, 6)], 6: [(7, 7, 5), (7, 7, 0), (7, 4, 0)],
    7: [(7, 7, 7), (6, 6, 7), (4, 4, 6)], 0: [(3, 3, 4), (2, 2, 3), (1, 1, 2)],
}


# --- the panel ---------------------------------------------------------------
# Common colours of Layer 2: 0 black, then ramps of 8.

COMMON = [K]
RAMPS = {}
for name, stops in (
        ('green', [(0, 1, 0), (0, 4, 1), (2, 7, 2), (6, 7, 5)]), ('yellow', [(3, 1, 0), (7, 4, 0), (7, 7, 1), (7, 7, 5)]),
        ('red', [(2, 0, 0), (5, 0, 0), (7, 1, 0), (7, 4, 2)]), ('magenta', [(2, 0, 2), (5, 0, 5), (7, 2, 7), (7, 5, 7)]),
        ('grey', [(1, 1, 1), (3, 3, 4), (5, 5, 6), (7, 7, 7)]), ('cyan', [(0, 1, 2), (0, 4, 5), (1, 7, 7), (6, 7, 7)]),
        ('blue', [(0, 0, 2), (0, 1, 5), (2, 3, 7), (5, 6, 7)])):
    RAMPS[name] = len(COMMON)
    COMMON += ramp(stops, 8)
NAMES = [None, 'blue', 'red', 'magenta', 'green', 'cyan', 'yellow', 'grey']


def paint_panel(scr):
    """The play screen around the play area, 256x192, as Layer 2 indexes."""
    out = [[0] * 256 for _ in range(192)]
    for y in range(192):
        for x in range(256):
            on, at = scr[y][x]
            c = at & 7 if on else at >> 3 & 7
            if not c:
                continue
            base = RAMPS[NAMES[c]]
            if y < 160:                             # the frame, as a round tube
                d = min(x, 255 - x, y, 159 - y)
                if NAMES[c] == 'green':
                    s = [3, 5, 7, 5, 4, 3, 2, 1][min(7, d)]
                    if x > 247 or y > 151: s = max(1, s - 1)
                else:
                    s = 7 - y % 8
            elif NAMES[c] in ('red', 'magenta'):    # the ribbon behind the boxes
                t = (y - 160) / 31
                s = int(clamp(7 - abs(t - .3) * 11, 1, 7))
            elif NAMES[c] == 'grey':
                s = 7 if y > 183 else 6 if not (16 <= x < 32) else int(clamp(7 - abs(x - 21) * .7, 1, 7))
            else:
                s = 6
            out[y][x] = base + s
    return out


# --- the levels: floor, ceiling and wall --------------------------------------

SPECTRUM = [(0.6, 0.6, 1.2), (0, 1, 7), (7, 1, 0), (7, 0.5, 7), (0.5, 6, 1), (0.5, 6.5, 7), (7, 6, 0.5), (7, 7, 7)]
LEVEL_FIRST = 80


def level_palette(n):
    """165 colours from index 80, made from the original's three attributes."""
    a, w, s = (o.byte(0x9DEE + 3 * n + i) for i in range(3))
    ink, paper, wall = SPECTRUM[a & 7], SPECTRUM[a >> 3 & 7], SPECTRUM[w & 7]
    edge_ink, edge_paper = SPECTRUM[s & 7], SPECTRUM[s >> 3 & 7]
    dark = (0.4, 0.4, 1.0)
    out = []
    for top in (0, 1):                              # the floor, then the ceiling
        for c, e in ((ink, edge_ink), (paper, edge_paper)):
            for r in range(33):
                if r == 32:
                    out.append(mix(e, dark, .15 + .15 * top))
                else:
                    t = r / 31                      # the far rows are in the haze of the wall
                    v = mix(mix(c, mix(wall, dark, .6), .55), c, min(1, t * 1.3))
                    out.append(mix(v, dark, (.12 if top else 0) + .25 * (1 - t)))
    for r in range(32):                             # the wall, brightest at a third
        t = abs(r / 31 - .38)
        out.append(mix(mix(wall, (7, 7, 7), .12 * (1 - 2 * t)), dark, clamp(t * 1.05, 0, 1)))
    out += [SPECTRUM[w >> 3 & 7]] * 1               # and its other colour, for the flash
    return out


# --- everything together ------------------------------------------------------

def pack4(values):
    return bytes(values[i] << 4 | values[i + 1] for i in range(0, len(values), 2))


def sheet(name, pictures, palette_of, scale=3):
    """Pairs of the original and the new picture."""
    x = y = tall = 0
    im = Image.new('RGB', (1500, 1100), (70, 60, 110))
    for i, (p, a) in enumerate(pictures):
        h, w = len(a), len(a[0])
        if x + (2 * w + 3) * scale > 1500:
            x, y, tall = 0, y + tall + 8, 0
        for k, rows in enumerate((p, a)):
            for yy in range(h):
                for xx in range(w):
                    v = rows[yy][xx]
                    if not v: continue
                    c = (255, 255, 255) if v == 1 else (0, 0, 0)
                    if k: c = palette_of(i)[v]
                    im.paste(c, (x + (xx + k * (w + 1)) * scale, y + yy * scale, x + (xx + k * (w + 1) + 1) * scale, y + (yy + 1) * scale))
        x += (2 * w + 3) * scale
        tall = max(tall, h * scale)
    im.crop((0, 0, 1500, min(1100, y + tall + 8))).save(os.path.join(ROOT, 'build', 'art', name))


def main():
    os.makedirs(os.path.join(ROOT, 'build', 'art'), exist_ok=True)
    scr = o.screen_pixels(o.unpack_panel()[0])
    panel = paint_panel(scr)
    small, logo = tiles_8()
    logo_first = 0x60
    side_first = len(small)
    small += side_tiles(panel, scr)
    big, table = sprite_tiles()

    parts = []
    parts.append(('TILES', b''.join(pack4([a ^ p for a, p in t]) for t in small)))
    parts.append(('SPRITES', b''.join(pack4([a ^ p for a, p in t]) for t in big)))
    parts.append(('PANEL', bytes(panel[y][x] ^ (255 if scr[y][x][0] else 0) for x in range(256) for y in range(192))))
    tile_pal = []
    for c in range(8):
        tile_pal += [K] + ramp(TEXT_COLOURS[c], 8) + [mix(K, TEXT_COLOURS[c][-1], .35)] + [K] * 6
    tile_pal += [K] + ramp([(7, 5, 2), (7, 1, 0), (4, 0, 0)], 8) + ramp([(7, 7, 7), (5, 6, 7)], 4) + [(6, 1, 1), K, K]     # 8 the logo
    side = [K] * 16
    for v, k in FRAME_INDEX.items(): side[k] = COMMON[v]
    tile_pal += side                                                                                # 9 the frame
    tile_pal += [K] * (256 - len(tile_pal))
    sprite_pal = sum((SPRITES[g] for g in GROUPS), [])
    sprite_pal += [K] * (256 - len(sprite_pal))
    assert len(COMMON) <= LEVEL_FIRST
    for name, pal in (('TILE_COLOURS', tile_pal), ('SPRITE_COLOURS', sprite_pal), ('COMMON_COLOURS', COMMON)):
        parts.append((name, b''.join(colour(c) for c in pal)))
    levels = [level_palette(n) for n in range(8)]
    parts.append(('LEVEL_COLOURS', b''.join(colour(c) for p in levels for c in p)))

    data, defines = b'', []
    for name, d in parts:
        defines.append(f'#define ART_{name} {len(data)}UL')
        data += d
    open(os.path.join(ROOT, 'data', 'art.bin'), 'wb').write(data)
    x0, y0 = min(c[0] for c in logo), min(c[1] for c in logo)
    with open(os.path.join(ROOT, 'src', 'front', 'art.h'), 'w') as f:
        f.write('/* Written by tools/art/paint.py: where the parts of data/art.bin are. */\n#ifndef ART_H\n#define ART_H\n\n')
        f.write('\n'.join(defines) + f'\n#define ART_SIZE {len(data)}UL\n\n')
        f.write(f'#define TILE_COUNT {len(small)}\n#define TILE_LOGO {logo_first}\n#define TILE_SIDES {side_first}\n')
        f.write(f'#define SPRITE_TILES {len(big)}\n#define LEVEL_COLOUR_COUNT {len(levels[0])}\n#define COMMON_COUNT {len(COMMON)}\n\n#endif\n')
    with open(os.path.join(ROOT, 'src', 'play', 'pictures.h'), 'w') as f:
        f.write('/* Written by tools/art/paint.py: for each picture its first tile, its columns\n * and rows of tiles, and its colours. */\n')
        f.write('#include "../bank.h"\n\n')
        f.write(f'static const picture_t pictures_room[{PICS}] = {{\n')
        for i in range(0, PICS, 6):
            f.write('    ' + ' '.join('{%d, %d, %d, 0x%02X},' % (t, c, r, g << 4) for t, c, r, g in table[i:i + 6]) + '\n')
        f.write('};\nBANK_TABLE(picture_t, pictures);\n')
    print(len(small), 'tiles,', len(big), 'sprite tiles,', len(data), 'bytes')

    pals = {g: [rgb(colour(c)) for c in SPRITES[g]] for g in GROUPS}
    sheet('things.png', [(plain(n), paint(n)) for n in range(PICS)], lambda n: pals[kind(n)])
    im = Image.new('RGB', (256, 192))
    com = [rgb(colour(c)) for c in COMMON]
    for y in range(192):
        for x in range(256): im.putpixel((x, y), com[panel[y][x]])
    im.resize((1024, 768), 0).save(os.path.join(ROOT, 'build', 'art', 'panel.png'))
    tp = [rgb(colour(c)) for c in tile_pal]
    im = Image.new('RGB', (256, 80))
    for i in range(96):
        for k in range(64): im.putpixel((i % 32 * 8 + k % 8, i // 32 * 8 + k // 8), tp[[7, 5, 6][i // 32] * 16 + small[i][k][0]])
    for (col, row, _, _), t in zip(logo, small[96:]):
        for k in range(64): im.putpixel(((col - x0) * 8 + 40 + k % 8, 32 + (row - y0) * 8 + k // 8), tp[128 + t[k][0]])
    im.resize((1024, 320), 0).save(os.path.join(ROOT, 'build', 'art', 'text.png'))
    im = Image.new('RGB', (8 * 130, 144))
    for n, p in enumerate(levels):
        c = [rgb(colour(v)) for v in p]
        for y in range(144):
            r = 32 if y < 8 or y >= 136 else y - 8 if 0 else None
            for x in range(126):
                if y < 8 or y >= 136: row, top = 32, y < 8
                elif y < 40: row, top = 39 - y, 1
                elif y < 104: im.putpixel((n * 130 + x, y), c[132 + (y - 40) // 2]); continue
                else: row, top = y - 104, 0
                bits = o.edge_row() if row == 32 else o.floor_row(row)
                v = bits[x % len(bits)]
                im.putpixel((n * 130 + x, y), c[(66 if top else 0) + (0 if v else 33) + row])
    im.save(os.path.join(ROOT, 'build', 'art', 'levels.png'))


if __name__ == '__main__':
    main()
