/* The original's data in RAM. An address is the one that the original runs at.
 * On the Next, page 11 at 0x6000 has the parts below. front_load in
 * src/front/load.c fills it. A test on another machine sets orig_mem.
 *
 *   LEVEL  0x6100-0x69FF  the levels, at their own address
 *   TABLE  0x8A00-0x9AFF  what the rules read, 0x1F00 lower
 *   BALL   0x8677-0x8937  sizes of the ball and the perspective
 *   THING  0xE602-0xE9F5  which picture a thing has, and where it stands
 *   NOTE   0x9E26-0x9FAB  the sounds and the pitches
 *   TUNE   0x5B00-0x5BC4  the title tune
 *   FLAME  0x9BFB-0x9C02  the kinds of a flame in turn
 * BALL, NOTE, TUNE and FLAME are in parts of TABLE that have nothing for the rules. */
#ifndef ORIG_H
#define ORIG_H

#include <stdint.h>

#ifdef __SDCC
#define ORIG_LEVEL(a) ((uint8_t *)(a))
#define ORIG_TABLE(a) ((uint8_t *)((a) - 0x1F00))
#define ORIG_BALL(a)  ((uint8_t *)((a) - 0x1B00))
#define ORIG_THING(a) ((uint8_t *)((a) - 0x6A00))
#define ORIG_NOTE(a)  ((uint8_t *)((a) - 0x2E00))
#define ORIG_TUNE(a)  ((uint8_t *)((a) + 0x1700))
#define ORIG_FLAME(a) ((uint8_t *)((a) - 0x2A40))
#else
extern uint8_t *orig_mem;
#define ORIG_LEVEL(a) (orig_mem + (a))
#define ORIG_TABLE(a) (orig_mem + (a))
#define ORIG_BALL(a)  (orig_mem + (a))
#define ORIG_THING(a) (orig_mem + (a))
#define ORIG_FLAME(a) (orig_mem + (a))
#endif

#endif
