/* SPDX-License-Identifier: GPL-3.0-only */
/* flash.h -- the save area: the top 8 KiB of the cartridge's flash, two
 * sectors of 4 KiB at 0x6000 and 0x7000 in BANK_SAVE.
 *
 * Offsets are from the start of the area (0-0x1FFF). Reading needs
 * flash_open() first, which selects BANK_SAVE, and flash_close() after,
 * which selects the caller's bank again; erasing and programming select it
 * themselves. Interrupts are off while the flash works: up to 25 ms for an
 * erase, some 20 us a byte.
 *
 * The tests (tests/test_save.c) build save.c against a simulated flash with
 * the same interface. */
#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

#define SAVE_SECTOR 4096u

#ifdef __SDCC
#define SAVE_AREA ((const uint8_t *)0x6000)
#else
extern uint8_t save_area[2 * SAVE_SECTOR];
#define SAVE_AREA ((const uint8_t *)save_area)
#endif

/* An SST39SF010, 020 or 040 answering its ID: 1. Not on an emulator, on a
 * cartridge without a writable flash or in the browser. */
uint8_t flash_init(void);

void flash_open(void);
void flash_close(void);

/* 0 when done; the bytes come from work RAM. */
uint8_t flash_erase(uint16_t offset);       /* the sector holding offset */
uint8_t flash_program(uint16_t offset, const uint8_t *src, uint8_t len);

#endif
