#ifndef ORIGINAL_H
#define ORIGINAL_H
#include "z80.h"
/* Loads the tape file `path`: its screen, then the program as the loader leaves
 * it. Returns 0, or -1 with a message. */
int original_load(z80_t *z, const char *path);
/* Runs until PC is `pc`, or for `limit` T-states. Returns 1 when it got there. */
int run_to(z80_t *z, uint16_t pc, long long limit);
/* Writes the picture as a PPM file. */
void screen_ppm(const z80_t *z, const char *path);
#endif
