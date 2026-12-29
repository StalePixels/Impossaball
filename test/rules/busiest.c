/* The most sprites, and the most different tiles, that a picture can need: every place of the ball
 * in every level, over the ways of the moving things and all flames.
 *   cc -o build/test/busiest test/rules/busiest.c src/rules/{rules,shared,scene}.c test/sim/{z80,original}.c
 *   build/test/busiest original/IMPOSBAL.TAP */
#include <stdio.h>
#include <string.h>
#include "../sim/original.h"
#include "../../src/rules/rules.h"
#include "../../src/rules/scene.h"
#include "../../src/play/play.h"
#include "../../src/play/pictures.h"

uint8_t *orig_mem;

int main(int argc, char **argv)
{
    static z80_t z;
    static uint8_t used[400];
    int best = 0, best_tiles = 0, n, i, r, c, tile, x, sprites, tiles, turn, most_shapes = 0, line[160], y, k, best_line = 0;

    if (argc != 2 || original_load(&z, argv[1])) return 2;
    orig_mem = z.mem; lives = 4;
    rules_reset(); scene_init();
    for (level = 0; level < 8; ++level) {
        level_restore(); level_begin(); life_begin();
        for (turn = 0; turn < 40; ++turn) {
            for (n = 0; n < 5; ++n) { ball.x = -90; ball.depth = 32; life_begin(); rules_pass(); }
            for (n = -60; n < 1024; n += 2) {
                ball.x = n; ball.depth = 57; ball.height = 30;
                scene_still(); scene_make(0);
                memset(used, 0, sizeof used); memset(line, 0, sizeof line);
                sprites = tiles = 0;
                for (i = 0; i < shape_count; ++i) {
                    const picture_t *p = pictures + shapes[i].pic;
                    int repeat = shapes[i].pic == PIC_NEAR ? 8 : shapes[i].pic == PIC_FAR ? 4 : 1;
                    y = shapes[i].y;
                    while (repeat--) for (r = 0, tile = p->tile; r < p->rows; ++r, y += 16) for (c = 0; c < p->cols; ++c, ++tile) {
                        x = shapes[i].x + 32 + 16 * c;
                        if (x <= 24 || x >= 280) continue;
                        ++sprites; tiles += !used[tile]; used[tile] = 1;
                        for (k = 0; k < 16; ++k) if (y + k >= 0 && y + k < 160) ++line[y + k];
                    }
                }
                for (k = 0; k < 160; ++k) if (line[k] > best_line) best_line = line[k];
                if (shape_count > most_shapes) most_shapes = shape_count;
                if (sprites > best) { best = sprites; printf("level %d, x %d: %d sprites in %d shapes, %d tiles\n", level, n, sprites, shape_count, tiles); }
                if (tiles > best_tiles) best_tiles = tiles;
            }
        }
    }
    printf("at most %d sprites, %d different tiles, %d shapes, %d sprites on one line\n", best, best_tiles, most_shapes, best_line);
    return best > 128 || best_tiles > 128;
}
