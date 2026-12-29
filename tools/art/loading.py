#!/usr/bin/env python3
"""Paints the loading screen over the original's pixels: art/loading/screen.png.
Then:  tools/masks.py palette loading art/loading/screen.png
       tools/masks.py make loading"""
import math
import os

from PIL import Image

from paint import K, ROOT, clamp, colour, mix, o, ramp, rgb

RAMPS = {
    'blue': [(0, 0, 2), (0, 1, 5), (1, 2, 7), (3, 5, 7)], 'white': [(2, 2, 5), (4, 5, 7), (6, 7, 7), (7, 7, 7)],
    'red': [(2, 0, 1), (5, 0, 0), (7, 1, 0), (7, 4, 2)], 'gold': [(3, 1, 0), (7, 4, 0), (7, 7, 0), (7, 7, 5)],
    'back': [(0, 0, 1), (0, 0, 3), (1, 1, 5)], 'cyan': [(0, 2, 4), (0, 5, 7), (2, 7, 7), (6, 7, 7)],
    'green': [(0, 3, 0), (1, 7, 1), (5, 7, 4)], 'ball': [(1, 1, 3), (3, 3, 5), (6, 6, 7), (7, 7, 7)],
    'silver': [(2, 2, 3), (5, 5, 6), (7, 7, 7)],
}
N = 20
BALL = (95.5, 111.5, 24)


def main():
    scr = o.screen_pixels(o.data[125:125 + 6912])
    pal, first = [K], {}
    for name, stops in RAMPS.items():
        first[name] = len(pal)
        pal += ramp(stops, N)
    pal += [K] * (256 - len(pal))

    def shade(name, t):
        return first[name] + int(clamp(t * N, 0, N - 1))

    im = Image.new('P', (256, 192))
    im.putpalette([v for c in pal for v in rgb(colour(c))])
    for y in range(192):
        for x in range(256):
            on, at = scr[y][x]
            c = at & 7 if on else at >> 3 & 7
            row = (y & 7) / 7
            if x < 144 and y >= 8:
                inside = 8 <= x < 136 and 16 <= y < 184
                far = abs(y - (92 + (x - 8) * .55)) / 85        # from the red wall
                dx, dy = (x - BALL[0]) / BALL[2], (y - BALL[1]) / BALL[2]
                r = dx * dx + dy * dy
                if c == 6:
                    v = shade('gold', 1 - (x / 144 + y / 192) / 2)
                elif not inside:
                    v = shade('gold', .1) if c else 0
                elif r < 1 and c in (7, 2):
                    light = -.45 * dx - .6 * dy + .66 * math.sqrt(1 - r)
                    v = shade('ball' if c == 7 else 'red', light * .95 + (.05 if c == 7 else .15))
                elif c == 2:
                    v = shade('red', .85 - abs(y - (92 + (x - 8) * .55)) / 30)
                elif c == 7:
                    v = shade('white', .12 + far * 1.15)
                else:
                    v = shade('blue', .08 + far * .85)
            elif y < 9 * 8 and 32 <= y < 48 and c in (5, 7, 0):
                v = shade('silver', 1 - (y - 32) / 22) if c == 7 else 0
            elif c == 1:
                v = shade('back', 1 - abs(y - 88) / 100)
            elif c == 5:
                v = shade('cyan', 1 - row * .8)
            elif c in (4, 6):
                v = shade('green' if c == 4 else 'gold', 1 - row * .75)
            elif c == 2:
                v = shade('red', .95 - (y - 80) / 22)
            elif c == 7:
                v = shade('silver', 1 - ((y - 80) / 30 if y < 96 else (y - 136) / 34))
            else:
                v = 0
            im.putpixel((x, y), v)
    os.makedirs(os.path.join(ROOT, 'art', 'loading'), exist_ok=True)
    im.save(os.path.join(ROOT, 'art', 'loading', 'screen.png'))
    im.convert('RGB').resize((1024, 768), 0).save(os.path.join(ROOT, 'build', 'art', 'loading.png'))


if __name__ == '__main__':
    main()
