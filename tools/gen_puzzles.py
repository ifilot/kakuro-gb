#!/usr/bin/env python3
"""Generate src/puzzles.h, src/puzzles.c (bank 0: the groups),
src/puzzle_data.c (BANK_PUZZLES: puzzles 0-511) and src/puzzle_data2.c
(BANK_PUZZLES + 1: puzzles 512-1023) from assets/puzzles/*.puz.

A .puz file (from kakuro-8bit, assets/puzzles/e5) is a header line
"# B5/P<n>/<stars>*" and a square grid of whitespace-separated cells: 0 is a
black cell, 1-9 the solution digit of a white cell, and a leading # marks a
digit that is given at the start. Row 0 and column 0 are always black; every
sum sits in a black cell to the left of or above its run. A run of a single
white cell has no sum in that direction.

Every puzzle is checked (rules, and exactly one solution with its givens);
should one have more solutions, givens are added from the stored solution
until only one remains, and reported on stdout.

The puzzles are ordered by size, then by difficulty (stars), then by their
original number, and stored in that order. The puzzles of one size and
difficulty form a group, a card in the menu: GROUPS lists them in the
menu's order, a size a row and a difficulty a column; a size with a single
group has one card across the row. Every group must have puzzles. In the
game a puzzle is numbered within its group, from 1.

Encoding: PUZZLE_BYTES (32) a puzzle, PUZZLES_PER_BANK (512) to a bank;
puzzle k is record k % 512 of puzzle_data (k < 512) or puzzle_data2. A
record: the inner (n-1)x(n-1) grid (rows and columns 1..n-1) as nibbles,
high nibble first, 0 black and 1-9 the solution digit, padded with zeros to
GIVEN_MASK (25) bytes; then a bit for every inner cell j that is given, bit
j % 8 of byte GIVEN_MASK + j / 8. The grid size n and the stars come from
the group.

  python3 tools/gen_puzzles.py [source directory]   (default assets/puzzles)
"""
from __future__ import annotations

import re
import sys
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "assets/puzzles"
OUTPUT = ROOT / "src/puzzles.h"
LIMIT = 400                       # solutions enumerated per round of adding givens
MAX_N = 8                         # the largest grid, with the sums (MAX_N in src/puzzle.h)
PUZZLE_BYTES, GIVEN_MASK, PER_BANK = 32, 25, 512   # a record, its mask's offset; records a bank
GROUPS = [(6, 1), (6, 2), (7, 2), (7, 3), (8, 2), (8, 3), (8, 4)]   # (size, stars), sorted

# combos[(k, s)]: bit masks (bit d = digit d) of k distinct digits 1-9 summing to s
COMBOS: dict[tuple[int, int], list[int]] = {}
for k in range(1, 10):
    for digits in combinations(range(1, 10), k):
        COMBOS.setdefault((k, sum(digits)), []).append(sum(1 << d for d in digits))


class Puzzle:
    def __init__(self, path: Path):
        lines = path.read_text().splitlines()
        header = lines[0] if lines and lines[0].startswith("#") else ""
        m = re.search(r"P(\d+)/(\d)\*", header)
        self.name = path.stem
        self.number = int(m.group(1)) if m else 0
        self.stars = int(m.group(2)) if m else 0
        rows = [line.split() for line in lines if line.strip() and not line.startswith("#")]
        self.n = len(rows)
        if not 6 <= self.n <= MAX_N or any(len(r) != self.n for r in rows):
            raise ValueError(f"not a square grid of 6 to {MAX_N}")
        self.solution = [int(c.lstrip("#")) for r in rows for c in r]
        self.given = {i for i, c in enumerate(c for r in rows for c in r) if c.startswith("#")}
        self.runs = self._runs()

    def _runs(self) -> list[list[int]]:
        """Runs of two or more white cells, across then down, as cell indices."""
        n, sol, runs = self.n, self.solution, []
        for step, starts in ((1, [r * n for r in range(n)]), (n, list(range(n)))):
            for first in starts:
                run = []
                for k in range(n + 1):
                    i = first + k * step
                    if k < n and sol[i]:
                        run.append(i)
                        continue
                    if len(run) >= 2:
                        runs.append(run)
                    run = []
        return runs

    def check(self) -> str | None:
        n, sol = self.n, self.solution
        if any(sol[i] for i in range(n)) or any(sol[r * n] for r in range(n)):
            return "white cell in the sum row or column"
        if any(not 0 <= v <= 9 for v in sol):
            return "cell value out of range"
        covered = {i for run in self.runs for i in run}
        if any(v and i not in covered for i, v in enumerate(sol)):
            return "white cell without a sum"
        for run in self.runs:
            digits = [sol[i] for i in run]
            if len(set(digits)) != len(digits):
                return f"digit twice in a run: {digits}"
        return None

    def solve(self, given: set[int], limit: int) -> list[list[int]]:
        """Up to `limit` solutions with the digits in `given` fixed."""
        sol = self.solution
        cell_runs: dict[int, list[int]] = {}
        for r, run in enumerate(self.runs):
            for i in run:
                cell_runs.setdefault(i, []).append(r)
        target = [sum(sol[i] for i in run) for run in self.runs]
        value = [sol[i] if i in given else 0 for i in range(len(sol))]
        free = [i for i in cell_runs if not value[i]]
        found: list[list[int]] = []

        def allowed(i: int) -> int:
            mask = 0x3FE
            for r in cell_runs[i]:
                used = total = left = 0
                for j in self.runs[r]:
                    if value[j]:
                        used |= 1 << value[j]
                        total += value[j]
                    else:
                        left += 1
                ok = 0
                for m in COMBOS.get((left, target[r] - total), []):
                    if not m & used:
                        ok |= m
                mask &= ok
            return mask

        def search() -> None:
            if len(found) >= limit:
                return
            best, best_mask, best_count = None, 0, 10
            for i in free:
                if value[i]:
                    continue
                mask = allowed(i)
                count = bin(mask).count("1")
                if count < best_count:
                    best, best_mask, best_count = i, mask, count
                    if count <= 1:
                        break
            if best is None:
                found.append(value[:])
                return
            for d in range(1, 10):
                if best_mask & (1 << d):
                    value[best] = d
                    search()
                    value[best] = 0

        search()
        return found

    def make_unique(self) -> list[int]:
        """Adds givens until the solution is unique; returns the cells added."""
        given, added = set(self.given), []
        while True:
            solutions = self.solve(given, LIMIT)
            if self.solution not in solutions:
                raise ValueError("the stored solution does not satisfy the sums")
            if len(solutions) == 1:
                return added
            candidates = [i for i, v in enumerate(self.solution) if v and i not in given]
            cell = min(candidates, key=lambda i: sum(s[i] == self.solution[i] for s in solutions))
            given.add(cell)
            added.append(cell)
            self.given = given

    def encode(self) -> bytes:
        n = self.n
        inner = [(r, c) for r in range(1, n) for c in range(1, n)]
        nibbles = [self.solution[r * n + c] for r, c in inner]
        nibbles += [0] * (2 * GIVEN_MASK - len(nibbles))
        data = bytearray((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2))
        mask = sum(1 << k for k, (r, c) in enumerate(inner) if r * n + c in self.given)
        data += mask.to_bytes(PUZZLE_BYTES - GIVEN_MASK, "little")
        assert len(data) == PUZZLE_BYTES
        return bytes(data)


def c_bytes(data, indent="    ", per_line=16):
    items = [f"0x{b:02X}" for b in data]
    return ",\n".join(indent + ", ".join(items[i:i + per_line]) for i in range(0, len(items), per_line))


def main() -> int:
    puzzles = []
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else SOURCE
    for path in sorted(source.glob("*.puz")):
        try:
            p = Puzzle(path)
        except ValueError as e:
            print(f"{path.name}: skipped ({e})")
            continue
        problem = p.check()
        if problem:
            print(f"{path.name}: skipped ({problem})")
            continue
        added = p.make_unique()
        if added:
            names = ", ".join(f"r{i // p.n}c{i % p.n}={p.solution[i]}" for i in added)
            print(f"{path.name}: {len(added)} given(s) added ({names})")
        puzzles.append(p)
    puzzles.sort(key=lambda p: (p.n, p.stars, p.number))

    assert GROUPS == sorted(GROUPS)
    for p in puzzles:
        if (p.n, p.stars) not in GROUPS:
            raise SystemExit(f"{p.name}: {p.n}x{p.n} with {p.stars} stars is in none of GROUPS")
    groups: list[list[int]] = []                       # [n, stars, first, count]
    for n, stars in GROUPS:
        members = [k for k, p in enumerate(puzzles) if (p.n, p.stars) == (n, stars)]
        if not members:
            raise SystemExit(f"{n}x{n} with {stars} stars: no puzzles (GROUPS)")
        if len(members) > 99:
            raise SystemExit(f"{n}x{n} with {stars} stars: {len(members)} puzzles, at most 99")
        groups.append([n, stars, members[0], len(members)])
    if len(puzzles) > 2 * PER_BANK:
        raise SystemExit(f"{len(puzzles)} puzzles, at most {2 * PER_BANK} (two banks)")

    data = b"".join(p.encode() for p in puzzles)
    halves = [data[:PER_BANK * PUZZLE_BYTES], data[PER_BANK * PUZZLE_BYTES:]]

    header = ["/* Generated by tools/gen_puzzles.py from assets/puzzles -- do not edit. */",
              "#ifndef PUZZLES_H", "#define PUZZLES_H", "",
              f"#define PUZZLE_COUNT {len(puzzles)}",
              f"#define GROUP_COUNT {len(groups)}",
              f"#define MAX_STARS {max(3, max(g[1] for g in groups))}            /* stars are shown out of this many */", "",
              "/* Groups of one size and difficulty: grid size (with the sum row and",
              " * column), stars, first puzzle, count. */",
              "extern const unsigned char group_n[GROUP_COUNT], group_stars[GROUP_COUNT];",
              "extern const unsigned int group_first[GROUP_COUNT];",
              "extern const unsigned char group_count[GROUP_COUNT];", "",
              "/* Puzzle k: record k % PUZZLES_PER_BANK of puzzle_data (in BANK_PUZZLES) for",
              " * k < PUZZLES_PER_BANK, else of puzzle_data2 (in BANK_PUZZLES + 1). A record:",
              " * the inner (n-1)x(n-1) grid as nibbles, high one first (0 black, 1-9 the",
              " * solution digit), padded to GIVEN_MASK bytes; then a bit for every given",
              " * inner cell j, bit j % 8 of byte GIVEN_MASK + j / 8. */",
              f"#define PUZZLE_BYTES {PUZZLE_BYTES}",
              f"#define PUZZLES_PER_BANK {PER_BANK}",
              f"#define GIVEN_MASK {GIVEN_MASK}",
              "extern const unsigned char puzzle_data[], puzzle_data2[];", "", "#endif", ""]
    source = ["/* Generated by tools/gen_puzzles.py from assets/puzzles -- do not edit.",
              " * Source files, in order: " + " ".join(p.name for p in puzzles) + " */",
              '#include "puzzles.h"', ""]
    for name, ctype, column in (("group_n", "char", 0), ("group_stars", "char", 1),
                                ("group_first", "int", 2), ("group_count", "char", 3)):
        source.append(f"const unsigned {ctype} {name}[GROUP_COUNT] = {{ " + ", ".join(str(g[column]) for g in groups) + " };")
    source.append("")
    OUTPUT.write_text("\n".join(header))
    OUTPUT.with_suffix(".c").write_text("\n".join(source))
    for bank, (name, half) in enumerate((("puzzle_data", halves[0]), ("puzzle_data2", halves[1]))):
        first = bank * PER_BANK
        body = [f"const unsigned char {name}[{len(half)}] = {{", c_bytes(half), "};"] if half else [
            f"const unsigned char {name}[1] = {{ 0 }};   /* none: all fit in the bank before */"]
        text = ["/* Generated by tools/gen_puzzles.py from assets/puzzles -- do not edit.",
                f" * Puzzles {first}-{first + PER_BANK - 1}. */",
                f"#pragma bank {4 + bank}                  /* BANK_PUZZLES{' + 1' if bank else ''}, see banks.h */",
                '#include "puzzles.h"', ""] + body + [""]
        (OUTPUT.parent / f"{name}.c").write_text("\n".join(text))
    print(f"wrote {OUTPUT.relative_to(ROOT)} and .c: {len(puzzles)} puzzles in {len(groups)} groups, {len(data)} bytes")
    for n, stars, first, count in groups:
        print(f"  {n}x{n} {'*' * stars:5} {count} puzzles")
    return 0


if __name__ == "__main__":
    sys.exit(main())
