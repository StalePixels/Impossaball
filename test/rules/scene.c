/* Plays the original in the simulator and the rules of this game with the same
 * keys, and compares the state after each pass.
 * Then it compares where the original draws each picture with the shapes of the
 * scene, and writes the time of each pass.
 *   scene TAPE LEVEL PASSES SEED [TIMES]                                    */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sim/original.h"
#include "../../src/rules/rules.h"
#include "../../src/rules/scene.h"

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

/* What the original draws in this pass, from its calls of the routine at 0x8995
 * that turns a place into an address. */
static struct { int pic, x, y; } drawn[99];
static int drawn_count;
static FILE *times;
static long long released, busy;
static long lines[5], groups, posts[5];
static long same, wrong, his_frames, our_frames;
static int note, was_note, is_near, was_near, is_hit, was_hit, his_looks, was_looks, was_dying;

/* The floor. Row n has one period of 32 + n pixels, from bit 72 of the original's line, and
 * moves to the left by floor_phase * (32 + n) / 256, as view_make and the copper have it. The edge
 * is row 32. */
static int bit(uint16_t at, int n) { return z.mem[(uint16_t)(at + (n >> 3))] >> (7 - (n & 7)) & 1; }
static int floor_bad;
static uint8_t floor_at;

static void floor_check(void)
{
    int row, x, line, side, want, shift;
    for (row = 0; row < 32; ++row) {
        shift = (floor_at * (32 + row) + 255) >> 8;
        for (side = 0; side < 2; ++side) {
            line = side ? 96 + row : 31 - row;
            for (x = 0; x < 240; ++x) {
                want = bit(0x6C00 + 40 * row + 9, (x + shift) % (32 + row));
                if (bit(0xEA04 + 33 * line, x) != want) { floor_bad = 1 + row; return; }
            }
        }
    }
}
static void edge_check(void)
{
    int x, shift = (floor_at * 64 + 255) >> 8;
    for (x = 0; x < 240; ++x)
        if (bit(0x4021, x) != bit(0x81C5, (x + shift) % 64) || bit(0x5741, x) != bit(0x81C5, (x + shift) % 64)) { floor_bad = 33; return; }
}

static int watch(long long limit)
{
    long long end = z.t + limit;
    int pic, i, ix;
    uint16_t from;

    drawn_count = 0; memset(lines, 0, sizeof lines); groups = 0; memset(posts, 0, sizeof posts);
    do {
        if (z.pc == 0x8026 && !z.halted) busy = z.t - released;
        if (z.pc == 0x8027) {
            released = z.t;
            was_note = note; was_near = is_near; was_hit = is_hit; was_looks = his_looks; was_dying = z.mem[0xFD68];
            note = z.mem[0xFD34] == 255 ? 0 : z.mem[(uint16_t)w(0xFD35)];
        }
        if (z.pc == 0x8B7C) his_looks = 0;
        if (z.pc == 0x9855) ++his_looks;
        if (z.pc == 0x9DCD) his_looks = 100;
        if (z.pc == 0x987B) { is_near = z.mem[0xFC44]; is_hit = z.mem[0xFD48] & 31; }
        if (z.pc == 0x9CDB) { ++posts[z.mem[0x9CC4] ? 1 : 0]; posts[2] += z.b; }
        if (z.pc == 0x963D) ++posts[3];
        if (z.pc == 0x8372) ++posts[4];
        if (z.pc == 0x85A7) { lines[0] += 1; groups += z.mem[z.ix]; i = z.mem[z.ix + 4] | z.mem[z.ix + 5] << 8;
            for (pic = 0; pic < z.mem[z.ix]; ++pic) lines[z.a] += z.mem[i + pic]; }
        if (z.pc == 0xA117) floor_check();
        if (z.pc == 0x816C) edge_check();
        if (z.pc == 0x8995) {
            from = w(z.sp);
            pic = -1;
            if (from == 0x8564) {
                ix = (z.ix - 0xE66A) / 7;
                pic = ix >= 48 && z.mem[0xFD65] && z.mem[z.ix + 6] < 0x1B ? ix + PIC_OTHER - 48 : ix;
            }
            else if (from == 0x8705) {
                i = z.mem[0x8695 + z.mem[0xFD1A]] - 5;
                if (z.mem[0x86E1] == 1 || z.mem[0x86E1] == 2) i -= 4 * z.mem[0x86E1];
                pic = z.mem[0x86E1] == 4 ? -1 : PIC_BALL + i;
            }
            else if (from == 0x87AE) pic = PIC_SHADOW + z.c;    /* checked by place */
            else if (from == 0x9D29) pic = z.mem[0x9CC4] ? PIC_NEAR : PIC_FAR;
            i = (int16_t)(z.h << 8 | z.l);
            if (pic >= 0 && i >= -15 && i < 0xF7) {
                drawn[drawn_count].pic = pic;
                drawn[drawn_count].x = i;
                drawn[drawn_count++].y = z.a;
            }
        }
        z80_step(&z);
    } while (z.pc != LOOP && z.t < end);
    return z.pc == LOOP;
}
static int scene_differs(void)
{
    int i, k = 0, j, x;
    if (floor_bad) { printf("pass %ld level %d: floor row %d is in another place, phase %d, x %d\n", passes, level, floor_bad - 1, floor_at, ball.x); return 1; }
    for (i = 0; i < drawn_count; ++i) {
        x = drawn[i].x;
        if (drawn[i].pic >= PIC_SHADOW && drawn[i].pic < PIC_FAR) {
            for (j = 0; j < shape_count && (shapes[j].pic < PIC_SHADOW || shapes[j].pic >= PIC_FAR); ++j) ;
            if (j == shape_count || shapes[j].y != (uint8_t)(drawn[i].y + 2) || (shapes[j].x != x - 8 && shapes[j].x != x - 16)) {
                printf("pass %ld level %d: the shadow is wrong\n", passes, level); return 1;
            }
            continue;
        }
        if (drawn[i].pic >= PIC_BALL + 12 && drawn[i].pic < PIC_SHADOW) x -= 8;
        for (; k < shape_count; ++k)
            if (shapes[k].pic == drawn[i].pic && shapes[k].x == x && shapes[k].y == (uint8_t)drawn[i].y) break;
        if (k++ >= shape_count) {
            printf("pass %ld level %d: picture %d at %d,%d is not in the scene\n", passes, level, drawn[i].pic, x, drawn[i].y);
            for (j = 0; j < shape_count; ++j) printf(" %d at %d,%d;", shapes[j].pic, shapes[j].x, shapes[j].y);
            printf("\nthe original:");
            for (j = 0; j < drawn_count; ++j) printf(" %d at %d,%d;", drawn[j].pic, drawn[j].x, drawn[j].y);
            puts("");
            return 1;
        }
    }
    return 0;
}
int main(int argc, char **argv)
{
    static z80_t start;
    int most = 0, i, last_guess = 0;
    long n; int r, hold = 0;
    long long t;

    if (argc < 5 || original_load(&z, argv[1])) return 2;
    orig_mem = mine;
    memcpy(mine, z.mem, sizeof mine);
    if (argc > 5) times = fopen(argv[5], "w");
    scene_init();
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
            set_place(((rand() % (level_length * 256 + 60) - 100 - ball.x) & ~31) + ball.x, rand() % 52 + 6, rand() % 52 + 6);
        if (rand() % 1500 == 0) cylinders = z.mem[0x9272] = 0;
        if (rand() % 3000 == 0) { clock = 0x0003; z.mem[0x9266] = 3; z.mem[0x9267] = 0; }
        if (rand() % 400 == 0) { score[1] = z.mem[0x926D] = 0x49; score[0] = z.mem[0x926C] = 0x90; }
        keys();
        t = z.t;
        if (getenv("SHOW")) printf("%ld: x %d d %d h %d v %d %d %d near %d in %d %d %d frozen %d\n", passes, ball.x, ball.depth, ball.height, vel_along, vel_depth, vel_height, near_count, input.along, input.away, input.fire, no_control);
        scene_still();
        scene_make(0);
        floor_at = floor_phase; floor_bad = 0;
        if (shape_count > most) most = shape_count;
        if (times && passes > 1)
            fprintf(times, "%lld %ld %ld %ld %ld %ld %d %d %d %d %d %d %d %ld %ld %ld %ld %ld\n", busy, lines[0], lines[2], lines[3], lines[4], groups,
                    was_near, was_note, z.mem[0x8695 + ball.depth], level, was_hit, was_looks, was_dying, posts[0], posts[1], posts[2], posts[3], posts[4]);
        r = rules_pass();
        scene_passed();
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
            if (!watch(4000000)) { printf("pass %ld: the original has left the game, at %04X, sp %04X\n", passes, z.pc, z.sp); return 1; }
            if ((z.t - t) > 5.5 * FRAME_T) ++slow;
        }
        if (r == PASS_ON && scene_differs()) return 1;
        if (last_guess && r == PASS_ON) {
            i = (busy + FRAME_T - 1) / FRAME_T;
            his_frames += i; our_frames += last_guess;
            if (i == last_guess) ++same; else ++wrong;
        }
        last_guess = r == PASS_ON ? pass_frames(note) : 0;
        if (differs()) return 1;
    }
    printf("time: %ld passes have the same frames, %ld have others; frames %ld, the original %ld. ", same, wrong, our_frames, his_frames);
    printf("level %d: %ld scenes agree, with %d shapes at most. %ld lives lost, %ld levels won, %ld cylinders, %ld discs, %ld solid; %ld passes over 5 frames\n",
           level, passes, most, lives_lost, levels_won, squashes, bonuses, solids, slow);
    return 0;
}
