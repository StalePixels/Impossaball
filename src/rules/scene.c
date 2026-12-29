/* The scene: what is where in the picture. */
#include "orig.h"
#include "rules.h"
#include "scene.h"
#include "../bank.h"

#define O_BURST_SIZES   0x8677
#define O_SIZES         0x8695      /* the ball's size at each depth */
#define O_SHADOW_ROWS   0x86CF
#define O_SHADOW_LESS   0x874B      /* how much smaller, by height */
#define O_NEARER        0x88B8      /* 256 times the scale at each depth */
#define O_KINDS         0xE602      /* the pictures of each kind of thing */
#define O_ORDER         0x95B5      /* where the ball comes between the things */

#define WORD(p) ((uint16_t)((p)[0] | (uint16_t)(p)[1] << 8))
#define MIDDLE_X 128
#define MIDDLE_Y 64

/* A thing near enough to be seen in this pass. */
typedef struct {
    int16_t x8;                 /* place in the corridor, in eighths */
    int8_t moves8;              /* how far it goes in this pass, in eighths */
    uint8_t pic, y, half;
    uint16_t scale;
} seen_t;
#define SEEN_MAX 44

shape_t shapes[SHAPE_MAX];
uint8_t shape_count;
uint8_t floor_phase;

BANK_ARRAY(seen_t, seen, SEEN_MAX);
BANK_ARRAY(uint8_t *, seen_at, SEEN_MAX);
BANK_ARRAY(int16_t, base, 2);       /* where each segment starts, */
BANK_ARRAY(range_t, see, 2);        /* what is in view of it, */
BANK_ARRAY(range_t, costs, 2);      /* and what the original draws */
BANK_ARRAY(uint8_t, thing_cost, 64);
static uint16_t draw_cost;          /* in units of 64 T-states */
static uint8_t seen_count, ball_before;     /* the ball comes before this one */
static place_t was, now;
static uint8_t shown_burst, shown_dying, shown_flash;

/* The time of the original, in units of 64 T-states: a frame has 1092. The
 * numbers are a fit to its measured passes. */
#define FRAME_COST   1092
#define DRAW_ALWAYS  3440

void scene_init(void)
{
    uint8_t n, k, *q = ORIG_THING(0xE66A), *p, lines;

    for (n = 0; n != 64; ++n, q += 7) {
        p = ORIG_THING(0) + WORD(q + 4);
        lines = 0;
        for (k = q[0]; k; --k)
            lines += *p++;
        thing_cost[n] = 41 + q[0] + (uint8_t)((uint16_t)lines * (q[3] < 8 ? 14 : 17) >> 3);
    }
}

uint8_t pass_frames(uint8_t note)
{
    uint16_t t = draw_cost;
    uint8_t size = *(ORIG_BALL(O_SIZES) + was.depth), n;
    int16_t at;

    if (dying)
        t -= 163;
    t += 5 * size;
    if (note)
        t += note < 0x80 ? 38 : note == 0x80 ? 6 : note == 0x81 ? 60 : 85;
    t += 47 * looks + ((uint16_t)(looks * near_count * 13) >> 1);
    at = -6 - was.x;
    if (at < -140)
        at += level_length << 8;
    if (at < 120 && at > -140)
        t += 308;                           /* the far post, and the near one */
    if (at < 60 && at > -70)
        t += 532;
    for (n = 1; t > FRAME_COST; t -= FRAME_COST)
        ++n;
    return n;
}

static uint16_t scale_at(uint8_t depth)
{
    uint8_t *p = ORIG_BALL(O_NEARER) + 2 * depth;

    return WORD(p);
}

/* v is in eighths. The original cuts to whole pixels toward the middle. */
static int16_t scaled(int16_t v, uint16_t scale)
{
    uint8_t minus = v < 0;
    uint16_t n = minus ? -v : v;
    uint16_t part = scale & 0xFF;

    n = n + (uint16_t)(((n >> 8) * part) + (((n & 0xFF) * part) >> 8));
    n >>= 3;
    return minus ? -(int16_t)n : (int16_t)n;
}

/* Where the ball comes in the order of the 16 rows. */
static uint8_t ball_order(void)
{
    uint8_t d = ball.depth, h = ball.height, n;

    n = d < 0x08 ? 0 : d < 0x18 ? 4 : d < 0x28 ? 8 : d < 0x38 ? 12 : 16;
    n += h < 0x16 ? 0 : h < 0x26 ? 1 : h < 0x2A ? 2 : 3;
    return *(ORIG_TABLE(O_ORDER) + n);
}

void scene_take(void)
{
    static uint8_t *lists[2];
    static uint8_t lane, h, row, order;
    static uint16_t scale;
    uint8_t side, n, *p, *q, *kinds, pic, at, see_first, see_last;
    uint8_t first = ball.x < 128 ? 0xFF : (uint16_t)(ball.x - 128) >> 8;
    seen_t *s = seen;

    row = 0;
    order = ball_order();
    was = ball;
    shown_burst = burst;
    shown_dying = dying;
    shown_flash = !flash;               /* a pass starts with the other one */
    seen_count = 0;
    ball_before = 0xFF;
    draw_cost = DRAW_ALWAYS;
    lists[0] = segment(first);
    lists[1] = segment(first + 1);
    base[0] = (int16_t)(int8_t)first << 8;
    base[1] = base[0] + 256;
    for (side = 0; side != 2; ++side) {
        range_near(see + side, ball.x - base[side], -139, 139);
        range_near(costs + side, ball.x - base[side], -99, 99);
    }
    for (lane = 0; lane != 4; ++lane) {
        scale = scale_at((lane << 4) + 8);
        for (h = 0; h != 4; ++h, ++row) {
            if (row == order)
                ball_before = seen_count;
            /* 0x10 and 0x20 have the second picture of a pair. */
            kinds = ORIG_THING(O_KINDS) + (uint8_t)((lane << 1) | (h & 1));
            for (side = 0; side != 2; ++side) {
                p = lists[side];
                n = *p++;
                if (!n) {
                    lists[side] = p;
                    continue;
                }
                draw_cost += 7 * n;
                see_first = see[side].first;
                see_last = see[side].last;
                for (; n; --n, p += 2) {
                    at = p[1];
                    if (at < see_first || at > see_last)
                        continue;
                    if (*p > T_HOOP || (*p == T_DISC && !shown_flash))
                        continue;
                    pic = kinds[(uint8_t)(*p << 3)];
                    if (pic == 0xFF || seen_count == SEEN_MAX)
                        continue;
                    if (at >= costs[side].first && at <= costs[side].last)
                        draw_cost += thing_cost[pic];
                    q = ORIG_THING(0xE66A) + (((uint16_t)pic << 3) - pic);
                    s->x8 = (base[side] + at) << 3;
                    s->moves8 = 0;
                    s->y = q[h < 2 ? 1 : 2];
                    s->half = q[3];
                    s->pic = pic;
                    if (shown_flash && q[6] >= 0x10 && q[6] < 0x1B)
                        s->pic = pic + (PIC_OTHER - 48);
                    s->scale = scale;
                    seen_at[seen_count] = p + 1;
                    ++seen_count;
                    ++s;
                }
                lists[side] = p;
            }
        }
    }
    if (order == 16)
        ball_before = seen_count;
}

void scene_passed(void)
{
    seen_t *s = seen;
    uint8_t n;

    now = ball;
    for (n = 0; n != seen_count; ++n, ++s)
        s->moves8 = (int8_t)(*seen_at[n] - (uint8_t)(s->x8 >> 3)) << 3;
}

void scene_still(void)
{
    scene_take();
    now = was;
}

static void add(uint8_t pic, int16_t x, uint8_t y)
{
    shape_t *s = shapes + shape_count;

    if (x <= -40 || x >= 256 || shape_count == SHAPE_MAX)
        return;
    s->pic = pic;
    s->x = x;
    s->y = y;
    ++shape_count;
}

/* One coordinate, in eighths, at `part` of 128. */
static int16_t between(int16_t from, int16_t to, uint8_t part)
{
    int16_t d = to - from;

    if (part == 128)
        return to << 3;
    return (from << 3) + (int16_t)((d * part) >> 4);
}

static void add_ball(uint8_t depth, int16_t height8, uint16_t scale)
{
    uint8_t size = *(ORIG_BALL(O_SIZES) + depth), pic = size - 5;
    int8_t y;

    if (shown_burst == 4)
        return;
    if (shown_burst && shown_burst != 3)
        pic -= shown_burst << 2;
    y = MIDDLE_Y + scaled((0x20 << 3) - height8, scale);
    y -= (size >> 1) - (shown_burst & 3);
    add(PIC_BALL + pic, pic < 12 ? MIDDLE_X - 8 : MIDDLE_X - 16, y);
}

static void add_shadow(uint8_t depth, uint8_t height, uint16_t scale)
{
    uint8_t n = (uint8_t)(height - 6) >> 1, rows;

    if (shown_dying)
        return;
    if (n > 0x18)
        n = 0x18;
    n = *(ORIG_BALL(O_SIZES) + depth) - 5 - *(ORIG_BALL(O_SHADOW_LESS) + n);
    rows = *(ORIG_BALL(O_SHADOW_ROWS) + n);
    add(PIC_SHADOW + n, rows < 6 ? MIDDLE_X - 8 : MIDDLE_X - 16,
        MIDDLE_Y + 2 + scaled(0x20 << 3, scale) - (rows >> 1));
}

static void add_post(uint8_t near, int16_t x8)
{
    int16_t end = (int16_t)((level_length << 8) - 6) << 3, at;

    at = -6 * 8 - x8;
    if (at < -(256 << 3))
        at = end - x8;
    if (near)
        at <<= 1;
    at >>= 3;
    if (at > -200 && at < 200)
        add(near ? PIC_NEAR : PIC_FAR, MIDDLE_X + at, near ? 0 : 0x20);
}

void scene_make(uint8_t part)
{
    int16_t x8 = between(was.x, now.x, part);
    int16_t h8 = between(was.height, now.height, part);
    uint8_t depth = (uint8_t)((between(was.depth, now.depth, part) + 4) >> 3);
    uint16_t scale = scale_at(depth);
    seen_t *s = seen;
    uint8_t n;
    int16_t at;

    shape_count = 0;
    floor_phase = (uint8_t)(x8 + (48 << 3));
    add_post(0, x8);
    add_shadow(depth, h8 >> 3, scale);
    for (n = 0; ; ++n, ++s) {
        if (n == ball_before)
            add_ball(depth, h8, scale);
        if (n == seen_count)
            break;
        at = s->x8 - x8;
        if (s->moves8)
            at += (int16_t)(s->moves8 * part) >> 7;
        add(s->pic, MIDDLE_X + scaled(at, s->scale) - s->half, s->y);
    }
    add_post(1, x8);
}
