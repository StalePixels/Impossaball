/* The frame interrupt, the copper list, the samples of the play and the keys. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "hw.h"

/* The interrupt comes when the last line of the play area is out. The copper
 * list for the top of the next frame is then free to change. */
#define INTERRUPT_LINE 152

volatile uint8_t frames;
uint16_t frame_lines;
uint8_t is_60hz;

uint16_t clip_wanted;               /* a clip to start, in PAGE_SAMPLES, or 0 */
static uint8_t clip_on;             /* the last frame had one */
static uint8_t vectors[63];                 /* 32 bytes of it, on a multiple of 32 */

/* Each line of the picture has three instructions in the copper: a wait, a
 * scroll or nothing, and for the first CLIP_LINES lines a write to the DAC. A
 * clip is one frame of it. The interrupt writes its samples, and a frame later
 * the rest again.
 *
 * ++frames;
 * for (n = 0; n != CLIP_LINES; ++n)
 *     copper_byte[n * 6 + 5] = clip_wanted ? clip_wanted[n] : DAC_REST;
 * It does nothing when there is no clip now and there was none before.        */
static void on_frame(void) __naked
{
    __asm
    ld hl, _frames
    inc (hl)
    ld de, (_clip_wanted)
    ld a, d
    or e
    jr nz, clip_new
    ld a, (_clip_on)
    or a
    ret z
    xor a
    ld (_clip_on), a
    ld hl, 0xC005
    ld b, CLIP_LINES
clip_rest:
    ld a, l
    nextreg 0x61, a
    ld a, h
    nextreg 0x62, a
    nextreg 0x60, DAC_REST
    ld a, 6
    add hl, a
    djnz clip_rest
    ret
clip_new:
    ld hl, 0
    ld (_clip_wanted), hl
    ld a, 1
    ld (_clip_on), a
    ld bc, 0x243B
    ld a, 0x52
    out (c), a
    inc b
    in a, (c)
    push af
    nextreg 0x52, PAGE_SAMPLES
    ld hl, 0xC005
    ld b, CLIP_LINES
clip_line:
    ld a, l
    nextreg 0x61, a
    ld a, h
    nextreg 0x62, a
    ld a, (de)
    inc de
    nextreg 0x60, a
    ld a, 6
    add hl, a
    djnz clip_line
    pop af
    nextreg 0x52, a
    ret
    __endasm;
}

static uint16_t line_now(void)
{
    uint8_t high, low;

    do {                                    /* the two halves of one line */
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1;
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != (ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1));
    return (uint16_t)high << 8 | low;
}

void hw_start(void)
{
    static uint16_t words[3];
    uint16_t n, last = 0;
    uint8_t *table = (uint8_t *)(((uint16_t)vectors + 31) & 0xFFE0);

    is_60hz = (ZXN_READ_REG(REG_PERIPHERAL_1) & 0x04) != 0;
    do                                      /* the last line of a frame */
        n = line_now();
    while (n >= 100);
    do {
        n = line_now();
        if (n > last && n < 330)
            last = n;
    } while (last < 250 || n > 100);
    frame_lines = last + 1;

    sp_copper_mode(SP_COPPER_STOP);
    for (n = 0; n != frame_lines; ++n) {
        words[0] = n ? SP_COPPER_WAIT(n - 1, 40) : SP_COPPER_WAIT(0, 0);
        words[1] = SP_COPPER_NOOP;
        /* Changing the scroll: the edges, each row, and once for the wall. */
        if ((n >= 8 && n <= 48) || (n >= 112 && n <= 152))
            words[1] = SP_COPPER_MOVE(0x16, 0);
        words[2] = n < CLIP_LINES ? SP_COPPER_MOVE(0x2D, DAC_REST) : SP_COPPER_NOOP;
        sp_copper_load(n * 3, words, 3);
    }
    words[0] = SP_COPPER_HALT;
    sp_copper_load(frame_lines * 3, words, 1);
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);     /* the DACs */
    ZXN_WRITE_REG(0x2D, DAC_REST);
    sp_copper_mode(SP_COPPER_FRAME);

    sp_irq_im2_on(table, on_frame);
    intrinsic_di();
    table[0] = table[22];                   /* the line interrupt has the frame's place */
    table[1] = table[23];
    ZXN_WRITE_REG(REG_LINE_INTERRUPT_VALUE_L, INTERRUPT_LINE);
    ZXN_WRITE_REG(REG_LINE_INTERRUPT_CONTROL, 0x06);    /* on, and no ULA interrupt */
    ZXN_WRITE_REG(0xC4, 0x02);
    intrinsic_ei();
}

void frame_wait(void)
{
    uint8_t n = frames;

    while (n == frames)
        ;
}

void wait_fiftieths(uint8_t n)
{
    static uint8_t part;

    while (n--) {
        frame_wait();
        if (is_60hz && ++part == 5) {       /* 6 frames for 5 */
            part = 0;
            frame_wait();
        }
    }
}

/* --- keys ------------------------------------------------------------------ */

/* Bits 2 to 0 are the row, 0 for SPACE to 7 for CAPS SHIFT, and the bits above
 * it the key, 0 for the inner one. */
uint8_t key(uint8_t code)
{
    uint8_t row = ~(0x80 >> (code & 7));

    return !(z80_inp((uint16_t)row << 8 | 0xFE) & (0x10 >> (code >> 3)));
}

uint8_t kempston(void)
{
    uint8_t v = z80_inp(0x1F) & 0x1F;

    return v == 0x1F ? 0 : v;
}

uint8_t any_key(void)
{
    return (~z80_inp(0x00FE) & 0x1F) || (kempston() & 0x10);
}

void no_key_wait(void)
{
    while (any_key())
        ;
}
