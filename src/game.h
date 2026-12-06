/* SPDX-License-Identifier: GPL-3.0-only */
/* game.h -- playing a puzzle. */
#ifndef GAME_H
#define GAME_H

#include <gb/gb.h>                          /* BANKED */
#include <stdint.h>

/* Plays puzzle `current`, from where it was left if it is the kept one
 * (save.h); returns the next screen: SCREEN_GAME for the next puzzle
 * (current is advanced) or SCREEN_GRID (solved, or quit: it stays kept). */
uint8_t game_play(void) BANKED;

#endif
