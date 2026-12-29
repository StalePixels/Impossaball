/* Start-up, the load, and the order of the screens. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "layer2/layer2.h"
#include "mem/mem.h"
#include "sprite/sprite.h"
#include "tilemap/tilemap.h"
#include "spooge.h"
#include "rules/rules.h"
#include "front/front.h"
#include "front/art.h"
#include "play/play.h"
#include "hw.h"

#define FRONT(f) sp_far16(f, SP_BANK16(BANK_FRONT))
#define PLAY(f)  sp_far16(f, SP_BANK16(BANK_PLAY))

uint8_t load_buffer[256];
uint8_t new_level, out_of_time, controls, first_level;
uint8_t play_keys[5];

/* The tilemap is on top. It has the sides of the frame and the text, and it
 * hides what the scroll of Layer 2 brings outside the play area. */
static void picture_on(void)
{
    uint8_t row, col, *p = (uint8_t *)TILEMAP_AT;

    window(PAGE_TILEMAP);
    for (row = 0; row != 32; ++row)
        for (col = 0; col != 40; ++col) {
            *p++ = row >= 5 && row < 23 ? 0 : TILE_CLEAR;
            *p++ = 0;
        }
    for (row = 0; row != 18; ++row) {
        p = CELL(row + 1, 0);
        *p++ = TILE_SIDES + row;
        *p = 0x90;
        p = CELL(row + 1, 31);
        *p++ = TILE_SIDES + 18 + row;
        *p = 0x90;
    }
    ZXN_WRITE_REG(REG_LAYER_2_RAM_BANK, BANK_LAYER2);
    ZXN_WRITE_REG(REG_LAYER_2_OFFSET_Y, 0);
    ZXN_WRITE_REG(REG_LAYER_2_OFFSET_X, 0);
    sp_l2_mode_set(SP_L2_MODE_320, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    ZXN_WRITE_REG(REG_TILEMAP_BASE_ADDRESS, 0x80);
    ZXN_WRITE_REG(REG_TILE_DEFINITIONS_BASE_ADDRESS, 0x80 | (TILES_AT - TILEMAP_AT) >> 8);
    sp_tmap_transparency_set(15);
    sp_tmap_clip_set(0, 159, 0, 255);
    ZXN_WRITE_REG(REG_TILEMAP_CONTROL, 0x80);
    sp_spr_transparency_set(0);
    sp_spr_clip_set(20, 139, 40, 183);
    /* Tilemap, sprites, Layer 2. The lowest sprite is on top. */
    sp_spr_layers_set(0x40 | 0x20 | 0x10 | 0x02 | 0x01);
    sp_l2_show();
}

static void game(void)
{
    uint8_t result;

    lives = 4;
    score[0] = score[1] = score[2] = 0;
    for (;;) {
        PLAY(play_level);
        new_level = 1;
        for (;;) {
            FRONT(front_level);
            new_level = 0;
            result = (uint8_t)(uint16_t)PLAY(play_life);
            if (result == PLAY_QUIT)
                return;
            if (result == PASS_WON)
                break;
            out_of_time = !clock;
            if (out_of_time || !--lives) {
                FRONT(front_over);
                return;
            }
            clock_bonus();
        }
        FRONT(front_bonus);
        if (++level == *(uint8_t *)0x6100)
            level = 0;
    }
}

int main(void)
{
    uint8_t n;

    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    n = (uint8_t)(uint16_t)FRONT(front_load);
    if (n != SPO_OK) {
        zx_border(2);
        for (;;)
            ;
    }
    zx_border(0);
    PLAY(play_init);
    ZXN_WRITE_REG(0x69, 0);        /* no picture while its colours change */
    PLAY(play_level);
    picture_on();
    hw_start();
    for (;;) {
        FRONT(front_title);
        game();
    }
}
