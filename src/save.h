/* SPDX-License-Identifier: GPL-3.0-only */
/* save.h -- what the game keeps: the best time of every puzzle, the puzzle
 * left unsolved (its digits and clock) and whether the music plays.
 *
 * All of it lives in work RAM. On the ATF1502 flash cartridge it is also
 * kept in the flash (save.c), and comes back at power-on; elsewhere (an
 * emulator, the browser) it lasts until switching off. */
#ifndef SAVE_H
#define SAVE_H

#include <stdint.h>

#ifndef SAVE_PUZZLES
#include "puzzles.h"
#define SAVE_PUZZLES PUZZLE_COUNT
#endif

#define KEPT_NONE   0xFFFFu
#define KEPT_DIGITS 25                      /* the 7 x 7 inner cells, a nibble each */

extern uint8_t save_on;                     /* 1: kept in the cartridge's flash */
extern uint16_t best_times[SAVE_PUZZLES];   /* seconds, 0 = not solved */
extern uint16_t kept;                       /* the puzzle left unsolved, or KEPT_NONE */
extern uint16_t kept_clock;
/* Inner cell j = (r - 1) * (n - 1) + c - 1 (r, c >= 1): its digit in the
 * high nibble of byte j / 2 for an even j, in the low nibble for an odd
 * one; 0 for no digit and for a given one. */
extern uint8_t kept_digits[KEPT_DIGITS];
extern uint8_t music_on;

void save_init(void);                       /* at power-on, with interrupts on */

uint16_t best_time(uint16_t k);
uint16_t best_solved(uint16_t first, uint16_t count);    /* how many of these are solved */
void save_best(uint16_t k, uint16_t seconds);

/* The puzzle being played changes. save_game() keeps puzzle k anew, from
 * kept_digits as the caller filled them in; save_cell() changes one digit
 * of the kept puzzle; save_end() forgets it. */
void save_game(uint16_t k, uint16_t clock);
void save_cell(uint8_t j, uint8_t digit, uint16_t clock);
void save_clock(uint16_t clock);
void save_end(void);

void save_music(uint8_t on);

/* At a quiet moment (the screen off): tidies the flash up if it is nearly
 * full, which takes some frames, so that a change in play need not. */
void save_tidy(void);

#endif
