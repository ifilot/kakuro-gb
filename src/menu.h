/* SPDX-License-Identifier: GPL-3.0-only */
/* menu.h -- start screen, title, puzzle choice, statistics and about.
 * Each returns the next screen. */
#ifndef MENU_H
#define MENU_H

#include <gb/gb.h>                          /* BANKED */
#include <stdint.h>

uint8_t splash_screen(void) BANKED;         /* at power-on */
uint8_t title_screen(void) BANKED;          /* the logo and the groups */
uint8_t grid_screen(void) BANKED;
uint8_t stats_screen(void) BANKED;
uint8_t about_screen(void) BANKED;

#endif
