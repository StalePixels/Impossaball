/* The rules of the game: the state, and one pass. No drawing and no sound here.
 * docs/map.md has the rules in words. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* Kinds of things. 1 to 3 are a cylinder on its way down. */
enum {
    T_NONE, T_FLAT, T_LOW, T_HALF, T_CYLINDER, T_SPIKES, T_DISC_OFF, T_DISC,
    T_POLE, T_FLAME1, T_FLAME2, T_FLAME3, T_HOOP
};

/* events of a pass, in `events` */
#define EV_DEAD   0x01
#define EV_SQUASH 0x02
#define EV_SHOCK  0x04
#define EV_BONUS  0x08
#define EV_SOLID  0x10

/* what the player holds down */
typedef struct {
    int8_t along;       /* 1 right, -1 left */
    int8_t away;        /* 1 to the back wall, -1 to the player */
    uint8_t fire;
} input_t;

typedef struct {
    int16_t x;          /* along the corridor; the level starts at 0 */
    uint8_t depth;      /* 6 at the back wall, 57 at the front */
    uint8_t height;     /* 6 on the floor, 57 at the ceiling */
} place_t;

/* a thing close enough to be touched */
typedef struct {
    uint8_t *at;        /* its two bytes in the level */
    int16_t x;
    uint8_t depth, height, type, hit;
} near_t;
#define NEAR_MAX 20

extern input_t input;
extern place_t ball;
extern int8_t vel_along, vel_depth, vel_height;
extern near_t nears[NEAR_MAX];
extern uint8_t near_count;
extern uint8_t events;          /* EV_ of this pass */
extern int8_t pushed;             /* 1 up from below, -1 down from above */
extern uint8_t bounce_at, bounce_len, bounce_level;
extern uint8_t dying, won, clock_on, burst, end_count, flash, no_control;
extern uint8_t squash_on;
extern uint8_t level, lives;
extern uint8_t level_first, level_length;
extern uint8_t cylinders;       /* BCD */
extern uint16_t clock;          /* BCD */
extern uint8_t clock_count;     /* passes to the next tick */
extern uint8_t score[3];        /* BCD, low byte first */
extern int16_t best_x;
extern uint8_t flame_type;
extern uint8_t panel_changed;
extern uint8_t looks;           /* how often this pass looked for a touch */

#define PASS_ON   0
#define PASS_WON  1
#define PASS_LOST 2

void rules_reset(void);         /* once, at the start of the program */
void level_restore(void);       /* cylinders and discs are whole again */
void level_begin(void);         /* a level starts: its size, clock and things */
void life_begin(void);          /* the ball is at the start */
uint8_t rules_pass(void);       /* one pass. PASS_ */

/* shared.c */
uint8_t bcd_dec(uint8_t a);
void score_add(uint16_t bcd);
void clock_down(void);
void clock_bonus(void);         /* 20 more */

/* The places in a segment from `low` to `high` units from the ball. `from` is the ball's
 * place less that of the segment. first is above last when there are none. */
typedef struct {
    uint8_t first, last;
} range_t;
void range_near(range_t *r, int16_t from, int16_t low, int16_t high);

/* The list of the 16 rows of things in a segment of the level, or an empty one. */
uint8_t *segment(uint8_t n);

#endif
