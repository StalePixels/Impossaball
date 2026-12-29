/* The state of a game that the rules and the text screens share, and its sums.
 * Main memory. */
#include "rules.h"

uint8_t level, lives;
uint8_t cylinders;
uint16_t clock;
uint8_t score[3];
uint8_t panel_changed;

/* ---- BCD ---- */

static uint8_t bcd_add(uint8_t a, uint8_t b, uint8_t *carry)
{
    uint8_t lo = (a & 15) + (b & 15) + *carry, hi = (a >> 4) + (b >> 4);
    if (lo > 9) { lo -= 10; ++hi; }
    *carry = 0;
    if (hi > 9) { hi -= 10; *carry = 1; }
    return hi << 4 | lo;
}

uint8_t bcd_dec(uint8_t a)
{
    if (a & 15) return a - 1;
    return a ? a - 7 : 0x99;
}

void score_add(uint16_t bcd)
{
    uint8_t carry = 0, before = score[1];

    score[0] = bcd_add(score[0], (uint8_t)bcd, &carry);
    score[1] = bcd_add(score[1], bcd >> 8, &carry);
    score[2] = bcd_add(score[2], 0, &carry);
    if (carry)
        score[0] = score[1] = score[2] = 0x99;
    /* A life at each 5000 that follows a 4: 5000, 15000, 25000. */
    if ((before & 0xF0) == 0x40 && ((carry ? 0x99 : score[1]) & 0xF0) == 0x50 && lives != 9)
        ++lives;
    panel_changed = 1;
}

void clock_down(void)
{
    uint8_t lo = (uint8_t)clock, hi = clock >> 8;

    lo = bcd_dec(lo);
    if (lo == 0x99)
        hi = bcd_dec(hi);
    clock = hi == 0x99 ? 0 : (uint16_t)hi << 8 | lo;
    panel_changed = 1;
}

void clock_bonus(void)
{
    uint8_t carry = 0, lo = bcd_add((uint8_t)clock, 0x20, &carry);

    clock = (uint16_t)bcd_add(clock >> 8, 0, &carry) << 8 | lo;
    panel_changed = 1;
}
