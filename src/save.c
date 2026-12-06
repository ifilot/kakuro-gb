/* SPDX-License-Identifier: GPL-3.0-only */
/* save.c -- keeping the game in the cartridge's flash.
 *
 * Flash bits only go from 1 to 0, and only a whole 4 KiB sector goes back
 * to 1, so the save is a log: every change appends a record. The save area
 * has two sectors; one is in use, and when it is full the state in RAM is
 * written afresh into the other one (compacting), whose header goes last.
 *
 * A sector:
 *
 *   0  header: 'K', SAVE_FORMAT, generation (2 bytes), the number of
 *      puzzles P (2), check, 0xFF. The sector in use is the one with a
 *      valid header and the newer generation.
 *   8  the best times, 2 bytes a puzzle, 0xFFFF for one not solved
 *   8 + 2P  the log, up to the first 0xFF
 *
 * A record is a type, its data and a check: the sum of the bytes before it
 * modulo 255, so never 0xFF. Numbers are little-endian.
 *
 *   R_BEST   puzzle (2), seconds (2)       a best time
 *   R_GAME   puzzle (2), clock (2), digits (KEPT_DIGITS)
 *   R_CELL   inner cell, digit, clock (2)  a digit of the kept puzzle
 *   R_CLOCK  clock (2)
 *   R_END                                  no puzzle kept
 *   R_MUSIC  on
 *
 * Switched off while writing, a record is left without its check, or with
 * a check that does not fit; reading skips it, and writing goes on after
 * it. A record of an unknown type ends the log: the next change compacts.
 * Switched off while compacting, the new sector has no valid header and
 * the old one is still in use.
 *
 * Kept in bank 0: reading the flash selects BANK_SAVE. */
#include <string.h>
#include "flash.h"
#include "save.h"

#define SAVE_FORMAT 1
#define HEADER      8
#define TIDY_ROOM   512                     /* save_tidy() compacts with less free */

enum { R_BEST = 1, R_GAME, R_CELL, R_CLOCK, R_END, R_MUSIC, R_TYPES };
static const uint8_t rec_size[R_TYPES] = { 0, 6, 5 + KEPT_DIGITS + 1, 6, 4, 2, 3 };

uint8_t save_on;
uint16_t best_times[SAVE_PUZZLES];
uint16_t kept, kept_clock;
uint8_t kept_digits[KEPT_DIGITS];
uint8_t music_on;

static uint16_t sector;                     /* the one in use: 0 or SAVE_SECTOR */
static uint16_t generation;
static uint16_t log_end;                    /* where the next record goes, from the sector's start */
static uint8_t rec[32];

static uint8_t check(const uint8_t *p, uint8_t len)
{
    uint8_t c = 0, b;
    while (len--) {
        b = *p++;
        c += b;
        if (c < b)                          /* end-around carry: modulo 255 */
            c++;
    }
    return c == 0xFF ? 0 : c;
}

static uint16_t word(const uint8_t *p)
{
    return p[0] | (uint16_t)p[1] << 8;
}

static void put_word(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = v >> 8;
}

/* --- reading ------------------------------------------------------------ */

static uint8_t header_ok(uint16_t base)
{
    const uint8_t *h = SAVE_AREA + base;
    return h[0] == 'K' && h[1] == SAVE_FORMAT && h[6] == check(h, 6);
}

static void apply(const uint8_t *p)
{
    uint16_t k;
    uint8_t j;
    switch (p[0]) {
    case R_BEST:
        k = word(p + 1);
        if (k < SAVE_PUZZLES)
            best_times[k] = word(p + 3);
        break;
    case R_GAME:
        k = word(p + 1);
        kept = k < SAVE_PUZZLES ? k : KEPT_NONE;
        kept_clock = word(p + 3);
        memcpy(kept_digits, p + 5, KEPT_DIGITS);
        break;
    case R_CELL:
        j = p[1];
        if (j < 2 * KEPT_DIGITS)
            kept_digits[j >> 1] = j & 1 ? (kept_digits[j >> 1] & 0xF0) | (p[2] & 0x0F)
                                        : (kept_digits[j >> 1] & 0x0F) | (uint8_t)(p[2] << 4);
        kept_clock = word(p + 3);
        break;
    case R_CLOCK:
        kept_clock = word(p + 1);
        break;
    case R_END:
        kept = KEPT_NONE;
        break;
    case R_MUSIC:
        music_on = p[1];
        break;
    }
}

/* The sector at base: its best times, then its log. Returns the number of
 * puzzles in its header. */
static uint16_t load(uint16_t base)
{
    const uint8_t *s = SAVE_AREA + base, *p;
    uint16_t count = word(s + 4), k, v, at;
    uint8_t t, len;
    for (k = 0; k < count && k < SAVE_PUZZLES; k++) {
        v = word(s + HEADER + 2 * k);
        best_times[k] = v == 0xFFFF ? 0 : v;
    }
    at = count < (SAVE_SECTOR - HEADER) / 2 ? HEADER + 2u * count : SAVE_SECTOR;
    while (at < SAVE_SECTOR) {
        p = s + at;
        t = p[0];
        if (t == 0xFF)
            break;
        len = t < R_TYPES ? rec_size[t] : 0;
        if (!len || at + len > SAVE_SECTOR) {
            at = SAVE_SECTOR;               /* unreadable from here: full */
            break;
        }
        if (p[len - 1] == check(p, len - 1))
            apply(p);
        at += len;
    }
    log_end = at;
    return count;
}

/* --- writing ------------------------------------------------------------ */

static uint8_t rec_game(void)
{
    rec[0] = R_GAME;
    put_word(rec + 1, kept);
    put_word(rec + 3, kept_clock);
    memcpy(rec + 5, kept_digits, KEPT_DIGITS);
    return rec_size[R_GAME];
}

static uint8_t rec_music(void)
{
    rec[0] = R_MUSIC;
    rec[1] = music_on;
    return rec_size[R_MUSIC];
}

static uint8_t seal(uint8_t len)
{
    rec[len - 1] = check(rec, len - 1);
    return len;
}

/* The state in RAM into the other sector. On a failure the old one stays
 * in use, and saving stops. */
static void compact(void)
{
    uint16_t base = sector ^ SAVE_SECTOR, k, at = HEADER + 2 * SAVE_PUZZLES;
    uint8_t len;
    if (flash_erase(base))
        goto fail;
    for (k = 0; k < SAVE_PUZZLES; k++)      /* erased is 0xFFFF: only the solved ones */
        if (best_times[k]) {
            put_word(rec, best_times[k]);
            if (flash_program(base + HEADER + 2 * k, rec, 2))
                goto fail;
        }
    if (kept != KEPT_NONE) {
        len = seal(rec_game());
        if (flash_program(base + at, rec, len))
            goto fail;
        at += len;
    }
    len = seal(rec_music());
    if (flash_program(base + at, rec, len))
        goto fail;
    at += len;
    generation++;
    rec[0] = 'K';
    rec[1] = SAVE_FORMAT;
    put_word(rec + 2, generation);
    put_word(rec + 4, SAVE_PUZZLES);
    rec[6] = check(rec, 6);
    if (flash_program(base, rec, 7))
        goto fail;
    sector = base;
    log_end = at;
    return;
fail:
    save_on = 0;
}

/* Appends rec, its type and data filled in. */
static void put(uint8_t len)
{
    if (!save_on)
        return;
    if (log_end + len > SAVE_SECTOR) {      /* the state in RAM has the change already */
        compact();
        return;
    }
    seal(len);
    if (flash_program(sector + log_end, rec, len))
        log_end = SAVE_SECTOR;              /* half written: compact with the next change */
    else
        log_end += len;
}

/* --- the interface ------------------------------------------------------ */

void save_init(void)
{
    uint8_t ok0, ok1;
    memset(best_times, 0, sizeof best_times);
    kept = KEPT_NONE;
    kept_clock = 0;
    memset(kept_digits, 0, sizeof kept_digits);
    music_on = 1;
    save_on = flash_init();
    if (!save_on)
        return;

    flash_open();
    ok0 = header_ok(0);
    ok1 = header_ok(SAVE_SECTOR);
    if (ok0 && ok1)                         /* both: the newer one, across a wrap */
        sector = (int16_t)(word(SAVE_AREA + SAVE_SECTOR + 2) - word(SAVE_AREA + 2)) > 0 ? SAVE_SECTOR : 0;
    else
        sector = ok1 ? SAVE_SECTOR : 0;
    if (!ok0 && !ok1) {                     /* nothing saved yet */
        flash_close();
        sector = SAVE_SECTOR;
        generation = 0;
        compact();
        return;
    }
    generation = word(SAVE_AREA + sector + 2);
    if (load(sector) != SAVE_PUZZLES)
        log_end = SAVE_SECTOR;              /* another layout: compact with the next change */
    flash_close();
}

uint16_t best_time(uint16_t k)
{
    return best_times[k];
}

uint16_t best_solved(uint16_t first, uint16_t count)
{
    uint16_t solved = 0;
    for (; count; count--, first++)
        if (best_times[first])
            solved++;
    return solved;
}

void save_best(uint16_t k, uint16_t seconds)
{
    best_times[k] = seconds;
    rec[0] = R_BEST;
    put_word(rec + 1, k);
    put_word(rec + 3, seconds);
    put(rec_size[R_BEST]);
}

void save_game(uint16_t k, uint16_t clock)
{
    kept = k;
    kept_clock = clock;
    put(rec_game());
}

void save_cell(uint8_t j, uint8_t digit, uint16_t clock)
{
    uint8_t *p = kept_digits + (j >> 1);
    *p = j & 1 ? (*p & 0xF0) | digit : (*p & 0x0F) | (uint8_t)(digit << 4);
    kept_clock = clock;
    rec[0] = R_CELL;
    rec[1] = j;
    rec[2] = digit;
    put_word(rec + 3, clock);
    put(rec_size[R_CELL]);
}

void save_clock(uint16_t clock)
{
    kept_clock = clock;
    rec[0] = R_CLOCK;
    put_word(rec + 1, clock);
    put(rec_size[R_CLOCK]);
}

void save_end(void)
{
    kept = KEPT_NONE;
    rec[0] = R_END;
    put(rec_size[R_END]);
}

void save_music(uint8_t on)
{
    music_on = on;
    put(rec_music());
}

void save_tidy(void)
{
    if (save_on && log_end > SAVE_SECTOR - TIDY_ROOM)
        compact();
}
