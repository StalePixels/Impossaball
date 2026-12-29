"""The original's memory and its pictures, from original/IMPOSBAL.TAP.

A plain picture is a list of rows. A pixel is 0 where the background shows, 1 for
a set bit (ink) and 2 for a clear bit under the mask (paper)."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TAPE = os.environ.get('IMPOSSABALL_TAPE', os.path.join(ROOT, 'original', 'IMPOSBAL.TAP'))
data = open(TAPE, 'rb').read()

RUN = 0x5B00                    # first address of the game as it runs
RUN_AT = 9366                   # its place in the file
RUN_LEN = 0x8F00
PANEL_AT = 7062                 # the unpacker and the packed panel, loaded at 0x6400


def place(address):
    """The offset in the file of an address of the running game."""
    assert RUN <= address < RUN + RUN_LEN, hex(address)
    return RUN_AT + address - RUN


def byte(a):
    return data[place(a)]


def word(a):
    return byte(a) | byte(a + 1) << 8


def signed(v):
    return v - 256 if v > 127 else v


def cells(at, count, masked=True):
    """A row of `count` cells: AND byte and pixel byte in turn."""
    row = []
    for c in range(count):
        m, d = byte(at + 2 * c), byte(at + 2 * c + 1)
        row += [1 if d >> k & 1 else 0 if m >> k & 1 else 2 for k in range(7, -1, -1)]
    return row


# --- the things -------------------------------------------------------------

THINGS = word(0xE600)           # 7 bytes each
THING_COUNT = 64


def thing(n, other=0, used=None):
    """Picture n, with its places: (rows, y on the floor, y at the ceiling, half
    width). `other` is the second picture of a flame or a hoop."""
    p = THINGS + 7 * n
    groups, floor_y, ceiling_y, half = (byte(p + i) for i in range(4))
    repeat, shape = word(p + 4), byte(p + 6)
    entry = 0xA200 + 24 * (shape + other)
    src, width = 0xA4A0 + word(entry), byte(entry + 2)
    if used is not None:
        used += [(p, 7), (repeat, groups), (entry, 24), (src, groups * width * 2)]
    rows = []
    for g in range(groups):
        rows += [cells(src + g * width * 2, width) for _ in range(byte(repeat + g))]
    return rows, floor_y, ceiling_y, half


def has_other(n):
    return 0x10 <= byte(THINGS + 7 * n + 6) < 0x1B


# --- the ball ---------------------------------------------------------------

BALLS = 18                      # sizes 5 to 22


def ball(n, used=None):
    rep, groups = 0x85DD + byte(0x8677 + 2 * n), byte(0x8678 + 2 * n)
    src, width = 0xE000 + word(0xE000 + 2 * n), 2 if 2 * n < 0x18 else 4
    if used is not None:
        used += [(rep, groups), (0xE000 + 2 * n, 2), (src, groups * width * 2)]
    rows = []
    for g in range(groups):
        rows += [cells(src + g * width * 2, width) for _ in range(byte(rep + g))]
    return rows


def shadow(n, used=None):
    height = byte(0x86CF + n)
    src, width = 0xE000 + word(0xE024 + 2 * n), 2 if height < 6 else 4
    if used is not None:
        used += [(0xE024 + 2 * n, 2), (src, height * width)]
    return [[byte(src + y * width + c) >> k & 1 for c in range(width) for k in range(7, -1, -1)]
            for y in range(height)]


# --- the two posts of a gate ------------------------------------------------

def post(near):
    """16 or 8 rows, which repeat down the picture."""
    src, rep, n = (0x9C25, 0x9C75, 5) if near else (0x9C7A, 0x9C92, 3)
    rows = []
    for g in range(n):
        rows += [cells(src + 8 * g, 4) for _ in range(byte(rep + g))]
    return rows


# --- floor, font, panel -----------------------------------------------------

def floor_row(n):
    """Row n of the floor, 0 at the wall and 31 at the front; one period."""
    bits = [byte(0x6C00 + 40 * n + c) >> k & 1 for c in range(40) for k in range(7, -1, -1)]
    return bits[72:72 + 32 + n]


def edge_row():
    return [byte(0x81C5 + c) >> k & 1 for c in range(8) for k in range(7, -1, -1)]


def glyph(code):
    return [[byte(0x5E00 + 8 * (code - 0x20) + y) >> k & 1 for k in range(7, -1, -1)] for y in range(8)]


def unpack_panel():
    """The packed screen: 6912 bytes. Two levels of flag bits say which bytes
    are new; the others repeat the byte before."""
    m, base = data, PANEL_AT
    w = lambda o: m[base + o] | m[base + o + 1] << 8
    new, flags, top = base + w(3), base + w(5), base + w(7)
    out = bytearray()
    for _ in range(0x6C):
        for i in range(8):
            f = 0
            if m[top] >> i & 1:
                f = m[flags]
                flags += 1
            for j in range(8):
                if not out or not f >> j & 1:
                    out.append(m[new])
                    new += 1
                else:
                    out.append(out[-1])
        top += 1
    return bytes(out), (base + w(3), new), (base + w(5), flags), (base + w(7), top)


def screen_pixels(scr):
    """Rows of (set, attribute) of a 6912 byte screen."""
    return [[(scr[(y & 192) << 5 | (y & 7) << 8 | (y & 56) << 2 | x >> 3] >> (7 - (x & 7)) & 1,
              scr[6144 + (y >> 3) * 32 + (x >> 3)]) for x in range(256)] for y in range(192)]
