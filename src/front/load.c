/* Everything that comes from the card, once: the original's memory, then the
 * masks and colours at the end of the NEX. It makes the finished pictures. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "file/file.h"
#include "layer2/layer2.h"
#include "palette/palette.h"
#include "sprite/sprite.h"
#include "spooge.h"
#include "rules/orig.h"
#include "rules/scene.h"
#include "bank.h"
#include "hw.h"
#include "front.h"
#include "art.h"

/* While files are read, MMU2 keeps the page of NextZXOS. So the window here is
 * MMU3, and page 11 comes back at the end. */
#define LOAD_WINDOW ((uint8_t *)0x6000)
#define load_window(page) ZXN_WRITE_MMU3(page)

#define O_THINGS   0xE66A
#define O_SHAPES   0xA200
#define O_ROWS     0xA4A0
#define O_FONT     0x5E00
#define O_FLOOR    0x6C00
#define O_EDGE     0x81C5

extern uint8_t load_buffer[256];            /* main memory: files are read here */

static uint8_t picture_room[64][32];        /* one original picture: 0, 10, 15 */
static uint8_t (*const picture)[32] = picture_room;     /* bank.h says why */
static uint8_t tall;
static uint8_t orig_page = 0xFF;

static uint8_t byte_at(uint16_t a)
{
    uint8_t page;

    a -= 0x5B00;
    page = PAGE_ORIG + (uint8_t)(a >> 13);
    if (page != orig_page) {
        orig_page = page;
        load_window(page);
    }
    return LOAD_WINDOW[a & 0x1FFF];
}

static uint16_t word_at(uint16_t a)
{
    uint8_t low = byte_at(a);

    return (uint16_t)byte_at(a + 1) << 8 | low;
}

static void other_window(uint8_t page)
{
    orig_page = 0xFF;
    load_window(page);
}

/* --- the original's pictures, in one plain form ---------------------------- */

static void row_masked(uint16_t at, uint8_t cells)
{
    uint8_t keep, set, bit, *p = picture[tall];

    memset(p, 0, 32);
    while (cells--) {
        keep = byte_at(at++);
        set = byte_at(at++);
        for (bit = 0x80; bit; bit >>= 1)
            *p++ = set & bit ? 15 : keep & bit ? 0 : 10;
    }
    ++tall;
}

static void rows_masked(uint16_t at, uint16_t repeats, uint8_t count, uint8_t cells)
{
    uint8_t n;

    for (; count; --count) {
        for (n = byte_at(repeats++); n; --n)
            row_masked(at, cells);
        at += 2 * cells;
    }
}

static void take_thing(uint8_t n, uint8_t other)
{
    uint16_t p = O_THINGS + 7 * n, shape;

    shape = O_SHAPES + 24 * (uint16_t)(uint8_t)(byte_at(p + 6) + other);
    rows_masked(O_ROWS + word_at(shape), word_at(p + 4), byte_at(p), byte_at(shape + 2));
}

static void take_ball(uint8_t n)
{
    uint16_t p = 0x8677 + 2 * n;

    rows_masked(0xE000 + word_at(0xE000 + 2 * n), 0x85DD + byte_at(p), byte_at(p + 1), n < 12 ? 2 : 4);
}

static void take_shadow(uint8_t n)
{
    uint8_t rows = byte_at(0x86CF + n), cells = rows < 6 ? 2 : 4, c, set, bit, *p;
    uint16_t at = 0xE000 + word_at(0xE024 + 2 * n);

    for (; rows; --rows, ++tall) {
        p = picture[tall];
        memset(p, 0, 32);
        for (c = cells; c; --c) {
            set = byte_at(at++);
            for (bit = 0x80; bit; bit >>= 1)
                *p++ = set & bit ? 15 : 0;
        }
    }
}

static void take(uint8_t pic)
{
    memset(picture, 0, 64 * 32);
    tall = 0;
    if (pic < PIC_OTHER)
        take_thing(pic, 0);
    else if (pic < PIC_BALL)
        take_thing(pic - (PIC_OTHER - 48), 1);
    else if (pic < PIC_SHADOW)
        take_ball(pic - PIC_BALL);
    else if (pic < PIC_FAR)
        take_shadow(pic - PIC_SHADOW);
    else if (pic == PIC_NEAR)
        rows_masked(0x9C25, 0x9C75, 5, 4);
    else {                                  /* 8 rows, twice */
        rows_masked(0x9C7A, 0x9C92, 3, 4);
        rows_masked(0x9C7A, 0x9C92, 3, 4);
    }
}

/* --- masks ------------------------------------------------------------------ */

static uint8_t art_read(uint16_t n)
{
    return sp_nex_data_read(load_buffer, n) == n;
}

#if TILE_COUNT > TILE_CLEAR
#error the tiles do not fit in their page
#endif

static uint8_t load_tiles(void)
{
    uint8_t n, i, x, y, set, bit, v, *q;
    static uint16_t logo;
    uint16_t at;

    logo = 0x911F;
    for (n = 0; n != TILE_COUNT; ++n) {
        if (!art_read(32))
            return 0;
        if (n < TILE_LOGO)
            at = O_FONT + 8 * n;
        else if (n < TILE_SIDES) {
            do
                v = byte_at(logo++);
            while (v < 0x20 || v >= 0xA0);
            at = O_FONT + 8 * (v - 0x20);
        } else
            at = 0;
        q = load_buffer;
        for (y = 0; y != 8; ++y) {
            if (at)
                set = byte_at(at++);
            else {                          /* the sides of the panel */
                x = n - TILE_SIDES;
                i = (x % 18 + 1) * 8 + y;
                other_window(PAGE_LAYER2 + (x < 18 ? 1 : 8));
                /* There the panel is still black and white: columns 32 and 280. */
                set = 0;
                x = x < 18 ? 0 : 24;
                for (bit = 0x80; bit; bit >>= 1, ++x)
                    if (LOAD_WINDOW[(uint16_t)x << 8 | (uint8_t)(i + 32)])
                        set |= bit;
            }
            for (bit = 0x80; bit; bit >>= 2) {
                v = (set & bit ? 0xF0 : 0) | (set & (bit >> 1) ? 0x0F : 0);
                *q++ ^= v;
            }
        }
        other_window(PAGE_TILEMAP);
        memcpy(LOAD_WINDOW + (TILES_AT - TILEMAP_AT) + 32 * n, load_buffer, 32);
    }
    memset(LOAD_WINDOW + (TILES_AT - TILEMAP_AT) + 32 * TILE_CLEAR, 0xFF, 32);
    return 1;
}

static uint8_t load_sprites(void)
{
    static uint16_t tile;
    uint8_t pic, cols, rows, cx, cy, x, y, *q, *p, used;

    tile = 0;
    for (pic = 0; pic != PICS; ++pic) {
        take(pic);
        used = 0;                           /* the last column with something */
        for (y = 0; y != tall; ++y)
            for (x = 31; x > used; --x)
                if (picture[y][x])
                    used = x;
        cols = used >= 16 ? 2 : 1;
        rows = (tall + 15) >> 4;
        for (cy = 0; cy != rows; ++cy)
            for (cx = 0; cx != cols; ++cx, ++tile) {
                if (!art_read(128))
                    return 0;
                q = load_buffer;
                for (y = 0; y != 16; ++y) {
                    p = picture[(cy << 4) + y] + (cx << 4);
                    for (x = 8; x; --x, p += 2)
                        *q++ ^= p[0] << 4 | p[1];
                }
                other_window(PAGE_TILES + (uint8_t)(tile >> 6));
                memcpy(LOAD_WINDOW + (((uint16_t)tile & 63) << 7), load_buffer, 128);
            }
    }
    return tile == SPRITE_TILES;
}

/* The packed screen at the start of the original: two levels of flag bits say
 * which bytes are new. The others are the byte before again. It goes to
 * Layer 2 as 0 and 255. */
static void unpack_panel(void)
{
    static uint16_t fresh, flags, top, n;
    static uint8_t f, t, i, j, v;
    uint8_t x, y, bit, *p;

    for (i = 0; i != 10; ++i) {
        other_window(PAGE_LAYER2 + i);
        memset(LOAD_WINDOW, 0, 0x2000);
    }
    fresh = 0x009D;
    flags = 0x045E;
    top = 0x07B7;
    v = 0;
    for (n = 0; n != 6144; ) {
        other_window(PAGE_PANEL);
        t = LOAD_WINDOW[top++];
        for (i = 0; i != 8; ++i) {
            f = 0;
            other_window(PAGE_PANEL);
            if (t & 1)
                f = LOAD_WINDOW[flags++];
            t >>= 1;
            for (j = 0; j != 8; ++j, ++n) {
                other_window(PAGE_PANEL);
                if (!n || !(f & 1))
                    v = LOAD_WINDOW[fresh++];
                f >>= 1;
                x = (uint8_t)n & 31;
                y = (uint8_t)(n >> 5);
                y = (y & 0xC0) | (y & 7) << 3 | (y >> 3 & 7);
                other_window(PAGE_LAYER2 + 1 + (x >> 2));
                p = LOAD_WINDOW + ((uint16_t)(x & 3) << 11) + y + 32;
                for (bit = 0x80; bit; bit >>= 1, p += 256)
                    *p = v & bit ? 255 : 0;
            }
        }
    }
}

static uint8_t load_panel(void)
{
    uint8_t page, col, y, *p;

    for (page = 1; page != 9; ++page)
        for (col = 0; col != 32; ++col) {
            if (!art_read(192))
                return 0;
            other_window(PAGE_LAYER2 + page);
            p = LOAD_WINDOW + ((uint16_t)col << 8) + 32;
            for (y = 0; y != 192; ++y)
                *p++ ^= load_buffer[y];
        }
    return 1;
}

/* The floor, the ceiling, the edges and the wall: 304 pixels wide, from column
 * 40 round to column 23. The copper moves each line by up to 63 pixels. */
static uint8_t bits_left(uint16_t row, uint8_t n)
{
    return byte_at(row + (n >> 3)) & (0x80 >> (n & 7));
}

BANK_ARRAY(uint16_t, at, 33);
BANK_ARRAY(uint8_t, period, 33);
BANK_ARRAY(uint8_t, place, 33);
BANK_ARRAY(uint8_t, column, 144);

static void draw_floor(void)
{
    static uint8_t row, shade;
    static uint16_t x, col;
    uint8_t y, v;

    for (row = 0; row != 32; ++row) {
        at[row] = O_FLOOR + 40 * row + 9;
        period[row] = 32 + row;
        place[row] = 0;
    }
    at[32] = O_EDGE;
    period[32] = 64;
    place[32] = 0;
    for (x = 0; x != 304; ++x) {
        for (row = 0; row != 33; ++row) {
            v = bits_left(at[row], place[row]) ? row : 33 + row;
            if (++place[row] == period[row])
                place[row] = 0;
            if (row == 32)
                for (y = 0; y != 8; ++y) {
                    column[y] = COLOUR_CEILING + v;
                    column[136 + y] = COLOUR_FLOOR + v;
                }
            else {
                column[39 - row] = COLOUR_CEILING + v;
                column[104 + row] = COLOUR_FLOOR + v;
            }
        }
        /* The wall has a seam at each period of its scroll, light then dark. */
        y = (uint8_t)x & 31;
        shade = y == 0 ? 6 : y == 1 ? 3 : 0;
        for (y = 0; y != 64; ++y) {
            v = y >> 1;
            v = shade == 6 ? (v + 6 < 32 ? v + 6 : 31) : shade ? (v > 3 ? v - 3 : 0) : v;
            column[40 + y] = COLOUR_WALL + v;
        }
        col = x + 40;
        if (col >= 320)
            col -= 320;
        other_window(PAGE_LAYER2 + (uint8_t)(col >> 5));
        memcpy(LOAD_WINDOW + ((col & 31) << 8) + 40, column, 144);
    }
}

/* --- colours, and the parts for the rules ----------------------------------- */

static uint8_t load_colours(void)
{
    static uint16_t left, to;
    uint16_t n;

    if (!art_read(256)) return 0;
    sp_pal_9bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, load_buffer, 128);
    if (!art_read(256)) return 0;
    sp_pal_9bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 128, load_buffer, 128);
    if (!art_read(256)) return 0;
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, 0, load_buffer, 128);
    if (!art_read(256)) return 0;
    sp_pal_9bit_load(RPC_SELECT_SPRITES_PALETTE_0, 128, load_buffer, 128);
    /* The common colours wait after those of the levels: the loading screen is
     * still there. */
    if (!art_read(COMMON_COUNT * 2)) return 0;
    other_window(PAGE_COLOURS);
    memcpy(LOAD_WINDOW + 8 * 2 * LEVEL_COLOUR_COUNT, load_buffer, COMMON_COUNT * 2);
    left = 8 * 2 * LEVEL_COLOUR_COUNT;
    for (to = 0; left; to += n, left -= n) {
        n = left < 256 ? left : 256;
        if (!art_read(n)) return 0;
        memcpy(LOAD_WINDOW + to, load_buffer, n);
    }
    return 1;
}

static void part(uint8_t *to, uint16_t from, uint16_t n)
{
    static uint8_t v;

    while (n--) {
        v = byte_at(from++);
        load_window(PAGE_TABLES);
        *to++ = v;
        load_window(orig_page);
    }
}

void *front_load(void)
{
    if (load_group(GROUP_GAME) != SPO_OK || load_group(GROUP_PANEL) != SPO_OK)
        return (void *)SPO_READ;
    unpack_panel();
    if (sp_nex_data_seek(0 - ART_SIZE) || !load_tiles() || !load_sprites() || !load_panel() || !load_colours())
        return (void *)SPO_PROGRAM;
    draw_floor();
    part(ORIG_LEVEL(0x6100), 0x6100, 0x900);
    part(ORIG_TABLE(0x8A00), 0x8A00, 0x20);
    part(ORIG_TABLE(0x89D0), 0x89D0, 0x30);
    part(ORIG_TABLE(0x93B0), 0x93B0, 0x750);
    part(ORIG_BALL(0x8677), 0x8677, 0x2C1);
    part(ORIG_NOTE(0x9E26), 0x9E26, 0x186);
    part(ORIG_TUNE(0x5B00), 0x5B00, 0xC5);
    part(ORIG_FLAME(0x9BFB), 0x9BFB, 8);
    part(ORIG_THING(0xE602), 0xE602, 0x3F4);
    load_window(PAGE_TABLES);
    orig_page = 0xFF;
    return (void *)SPO_OK;
}
