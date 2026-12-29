/* Plays the original in the simulator and the rules of this game with the same
 * keys, and compares the state after each pass.
 *   compare TAPE LEVEL PASSES SEED                                          */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sim/original.h"
#include "../../src/rules/rules.h"

uint8_t *orig_mem;
static z80_t z;
static uint8_t mine[65536];
static long passes, lives_lost, levels_won, squashes, bonuses, solids, slow;

#define LOOP 0xA10E
static int16_t w(uint16_t a) { return (int16_t)(z.mem[a] | z.mem[a + 1] << 8); }

static int check(const char *what, long his, long ours)
{
    if (his == ours) return 0;
    printf("pass %ld level %d: %s is %ld, the original has %ld\n", passes, level, what, ours, his);
    return 1;
}
static int differs(void)
{
    int bad = 0, i;
    bad |= check("x", w(0xFD18), ball.x);
    bad |= check("depth", z.mem[0xFD1A], ball.depth);
    bad |= check("height", z.mem[0xFD1B], ball.height);
    bad |= check("velocity along", (int8_t)z.mem[0xFD1C], vel_along);
    bad |= check("velocity in depth", (int8_t)z.mem[0xFD1D], vel_depth);
    bad |= check("bounce", z.mem[0xFD26], bounce_at);
    bad |= check("bounce level", z.mem[0xFD2A], bounce_level);
    bad |= check("events", z.mem[0xFD48], events);
    bad |= check("push", (int8_t)z.mem[0xFD47], pushed);
    bad |= check("dying", z.mem[0xFD68], dying);
    bad |= check("won", z.mem[0xFD69], won);
    bad |= check("burst", z.mem[0x86E1], burst);
    bad |= check("no control", z.mem[0x8A4F], no_control);
    bad |= check("clock on", z.mem[0xFD5D], clock_on);
    bad |= check("clock", w(0x9266), (int16_t)clock);
    bad |= check("clock count", z.mem[0x933C], clock_count);
    bad |= check("lives", z.mem[0xFD6E], lives);
    bad |= check("cylinders", z.mem[0x9272], cylinders);
    bad |= check("squash", w(0xFD49) != 0, squash_on);
    bad |= check("flash", z.mem[0xFD65] != 0, flash);
    bad |= check("flame", z.mem[0x9BFA], flame_type);
    for (i = 0; i < 3; ++i) bad |= check("score", z.mem[0x926C + i], score[i]);
    for (i = 0x6100; i < 0x6A00; ++i)
        if (z.mem[i] != mine[i]) { printf("at 0x%04X: ", i); bad |= check("level data", z.mem[i], mine[i]); }
    return bad;
}
static void set_place(int16_t x, int depth, int height)
{
    z.mem[0xFD18] = x; z.mem[0xFD19] = x >> 8;
    ball.x = x;
    best_x = x < 0 ? 0 : x;                     /* a jump gives no points */
    z.mem[0xFD66] = best_x; z.mem[0xFD67] = best_x >> 8;
    if (!depth) return;
    z.mem[0xFD1A] = depth; z.mem[0xFD1B] = height;
    ball.depth = depth; ball.height = height;
}
static void keys(void)
{
    memset(z.keys, 0, sizeof z.keys);
    if (input.along < 0) z.keys[5] |= 2;
    if (input.along > 0) z.keys[5] |= 1;
    if (input.away > 0) z.keys[2] |= 1;
    if (input.away < 0) z.keys[1] |= 2;
    if (input.fire) z.keys[7] |= 4;
}
static int to_play(void)            /* press fire until play starts */
{
    int i;
    memset(z.keys, 0, sizeof z.keys);
    for (i = 0; i < 400; ++i) {
        z.keys[7] = i & 1 ? 4 : 0;
        if (run_to(&z, LOOP, 1000000)) { memset(z.keys, 0, sizeof z.keys); return 1; }
    }
    return 0;
}
int main(int argc, char **argv)
{
    static z80_t start;
    long n; int r, hold = 0;
    long long t;

    if (argc != 5 || original_load(&z, argv[1])) return 2;
    orig_mem = mine;
    memcpy(mine, z.mem, sizeof mine);
    level = atoi(argv[2]); n = atol(argv[3]); srand(atoi(argv[4]));
    z.mem[0xA082] = level;
    if (!to_play()) { printf("the original does not start\n"); return 2; }
    start = z;
    rules_reset();
restart:
    z = start;
    memcpy(mine + 0x6100, z.mem + 0x6100, 0x900);
    flash = 0; clock_count = 5; flame_type = T_FLAME1; rules_reset();
    lives = 4; memset(score, 0, sizeof score);
    level_restore(); level_begin(); life_begin(); pushed = 0;
    if (differs()) return 1;
    while (passes < n) {
        if (!hold--) {
            hold = rand() % 12;
            input.along = rand() % 5 < 3 ? 1 : rand() % 3 - 1;
            input.away = rand() % 3 - 1;
            input.fire = rand() % 3 == 0;
        }
        if (!dying && !won && rand() % 60 == 0)
            set_place(rand() % (level_length * 256 + 60) - 100, rand() % 52 + 6, rand() % 52 + 6);
        if (rand() % 1500 == 0) cylinders = z.mem[0x9272] = 0;
        if (rand() % 3000 == 0) { clock = 0x0003; z.mem[0x9266] = 3; z.mem[0x9267] = 0; }
        if (rand() % 400 == 0) { score[1] = z.mem[0x926D] = 0x49; score[0] = z.mem[0x926C] = 0x90; }
        keys();
        t = z.t;
        if (getenv("SHOW")) printf("%ld: x %d d %d h %d v %d %d %d near %d in %d %d %d frozen %d\n", passes, ball.x, ball.depth, ball.height, vel_along, vel_depth, vel_height, near_count, input.along, input.away, input.fire, no_control);
        r = rules_pass();
        ++passes;
        squashes += !!(events & EV_SQUASH); bonuses += !!(events & EV_BONUS); solids += !!(events & EV_SOLID);
        if (r == PASS_WON) { ++levels_won; goto restart; }
        if (r == PASS_LOST) {
            ++lives_lost;
            if (!clock || lives == 1) goto restart;
            --lives; clock_bonus(); life_begin();
            pushed = (int8_t)z.mem[0xFD47];
            if (!to_play()) { printf("no new life\n"); return 1; }
            pushed = (int8_t)z.mem[0xFD47];
        } else {
            if (!run_to(&z, LOOP, 4000000)) { printf("pass %ld: the original has left the game, at %04X, sp %04X\n", passes, z.pc, z.sp); return 1; }
            if ((z.t - t) > 5.5 * FRAME_T) ++slow;
        }
        if (differs()) return 1;
    }
    printf("level %d: %ld passes agree. %ld lives lost, %ld levels won, %ld cylinders, %ld discs, %ld solid; %ld passes over 5 frames\n",
           level, passes, lives_lost, levels_won, squashes, bonuses, solids, slow);
    return 0;
}
