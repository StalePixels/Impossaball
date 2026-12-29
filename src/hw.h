/* Main memory: the page plan of the game, the frame interrupt, the sound, and
 * the keys. */
#ifndef HW_H
#define HW_H

#include <stdint.h>

/* --- 8K pages --------------------------------------------------------------
 *
 * 11       at 0x6000 (MMU3), always: the original's tables, see rules/orig.h
 * 14       the tilemap and its tiles
 * 24       the clips of the play's notes
 * 32 to 35 the banks play and front
 * 48 to 53 the original's memory: 0x5B00 to 0xE9FF, then the packed panel
 * 54 to 58 the sprite tiles, 64 in each
 * 59       the colours of the levels
 * 60 to 69 Layer 2, 320 x 256
 *
 * MMU2 is a window for data. Whoever needs a page there maps it. */
#define PAGE_TABLES   11
#define PAGE_TILEMAP  14
#define PAGE_SAMPLES  24
#define PAGE_ORIG     48
#define PAGE_PANEL    53
#define PAGE_TILES    54
#define PAGE_COLOURS  59
#define PAGE_LAYER2   60
#define BANK_LAYER2   30
#define BANK_PLAY     16
#define BANK_FRONT    17

#define WINDOW ((uint8_t *)0x4000)
#define window(page) do { ZXN_WRITE_MMU2(page); } while (0)

/* Layer 2: 0 black, the common colours, then those of the level. */
#define COLOUR_LEVEL    80
#define COLOUR_FLOOR    80     /* + row for ink, + 33 + row for paper */
#define COLOUR_CEILING  146
#define COLOUR_WALL     212    /* + line / 2 */
#define COLOUR_FLOOR_PAPER    113
#define COLOUR_CEILING_PAPER  179

/* The tilemap: cell (row, column) of the original's screen. */
#define TILEMAP_AT   0x4000     /* in PAGE_TILEMAP, in the window */
#define TILES_AT     0x4A00
#define CELL(row, col) ((uint8_t *)(TILEMAP_AT + ((row) + 4) * 80 + ((col) + 4) * 2))
#define TILE_CLEAR   174        /* shows what is behind. The last that fits in the page */

/* The play area, in pixels of the picture. */
#define PLAY_X   32             /* of x = 0 of a shape */
#define PLAY_Y   48             /* of y = 0 */

extern volatile uint8_t frames;     /* counts the frame interrupts */
extern uint16_t frame_lines;        /* video lines in a frame */
extern uint8_t is_60hz;

void hw_start(void);                /* the copper list and the interrupt */
void frame_wait(void);              /* the next interrupt */
void wait_fiftieths(uint8_t n);

/* The place in the copper list of a video line's scroll. */
#define COPPER_SCROLL(line) ((line) * 6 + 3)

/* --- sound -----------------------------------------------------------------
 *
 * A note is one byte of the original: below 0x24 a pitch from its table, 0x80
 * noise, 0x81 a sweep, 0x82 on the bits of the original's own bytes.
 *
 * The screens with text stop for a note and use the beeper: front/beeper.c. The
 * play goes on, so its notes are clips of samples for the DAC, one for each
 * video line: play/clips.c. */
#define CLIP_LINES 110
#define DAC_REST   0x80             /* speaker off, and silence */
#define DAC_ON     32               /* more when it is on: a quarter of the beeper */
extern uint16_t clip_wanted;        /* the interrupt starts it */

/* --- keys ------------------------------------------------------------------ */

uint8_t key(uint8_t code);          /* a key by the original's code for it */
uint8_t kempston(void);
uint8_t any_key(void);              /* the right half of a row, or fire */
void no_key_wait(void);

#endif
