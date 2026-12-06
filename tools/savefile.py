#!/usr/bin/env python3
"""Reads the game's save area (src/save.c): the top 8 KiB of ROM bank 7 in
the cartridge's flash, two sectors of 4 KiB.

As a script it shows what a cartridge keeps, from a dump of the whole
cartridge (cartflash read) or of the save area alone:

  cartflash read dump.gb --banks 8
  python3 tools/savefile.py dump.gb

The tests use parse() to check the flash against what the game shows, and
build() to start the game from a save of their own.
"""
from __future__ import annotations

import sys
from pathlib import Path

SECTOR = 4096
AREA = 2 * SECTOR
BANK, AREA_START = 7, 0x2000                # within the bank: 0x6000-0x7FFF
FORMAT, HEADER = 1, 8
KEPT_NONE, KEPT_DIGITS = 0xFFFF, 25
R_BEST, R_GAME, R_CELL, R_CLOCK, R_END, R_MUSIC = range(1, 7)
SIZE = {R_BEST: 6, R_GAME: 5 + KEPT_DIGITS + 1, R_CELL: 6, R_CLOCK: 4, R_END: 2, R_MUSIC: 3}


def check(data: bytes) -> int:
    return sum(data) % 255


def word(b: bytes, at: int) -> int:
    return b[at] | b[at + 1] << 8


def header_ok(s: bytes) -> bool:
    return s[0] == ord("K") and s[1] == FORMAT and s[6] == check(s[:6])


def area_of(data: bytes) -> bytes:
    """The save area of a whole ROM (8 banks or more), or the area itself."""
    if len(data) == AREA:
        return data
    start = BANK * 0x4000 + AREA_START
    return data[start:start + AREA]


def parse(area: bytes, puzzles: int) -> dict:
    """What the game reads at power-on: the sector in use, its best times
    and its log replayed; None for no valid sector."""
    s0, s1 = area[:SECTOR], area[SECTOR:]
    ok0, ok1 = header_ok(s0), header_ok(s1)
    if not ok0 and not ok1:
        return None
    if ok0 and ok1:
        use = 1 if (word(s1, 2) - word(s0, 2)) & 0x8000 == 0 and word(s1, 2) != word(s0, 2) else 0
    else:
        use = 1 if ok1 else 0
    s = (s0, s1)[use]
    count = word(s, 4)
    st = {"sector": use, "generation": word(s, 2), "count": count, "best": [0] * puzzles,
          "kept": KEPT_NONE, "clock": 0, "digits": [0] * KEPT_DIGITS, "music": 1,
          "records": 0, "torn": 0}
    for k in range(min(count, puzzles)):
        v = word(s, HEADER + 2 * k)
        st["best"][k] = 0 if v == 0xFFFF else v
    at = HEADER + 2 * count if count < (SECTOR - HEADER) // 2 else SECTOR
    while at < SECTOR:
        t = s[at]
        if t == 0xFF:
            break
        n = SIZE.get(t, 0)
        if not n or at + n > SECTOR:
            at = SECTOR
            break
        r = s[at:at + n]
        if r[-1] != check(r[:-1]):
            st["torn"] += 1
        else:
            st["records"] += 1
            if t == R_BEST and word(r, 1) < puzzles:
                st["best"][word(r, 1)] = word(r, 3)
            elif t == R_GAME:
                st["kept"] = word(r, 1) if word(r, 1) < puzzles else KEPT_NONE
                st["clock"] = word(r, 3)
                st["digits"] = list(r[5:5 + KEPT_DIGITS])
            elif t == R_CELL:
                j, d = r[1], r[2]
                if j < 2 * KEPT_DIGITS:
                    b = st["digits"][j >> 1]
                    st["digits"][j >> 1] = (b & 0xF0) | (d & 0x0F) if j & 1 else (b & 0x0F) | (d << 4 & 0xF0)
                st["clock"] = word(r, 3)
            elif t == R_CLOCK:
                st["clock"] = word(r, 1)
            elif t == R_END:
                st["kept"] = KEPT_NONE
            elif t == R_MUSIC:
                st["music"] = r[1]
        at += n
    st["log_end"] = at
    return st


def record(t: int, data: bytes) -> bytes:
    r = bytes([t]) + data
    return r + bytes([check(r)])


def build(puzzles: int, best: dict[int, int], log: bytes = b"", generation: int = 1, use: int = 0) -> bytes:
    """A save area with one sector in use: these best times, then the log."""
    s = bytearray(b"\xff" * SECTOR)
    s[0:6] = bytes([ord("K"), FORMAT, generation & 0xFF, generation >> 8, puzzles & 0xFF, puzzles >> 8])
    s[6] = check(s[:6])
    for k, v in best.items():
        s[HEADER + 2 * k:HEADER + 2 * k + 2] = bytes([v & 0xFF, v >> 8])
    at = HEADER + 2 * puzzles
    s[at:at + len(log)] = log
    blank = b"\xff" * SECTOR
    return bytes(s) + blank if use == 0 else blank + bytes(s)


def main() -> int:
    import re
    root = Path(__file__).resolve().parent.parent
    puzzles = int(re.search(r"#define PUZZLE_COUNT (\d+)", (root / "src/puzzles.h").read_text()).group(1))
    st = parse(area_of(Path(sys.argv[1]).read_bytes()), puzzles)
    if st is None:
        print("no save")
        return 1
    solved = [(k, v) for k, v in enumerate(st["best"]) if v]
    print(f"sector {st['sector']}, generation {st['generation']}, {st['count']} puzzles, "
          f"log {st['log_end']} of {SECTOR} bytes, {st['records']} records, {st['torn']} torn")
    print(f"music {'on' if st['music'] else 'off'}; {len(solved)} solved")
    for k, v in solved:
        print(f"  puzzle {k + 1}: {v // 60}:{v % 60:02d}")
    if st["kept"] != KEPT_NONE:
        digits = "".join(f"{b >> 4}{b & 15}" for b in st["digits"])[:49]
        print(f"kept: puzzle {st['kept'] + 1} at {st['clock'] // 60}:{st['clock'] % 60:02d}, digits {digits}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
