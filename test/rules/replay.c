/* Reads what the Next did, from the "pass" lines of test/next/stage.lua, does the same passes
 * with the rules on this computer, and compares.
 *   replay TAPE LEVEL LOG
 * Each line has: input:3 ball:4 vel_along:1 vel_depth:1 events:1 clock:2 score:3 cylinders:1
 * dying:1 won:1 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sim/original.h"
#include "../../src/rules/rules.h"

uint8_t *orig_mem;

int main(int argc, char **argv)
{
    static z80_t z;
    char line[400], *p;
    int v[18], n, passes = 0, ended = PASS_ON;
    FILE *f;

    if (argc != 4 || original_load(&z, argv[1]) || !(f = fopen(argv[3], "r"))) return 2;
    orig_mem = z.mem;
    level = atoi(argv[2]); lives = 4;
    rules_reset(); level_restore(); level_begin(); life_begin();
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "log pass ", 9)) continue;
        for (p = line; *p; ++p) if (*p == '|') *p = ' ';
        p = strchr(line + 9, ' ');
        for (n = 0; n < 18; ++n) v[n] = strtol(p, &p, 16);
        if (ended == PASS_LOST) { --lives; clock_bonus(); life_begin(); ended = PASS_ON; }
        input.along = v[0]; input.away = v[1]; input.fire = v[2];
        ended = rules_pass();
        if (ended != PASS_ON) {             /* the Next does not log a last pass */
            --lives; clock_bonus(); life_begin();
            input.along = v[0]; input.away = v[1]; input.fire = v[2];
            ended = rules_pass();
        }
        ++passes;
        if ((uint8_t)ball.x != v[3] || (uint8_t)(ball.x >> 8) != v[4] || ball.depth != v[5] || ball.height != v[6] ||
            (uint8_t)vel_along != v[7] || (uint8_t)vel_depth != v[8] || events != v[9] || clock != (v[10] | v[11] << 8) ||
            score[0] != v[12] || score[1] != v[13] || score[2] != v[14] || cylinders != v[15] || dying != v[16] || won != v[17]) {
            printf("pass %d is different: here x %d depth %d height %d, clock %x, score %02x%02x; there: %s", passes, ball.x, ball.depth,
                   ball.height, clock, score[1], score[0], line);
            return 1;
        }
    }
    printf("%d passes on the Next are the same, to x %d\n", passes, ball.x);
    return passes ? 0 : 1;
}
