/* SPDX-License-Identifier: GPL-3.0-only */
/* banks.h -- what lives in which ROM bank.
 *
 * The game runs on the ATF1502AS flash cartridge as an MBC1 cartridge of
 * 128 KiB: bank 0 (0x0000-0x3FFF) always, one of banks 1-7 at
 * 0x4000-0x7FFF, chosen with a write to 0x2000.
 *
 * Bank 0 holds the code that runs every frame and on interrupts (clock,
 * sound, wave) with the data they read, so an interrupt never depends on
 * the bank selected. A banked module sits in the bank of the data it uses;
 * bank 0 code that reads banked data switches to its bank and back to
 * CURRENT_BANK, the caller's.
 */
#ifndef BANKS_H
#define BANKS_H

#define BANK_GAME    1      /* game.c: the course of a puzzle */
#define BANK_PANEL   2      /* panel.c and the game's tiles and fonts (gfx_game.c) */
#define BANK_MENU    3      /* menu.c and the menus' graphics (gfx_menu.c) */
#define BANK_PUZZLES 4      /* the puzzles (puzzle_data.c) */
#define BANK_SAVE    7      /* odd, as the flash's unlock needs: its top 8 KiB */

#endif
