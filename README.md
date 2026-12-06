# Kakuro for the Game Boy

[![Version](https://img.shields.io/badge/version-2.0.0-blue)](CHANGELOG.md)
[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)
[![Language: C](https://img.shields.io/badge/language-C-A8B9CC.svg?logo=c&logoColor=white)](src)

Kakuro, the number crossword, for the Game Boy, in colour on the Game Boy
Color. There are 602 puzzles, from 6x6 to 8x8 and from one star to four,
in a 128 KiB MBC1 ROM. On the
[ATF1502 flash cartridge](https://github.com/ifilot/gameboy-cartridges)
the game saves in the cartridge's own flash: the best times, the puzzle
left unsolved and the music setting. In an emulator or the browser they
last until the game is switched off.

[Play it in your browser](https://ifilot.github.io/kakuro-gb/), in the
[binjgb](https://github.com/binji/binjgb) emulator, on a Game Boy or a Game
Boy Color.

<p align="center">
  <img src="docs/start.png" alt="The start screen: Kakuro, a sun and maple leaves" width="24%">
  <img src="docs/title.png" alt="Title screen: the groups of puzzles" width="24%">
  <img src="docs/grid.png" alt="Choosing a puzzle" width="24%">
  <img src="docs/playing.png" alt="An 8x8 puzzle in progress" width="24%">
</p>
<p align="center">
  <img src="docs/keypad.png" alt="Entering a digit with the keypad" width="24%">
  <img src="docs/combinations.png" alt="The combinations of the cursor's runs" width="24%">
  <img src="docs/pause.png" alt="The pause menu" width="24%">
  <img src="docs/kept.png" alt="The grid after quitting: the puzzle is kept" width="24%">
</p>
<p align="center">
  <img src="docs/wave.png" alt="The wave from a solved puzzle to the overview" width="24%">
  <img src="docs/solved.png" alt="The overview after a solved puzzle" width="24%">
  <img src="docs/color_keypad.png" alt="On a Game Boy Color: a puzzle in progress" width="24%">
  <img src="docs/color_grid.png" alt="On a Game Boy Color: choosing a puzzle" width="24%">
</p>
<p align="center">
  <img src="docs/title_more.png" alt="The title scrolled down: statistics and about" width="24%">
  <img src="docs/stats.png" alt="Statistics: the puzzles solved and their times" width="24%">
  <img src="docs/about.png" alt="About: credits and license" width="24%">
</p>

## Play

The opening screen shows the maple artwork with a blinking PRESS START.
Music begins with its fade-in; press START to choose a puzzle group.

Load `build/kakuro.gb` in an emulator (mGBA, SameBoy, BGB, ...), or
write it to the ATF1502 flash cartridge with `cartflash` from the
[reader's tools](https://github.com/ifilot/gameboy-cartridge-reader-gui)
(`cartflash flash build/kakuro.gb`; that erases the save too). It needs an
MBC1 cartridge of at least 128 KiB: the 32 KiB ROM-only cartridge of 1.x
is too small. It plays in colour on the Game Boy Color and in shades on the
others.

Fill every white cell with a digit from 1 to 9 so that each run of white
cells adds up to the sum before it: the upper-right triangle is the sum of
the run to its right, the lower-left one of the run below. No digit repeats
within a run, and grey cells are given. Every puzzle has exactly one
solution.

| Button | On the board |
| --- | --- |
| D-pad | Move to the nearest white cell in that direction |
| A | Keypad: choose 1-9 or erase (x), A to put it, B to cancel |
| B | Wipe the cell |
| SELECT | Combinations of the cursor's runs |
| START | Pause: resume, reveal the cell (+30 seconds), start over, music, quit |

The status line shows the cursor's runs (`→20/4`, `↓16/2`) and the clock.
When stuck, SELECT lists every combination that makes each sum, plus the
digits the cell can still take.

On the title screen choose a size (a row) and a difficulty (a card along
it), then a puzzle; solved ones get a check mark. A group shows 20 puzzles
a page: move past the left or right edge for the page before or after.

Below the groups the title scrolls down to two more choices. STATISTICS
shows the puzzles solved, the fastest, average and total of their best
times, and how far each group is. ABOUT has the credits, where the source
code is and the license. B goes back from either.

A puzzle left unsolved is kept from its first digit: QUIT TO MENU leaves
it, the grid marks it with a dot (STARTED), and opened again it has its
digits and clock. One puzzle is kept at a time: a digit in another puzzle
replaces it, and START OVER forgets it. After switching on, the menus open
at the kept puzzle.

## Saving

On the ATF1502 flash cartridge the game writes every change to the top
8 KiB of the flash (bank 7, which the ROM leaves empty), with the flash
commands run from work RAM. The save is a log of small records in one 4 KiB
sector; when it is full, the state is written afresh into the other sector,
whose header goes last. Switched off at any moment, even while writing, the
game comes back with the state before or after the last change
(`src/save.c`). At power-on it looks for the flash by its ID; without one,
in an emulator or the browser, nothing is written.

`tools/savefile.py` shows what a cartridge keeps, from a dump:

```sh
cartflash read dump.gb --banks 8
python3 tools/savefile.py dump.gb
```

## Puzzles

80 puzzles (`001.puz` to `105.puz`) come from
[kakuro-8bit](https://github.com/ifilot/kakuro-8bit) (`assets/puzzles/e5`).
That project also forbids two runs from using the same set of digits; with
the standard rules alone, 26 of them have more than one solution.
`tools/gen_puzzles.py` adds givens from the stored solution (1 to 3 per
puzzle) until each has exactly one.

The other 522 (`1001.puz` to `1522.puz`) were generated for version 2.0:
random grid shapes with runs of 2 to 4 cells, digits annealed until a
solver that never guesses rates the puzzle in its group's band. The rating
sums the effort of the deductions needed, from a run's last empty cell up
to the sums of a region; one star needs no pencil marks, four stars needs
analysing runs or regions several times. Each has exactly one solution
without givens (one-star puzzles have two), and no two puzzles are the
same, also when mirrored, rotated or transposed. kakuro-8bit's stars agree
with this rating only loosely, so the older puzzles of a group may be
easier or harder than the new ones.

| Grid (with the sums) | Difficulty | Puzzles |
| --- | --- | --- |
| 6 x 6 | ★ | 86 |
| 6 x 6 | ★★ | 86 |
| 7 x 7 | ★★ | 86 |
| 7 x 7 | ★★★ | 86 |
| 8 x 8 | ★★ | 86 |
| 8 x 8 | ★★★ | 86 |
| 8 x 8 | ★★★★ | 86 |

Puzzles are numbered within their group, from 1. They are stored as
32-byte records (the digits as nibbles and a mask of the givens), 512 to a
ROM bank.

A cell is 16x16 dots, so an 8x8 grid (128 dots) fits the 160x136 dots above
the status line whole. kakuro-8bit's 9x9 and 10x10 puzzles would not, and
are left out.

## Build

The game is C for [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020)
(4.5.0). Nothing needs root: unpack the Linux release in your home
directory, which is where the Makefile looks by default (`GBDK_HOME`).

```sh
curl -sL https://github.com/gbdk-2020/gbdk-2020/releases/download/4.5.0/gbdk-linux64.tar.gz | tar xz -C ~
make                  # -> build/kakuro.gb, and the space used in every bank
```

The opening artwork alone uses ZX0 compression. `make gfx` uses the
`gbcompress` tool bundled with GBDK and verifies both compressed streams
by decompressing them again. The game expands the tiles and map directly
into video memory while the display is off, without an image buffer in RAM.

`make run` plays it in [mGBA](https://mgba.io) (`sudo apt install mgba-qt`;
`MGBA=` names another binary). The tests and screenshots use
[PyBoy](https://github.com/Baekalfen/PyBoy):

```sh
python3 -m venv ~/.venvs/pyboy && ~/.venvs/pyboy/bin/pip install pyboy pillow
make test PYTHON=~/.venvs/pyboy/bin/python
```

| Target | |
| --- | --- |
| `make` | Build `build/kakuro.gb` |
| `make run` | Play in mGBA (arrows; A = `x`, B = `z`, START = Return, SELECT = Backspace) |
| `make test` | The save format against a simulated flash, then every puzzle solved in the emulator (`tools/test_game.py`) |
| `make screenshots` | Every screen -> `build/screens/` |
| `make docs` | The pictures above, in Game Boy green -> `docs/` |
| `make sticker` | Printable cartridge label -> `assets/cartridge/` (requires `rsvg-convert`) |
| `make sticker-zen` | Five illustrated labels with a verified puzzle -> `assets/cartridge/zen-v2/` |
| `make puzzles` | Regenerate `src/puzzles.[ch]` and `src/puzzle_data*.c` from `assets/puzzles` |
| `make gfx` | Regenerate `src/gfx.[ch]`, `gfx_game.c` and `gfx_menu.c`; tile sheet in `build/gfx_preview.png` |
| `make music` | Regenerate `src/music.[ch]` from the notes in `tools/gen_music.py` |
| `make listen` | The music as PyBoy plays it -> `build/music.wav` |
| `make site` | The website, the game in the browser -> `_site/` (checked) |
| `make serve` | The website at http://localhost:8000 |

Every push, to any branch, builds the ROM and runs `make test`
(`.github/workflows/build.yml`); a tag `v<version>`, matching
`src/version.h`, also publishes a release with the ROM, a zip and that
version's CHANGELOG section. Every push to `master` builds the website and
deploys it to GitHub Pages (`.github/workflows/pages.yml`); Pages must use
GitHub Actions as its source.

## License

GNU General Public License v3.0; see [LICENSE](LICENSE).
