/* SPDX-License-Identifier: GPL-3.0-only */
/* main.h -- the screens and the puzzle being chosen or played. */
#ifndef MAIN_H
#define MAIN_H

#include <stdint.h>

enum { SCREEN_SPLASH, SCREEN_TITLE, SCREEN_GRID, SCREEN_GAME, SCREEN_STATS, SCREEN_ABOUT };

extern uint8_t screen;                       /* the one shown */

extern uint16_t current;                     /* the puzzle (0-based) */

#endif
