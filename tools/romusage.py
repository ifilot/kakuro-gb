#!/usr/bin/env python3
"""Reports how much of each ROM bank a build uses, from the linker map.

The ROM is MBC1, 8 banks of 16 KiB (src/banks.h). The map lists bank 0's
areas at 0x0000-0x3FFF and bank N's (_CODE_N) at N << 16 | 0x4000; an area
that runs past its bank's end fails the build.

  python3 tools/romusage.py build/kakuro.gb build/kakuro.map
"""
import re
import sys
from pathlib import Path

BANK_SIZE = 16 * 1024
BANKS = 8
ROM_SIZE = BANKS * BANK_SIZE


def main() -> int:
    rom = Path(sys.argv[1]).read_bytes()
    if len(rom) != ROM_SIZE:
        print(f"ROM is {len(rom)} bytes, expected {ROM_SIZE}")
        return 1
    text = Path(sys.argv[2]).read_text(errors="replace")
    end = [0] * BANKS                       # the end of the last area in each bank, from its start
    for m in re.finditer(r"^(_\w+)\s+([0-9A-F]{8})\s+([0-9A-F]{8})", text, re.M):
        name, addr, size = m.group(1), int(m.group(2), 16), int(m.group(3), 16)
        if not size or name.startswith(("_HEADER", "_CABS")):
            continue
        bank, at = addr >> 16, addr & 0xFFFF
        if bank == 0 and at < 0x4000:
            end[0] = max(end[0], at + size)
        elif bank and 0x4000 <= at < 0x8000:
            if bank >= BANKS:
                print(f"{name} is in bank {bank}, the ROM has {BANKS}")
                return 1
            end[bank] = max(end[bank], at - 0x4000 + size)
    bad = [b for b in range(BANKS) if end[b] > BANK_SIZE]
    print("ROM banks: " + ", ".join(f"{b}: {end[b] * 100 // BANK_SIZE}%" for b in range(BANKS))
          + f"; {sum(end)} of {ROM_SIZE} bytes used")
    for b in bad:
        print(f"bank {b} overflows: {end[b]} of {BANK_SIZE} bytes")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
