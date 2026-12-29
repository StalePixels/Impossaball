/* Text, on the tilemap. It lies over everything else. */
#include <stdint.h>
#include <arch/zxn.h>

#include "rules/rules.h"
#include "hw.h"
#include "front.h"
#include "art.h"

#define O_LOGO    0x911F
#define O_DIGITS  0x8C66        /* four characters for each big digit */

#define SIDE_COLOURS 0x90
#define LOGO_COLOURS 0x80

static uint16_t orig_at;
static uint8_t *cell;
static uint8_t attribute;

void orig_open_at(uint16_t address)
{
    orig_at = address - 0x5B00;
}

uint8_t orig_next(void)
{
    uint8_t v;

    window(PAGE_ORIG + (uint8_t)(orig_at >> 13));
    v = WINDOW[orig_at & 0x1FFF];
    ++orig_at;
    window(PAGE_TILEMAP);
    return v;
}

uint8_t orig_byte(uint16_t address)
{
    orig_open_at(address);
    return orig_next();
}

void text_at(uint8_t row, uint8_t col)
{
    window(PAGE_TILEMAP);
    cell = CELL(row, col);
}

void text_colour(uint8_t colour)
{
    attribute = colour << 4;
}

static void tile(uint8_t n)
{
    *cell++ = n;
    *cell++ = attribute;
}

void text_char(uint8_t code)
{
    window(PAGE_TILEMAP);
    tile(code - 0x20);
}

/* A code of 0xC0 on is a row, of 0xA0 on a column, and below 0x20 a colour. The
 * column and the row come in any order, so both stay. */
void text_orig_next(void)
{
    static uint8_t row, col;
    uint8_t c;

    while ((c = orig_next()) != 13) {
        if (c >= 0xC0)
            row = c - 0xC0;
        else if (c >= 0xA0) {
            col = c - 0xA0;
            text_at(row, col);
        } else if (c < 0x20)
            text_colour(c & 7);
        else
            tile(c - 0x20);
    }
}

void text_orig(uint16_t address)
{
    orig_open_at(address);
    text_orig_next();
}

/* BCD digits from the top byte down, with blanks for the zeros in front. */
void text_number(const uint8_t *top, uint8_t digits)
{
    uint8_t v, started = 0;

    window(PAGE_TILEMAP);
    while (digits) {
        --digits;
        v = digits & 1 ? *top >> 4 : *top-- & 15;
        if (v || !digits)
            started = 1;
        tile(started ? v + '0' - 0x20 : 0);
    }
}

void text_cover(void)
{
    uint8_t row, n;

    attribute = 0;
    for (row = 1; row != 19; ++row) {
        text_at(row, 1);
        for (n = 30; n; --n)
            tile(0);
    }
}

/* The logo's string has its cells in order. Its tiles have the same order. */
void text_logo(void)
{
    uint8_t c, n = TILE_LOGO;
    static uint8_t row, col;

    attribute = LOGO_COLOURS;
    orig_open_at(O_LOGO);
    while ((c = orig_next()) != 13) {
        if (c >= 0xC0)
            row = c - 0xC0;
        else if (c >= 0xA0) {
            col = c - 0xA0;
            text_at(row, col);
        } else if (c >= 0x20)
            tile(n++);
    }
}

/* --- the panel -------------------------------------------------------------- */

static void big_digit(uint8_t *at, uint8_t v, uint8_t top, uint8_t bottom)
{
    uint8_t n, c;

    orig_open_at(O_DIGITS + 4 * v);
    for (n = 0; n != 4; ++n) {
        c = orig_next();
        cell = at + (n & 1 ? 2 : 0) + (n & 2 ? 80 : 0);
        attribute = (n & 2 ? bottom : top) << 4;
        tile(c < 0x40 ? c + 0x40 : 0);
    }
}

static void big_number(uint8_t col, const uint8_t *top, uint8_t digits, uint8_t colour, uint8_t below)
{
    uint8_t v, started = 0;
    uint8_t *at = CELL(21, col);

    while (digits) {
        --digits;
        v = digits & 1 ? *top >> 4 : *top-- & 15;
        if (v || !digits)
            started = 1;
        big_digit(at, started ? v : 10, colour, below);
        at += 4;
    }
}

void panel_show(void)
{
    static uint8_t time[2];

    window(PAGE_TILEMAP);
    time[0] = (uint8_t)clock;
    time[1] = clock >> 8;
    big_number(4, &cylinders, 2, 6, 4);
    big_number(10, score + 2, 6, 7, 5);
    big_number(24, time + 1, 3, 6, 4);
    panel_changed = 0;
}

void *front_panel(void)
{
    panel_show();
    return 0;
}
