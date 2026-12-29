#include <stdio.h>
#include <string.h>
#include "original.h"

int original_load(z80_t *z, const char *path)
{
    static uint8_t d[45993];
    FILE *f = fopen(path, "rb");
    if (!f || fread(d, 1, sizeof d, f) != sizeof d) { fprintf(stderr, "cannot read %s\n", path); if (f) fclose(f); return -1; }
    fclose(f);
    memset(z, 0, sizeof *z);
    memcpy(z->mem + 0x4000, d + 125, 6912);
    memcpy(z->mem + 0x6400, d + 7062, 38930);
    z->sp = 0x63F0; z->im = 1; z->frame = 0;
    z->mem[0x5C00] = 0x76;                      /* where the first call returns */
    z->sp -= 2; z->mem[z->sp] = 0; z->mem[z->sp + 1] = 0x5C;
    z->pc = 0x6400;                             /* unpacks the panel */
    if (!run_to(z, 0x5C00, 10000000)) { fprintf(stderr, "the panel does not unpack\n"); return -1; }
    z->iff = 0; z->pc = 0xFC00;
    return run_to(z, 0x8000, 10000000) ? 0 : -1;
}
int run_to(z80_t *z, uint16_t pc, long long limit)
{
    long long end = z->t + limit;
    do z80_step(z); while (z->pc != pc && z->t < end);
    return z->pc == pc;
}
void screen_ppm(const z80_t *z, const char *path)
{
    FILE *f = fopen(path, "wb");
    int x, y, k;
    fprintf(f, "P6 256 192 255\n");
    for (y = 0; y < 192; y++) for (x = 0; x < 256; x++) {
        uint8_t v = z->mem[0x4000 | (y & 192) << 5 | (y & 7) << 8 | (y & 56) << 2 | x >> 3];
        uint8_t a = z->mem[0x5800 + (y >> 3) * 32 + (x >> 3)];
        int c = v >> (7 - (x & 7)) & 1 ? a & 7 : a >> 3 & 7, l = a & 64 ? 255 : 205;
        for (k = 1; k >= 0; k--) fputc(c >> k & 1 ? l : 0, f), k == 1 ? fputc(c >> 2 & 1 ? l : 0, f) : 0;
    }
    fclose(f);
}
