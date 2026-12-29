/* What a picture shows, from the state of the rules. scene_take keeps the state
 * before a pass; scene_make then gives the picture at any moment of the pass. */
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>

/* Pictures: the 64 things, the second pictures of the last 16, the ball at its
 * sizes, its shadow at its sizes, and the posts of a gate. */
#define PIC_THING   0
#define PIC_OTHER   64          /* things 48 to 63 again */
#define PIC_BALL    80          /* 18: across 5 to 22 */
#define PIC_SHADOW  98          /* 18 */
#define PIC_FAR     116
#define PIC_NEAR    117
#define PICS        118

typedef struct {
    uint8_t pic;
    uint8_t y;                  /* line of the play area */
    int16_t x;                  /* pixel of the play area */
} shape_t;
#define SHAPE_MAX 72

extern shape_t shapes[SHAPE_MAX];   /* the farthest first */
extern uint8_t shape_count;
extern uint8_t floor_phase;         /* the floor's place, 0 to 255 for 32 units */

void scene_init(void);              /* once, when the original's data is there */
void scene_take(void);              /* before rules_pass */
void scene_still(void);             /* instead of both: nothing moves */
void scene_passed(void);            /* after rules_pass */
void scene_make(uint8_t part);      /* part of the pass that has gone: 0 to 128 */

/* How many fiftieths of a second the original takes for this pass, after
 * scene_take and rules_pass. `note` is what its speaker plays: 0 nothing, or the
 * byte of the sound. */
uint8_t pass_frames(uint8_t note);

#endif
