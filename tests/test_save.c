/* SPDX-License-Identifier: GPL-3.0-only */
/* test_save.c -- save.c on the host, against a simulated flash.
 *
 * The flash: bits only go from 1 to 0, programming a byte that is not
 * erased is an error, and the power can go at any byte programmed or
 * sector erased: the byte then has some of its bits, the sector some of
 * its bytes erased.
 *
 *   cc -std=c99 -Isrc -DSAVE_PUZZLES=600 tests/test_save.c src/save.c
 *
 * 1. Without a flash nothing is written and the state is the default.
 * 2. A long run of changes, switched off and on now and then: what comes
 *    back is what was there, across many compactions.
 * 3. The power going at every byte of a run: what comes back is the state
 *    before or after the change being written, and the game goes on from
 *    there to the same end.
 * 4. Headers: the newer generation, also across the wrap; a sector of
 *    another number of puzzles; a damaged header.
 */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "flash.h"
#include "save.h"

uint8_t save_area[2 * SAVE_SECTOR];

static int flash_present = 1;
static long budget = -1;                    /* flash steps until the power goes; -1: it stays */
static jmp_buf power_cut;
static int opened, failures, erases;
static unsigned long seed = 1;

static unsigned rnd(void)
{
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned)(seed >> 33);
}

static void fail(const char *what)
{
    if (failures++ < 20)
        printf("  FAIL: %s\n", what);
}

#define CHECK(c, what) do { if (!(c)) fail(what); } while (0)

/* --- the simulated flash ------------------------------------------------- */

uint8_t flash_init(void) { return (uint8_t)flash_present; }
void flash_open(void) { opened++; }
void flash_close(void) { opened--; }

static int step(void)
{
    return budget >= 0 && budget-- == 0;
}

uint8_t flash_erase(uint16_t offset)
{
    uint16_t base = offset & ~(SAVE_SECTOR - 1), i;
    CHECK(!opened, "erase while reading");
    if (step()) {
        for (i = 0; i < SAVE_SECTOR; i++)
            if (rnd() & 1)
                save_area[base + i] = 0xFF;
        longjmp(power_cut, 1);
    }
    memset(save_area + base, 0xFF, SAVE_SECTOR);
    erases++;
    return 0;
}

uint8_t flash_program(uint16_t offset, const uint8_t *src, uint8_t len)
{
    uint8_t i;
    CHECK(!opened, "program while reading");
    CHECK(len && offset + len <= 2 * SAVE_SECTOR, "program out of the area");
    for (i = 0; i < len; i++) {
        uint8_t *b = &save_area[offset + i];
        CHECK(*b == 0xFF, "programming a byte that is not erased");
        CHECK((offset + i) / SAVE_SECTOR == offset / SAVE_SECTOR, "a record across sectors");
        if (step()) {
            *b &= src[i] | (uint8_t)rnd();
            longjmp(power_cut, 1);
        }
        *b &= src[i];
    }
    return 0;
}

/* --- the state ------------------------------------------------------------ */

typedef struct {
    uint16_t best[SAVE_PUZZLES];
    uint16_t kept, clock;
    uint8_t digits[KEPT_DIGITS];
    uint8_t music;
} state_t;

static void snap(state_t *s)
{
    memset(s, 0, sizeof *s);
    memcpy(s->best, best_times, sizeof s->best);
    s->kept = kept;
    if (kept != KEPT_NONE) {                /* only a kept puzzle's digits and clock are kept */
        s->clock = kept_clock;
        memcpy(s->digits, kept_digits, KEPT_DIGITS);
    }
    s->music = music_on;
}

static int same(const state_t *a, const state_t *b)
{
    return !memcmp(a, b, sizeof *a);
}

static void power_on(void)
{
    budget = -1;
    save_init();
    CHECK(!opened, "flash left open");
}

/* --- changes ---------------------------------------------------------------- */

typedef struct { uint8_t kind, a, b; uint16_t k, v; } op_t;
enum { O_BEST, O_GAME, O_CELL, O_CLOCK, O_END, O_MUSIC, O_TIDY };

static op_t random_op(void)
{
    op_t o;
    unsigned r = rnd() % 100;
    o.kind = r < 55 ? O_CELL : r < 63 ? O_CLOCK : r < 70 ? O_END : r < 82 ? O_BEST
           : r < 92 ? O_GAME : r < 96 ? O_MUSIC : O_TIDY;
    o.k = (uint16_t)(rnd() % SAVE_PUZZLES);
    o.v = (uint16_t)(rnd() % 36000);
    o.a = (uint8_t)(rnd() % (2 * KEPT_DIGITS - 1));
    o.b = (uint8_t)(rnd() % 10);
    return o;
}

static void run_op(const op_t *o)
{
    uint8_t j;
    switch (o->kind) {
    case O_BEST:  save_best(o->k, o->v ? o->v : 1); break;
    case O_GAME:
        for (j = 0; j < KEPT_DIGITS; j++)
            kept_digits[j] = (uint8_t)(((o->k + j) % 10) << 4 | (o->v + j) % 10);
        save_game(o->k, o->v);
        break;
    case O_CELL:  save_cell(o->a, o->b, o->v); break;
    case O_CLOCK: save_clock(o->v); break;
    case O_END:   save_end(); break;
    case O_MUSIC: save_music(o->b & 1); break;
    case O_TIDY:  save_tidy(); break;
    }
}

/* --- the tests ------------------------------------------------------------- */

static void test_no_flash(void)
{
    uint8_t blank[2 * SAVE_SECTOR];
    op_t o;
    int i;
    printf("no flash\n");
    memset(save_area, 0xFF, sizeof save_area);
    memcpy(blank, save_area, sizeof blank);
    flash_present = 0;
    power_on();
    CHECK(!save_on, "saving without a flash");
    CHECK(kept == KEPT_NONE && music_on == 1 && !best_time(0), "not the default state");
    for (i = 0; i < 200; i++) {
        o = random_op();
        run_op(&o);
    }
    CHECK(!memcmp(blank, save_area, sizeof blank), "the flash changed");
    save_best(3, 77);
    CHECK(best_time(3) == 77, "a best time not kept in RAM");
    flash_present = 1;
}

static void test_long_run(void)
{
    state_t want, got;
    op_t o;
    int i, cycles = 0, compactions;
    printf("long run\n");
    memset(save_area, 0xFF, sizeof save_area);
    erases = 0;
    power_on();
    CHECK(save_on, "no saving on a blank flash");
    snap(&want);
    for (i = 0; i < 30000; i++) {
        o = random_op();
        run_op(&o);
        CHECK(save_on, "saving stopped");
        if (rnd() % 50 == 0) {
            snap(&want);
            power_on();
            snap(&got);
            CHECK(same(&want, &got), "the state changed across a power cycle");
            cycles++;
        }
    }
    compactions = erases;
    snap(&want);
    power_on();
    snap(&got);
    CHECK(same(&want, &got), "the state changed at the end");
    printf("  %d changes, %d power cycles, %d compactions\n", i, cycles, compactions);
    CHECK(compactions > 20, "too few compactions to test them");
}

#define CUT_OPS 1500

static void test_power_cuts(void)
{
    static op_t ops[CUT_OPS];
    static state_t ref[CUT_OPS + 1];
    state_t got, end;
    long steps, cut;
    static volatile int n;                  /* across the longjmp */
    static volatile int tries;
    int i, at_before = 0, at_after = 0;
    tries = 0;
    unsigned long seed0;

    printf("power cuts\n");
    seed = 7;
    for (i = 0; i < CUT_OPS; i++)
        ops[i] = random_op();
    seed0 = seed;

    /* the run without a cut: the state after every change, and its steps */
    memset(save_area, 0xFF, sizeof save_area);
    power_on();
    snap(&ref[0]);
    budget = 1L << 40;
    for (i = 0; i < CUT_OPS; i++) {
        run_op(&ops[i]);
        snap(&ref[i + 1]);
    }
    steps = (1L << 40) - budget;
    budget = -1;
    printf("  %ld flash steps in %d changes\n", steps, CUT_OPS);

    for (cut = 0; cut < steps; cut++) {
        seed = seed0 + (unsigned long)cut;
        memset(save_area, 0xFF, sizeof save_area);
        power_on();
        n = 0;
        budget = cut;
        if (!setjmp(power_cut)) {
            for (; n < CUT_OPS; n++)
                run_op(&ops[n]);
            fail("the power did not go");
            continue;
        }
        /* the power went during change n */
        power_on();
        snap(&got);
        CHECK(save_on, "saving stopped after a cut");
        if (same(&got, &ref[n]))
            at_before++;
        else if (same(&got, &ref[n + 1])) {
            at_after++;
            n++;
        } else {
            char msg[80];
            snprintf(msg, sizeof msg, "cut %ld in change %d: neither the state before nor after", cut, n);
            fail(msg);
            continue;
        }
        for (; n < CUT_OPS; n++)            /* and on from there, once more off and on */
            run_op(&ops[n]);
        power_on();
        snap(&end);
        CHECK(same(&end, &ref[CUT_OPS]), "a different end after a cut");
        tries++;
    }
    printf("  %d cuts: %d came back before the change, %d after\n", tries, at_before, at_after);
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static uint8_t sum255(const uint8_t *p, int len)
{
    unsigned s = 0;
    while (len--)
        s += *p++;
    return (uint8_t)(s % 255);
}

/* A sector by hand: generation g, `count` puzzles, puzzle 1 solved in 99 s. */
static void hand_sector(uint16_t base, uint16_t g, uint16_t count, uint16_t best1)
{
    uint8_t *s = save_area + base, *r;
    memset(s, 0xFF, SAVE_SECTOR);
    s[0] = 'K';
    s[1] = 1;
    put16(s + 2, g);
    put16(s + 4, count);
    s[6] = sum255(s, 6);
    put16(s + 8 + 2, best1);                /* puzzle 1 */
    r = s + 8 + 2 * count;                  /* the log: music off */
    r[0] = 6;
    r[1] = 0;
    r[2] = sum255(r, 2);
}

static void test_headers(void)
{
    printf("headers\n");
    memset(save_area, 0xFF, sizeof save_area);
    hand_sector(0, 5, SAVE_PUZZLES, 99);
    hand_sector(SAVE_SECTOR, 6, SAVE_PUZZLES, 50);
    power_on();
    CHECK(best_time(1) == 50, "not the newer sector");
    CHECK(music_on == 0, "the log not read");

    hand_sector(0, 0xFFFF, SAVE_PUZZLES, 99);
    hand_sector(SAVE_SECTOR, 0x0000, SAVE_PUZZLES, 50);
    power_on();
    CHECK(best_time(1) == 50, "not the newer sector across the wrap");

    hand_sector(SAVE_SECTOR, 7, SAVE_PUZZLES, 50);
    save_area[SAVE_SECTOR + 3] ^= 0x01;     /* the generation damaged: its check fails */
    power_on();
    CHECK(best_time(1) == 99, "a damaged header used");

    memset(save_area, 0xFF, sizeof save_area);
    hand_sector(SAVE_SECTOR, 3, 80, 42);     /* a build with 80 puzzles */
    power_on();
    CHECK(best_time(1) == 42 && music_on == 0, "a sector of 80 puzzles not read");
    save_best(2, 10);                       /* the first change compacts into this layout */
    CHECK(save_area[4] == (SAVE_PUZZLES & 0xFF) && save_area[5] == SAVE_PUZZLES >> 8,
          "not compacted into the new layout");
    power_on();
    CHECK(best_time(1) == 42 && best_time(2) == 10 && music_on == 0, "lost in the new layout");
}

int main(void)
{
    test_no_flash();
    test_long_run();
    test_headers();
    test_power_cuts();
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("all save tests passed\n");
    return 0;
}
