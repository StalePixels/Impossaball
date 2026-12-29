/* The changes of the original's speaker, in T-states.
 *   speaker TAPE tune BEATS     from the start of the title tune
 *   speaker TAPE NOTE           one note of the play, a byte in hexadecimal */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "original.h"

static long long from;
static int now = -1;

static void out(long long t, uint16_t port, uint8_t v)
{
    if (port & 1 || (v & 0x10) == now) return;
    now = v & 0x10;
    printf("%lld %d\n", t - from, now >> 4);
}

int main(int argc, char **argv)
{
    static z80_t z;
    int n;

    if (argc < 3 || original_load(&z, argv[1])) return 2;
    if (!strcmp(argv[2], "tune")) {
        run_to(&z, 0xA047, 900000000LL);
        from = z.t; now = 0; z.out = out;
        for (n = 2 * atoi(argv[3]); n; --n) run_to(&z, 0xA068, 9000000);
        return 0;
    }
    run_to(&z, 0x8DB7, 900000000LL);
    z.iff = 0;
    z.mem[0xFD34] = 0; z.mem[0xFD35] = 0; z.mem[0xFD36] = 0x5C; z.mem[0xFD37] = 2; z.mem[0xFD33] = 0;
    z.mem[0x5C00] = strtol(argv[2], 0, 16);
    z.mem[0x5C10] = 0x76; z.sp -= 2; z.mem[z.sp] = 0x10; z.mem[z.sp + 1] = 0x5C;
    z.pc = 0x9FAC; from = z.t; now = 0; z.out = out;
    run_to(&z, 0x5C10, 9000000);
    printf("%lld end\n", z.t - from);
    return 0;
}
