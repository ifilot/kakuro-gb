/* SPDX-License-Identifier: GPL-3.0-only */
/* menu.c -- the screens around the game: the start screen, the title with
 * the groups to choose from (and, scrolled down, statistics and about), the
 * puzzles of a group, the statistics and the about screen.
 *
 * They look like the board: black, with white cells and sums. Cells and
 * texts are drawn on canvases (canvas.c), each in tiles of its own, once
 * (that takes frames); the choice has the board's cursor, sprites 0-3, that
 * steps a dot inwards every half second. */
#pragma bank 3                              /* BANK_MENU: with its graphics, banks.h */
#include <gb/gb.h>
#include <gbdk/zx0decompress.h>
#include <string.h>
#include "menu.h"
#include "main.h"
#include "canvas.h"
#include "gfx.h"
#include "input.h"
#include "puzzle.h"
#include "puzzles.h"
#include "save.h"
#include "sound.h"
#include "version.h"
#include "video.h"

#define PREVIEW_REST 8                      /* frames before the puzzle's details are drawn */
#define SCROLL_STEP  4                      /* dots a frame */

static char text[24];
static uint8_t br_x, br_y, br_w, br_h, br_on, pulse;
static uint8_t scroll, scroll_to;           /* the background's, in dots down */

static void brackets_place(void)
{
    uint8_t p = (pulse & 0x20) ? 1 : 0;
    if (!br_on)
        return;
    uint8_t x0 = br_x + 8 + p, x1 = br_x + br_w - p;
    uint8_t y0 = br_y + 16 + p - scroll, y1 = br_y + br_h + 8 - p - scroll;
    move_sprite(0, x0, y0);
    move_sprite(1, x1, y0);
    move_sprite(2, x0, y1);
    move_sprite(3, x1, y1);
}

/* The cursor around w x h dots from map dot (x, y). */
static void brackets(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    br_x = x;
    br_y = y;
    br_w = w;
    br_h = h;
    br_on = 1;
    brackets_place();
}

static void menu_begin(void)
{
    uint8_t k;
    screen_off();
    video_palettes(0, 0);
    vram_tiles(0, MENU_TILE_COUNT, menu_tiles);
    fill_bkg_rect(0, 0, 32, 32, M_BLACK);
    attr_bkg(0, 0, 32, 32, CPAL_PAPER);
    scroll = scroll_to = 0;
    move_bkg(0, 0);
    move_win(7, 144);
    for (k = 0; k < 40; k++)
        hide_sprite(k);
    br_on = 0;
    for (k = 0; k < 4; k++) {
        set_sprite_tile(k, S_CORNER);
        set_sprite_prop(k, (k & 1 ? S_FLIPX : 0) | (k & 2 ? S_FLIPY : 0));
    }
    pulse = 0;
}

static void menu_end(void)
{
    screen_on();
    input_flush();
}

static void menu_frame(void)
{
    frame();
    input_update();
    if (scroll != scroll_to) {
        if (scroll < scroll_to)
            scroll += SCROLL_STEP;
        else
            scroll -= SCROLL_STEP;
        move_bkg(0, scroll);
        brackets_place();
    }
    if (!(++pulse & 0x1F))
        brackets_place();
}

/* The border with the logo, and a line under the logo in its last row. */
#define T_SUBTITLE M_FREE_TITLE             /* 10 tiles */
#define T_PAGE     (T_SUBTITLE + 10)        /* the rest of the page's tiles from here */

static void logo_frame(const char *subtitle)
{
    vram_tiles(M_LOGO, FRAME_TILE_COUNT, frame_tiles);
    set_bkg_tiles(0, 0, 20, 18, frame_map);
    attr_bkg(0, 0, LOGO_W, LOGO_H, CPAL_CLUE);
    canvas_begin(10, 1, C_BLACK);
    canvas_tiny((80 + 1 - canvas_tiny_width(subtitle)) / 2, 2, subtitle, C_LIGHT);
    canvas_show(T_SUBTITLE, 5, LOGO_H - 1);
    attr_bkg(5, LOGO_H - 1, 10, 1, CPAL_PAPER);
}

/* "33 OF 80 SOLVED" for count of total */
static char *put_solved(char *p, uint16_t count, uint16_t total)
{
    p = put_num(p, count, 0);
    p = put_str(p, " OF ");
    p = put_num(p, total, 0);
    return put_str(p, " SOLVED");
}

/* --- the start screen ----------------------------------------------------- */

/* The full-screen maple artwork uses its own tile bank and one palette.
 * The music begins as the prepared screen fades in. */
#define T_PRESS     SCENE_PRESS_FIRST

static void press_line(uint8_t on)
{
    uint8_t row[PRESS_W], k;
    for (k = 0; k < PRESS_W; k++)
        row[k] = on ? (uint8_t)(T_PRESS + k) : SCENE_BLANK;
    set_bkg_tiles(PRESS_X, PRESS_Y, PRESS_W, 1, row);
}

uint8_t splash_screen(void) BANKED
{
    uint8_t t = 0;

    menu_begin();
    video_palettes(scene_colours, 1);
    /* menu_begin() leaves the LCD off and VRAM bank 0 selected. Both
     * streams expand straight into VRAM; no artwork buffer is needed. */
    zx0_decompress((void *)scene_tiles_zx0, (void *)0x8800);
    zx0_decompress((void *)scene_map_zx0, (void *)0x9800);
    attr_bkg(0, 0, 20, 18, 0);
    canvas_begin(PRESS_W, 1, C_WHITE);
    canvas_text((PRESS_W * 8 - (11 * 8 - 3)) / 2, 0, "PRESS START", C_BLACK);
    canvas_show((uint8_t)T_PRESS, PRESS_X, PRESS_Y);
    music_enable(music_on);
    menu_end();

    for (;;) {
        menu_frame();
        t++;
        if (pressed & J_START) {
            sfx(SFX_SELECT);
            return SCREEN_TITLE;
        }
        if (!(t & 0x1F))
            press_line(!(t & 0x20));
    }
}

/* --- title ---------------------------------------------------------------- */

/* The logo in the border, and under it the groups: a size a row, with the
 * size as a board cell with a given digit at its start, then a card for
 * each difficulty (the fewer stars left). A card has the stars out of
 * MAX_STARS and the puzzles solved, as a number and a bar (light grey once
 * all are). The cards of a row share ROW_W tiles.
 *
 * Below the cards the page goes on past the screen's bottom, PAGE_DOWN
 * dots: STATISTICS and ABOUT, then the version and the number of puzzles.
 * On those the page scrolls up. */
#define ROW_X      1                        /* map tiles: the size's cell, 3 x 3 */
#define CARD_X     4                        /* the cards, 3 tiles high */
#define ROW_W      15
#define CARD_Y     6
#define CARD_ROWS  3                        /* sizes 6 to 8 */
#define ROW_CARDS  3                        /* at most */
#define ITEM_Y     16                       /* STATISTICS; ABOUT two rows down */
#define LINE_Y     20                       /* the bottom line; the border's bottom is row 21 */
#define PAGE_DOWN  32
#define T_CARDS    T_PAGE                   /* a row: 9 for its cell, 3 * ROW_W for its cards */
#define T_ITEMS    (T_CARDS + (9 + 3 * ROW_W) * CARD_ROWS)  /* 16 */
#define T_LINE     (T_ITEMS + 16)           /* 10 */
#define NO_CARD    0xFF

enum { ITEM_GROUPS, ITEM_STATS, ITEM_ABOUT };

/* Where the cursor is: on the cards, or on an item. Not static, for the
 * tests; the title opens on it again, back from an item's screen. */
uint8_t title_item;

/* An item's text: where it is drawn across the screen (its dots start one
 * further), and its width */
static const uint8_t item_x[] = { 41, 61 }, item_w[] = { 77, 37 };

static uint8_t card_row(uint8_t g)
{
    return group_n[g] - 6;
}

/* Its place in the row, from 0. */
static uint8_t card_col(uint8_t g)
{
    uint8_t c = 0;
    while (c < g && group_n[g - c - 1] == group_n[g])
        c++;
    return c;
}

/* How many cards row r has. */
static uint8_t row_cards(uint8_t r)
{
    uint8_t g, count = 0;
    for (g = 0; g < GROUP_COUNT; g++)
        if (card_row(g) == r)
            count++;
    return count;
}

/* Where a card starts in its row, in tiles from CARD_X, and how wide it is:
 * the row's tiles shared out, the wider ones to the right. */
static uint8_t card_x(uint8_t g)
{
    uint8_t count = row_cards(card_row(g)), c = card_col(g);
    return c * (ROW_W / count) + (c > count - ROW_W % count ? c - (count - ROW_W % count) : 0);
}

static uint8_t card_w(uint8_t g)
{
    uint8_t count = row_cards(card_row(g));
    return ROW_W / count + (card_col(g) >= count - ROW_W % count);
}

/* The group at row r, place c; NO_CARD for none. */
static uint8_t card_at(uint8_t r, uint8_t c)
{
    uint8_t g;
    for (g = 0; g < GROUP_COUNT; g++)
        if (card_row(g) == r && card_col(g) == c)
            return g;
    return NO_CARD;
}

/* The card's background: w tiles by 3, with rounded corners, from (1, 1). */
static void card_begin(uint8_t w, uint8_t shade)
{
    uint8_t x1 = w * 8 - 2;
    canvas_begin(w, 3, C_BLACK);
    canvas_fill(1, 1, x1, 22, shade);
    canvas_fill(1, 1, 1, 1, C_BLACK);
    canvas_fill(x1, 1, 1, 1, C_BLACK);
    canvas_fill(1, 22, 1, 1, C_BLACK);
    canvas_fill(x1, 22, 1, 1, C_BLACK);
}

/* "14/86" at the card's right edge (dot x1), and the bar under it. */
static void card_bar(uint8_t x1, uint8_t solved, uint8_t count)
{
    char *p = put_num(text, solved, 0);
    *p++ = '/';
    *put_num(p, count, 0) = 0;
    canvas_tiny(x1 - canvas_tiny_width(text), 11, text, C_BLACK);
    canvas_fill(4, 17, x1 - 4, 5, C_BLACK);
    canvas_fill(5, 18, x1 - 6, 3, C_WHITE);
    canvas_fill(5, 18, (uint8_t)((uint16_t)(x1 - 6) * solved / count), 3, C_DARK);
}

/* The difficulty out of MAX_STARS stars, the missing ones in shade off:
 * all in it, then the first ones over them. */
static const char all_stars[] = "^^^^";

/* Row r's size as a board cell with a given digit. */
static void row_cell(uint8_t r)
{
    canvas_begin(3, 3, C_BLACK);
    canvas_fill(4, 4, 16, 16, C_LIGHT);
    text[0] = (char)('6' + r);
    text[1] = 0;
    canvas_text(9, 8, text, C_BLACK);
    canvas_show(T_CARDS + (9 + 3 * ROW_W) * r, ROW_X, CARD_Y + 3 * r);
}

static void group_card(uint8_t g)
{
    uint8_t count = group_count[g], solved = best_solved(group_first[g], count);
    uint8_t done = solved == count, w = card_w(g), x = card_x(g), r = card_row(g);
    card_begin(w, done ? C_LIGHT : C_WHITE);
    canvas_text(4, 3, all_stars + 4 - MAX_STARS, done ? C_WHITE : C_LIGHT);
    canvas_text(4, 3, all_stars + 4 - group_stars[g], C_DARK);
    card_bar(w * 8 - 5, solved, count);
    canvas_show(T_CARDS + (9 + 3 * ROW_W) * r + 9 + 3 * x, CARD_X + x, CARD_Y + 3 * r);
}

/* The rows under the cards: the border's sides, then its bottom. */
static void title_page(void)
{
    uint8_t y;
    for (y = 16; y < LINE_Y; y++)
        set_bkg_tiles(0, y, 20, 1, frame_map + 15 * 20);
    set_bkg_tiles(0, LINE_Y, 20, 2, frame_map + 16 * 20);
    canvas_begin(10, 1, C_BLACK);
    canvas_text(item_x[0] - 40, 0, "STATISTICS", C_WHITE);
    canvas_show(T_ITEMS, 5, ITEM_Y);
    canvas_begin(6, 1, C_BLACK);
    canvas_text(item_x[1] - 56, 0, "ABOUT", C_WHITE);
    canvas_show(T_ITEMS + 10, 7, ITEM_Y + 2);
    canvas_begin(4, 1, C_BLACK);
    canvas_tiny(2, 2, "V" VERSION, C_DARK);
    canvas_show(T_LINE, 1, LINE_Y);
    canvas_begin(6, 1, C_BLACK);
    *put_str(put_num(text, PUZZLE_COUNT, 0), " PUZZLES") = 0;
    canvas_tiny(46 - canvas_tiny_width(text), 2, text, C_DARK);
    canvas_show(T_LINE + 4, 13, LINE_Y);
}

/* The cursor on group g, or on title_item; the page scrolled to it */
static void title_cursor(uint8_t g)
{
    uint8_t i = title_item - 1;
    if (title_item)
        brackets(item_x[i] - 3, (ITEM_Y + 2 * i) * 8 - 4, item_w[i] + 9, 15);   /* 3 dots clear */
    else
        brackets((CARD_X + card_x(g)) * 8 + 1, (CARD_Y + 3 * card_row(g)) * 8 + 1, card_w(g) * 8 - 2, 22);
    scroll_to = title_item ? PAGE_DOWN : 0;
}

uint8_t title_screen(void) BANKED
{
    uint8_t g, k, r, choice = puzzle_group(current);
    uint8_t column = card_col(choice);      /* kept on a shorter row, for up and down */

    menu_begin();
    logo_frame("THE NUMBER CROSSWORD");
    for (r = 0; r < CARD_ROWS; r++)
        if (row_cards(r))
            row_cell(r);
    for (g = 0; g < GROUP_COUNT; g++)
        group_card(g);
    title_page();
    title_cursor(choice);
    scroll = scroll_to;
    move_bkg(0, scroll);
    brackets_place();
    menu_end();

    for (;;) {
        menu_frame();
        if (title_item && (repeated & (J_UP | J_DOWN | J_LEFT | J_RIGHT))) {
            k = title_item;
            if (repeated & J_DOWN) {
                if (k < ITEM_ABOUT)
                    k++;
            } else if (repeated & J_UP)
                k--;
            if (k == title_item) {
                sfx(SFX_BUMP);
                continue;
            }
            title_item = k;
            if (!k) {                       /* up to the last row, at the same place */
                r = card_row(GROUP_COUNT - 1);
                choice = card_at(r, column < row_cards(r) ? column : row_cards(r) - 1);
            }
            title_cursor(choice);
            sfx(SFX_MOVE);
        } else if (repeated & (J_UP | J_DOWN | J_LEFT | J_RIGHT)) {
            r = card_row(choice);
            k = NO_CARD;
            if (repeated & J_LEFT) {
                if (card_col(choice))
                    k = choice - 1;
            } else if (repeated & J_RIGHT) {
                k = card_at(r, card_col(choice) + 1);
            } else {                        /* the same place, or the row's last */
                if (repeated & J_UP) {
                    while (r && !row_cards(--r))
                        ;
                } else
                    while (r + 1 < CARD_ROWS && !row_cards(++r))
                        ;
                if (r != card_row(choice) && row_cards(r))
                    k = card_at(r, column < row_cards(r) ? column : row_cards(r) - 1);
                else if (repeated & J_DOWN) {   /* below the last row */
                    title_item = ITEM_STATS;
                    title_cursor(choice);
                    sfx(SFX_MOVE);
                    continue;
                }
            }
            if (k == NO_CARD) {
                sfx(SFX_BUMP);
                continue;
            }
            if (repeated & (J_LEFT | J_RIGHT))
                column = card_col(k);
            choice = k;
            title_cursor(choice);
            sfx(SFX_MOVE);
        } else if (pressed & (J_A | J_START)) {
            sfx(SFX_SELECT);
            if (title_item)
                return title_item == ITEM_STATS ? SCREEN_STATS : SCREEN_ABOUT;
            if (puzzle_group(current) != choice)
                current = group_first[choice];
            return SCREEN_GRID;
        }
    }
}

/* --- puzzle grid ---------------------------------------------------------- */

/* The puzzles of the group as a board of cells, a page of PER_PAGE,
 * PER_ROW to a row (solved ones light grey like given digits, with a check
 * mark) and numbered within the group; under them a dot a page, when there
 * are more. Past the left or right edge is the page before or after. The
 * chosen puzzle's preview beside the cells, a tile a cell, and its details
 * below. */
#define PER_ROW   5
#define PER_PAGE  20
#define CELLS_X   1
#define CELLS_Y   3
#define PAGE_Y    11
#define PREVIEW_X 12
#define INFO_Y    12
#define T_GHEAD   M_FREE                    /* 40 tiles */
#define T_CELLS   (T_GHEAD + 40)            /* 80 */
#define T_INFO    (T_CELLS + 80)            /* 60 */
#define T_GKEYS   (T_INFO + 60)             /* 20 */
#define T_PAGES   (T_GKEYS + 20)            /* 10 */

/* Page `page` of the group's cells, and the dots under them. */
static void grid_page(uint16_t first, uint8_t count, uint8_t page)
{
    uint16_t k;
    uint8_t j, x, y, pages = (count + PER_PAGE - 1) / PER_PAGE;
    canvas_begin(10, 8, C_BLACK);
    for (j = 0; j < PER_PAGE && page * PER_PAGE + j < count; j++) {
        k = first + page * PER_PAGE + j;
        x = (j % PER_ROW) * 16;
        y = (j / PER_ROW) * 16;
        canvas_fill(x + 1, y + 1, 15, 15, best_time(k) ? C_LIGHT : C_WHITE);
        *put_num(text, page * PER_PAGE + j + 1, 0) = 0;
        canvas_tiny(x + (16 - canvas_tiny_width(text)) / 2, y + 7, text, C_BLACK);
        if (best_time(k))                   /* a check mark, top right */
            canvas_tiny(x + 9, y + 2, "]", C_DARK);
        if (k == kept)                      /* a dot, top left */
            canvas_fill(x + 3, y + 3, 3, 3, C_DARK);
    }
    /* Black while the tiles go up, on a page turn: no half old, half new
     * cells; canvas_show() puts the map back after the tiles. */
    fill_bkg_rect(CELLS_X, CELLS_Y, 10, 8, M_BLACK);
    canvas_show(T_CELLS, CELLS_X, CELLS_Y);
    if (pages < 2)
        return;
    canvas_begin(10, 1, C_BLACK);           /* 4-dot squares, 4 apart, centred under the cells */
    x = (80 + 1 - pages * 8 + 4) / 2;
    for (j = 0; j < pages; j++, x += 8)
        canvas_fill(x, 2, 4, 4, j == page ? C_WHITE : C_DARK);
    canvas_show(T_PAGES, CELLS_X, PAGE_Y);
}

static void grid_cursor(uint8_t j)
{
    j %= PER_PAGE;
    brackets(CELLS_X * 8 + (j % PER_ROW) * 16 + 1, CELLS_Y * 8 + (j / PER_ROW) * 16 + 1, 15, 15);
}

/* Puzzle k's preview and details. */
static void grid_info(uint16_t k)
{
    uint8_t map[64], i, r, c, v, o, t;
    uint16_t best = best_time(k);
    char *p;

    puzzle_load(k);
    for (i = 0; i < 64; i++)
        map[i] = M_BLACK;
    o = (8 - n) / 2;
    for (i = 0, r = 0; r < n; r++)
        for (c = 0; c < n; c++, i++) {
            v = cell[i];
            if (!(v & CELL_WHITE))
                continue;
            /* A plain if: SDCC 4.5 stored a ?: chain here through the
             * wrong pointer for cells that are not given. */
            t = M_PREVIEW;
            if (v & CELL_FIXED)
                t += 1;
            map[(r + o) * 8 + c + o] = t;
        }
    set_bkg_tiles(PREVIEW_X, CELLS_Y, 8, 8, map);

    canvas_begin(20, 3, C_BLACK);
    p = put_str(text, "PUZZLE ");
    *put_num(p, puzzle_number(k), 0) = 0;
    canvas_text(4, 0, text, C_WHITE);
    canvas_tiny(4, 11, "BEST", C_LIGHT);
    *put_best(text, best) = 0;
    canvas_tiny(40, 11, text, C_WHITE);
    canvas_tiny(4, 18, "STATE", C_LIGHT);
    canvas_tiny(40, 18, k == kept ? "STARTED" : best ? "SOLVED" : "NEW", C_WHITE);
    canvas_show(T_INFO, 0, INFO_Y);
}

uint8_t grid_screen(void) BANKED
{
    uint8_t g = puzzle_group(current), count = group_count[g];
    uint16_t first = group_first[g];
    uint8_t pages = (count + PER_PAGE - 1) / PER_PAGE;
    uint8_t j = current - first, k, c, page, rest = 0;

    menu_begin();
    canvas_begin(20, 2, C_BLACK);
    *put_size(text, group_n[g]) = 0;
    k = canvas_text(4, 4, text, C_WHITE);
    canvas_tiny(k + 2, 5, all_stars + 4 - MAX_STARS, C_DARK);
    canvas_tiny(k + 2, 5, all_stars + 4 - group_stars[g], C_LIGHT);
    *put_solved(text, best_solved(first, count), count) = 0;
    canvas_tiny(157 - canvas_tiny_width(text), 5, text, C_LIGHT);
    canvas_show(T_GHEAD, 0, 0);
    grid_page(first, count, j / PER_PAGE);
    attr_bkg(PREVIEW_X, CELLS_Y, 8, 8, CPAL_CELL);
    canvas_begin(20, 1, C_BLACK);
    canvas_tiny(3, 1, "A: PLAY   B: BACK", C_LIGHT);
    canvas_tiny(77, 1, "]", C_LIGHT);
    canvas_tiny(84, 1, "SOLVED", C_LIGHT);
    canvas_fill(115, 2, 3, 3, C_LIGHT);
    canvas_tiny(121, 1, "STARTED", C_LIGHT);
    canvas_show((uint8_t)T_GKEYS, 0, 17);
    grid_cursor(j);
    grid_info(first + j);
    menu_end();

    for (;;) {
        menu_frame();
        if (rest && !--rest)
            grid_info(first + j);
        if (repeated & (J_UP | J_DOWN | J_LEFT | J_RIGHT)) {
            page = j / PER_PAGE;
            c = j % PER_PAGE;
            k = j;
            if (repeated & J_LEFT) {
                if (c % PER_ROW)
                    k = j - 1;
                else                        /* the row's end on the page before */
                    k = (page ? page - 1 : pages - 1) * PER_PAGE + c + PER_ROW - 1;
            } else if (repeated & J_RIGHT) {
                if ((c + 1) % PER_ROW && j + 1 < count)
                    k = j + 1;
                else                        /* the row's start on the page after */
                    k = (page + 1 < pages ? page + 1 : 0) * PER_PAGE + c - c % PER_ROW;
            } else if (repeated & J_UP) {
                if (c >= PER_ROW)
                    k = j - PER_ROW;
            } else if (c + PER_ROW < PER_PAGE && j + PER_ROW < count)
                k = j + PER_ROW;
            if (k >= count)                 /* a shorter last page */
                k = count - 1;
            if (k == j) {
                sfx(SFX_BUMP);
                continue;
            }
            if (k / PER_PAGE != page)
                grid_page(first, count, k / PER_PAGE);
            j = k;
            grid_cursor(j);
            rest = PREVIEW_REST;
            sfx(SFX_MOVE);
        } else if (pressed & (J_A | J_START)) {
            sfx(SFX_SELECT);
            current = first + j;
            return SCREEN_GAME;
        } else if (pressed & J_B) {
            sfx(SFX_ERASE);
            current = first + j;
            return SCREEN_TITLE;
        }
    }
}

/* --- statistics and about ------------------------------------------------- */

/* Both have the title's logo, with their name under it, and rows of text
 * across the border's inside (columns 1-18), each a canvas of its own from
 * T_PAGE on; B goes back to the title, at the item. */
#define LINE_W   18
#define KEYS_Y   16

static uint8_t next_tile;

static void line_begin(void)
{
    canvas_begin(LINE_W, 1, C_BLACK);
}

static void line_show(uint8_t y)
{
    canvas_show(next_tile, 1, y);
    next_tile += LINE_W;
}

/* A row with s centred: in the 3x5 font, or the 5x7 one. */
static void centred(uint8_t y, const char *s, uint8_t tiny, uint8_t shade)
{
    line_begin();
    if (tiny)
        canvas_tiny((LINE_W * 8 + 1 - canvas_tiny_width(s)) / 2, 1, s, shade);
    else
        canvas_text((LINE_W * 8 + 3 - 8 * (uint8_t)strlen(s)) / 2, 0, s, shade);
    line_show(y);
}

/* The keys in the bottom row, and `right` at its end. */
static void keys_line(const char *right)
{
    line_begin();
    canvas_tiny(2, 2, "B: BACK", C_LIGHT);
    if (right)
        canvas_tiny(LINE_W * 8 - 2 - canvas_tiny_width(right), 2, right, C_DARK);
    line_show(KEYS_Y);
}

static uint8_t wait_back(void)
{
    menu_end();
    do
        menu_frame();
    while (!(pressed & J_B));
    sfx(SFX_ERASE);
    return SCREEN_TITLE;
}

/* h:mm:ss, for any number of hours */
static char *put_hours(char *p, uint32_t seconds)
{
    uint16_t tens = (uint16_t)(seconds / 36000);
    if (tens)
        p = put_num(p, tens, 0);
    return put_time(p, (uint16_t)(seconds - (uint32_t)tens * 36000));
}

/* The puzzles solved and the time they took (their best times): in all,
 * on average and the fastest. Under that a row a group, as on its card. */
#define STATS_Y  6
#define GROUPS_Y 9                          /* to row 15: at most 7 groups */

uint8_t stats_screen(void) BANKED
{
    uint32_t total = 0;
    uint16_t k, t, solved = 0, fastest = 0;
    uint8_t g, count, done;
    char *p;

    menu_begin();
    logo_frame("STATISTICS");
    next_tile = T_PAGE;
    for (k = 0; k < PUZZLE_COUNT; k++)
        if ((t = best_time(k))) {
            total += t;
            solved++;
            if (!fastest || t < fastest)
                fastest = t;
        }

    line_begin();
    canvas_tiny(4, 1, "SOLVED", C_LIGHT);
    p = put_num(text, solved, 0);
    *p++ = '/';
    *put_num(p, PUZZLE_COUNT, 0) = 0;
    canvas_tiny(40, 1, text, C_WHITE);
    canvas_tiny(76, 1, "FASTEST", C_LIGHT);
    *put_best(text, fastest) = 0;
    canvas_tiny(108, 1, text, C_WHITE);
    line_show(STATS_Y);
    line_begin();
    canvas_tiny(4, 1, "AVERAGE", C_LIGHT);
    *put_best(text, solved ? (uint16_t)(total / solved) : 0) = 0;
    canvas_tiny(40, 1, text, C_WHITE);
    canvas_tiny(76, 1, "TOTAL", C_LIGHT);
    *(solved ? put_hours(text, total) : put_best(text, 0)) = 0;
    canvas_tiny(108, 1, text, C_WHITE);
    line_show(STATS_Y + 1);

    for (g = 0; g < GROUP_COUNT; g++) {
        count = group_count[g];
        done = best_solved(group_first[g], count);
        line_begin();
        *put_size(text, group_n[g]) = 0;
        canvas_tiny(4, 1, text, C_WHITE);
        canvas_tiny(20, 1, all_stars + 4 - MAX_STARS, C_DARK);
        canvas_tiny(20, 1, all_stars + 4 - group_stars[g], C_LIGHT);
        p = put_num(text, done, 0);
        *p++ = '/';
        *put_num(p, count, 0) = 0;
        canvas_tiny(88 - canvas_tiny_width(text), 1, text, C_WHITE);
        canvas_fill(92, 2, 48, 3, C_DARK);
        canvas_fill(92, 2, (uint8_t)((uint16_t)48 * done / count), 3, done == count ? C_LIGHT : C_WHITE);
        line_show(GROUPS_Y + g);
    }
    keys_line(0);
    return wait_back();
}

uint8_t about_screen(void) BANKED
{
    menu_begin();
    logo_frame("ABOUT");
    next_tile = T_PAGE;
    centred(6, "MADE BY", 1, C_LIGHT);
    centred(7, "IVO FILOT", 0, C_WHITE);
    centred(9, "SOURCE CODE", 1, C_LIGHT);
    centred(10, "GITHUB.COM/IFILOT/KAKURO-GB", 1, C_WHITE);
    centred(12, "LICENSE", 1, C_LIGHT);
    centred(13, "GNU GENERAL PUBLIC LICENSE V3", 1, C_WHITE);
    centred(14, "FREE TO PLAY, SHARE AND CHANGE", 1, C_WHITE);
    keys_line("V" VERSION);
    return wait_back();
}
