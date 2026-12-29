/* The rules. Every table comes from the player's file: see orig.h. */
#include <string.h>
#include "orig.h"
#include "rules.h"
#include "../bank.h"

/* Addresses in the original. */
#define O_LEVELS        0x6100      /* the number of levels, then: */
#define O_FIRST         0x6101      /* first segment of each level */
#define O_LENGTH        0x6109      /* segments in each level */
#define O_CYLINDERS     0x6111
#define O_MOVERS        0x6119      /* offsets of the lists of moving things */
#define O_SEGMENTS      0x6129      /* offsets of the segments, from: */
#define O_THINGS        0x6169
#define O_BOUNCE        0x8A07      /* the four bounce tables */
#define O_BOUNCE_LEN    0x8A0F
#define O_CLOCKS        0x93BD
#define O_REACH         0x96D4      /* the width of each kind at each height */
#define O_SQUARES       0x982C
#define O_FRACTIONS     0x99DF
#define O_SIDES         0x9AAB
#define O_FLAMES        0x9BFB      /* 8 kinds, one after the other */

#define ROWS 16                     /* 4 depths, 4 heights */
#define LOWEST 6
#define HIGHEST 57
#define START_X (-48)

#define WORD(p) ((uint16_t)((p)[0] | (uint16_t)(p)[1] << 8))

input_t input;
place_t ball;
int8_t vel_along, vel_depth, vel_height;
near_t nears[NEAR_MAX];
static near_t *const near_list = nears;     /* bank.h says why */
uint8_t near_count;
uint8_t events;
int8_t pushed;
uint8_t bounce_at, bounce_len, bounce_level;
uint8_t dying, won, clock_on, burst, end_count, flash, no_control;
uint8_t squash_on;
uint8_t level_first, level_length;
uint8_t clock_count;
int16_t best_x;
uint8_t flame_type;
uint8_t looks;

static place_t next;
BANK_ARRAY(range_t, see, 2);        /* what is in view of each segment, and what is close */
BANK_ARRAY(range_t, close, 2);
static uint8_t *bounce_tab;
static uint8_t *squash_at;
static uint8_t stuck_count, stuck_height;
static int8_t bump_along, bump_depth;
static uint8_t flame_step, flame_count;
static const uint8_t no_things[ROWS] = {0};
/* The order of the heights in a segment. */
static const uint8_t height_of_room[4] = {0x00, 0x10, 0x30, 0x20};
BANK_TABLE(uint8_t, height_of);

/* ---- the level ---- */

void rules_reset(void)
{
    flame_type = T_FLAME1;
    flame_step = 0;
    flame_count = 4;
    clock_count = 5;
    flash = 0;
}

void level_restore(void)
{
    uint8_t *p = ORIG_LEVEL(O_THINGS);
    uint8_t n;

    squash_on = 0;
    while ((n = *p++) != 0xFF)
        for (; n; --n, p += 2) {
            if (*p < T_CYLINDER)
                *p = T_CYLINDER;
            else if (*p == T_DISC_OFF)
                *p = T_DISC;
        }
}

/* The movers of the level: a count, then for each the offset of its thing, the
 * ends of its way, and which way it goes. */
static uint8_t *movers(uint8_t *count)
{
    uint8_t *p = ORIG_LEVEL(O_MOVERS) + 2 * level;

    p = ORIG_LEVEL(O_LEVELS) + WORD(p);
    *count = *p;
    return p + 1;
}

void level_begin(void)
{
    uint8_t n, *p, *thing;

    p = movers(&n);
    for (; n; --n, p += 6) {
        p[5] = p[2];
        thing = ORIG_LEVEL(O_LEVELS) + WORD(p) + 1;
        *thing = p[2] == 0xFF ? p[4] : p[3];
    }
    level_first = *(ORIG_LEVEL(O_FIRST) + level);
    level_length = *(ORIG_LEVEL(O_LENGTH) + level);
    n = *(ORIG_LEVEL(O_CYLINDERS) + level);
    cylinders = n / 10 << 4 | n % 10;
    clock = WORD(ORIG_TABLE(O_CLOCKS) + 2 * level);
    clock_on = 0;
    panel_changed = 1;
}

static void move_things(void)
{
    uint8_t n, *p, *thing, at;

    if (dying)
        return;
    p = movers(&n);
    for (; n; --n, p += 6) {
        thing = ORIG_LEVEL(O_LEVELS) + WORD(p) + 1;
        at = *thing + (p[5] == 0xFF ? -4 : 4);
        if (at <= p[3]) {
            at = p[3];
            p[5] = 1;
        } else if (at >= p[4]) {
            at = p[4];
            p[5] = 0xFF;
        }
        *thing = at;
    }
}

uint8_t *segment(uint8_t n)
{
    uint8_t *p;

    if (n >= level_length)          /* also the one before the start, 0xFF */
        return (uint8_t *)no_things;
    p = ORIG_LEVEL(O_SEGMENTS) + 2 * (uint8_t)(level_first + n);
    return ORIG_LEVEL(O_THINGS) + WORD(p);
}

void range_near(range_t *r, int16_t from, int16_t low, int16_t high)
{
    low += from;
    high += from;
    if (high < 0 || low > 255) {
        r->first = 1;
        r->last = 0;
        return;
    }
    r->first = low < 0 ? 0 : low;
    r->last = high > 255 ? 255 : high;
}

/* Lists the things that the ball could touch, and moves the flames in view on
 * to their next picture. */
static void look_around(void)
{
    uint8_t *lists[2];
    uint8_t depth, h, side, n, *p, at, see_first, see_last;
    uint8_t first = (uint16_t)(ball.x - 128) >> 8;
    int16_t base[2];
    near_t *near = near_list;

    near_count = 0;
    if (ball.x < 128)
        first = 0xFF;
    lists[0] = segment(first);
    lists[1] = segment(first + 1);
    base[0] = (int16_t)(int8_t)first << 8;
    base[1] = base[0] + 256;
    for (side = 0; side != 2; ++side) {
        range_near(see + side, ball.x - base[side], -127, 127);
        range_near(close + side, ball.x - base[side], -20, 19);
    }
    for (depth = 0x08; depth != 0x48; depth += 0x10)
        for (h = 0; h != 4; ++h)
            for (side = 0; side != 2; ++side) {
                p = lists[side];
                see_first = see[side].first;
                see_last = see[side].last;
                for (n = *p++; n; --n, p += 2) {
                    at = p[1];
                    if (at < see_first || at > see_last)
                        continue;
                    if (at >= close[side].first && at <= close[side].last && near_count != NEAR_MAX) {
                        near->at = p;
                        near->x = base[side] + at;
                        near->depth = depth;
                        near->height = height_of[h];
                        near->type = *p;
                        ++near;
                        ++near_count;
                    }
                    if (*p >= T_FLAME1 && *p <= T_FLAME3)
                        *p = flame_type;
                }
                lists[side] = p;
            }
}

static void flames_on(void)
{
    if (--flame_count)
        return;
    flame_count = 4;
    flame_type = *(ORIG_FLAME(O_FLAMES) + flame_step);
    flame_step = (flame_step + 1) & 7;
}

/* ---- the ball ---- */

static uint8_t size_of(int8_t v)
{
    return v < 0 ? -v : v;
}

static uint8_t square(int8_t v)
{
    uint8_t n = size_of(v);

    return *(ORIG_TABLE(O_SQUARES) + (n < 11 ? n : 11));
}

static int8_t faster(int8_t v, int8_t by, int8_t limit)
{
    v += by;
    return v > limit ? limit : v < -limit ? -limit : v;
}

static int8_t slower(int8_t v)
{
    return v > 0 ? v - 1 : v < 0 ? v + 1 : 0;
}

static uint8_t inside(int8_t v)
{
    return v < LOWEST ? LOWEST : v > HIGHEST ? HIGHEST : v;
}

static void next_place(void)
{
    next.x = ball.x + vel_along;
    next.depth = inside(ball.depth + vel_depth);
    next.height = inside(ball.height + vel_height);
}

/* The square of how far the ball's centre can be from the centre of this thing,
 * at the height of the ball. 0: it is not that high. */
static uint8_t reach(near_t *near)
{
    static const uint8_t *p;
    uint8_t high = near->type == T_FLAME2 ? 31 : near->type == T_FLAME3 ? 42 : 27;
    int8_t at = next.height - near->height + 5;

    if (at < 0 || (uint8_t)at >= high)
        return 0;
    if (near->height >= 0x20)
        at = high - 1 - at;
    p = ORIG_TABLE(O_REACH) + 2 * near->type;
    return *(ORIG_TABLE(0) + WORD(p) + at);
}

static uint8_t touches(near_t *near)
{
    int16_t dx;
    int8_t dd;
    uint8_t r;

    if (near->type < T_CYLINDER)
        return 0;
    dx = next.x - near->x;
    if (dx >= 12 || dx <= -12)
        return 0;
    dd = next.depth - near->depth;
    if (dd >= 12 || dd <= -12)
        return 0;
    r = reach(near);
    return r && (uint8_t)(square((int8_t)dx) + square(dd)) <= r;
}

static uint8_t touching(void)
{
    near_t *near = near_list;
    uint8_t n, any = 0;

    ++looks;
    for (n = near_count; n; --n, ++near) {
        near->hit = touches(near);
        any |= near->hit;
    }
    return any;
}

static int16_t fraction(int8_t v, uint8_t row)
{
    uint8_t *p;
    int16_t f;

    if (!v)
        return 0;
    p = ORIG_TABLE(O_FRACTIONS) + 2 * ((size_of(v) - 1) | row);
    f = WORD(p);
    return v < 0 ? -f : f;
}

/* The way of this pass ends in a thing. Goes there in small steps, and stops at
 * the last place that is free. The velocity is then that of the last step. */
static void go_until_touch(void)
{
    int16_t sum_a = 0, sum_d = 0, sum_h = 0, add_a, add_d, add_h;
    uint8_t most, n;
    int8_t old_height;
    place_t old;

    most = size_of(vel_along);
    n = size_of(vel_depth);
    if (n > most) most = n;
    n = size_of(vel_height);
    if (n > most) most = n;
    if (!most)
        return;
    n = (most - 1) << 3;
    add_a = fraction(vel_along, n);
    add_d = fraction(vel_depth, n);
    add_h = fraction(vel_height, n);
    next = ball;
    vel_height = 0;
    ++n;
    do {
        old = next;
        old_height = vel_height;
        vel_along = sum_a >> 8;
        vel_depth = sum_d >> 8;
        vel_height = sum_h >> 8;
        next_place();
        if (touching()) {
            next = old;
            vel_height = old_height;
            return;
        }
        sum_a += add_a;
        sum_d += add_d;
        sum_h += add_h;
    } while (--n);
    next = ball;
    vel_along = vel_depth = vel_height = 0;
}

static void solid(near_t *near)
{
    events |= EV_SOLID;
    bump_along += (int8_t)(next.x - near->x);
    bump_depth += next.depth - near->depth;
}

static void squash(near_t *near)
{
    if (!squash_on) {
        squash_at = near->at;
        squash_on = 1;
        events |= EV_SQUASH;
    }
}

static uint8_t is_above(near_t *near, uint8_t side)
{
    int8_t at = near->height + *(ORIG_TABLE(O_SIDES) + side);

    return at < 0 || next.height >= (uint8_t)at;
}

static void touch(near_t *near)
{
    uint8_t hangs = near->height >= 0x20;

    switch (near->type) {
    case T_CYLINDER:
        if (!hangs) {
            if (is_above(near, 0)) { squash(near); pushed = 1; return; }
            if (is_above(near, 1)) solid(near);
        } else {
            if (!is_above(near, 1)) { squash(near); pushed = -1; return; }
            if (!is_above(near, 0)) solid(near);
        }
        return;
    case T_SPIKES:
        if (hangs ? !is_above(near, 3) : is_above(near, 2))
            events |= EV_DEAD;
        else
            solid(near);
        return;
    case T_DISC_OFF:
        events |= EV_SHOCK | EV_DEAD;
        return;
    case T_DISC:
        events |= EV_BONUS;
        *near->at = T_DISC_OFF;
        pushed = hangs ? -1 : 1;
        return;
    case T_POLE:
        solid(near);
        return;
    default:
        events |= EV_DEAD;
    }
}

static void touch_all(void)
{
    near_t *near = near_list;
    uint8_t n;

    bump_along = bump_depth = 0;
    for (n = near_count; n; --n, ++near)
        if (near->hit)
            touch(near);
    if (!(events & EV_SOLID))
        return;
    while ((bump_along | bump_depth) &&
           (uint8_t)(square(bump_along) + square(bump_depth)) > 50) {
        bump_along /= 2;
        bump_depth /= 2;
    }
    vel_along = bump_along;
    vel_depth = bump_depth;
    no_control = 1;
}

static void steer(void)
{
    if (!no_control && input.along)
        vel_along = faster(vel_along, input.along, 6);
    else
        vel_along = slower(vel_along);
    if (!no_control && input.away)
        vel_depth = faster(vel_depth, -input.away, 4);
    else
        vel_depth = slower(vel_depth);
    if (!(vel_along | vel_depth))
        no_control = 0;
    if (ball.x < -96)
        vel_along = 6;
}

/* A ball that stays at one height for some passes is stuck: it lets go. */
static void unstick(void)
{
    if (stuck_count != 0xFF && stuck_height == ball.height) {
        if (--stuck_count)
            return;
        vel_along = vel_depth = 0;
        stuck_count = 0xFF;
        pushed = ball.height < 0x20 ? 1 : -1;
        return;
    }
    stuck_height = ball.height;
    stuck_count = 3;
}

static void bounce(void)
{
    if (pushed == -1)
        bounce_at = bounce_len >> 1;
    if (pushed != 1)
        return;
    bounce_at = 0;
    if (input.fire) {
        if (bounce_level < 3)
            ++bounce_level;
    } else if (bounce_level)
        --bounce_level;
    bounce_len = *(ORIG_TABLE(O_BOUNCE_LEN) + bounce_level);
    bounce_tab = ORIG_TABLE(O_BOUNCE) + 2 * bounce_level;
    bounce_tab = ORIG_TABLE(0) + WORD(bounce_tab);
}

static void ball_moves(void)
{
    looks = 0;
    if (dying)
        return;
    events = 0;
    pushed = 0;
    vel_height = bounce_tab[bounce_at];
    if (bounce_at + 1 < bounce_len)
        ++bounce_at;
    next_place();
    if (touching()) {
        go_until_touch();
        touch_all();
    }
    ball = next;
    if (ball.depth == LOWEST && vel_depth < 0)
        vel_depth = 0;
    /* The front edge does not stop the velocity. That is a fault of the
     * original, and a player can feel it: the ball leaves the edge late. */
    if (ball.height == LOWEST)
        pushed = 1;
    else if (ball.height == HIGHEST)
        pushed = -1;
    steer();
    unstick();
    bounce();
}

void life_begin(void)
{
    ball.x = START_X;
    ball.depth = 0x20;
    ball.height = LOWEST;
    vel_along = vel_depth = vel_height = 0;
    no_control = 0;
    bounce_level = 0;
    bounce_at = 0;
    bounce_tab = ORIG_TABLE(O_BOUNCE);
    bounce_tab = ORIG_TABLE(0) + WORD(bounce_tab);
    bounce_len = *ORIG_TABLE(O_BOUNCE_LEN);
    best_x = 0;
    dying = won = burst = clock_on = 0;
    stuck_count = 0xFF;
    events = 0;
}

/* ---- one pass ---- */

static void count_up(void)
{
    uint8_t n, tens;

    if (clock_on && --clock_count == 0) {
        clock_count = 5;
        clock_down();
    }
    if (events & EV_SQUASH)
        score_add(0x100);
    if (ball.x >= 0 && (ball.x >> 2) > (best_x >> 2)) {
        n = (ball.x >> 2) - (best_x >> 2);
        best_x = ball.x;
        for (tens = 0; n >= 10; n -= 10)
            ++tens;
        score_add(tens << 4 | n);
    }
    if (events & EV_SQUASH)
        cylinders = bcd_dec(cylinders);
}

/* The end of the level. It is closed while a cylinder is left. */
static uint8_t at_end(void)
{
    int16_t end = (int16_t)level_length << 8;

    if (ball.x < end)
        return 0;
    if (!cylinders)
        return 1;
    ball.x = end;
    vel_along = -6;
    return 0;
}

uint8_t rules_pass(void)
{
    flash = !flash;
    look_around();
    flames_on();
    move_things();
    ball_moves();
    if (ball.x >= 0 && !dying && !won)
        clock_on = 1;
    if (squash_on && --*squash_at == 0)
        squash_on = 0;
    if (events & EV_BONUS)
        clock_bonus();
    if (dying | won) {
        no_control = 1;
        if (burst && burst != 4)
            ++burst;
        if (!--end_count)
            return won ? PASS_WON : PASS_LOST;
    } else if ((events & EV_DEAD) || !clock) {
        dying = 1;
        clock_on = 0;
        burst = 1;
        end_count = 9;
    }
    count_up();
    if (!won && at_end()) {
        clock_on = 0;
        won = 1;
        no_control = 1;
        end_count = 20;
    }
    return PASS_ON;
}
