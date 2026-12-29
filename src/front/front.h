/* Bank front: the load, and every screen with text. */
#ifndef FRONT_H
#define FRONT_H

#include <stdint.h>

/* Called from main memory with sp_far16. */
void *front_load(void);         /* everything from the card, once. SPO_OK */
void *front_title(void);        /* until fire. Sets `controls` and `level` */
void *front_level(void);        /* the level's number and name */
void *front_bonus(void);        /* counts the clock down into the score */
void *front_over(void);         /* the end of the game, and a high score */
void *front_panel(void);        /* cylinders, score and clock */
void *front_pause(void);        /* until fire */

/* Arguments and results, in main memory. */
extern uint8_t new_level;       /* front_level: with the rising notes */
extern uint8_t out_of_time;     /* front_over */
extern uint8_t controls;        /* the player's choice: 0 to 3 keys, 4 Kempston */
extern uint8_t play_keys[5];    /* their codes: left, right, to the front, to the wall, fire */
extern uint8_t first_level;

/* beeper.c, for the bank itself. Each comes back when it has played. */
void beep(uint8_t note);
void beat(uint8_t b);
void beep_rest(void);

/* text.c, for the bank itself */
void orig_open_at(uint16_t address);        /* reads the original in RAM */
uint8_t orig_next(void);
uint8_t orig_byte(uint16_t address);
void text_at(uint8_t row, uint8_t col);
void text_colour(uint8_t colour);
void text_char(uint8_t code);
void text_orig(uint16_t address);           /* a text of the original */
void text_orig_next(void);                  /* the one after it */
void text_number(const uint8_t *bcd_top, uint8_t digits);
void text_cover(void);                      /* the play area is black */
void text_logo(void);
void panel_show(void);

#endif
