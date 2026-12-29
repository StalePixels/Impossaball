/* The notes of the play as samples, made once. The rules go on while they
 * sound. A sample is the part of its video line that the original's speaker is
 * on. At rest the DAC is at its middle, and the speaker is off. */
#include <stdint.h>
#include <arch/zxn.h>

#include "rules/orig.h"
#include "hw.h"
#include "play.h"

#define O_NOTES    0x9E36           /* the notes of all sounds, with their counts */
#define NOTES      45
#define O_PITCHES  0x9F88
#define LINE_T     224
#define TURNS      323

static uint8_t *out, *end;
static uint8_t left, lit;           /* T-states of this line */

static void pulse(uint16_t t, uint8_t on)
{
    uint8_t part;

    while (t && out != end) {
        part = t < left ? (uint8_t)t : left;
        t -= part;
        left -= part;
        if (on)
            lit += part;
        if (!left) {
            *out++ = DAC_REST + (uint8_t)(lit / (LINE_T / DAC_ON));
            left = LINE_T;
            lit = 0;
        }
    }
}

static void tone(uint8_t pitch)
{
    uint16_t turns = TURNS, half = (uint16_t)pitch * 67 - 3;
    uint8_t on = 0;

    pulse(half, 0);                 /* the first change is to low */
    while (turns > pitch) {
        turns -= pitch;
        pulse(turns > pitch ? half : turns * 67, on);
        on = !on;
    }
}

static void hiss(void)
{
    uint16_t turns;
    uint8_t refresh = 0;

    for (turns = TURNS; turns; --turns) {
        refresh = (refresh + 12) & 0x7F;
        pulse(64, (uint8_t)((refresh ^ (uint8_t)(turns >> 8)) + (uint8_t)turns) & 0x10);
    }
}

/* Bit 4 of the original's own bytes, 60 T-states each. */
static void bits(uint8_t high)
{
    uint16_t at = ((uint16_t)high << 8) - 0x5B00, n;
    uint8_t v;

    for (n = TURNS; n; --n, ++at) {
        window(PAGE_ORIG + (uint8_t)(at >> 13));
        v = WINDOW[at & 0x1FFF];
        window(PAGE_SAMPLES);
        pulse(60, v & 0x10);
    }
}

static void sweep(void)
{
    uint8_t n;

    for (n = 0; n != 18; ++n)
        pulse((uint16_t)(uint8_t)(128 - 3 * n) * 13 + 45, !(n & 1));
}

void clips_make(void)
{
    uint8_t n, note;

    out = WINDOW;
    for (n = 0; n != NOTES; ++n) {
        note = *(ORIG_NOTE(O_NOTES) + n);
        window(PAGE_SAMPLES);
        end = out + CLIP_LINES - 1;
        left = LINE_T;
        lit = 0;
        if (note < 0x24)
            tone(*(ORIG_NOTE(O_PITCHES) + note));
        else if (note == 0x80)
            hiss();
        else if (note == 0x81)
            sweep();
        else if (note > 0x81)
            bits(note - 2);
        while (out != end)
            *out++ = DAC_REST;
        *out++ = DAC_REST;
    }
}

/* The clip of a note, by its place in the original's list. */
void clip_play(uint8_t *note) __z88dk_fastcall
{
    clip_wanted = (uint16_t)WINDOW + (uint16_t)CLIP_LINES * (uint8_t)(note - ORIG_NOTE(O_NOTES));
}
