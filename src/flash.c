/* SPDX-License-Identifier: GPL-3.0-only */
/* flash.c -- erasing and programming the cartridge's flash from the game.
 *
 * The commands themselves (flash_cmd.s) run from work RAM: while the flash
 * works, reading it gives status bits, not code. This file stays in bank 0
 * and only calls them. */
#include <gb/gb.h>
#include <string.h>
#include "banks.h"
#include "flash.h"

#define SAVE_ADDR 0x6000u                   /* the area in BANK_SAVE */

/* Shared with flash_cmd.s */
volatile uint8_t fl_cmd, fl_len, fl_status;
volatile uint16_t fl_addr;
const uint8_t *volatile fl_src;
volatile uint8_t fl_id[2];

extern const uint16_t flash_code_size;
extern void flash_code(void);
extern uint8_t flash_ram[];                 /* flash_code_size bytes */

static uint8_t bank_before;

static uint8_t flash_run(uint8_t cmd, uint16_t offset)
{
    uint8_t bank = CURRENT_BANK;
    fl_cmd = cmd;
    fl_addr = SAVE_ADDR + offset;
    SWITCH_ROM(BANK_SAVE);                  /* odd, for the unlock at 0x5555 */
    disable_interrupts();
    ((void (*)(void))flash_ram)();
    enable_interrupts();
    SWITCH_ROM(bank);                       /* also after an MBC1's bank register took 0x2AAA's 0x55 */
    return fl_status;
}

uint8_t flash_init(void)
{
    memcpy(flash_ram, (const void *)flash_code, flash_code_size);
    flash_run(0x90, 0);
    /* SST, 128, 256 or 512 KiB; not the ROM's own first bytes, as an
     * emulator shows them. */
    return fl_id[0] == 0xBF && fl_id[1] >= 0xB5 && fl_id[1] <= 0xB7
        && (*(const uint8_t *)0x0000 != 0xBF || *(const uint8_t *)0x0001 != fl_id[1]);
}

void flash_open(void)
{
    bank_before = CURRENT_BANK;
    SWITCH_ROM(BANK_SAVE);
}

void flash_close(void)
{
    SWITCH_ROM(bank_before);
}

uint8_t flash_erase(uint16_t offset)
{
    return flash_run(0x80, offset);
}

uint8_t flash_program(uint16_t offset, const uint8_t *src, uint8_t len)
{
    fl_src = src;
    fl_len = len;
    return flash_run(0xA0, offset);
}
