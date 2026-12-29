/* One life: the passes of the rules at the original's pace, and a picture for
 * every frame between them. */
#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "rules/orig.h"
#include "rules/rules.h"
#include "rules/scene.h"
#include "front/front.h"
#include "hw.h"
#include "play.h"

#define O_SOUNDS   0x9E26           /* where each of the 8 sounds starts */
#define KEY_PAUSE  0x21             /* ENTER */
#define KEY_CAPS   0x27             /* CAPS SHIFT, with */
#define KEY_SPACE  0x20             /* SPACE: back to the title */

#define ALL_ROWS   18
#define CLOSE_COLS 30

/* What asks for a sound, the most important first. */
enum { S_DEAD, S_START, S_WON, S_SQUASH, S_DISC, S_BOUNCE, S_SOLID, S_TICK, SOUNDS };

static uint8_t wanted[SOUNDS];      /* as the pass before had them */
static uint8_t playing;             /* 8: nothing */
static uint8_t *note_at;
static uint8_t notes_left;

void *play_init(void)
{
    view_init();
    rules_reset();
    scene_init();
    clips_make();
    return 0;
}

void *play_level(void)
{
    level_restore();
    level_begin();
    view_level();
    return 0;
}

/* --- sound: one note a pass ------------------------------------------------- */

static void sounds_reset(void)
{
    uint8_t n;

    for (n = 0; n != SOUNDS; ++n)
        wanted[n] = 0;
    playing = SOUNDS;
}

static uint8_t wants(uint8_t n)
{
    switch (n) {
    case S_DEAD:   return dying;
    case S_START:  return clock_on && !won;
    case S_WON:    return won;
    case S_SQUASH: return squash_on;
    case S_DISC:   return events & (EV_SHOCK | EV_BONUS);
    case S_BOUNCE: return pushed;
    case S_SOLID:  return events & EV_SOLID;
    }
    return clock_on && clock && clock_count == 5;
}

/* A sound starts when its cause appears, and only over a less important one.
 * Plays the note of this pass and returns it, or 0. */
static uint8_t next_note(void)
{
    uint8_t n, now, start = SOUNDS, note, *p;

    for (n = 0; n != SOUNDS; ++n) {
        now = wants(n) != 0;
        if (now && !wanted[n] && start == SOUNDS)
            start = n;
        wanted[n] = now;
    }
    if (start < playing) {
        playing = start;
        p = ORIG_NOTE(O_SOUNDS) + 2 * start;
        note_at = ORIG_NOTE((uint16_t)p[1] << 8 | p[0]);
        notes_left = *note_at++;
    }
    if (playing == SOUNDS)
        return 0;
    note = *note_at;
    clip_play(note_at++);
    if (!--notes_left)
        playing = SOUNDS;
    return note;
}

/* --- the player --------------------------------------------------------------- */

static void input_read(void)
{
    uint8_t v;

    if (controls == 4) {
        v = kempston();
        input.along = (v & 1) - (v >> 1 & 1);
        input.away = (v >> 3 & 1) - (v >> 2 & 1);
        input.fire = v & 0x10;
        return;
    }
    input.along = key(play_keys[1]) - key(play_keys[0]);
    input.away = key(play_keys[3]) - key(play_keys[2]);
    input.fire = key(play_keys[4]);
}

/* --- the picture opens from both sides ---------------------------------------- */

static void reveal(void)
{
    uint8_t row, n, *cell;

    for (n = 0; n != CLOSE_COLS; ++n) {
        wait_fiftieths(1);
        window(PAGE_TILEMAP);
        for (row = 0; row != ALL_ROWS; ++row) {
            cell = CELL(row + 1, row & 1 ? 1 + n : 30 - n);
            *cell = TILE_CLEAR;
        }
    }
}

/* --- a life --------------------------------------------------------------------- */

static uint16_t reciprocal;
static uint8_t flashing;

void *play_life(void)
{
    uint8_t length = 30, at = 0, last, gone, result, note, step = is_60hz ? 5 : 6;

    life_begin();
    sounds_reset();
    flashing = 0;
    scene_still();
    scene_make(0);
    view_make();
    frame_wait();
    view_send();
    reveal();
    last = frames;
    at = length;
    for (;;) {
        gone = frames - last;
        last += gone;
        if (gone > 10)
            gone = 1;                       /* after a pause */
        while (gone--)
            at += step;
        while (at >= length) {
            at -= length;
            if (key(KEY_CAPS) && key(KEY_SPACE)) {
                result = PLAY_QUIT;
                goto end;
            }
            if (key(KEY_PAUSE)) {
                sp_far16(front_pause, SP_BANK16(BANK_FRONT));
                last = frames;
            }
            note = next_note();
            if (dying && end_count >= 4) {
                flashing = !flashing;
                view_flash(flashing);
            }
            input_read();
            scene_take();
            result = rules_pass();
            if (result != PASS_ON)
                goto end;
            scene_passed();
            length = pass_frames(note) * 6;
            reciprocal = 32767 / length;
            if (panel_changed)
                sp_far16(front_panel, SP_BANK16(BANK_FRONT));
        }
        scene_make((uint8_t)((at * reciprocal) >> 8));
        view_make();
        while (last == frames)
            ;
        view_send();
    }
end:
    view_flash(0);
    sp_far16(front_panel, SP_BANK16(BANK_FRONT));
    view_hide();
    return (void *)result;
}
