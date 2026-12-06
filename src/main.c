/* SPDX-License-Identifier: GPL-3.0-only */
/* main.c -- Kakuro for the Game Boy: start-up and the screens. */
#include <gb/gb.h>
#include "main.h"
#include "banks.h"
#include "clock.h"
#include "game.h"
#include "gfx.h"
#include "menu.h"
#include "save.h"
#include "sound.h"
#include "video.h"

uint16_t current;
uint8_t screen = SCREEN_SPLASH;

void main(void)
{
    DISPLAY_OFF;
    video_init();
    BGP_REG = PAL_NORMAL;
    OBP0_REG = PAL_SPRITE;
    OBP1_REG = PAL_INVERT;
    SWITCH_ROM(BANK_MENU);
    set_sprite_data(0, SPRITE_TILE_COUNT, sprite_tiles);
    sound_init();
    save_init();                            /* after sound_init(): with interrupts on */
    music_enable(0);                       /* the intro starts it with its fade-in */
    clock_init();
    current = kept != KEPT_NONE ? kept : 0;     /* the menus open at the kept puzzle */

    for (;;) {
        switch (screen) {
        case SCREEN_SPLASH: screen = splash_screen(); break;
        case SCREEN_TITLE:  screen = title_screen(); break;
        case SCREEN_GRID:   screen = grid_screen(); break;
        case SCREEN_STATS:  screen = stats_screen(); break;
        case SCREEN_ABOUT:  screen = about_screen(); break;
        default:            screen = game_play(); break;
        }
    }
}
