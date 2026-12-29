/* Bank play: the rules, the scene and the picture of the play. */
#ifndef PLAY_H
#define PLAY_H

#include <stdint.h>

/* Called from main memory with sp_far16. */
void *play_init(void);          /* once, after the load */
void *play_level(void);         /* a level starts */
void *play_life(void);          /* one life: PASS_WON, PASS_LOST or PLAY_QUIT */
#define PLAY_QUIT 3

/* clips.c, for the bank itself */
void clips_make(void);
void clip_play(uint8_t *note) __z88dk_fastcall;

/* view.c, for the bank itself */
typedef struct {
    uint16_t tile;              /* the first 16x16 tile */
    uint8_t cols, rows;
    uint8_t colours;            /* attribute 2 of the sprites */
} picture_t;

void view_init(void);
void view_level(void);          /* the colours of the level */
void view_flash(uint8_t on);    /* the other colours, from the next view_send on */
void view_make(void);           /* sprites and scroll from the shapes */
void view_send(void);           /* to the hardware, after an interrupt */
void view_hide(void);           /* no sprites */

#endif
