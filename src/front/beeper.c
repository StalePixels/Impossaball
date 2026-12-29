/* The sounds of the screens with text, on the beeper. The original stops for
 * them, and so does this: 3.5 MHz, no interrupts, and the original's times. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "rules/orig.h"
#include "hw.h"
#include "front.h"

#define O_PITCHES 0x9F88
#define TUNE_TURNS  3000            /* of 67 T-states: a note of the tune */
#define SHORT_TURNS 323             /* any other note */

static void slow(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x00);
}

static void fast(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);
    intrinsic_ei();
}

/* n times 66 T-states. */
static void wait(uint16_t n) __naked __z88dk_fastcall
{
    (void)n;
    __asm
wait_turn:
    ex (sp), hl
    ex (sp), hl
    nop
    dec hl
    ld a, h
    or l
    jp nz, wait_turn
    ret
    __endasm;
}

/* The speaker changes `halves` times, after pitch * 67 - 3 T-states each. The
 * first change is to low. */
static void square(uint8_t pitch, uint16_t halves) __naked __z88dk_callee
{
    (void)pitch; (void)halves;
    __asm
    pop bc
    dec sp
    pop de                      ; D = pitch
    pop hl
    push bc
    dec d
    ld c, 0x10
square_half:
    ld b, d
square_turn:
    ex (sp), hl
    ex (sp), hl
    nop
    nop
    nop
    nop
    djnz square_turn
    nop
    nop
    nop
    ld a, c
    xor 0x10
    out (0xFE), a
    ld c, a
    dec hl
    ld a, h
    or l
    jr nz, square_half
    ret
    __endasm;
}

/* The original takes noise from the refresh register and its count, 64 T-states
 * for each turn. */
static void hiss(uint16_t turns) __naked __z88dk_fastcall
{
    (void)turns;
    __asm
    ld c, 0x10
hiss_turn:
    ld a, r
    nop
    xor h
    add a, l
    and c
    out (0xFE), a
    nop
    dec hl
    ld a, l
    or h
    jp nz, hiss_turn
    ret
    __endasm;
}

static void tone(uint8_t note, uint16_t turns)
{
    uint8_t pitch = *(ORIG_NOTE(O_PITCHES) + note);

    square(pitch, turns / pitch);
    wait(turns % pitch + 1);
}

void beep(uint8_t note)
{
    slow();
    tone(note, SHORT_TURNS);
    fast();
}

/* A beat of the title tune: a drum or nothing, then a note or nothing. The rest
 * in front is 20 turns shorter, for the time between two beats. */
void beat(uint8_t b)
{
    slow();
    if (b & 0x80) {
        wait(707);
        hiss(750);
        wait(1455);
    } else
        wait(2889);
    b &= 0x7F;
    if (b < 0x24)
        tone(b, TUNE_TURNS);
    else
        wait(2909);
    fast();
}

/* As long as the original needs to write the panel: with a beep, 0.87 of a
 * fiftieth of a second. */
void beep_rest(void)
{
    slow();
    wait(560);
    fast();
}
