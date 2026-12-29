/* The screens between the play: title, level, bonus, the end, high scores. Their
 * texts, places and times are those of the original. */
#include <stdint.h>
#include <arch/zxn.h>

#include "rules/orig.h"
#include "rules/rules.h"
#include "bank.h"
#include "hw.h"
#include "front.h"

/* Texts of the original. */
#define O_PRESS_FIRE   0x9155
#define O_START_LEVEL  0x916A
#define O_LEVEL        0x917B
#define O_LIVES        0x9191
#define O_GAME_OVER    0x91A1
#define O_NO_LIVES     0x91AE
#define O_NO_TIME      0x91BF
#define O_LIVES_BONUS  0x91D2
#define O_ENTER_NAME   0x91F7
#define O_PAUSE        0x9238
#define O_NAMES        0x8E4F       /* the addresses of the levels' names */
#define O_SCORES       0x8FA4       /* five: 3 bytes of BCD, 3 letters */
#define O_CHEAT        0x80B3       /* eight keys */
#define O_CHOOSE       0x8DB1       /* the fire key of each set of keys */
#define O_TUNE         0x5B00
#define O_KEYS         0x8079       /* the addresses of the four sets of keys */

#define KEY_LEVEL 0x19              /* L */
#define DIAMOND   0x5D

typedef struct {
    uint8_t points[3];
    uint8_t name[3];
} best_t;

BANK_ARRAY(best_t, best, 5);
static uint8_t best_there;
static uint8_t cheat;

static void digit(uint8_t v)
{
    text_char(v + '0');
}

static void best_show(void)
{
    uint8_t n, i;

    if (!best_there) {
        orig_open_at(O_SCORES);
        for (n = 0; n != 5 * sizeof(best_t); ++n)
            ((uint8_t *)best)[n] = orig_next();
        best_there = 1;
    }
    for (n = 0; n != 5; ++n) {
        text_colour(6 - n);
        text_at(8 + n, 9);
        text_number(best[n].points + 2, 6);
        text_at(8 + n, 18);
        for (i = 0; i != 3; ++i)
            text_char(best[n].name[i]);
    }
}

/* --- the title ---------------------------------------------------------------- */

static uint8_t cheat_keys(void)
{
    uint8_t n;

    for (n = 0; n != 8; ++n)
        if (!key(orig_byte(O_CHEAT + n)))
            return 0;
    return 1;
}

static void tune(void)
{
    uint8_t left = *ORIG_TUNE(O_TUNE), *p = ORIG_TUNE(O_TUNE + 1);

    for (; left && !any_key(); --left)
        beat(*p++);
}

static uint8_t chosen(void)
{
    uint8_t n;

    if (kempston() == 0x10)
        return 4;
    for (n = 0; n != 4; ++n)
        if (key(orig_byte(O_CHOOSE + n)))
            return n;
    return 0xFF;
}

static void keys_take(void)
{
    uint16_t at;
    uint8_t n;

    if (controls == 4)
        return;
    at = orig_byte(O_KEYS + 2 * controls);
    at |= (uint16_t)orig_next() << 8;
    orig_open_at(at);
    for (n = 0; n != 5; ++n)
        play_keys[n] = orig_next();
}

static void title_text(uint8_t colour)
{
    text_colour(colour);
    text_orig(O_PRESS_FIRE);
    if (cheat) {
        text_orig(O_START_LEVEL);
        digit(first_level + 1);
    }
}

void *front_title(void)
{
    uint8_t colour, note, rounds, choice;

    text_cover();
    text_logo();
    for (;;) {
        title_text(7);
        best_show();
        no_key_wait();
        tune();
        note = 0;
        colour = 1;
        for (rounds = 100; rounds; --rounds) {
            title_text(colour);
            wait_fiftieths(4);
            if (note)
                beep(note);
            if (++colour == 8) {
                colour = 1;
                if (cheat_keys())
                    cheat = 1;
                if (cheat && key(KEY_LEVEL) && ++first_level == *ORIG_LEVEL(0x6100))
                    first_level = 0;
            }
            choice = chosen();
            if (choice != 0xFF) {
                controls = choice;
                keys_take();
                level = first_level;
                return 0;
            }
            note += 5;
            if (note == 0x23)
                note = 0;
        }
    }
}

/* --- a level, and the end ------------------------------------------------------ */

/* Waits for fire, or for a second. With `notes`, each tick plays the next one. */
static void fire_wait(uint8_t note, int8_t by, uint8_t notes)
{
    uint8_t n;

    no_key_wait();
    for (n = 25; n; --n) {
        wait_fiftieths(2);
        if (notes) {
            beep(note);
            note += by;
        }
        if (any_key())
            return;
    }
}

void *front_level(void)
{
    uint16_t name;

    text_cover();
    text_logo();
    panel_show();
    text_orig(O_LEVEL);
    digit(level + 1);
    text_orig_next();
    name = orig_byte(O_NAMES + 2 * level);
    name |= (uint16_t)orig_next() << 8;
    text_orig(name);
    text_orig(O_LIVES);
    digit(lives);
    fire_wait(0, 1, new_level);
    text_cover();
    return 0;
}

void *front_bonus(void)
{
    while (clock) {
        clock_down();
        score_add(0x10);
        beep((score[0] >> 4) + 10);
        panel_show();
        beep_rest();
    }
    wait_fiftieths(100);
    return 0;
}

static void read_input(int8_t *along, uint8_t *fire)
{
    uint8_t v;

    *along = 0;
    if (controls == 4) {
        v = kempston();
        *fire = v & 0x10;
        *along = (v & 1) - (v >> 1 & 1);
        return;
    }
    *along = key(play_keys[1]) - key(play_keys[0]);
    *fire = key(play_keys[4]);
}

static void enter_name(uint8_t place)
{
    uint8_t n = 0, held = 0, colour = 4, i, fire;
    int8_t along;
    uint8_t *name = best[place].name;

    text_cover();
    text_logo();
    best_show();
    text_orig(O_ENTER_NAME);
    no_key_wait();
    while (n != 3) {
        wait_fiftieths(10);
        if (++colour == 8)
            colour = 4;
        text_colour(colour);
        text_at(8 + place, 18);
        for (i = 0; i != 3; ++i)
            text_char(name[i]);
        read_input(&along, &fire);
        if (fire) {
            if (!held && ++n != 3)
                name[n] = 'A';
            held = 1;
            continue;
        }
        held = 0;
        if (along > 0)
            name[n] = name[n] == 'Z' ? 'A' : name[n] + 1;
        else if (along < 0)
            name[n] = name[n] <= 'A' ? 'Z' : name[n] - 1;
    }
}

static uint8_t beats(const uint8_t *a, const uint8_t *b)
{
    uint8_t n = 3;

    while (n--)
        if (a[n] != b[n])
            return a[n] > b[n];
    return 0;
}

void *front_over(void)
{
    uint8_t n, i, count;

    text_cover();
    text_logo();
    text_orig(O_GAME_OVER);
    if (out_of_time) {
        text_orig(O_NO_TIME);
        if (lives) {
            count = lives < 10 ? lives : 9;
            text_orig(O_LIVES_BONUS);
            digit(count);
            text_orig_next();
            for (n = count << 1; n; --n) {
                beep(n + 0x14);
                score_add(0x100);
                panel_show();
                wait_fiftieths(4);
            }
        }
    } else
        text_orig(O_NO_LIVES);
    fire_wait(0x19, -1, 1);

    for (n = 0; n != 5; ++n)
        if (beats(score, best[n].points))
            break;
    if (n == 5)
        return 0;
    for (i = 4; i != n; --i)
        best[i] = best[i - 1];
    for (i = 0; i != 3; ++i) {
        best[n].points[i] = score[i];
        best[n].name[i] = i ? ' ' : 'A';
    }
    enter_name(n);
    return 0;
}

void *front_pause(void)
{
    int8_t along;
    uint8_t fire;

    text_orig(O_PAUSE);
    do
        read_input(&along, &fire);
    while (!fire);
    panel_show();
    return 0;
}
