/* The picture: the shapes of the scene become hardware sprites, and the floor's
 * place becomes the scroll of each line. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "palette/palette.h"
#include "rules/scene.h"
#include "rules/rules.h"
#include "front/art.h"
#include "bank.h"
#include "hw.h"
#include "play.h"
#include "pictures.h"

#define SLOTS 128                   /* patterns, and sprites, in the hardware */
#define SENDS 48                    /* new patterns in one picture */
#define NOWHERE 0xFF

typedef struct {
    uint8_t x, y, look, pattern, more;
} sprite_t;

BANK_ARRAY(sprite_t, sprites, SLOTS);
static uint8_t sprite_count, sprites_sent;
uint8_t sprites_lost;               /* had no sprite or no pattern: for a test */

/* Pattern memory is a cache of the tiles. */
BANK_ARRAY(uint8_t, slot_of, SPRITE_TILES);
BANK_ARRAY(uint16_t, tile_in, SLOTS);
BANK_ARRAY(uint8_t, slot_used, SLOTS);    /* the picture that used it last */
static uint8_t slot_next, picture_number;

BANK_ARRAY(uint8_t, send_slot, SENDS);
BANK_ARRAY(uint16_t, send_tile, SENDS);
static uint8_t send_count;

BANK_ARRAY(uint8_t, row_scroll, 33);
static uint8_t palette_shown;       /* which Layer 2 palette, for NextReg 0x43 */

void view_init(void)
{
    uint8_t n;

    memset(slot_of, NOWHERE, SPRITE_TILES);
    for (n = 0; n != SLOTS; ++n)
        tile_in[n] = 0xFFFF;
}

/* A slot for a tile that has none: one that this picture does not use. */
static uint8_t slot_for(uint16_t tile)
{
    uint8_t slot = slot_next, tries;

    if (send_count == SENDS)
        return NOWHERE;
    for (tries = SLOTS; slot_used[slot] == picture_number; --tries) {
        if (!tries)
            return NOWHERE;
        slot = (slot + 1) & (SLOTS - 1);
    }
    slot_next = (slot + 1) & (SLOTS - 1);
    if (tile_in[slot] != 0xFFFF)
        slot_of[tile_in[slot]] = NOWHERE;
    tile_in[slot] = tile;
    slot_of[tile] = slot;
    send_slot[send_count] = slot;
    send_tile[send_count] = tile;
    ++send_count;
    return slot;
}

/* The nearest shape takes the lowest sprite numbers, which are on top. */
void view_make(void)
{
    const picture_t *p;
    shape_t *s = shapes + shape_count;
    uint8_t *out = (uint8_t *)sprites;
    uint8_t n, cols, rows, slot, y, count = 0, repeat, i, colours;
    uint16_t tile, scroll;
    int16_t left, x;

    if (++picture_number == 0) {
        memset(slot_used, 0, SLOTS);
        picture_number = 1;
    }
    send_count = 0;
    sprites_lost = 0;
    for (n = shape_count; n; --n) {
        --s;
        p = pictures + s->pic;
        colours = p->colours;
        left = s->x + PLAY_X;
        y = s->y + PLAY_Y;
        repeat = s->pic == PIC_NEAR ? 8 : s->pic == PIC_FAR ? 4 : 1;
        for (; repeat; --repeat) {
            tile = p->tile;
            for (rows = p->rows; rows; --rows) {
                x = left;
                for (cols = p->cols; cols; --cols, ++tile, x += 16) {
                    if (x <= 24 || x >= 280)
                        continue;
                    slot = slot_of[tile];
                    if (slot == NOWHERE)
                        slot = slot_for(tile);
                    if (count == SLOTS || slot == NOWHERE) {
                        ++sprites_lost;
                        continue;
                    }
                    slot_used[slot] = picture_number;
                    *out++ = (uint8_t)x;
                    *out++ = y;
                    *out++ = colours | (uint8_t)((uint16_t)x >> 8);
                    *out++ = 0xC0 | slot >> 1;
                    *out++ = slot & 1 ? 0xC0 : 0x80;
                    ++count;
                }
                y += 16;
            }
        }
    }
    sprite_count = count;
    for (; count < sprites_sent; ++count, out += 5)
        out[3] = 0x40;                      /* hidden, and still five bytes long */

    /* Row n has a period of 32 + n pixels, and floor_phase counts it in 256. The
     * original cuts a move to the right, so this one to the left is rounded up. */
    scroll = ((uint16_t)floor_phase << 5) + 255;
    for (i = 0; i != 33; ++i) {
        row_scroll[i] = scroll >> 8;
        scroll += floor_phase;
    }
}

/* Writes one byte of the copper's list. */
static void copper_byte(uint16_t at, uint8_t v) __z88dk_callee __naked
{
    (void)at; (void)v;
    __asm
    pop bc
    pop hl
    dec sp
    pop af
    push bc
    ld b, a
    ld a, l
    nextreg 0x61, a
    ld a, h
    or 0xC0
    nextreg 0x62, a
    ld a, b
    nextreg 0x60, a
    ret
    __endasm;
}

/* Sends `n` runs of 128 bytes to the port of the patterns. */
static void send_pattern(uint8_t *from) __z88dk_fastcall __naked
{
    (void)from;
    __asm
    ld bc, 0x805B
    otir
    ret
    __endasm;
}

static void send_attributes(uint8_t *from, uint16_t n) __z88dk_callee __naked
{
    (void)from; (void)n;
    __asm
    pop bc
    pop hl
    pop de
    push bc
    ld a, d
    ld b, e
    ld c, 0x57
    inc b
    dec b
    jr z, whole
part_of:
    otir
whole:
    or a
    ret z
    dec a
    jr part_of
    __endasm;
}

void view_send(void)
{
    uint8_t n, slot, most;
    uint16_t at;

    ZXN_WRITE_REG(REG_PALETTE_CONTROL, palette_shown);
    for (n = 0; n != send_count; ++n) {
        slot = send_slot[n];
        at = send_tile[n];
        window(PAGE_TILES + (uint8_t)(at >> 6));
        z80_outp(0x303B, slot >> 1 | (slot & 1 ? 0x80 : 0));
        send_pattern(WINDOW + ((at & 63) << 7));
    }
    send_count = 0;
    most = sprite_count > sprites_sent ? sprite_count : sprites_sent;
    if (most) {
        z80_outp(0x303B, 0);
        send_attributes((uint8_t *)sprites, 5 * (uint16_t)most);
    }
    sprites_sent = sprite_count;

    copper_byte(COPPER_SCROLL(8), row_scroll[32]);
    at = COPPER_SCROLL(47);
    for (n = 0; n != 32; ++n, at -= 6)
        copper_byte(at, row_scroll[n]);
    copper_byte(COPPER_SCROLL(48), row_scroll[0]);
    at = COPPER_SCROLL(112);
    for (n = 0; n != 32; ++n, at += 6)
        copper_byte(at, row_scroll[n]);
    copper_byte(at, row_scroll[32]);
}

void view_hide(void)
{
    uint8_t n;

    shape_count = 0;
    view_make();
    for (n = 0; n != 33; ++n)
        row_scroll[n] = 0;
    frame_wait();
    view_send();
}

/* The first palette has the level's colours, the second has them for the flash:
 * ink and paper change places. */
void view_level(void)
{
    uint8_t *c = WINDOW + 2 * LEVEL_COLOUR_COUNT * (uint16_t)level;
    uint8_t *common = WINDOW + 2 * 8 * LEVEL_COLOUR_COUNT;
    uint8_t n;

    window(PAGE_COLOURS);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, common, COMMON_COUNT);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, COLOUR_LEVEL, c, LEVEL_COLOUR_COUNT);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, 0, common, COMMON_COUNT);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, COLOUR_FLOOR, c + 66, 33);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, COLOUR_FLOOR_PAPER, c, 33);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, COLOUR_CEILING, c + 198, 33);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, COLOUR_CEILING_PAPER, c + 132, 33);
    for (n = 0; n != 32; ++n)
        sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_1, COLOUR_WALL + n, c + 2 * (LEVEL_COLOUR_COUNT - 1), 1);
    view_flash(0);
}

void view_flash(uint8_t on)
{
    palette_shown = on ? 0x04 : 0x00;
}
