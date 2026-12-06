# Changelog

All notable changes to Kakuro for the Game Boy are listed here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the project uses [semantic versioning](https://semver.org/):

* **MAJOR**: something players or their cartridge depend on changes
  incompatibly, such as the cartridge the game needs, or saved data that a
  new version can no longer read.
* **MINOR**: new puzzles, features or visible changes.
* **PATCH**: fixes.

The version is `VERSION` in `src/version.h`, shown at the bottom of the
title screen, on the about screen and on the website. A release is a tag `vX.Y.Z` on `master`, whose CI publishes the
ROM with this version's section as notes.

## [2.0.0] - unreleased

Needs the ATF1502 flash cartridge (gameboy-cartridges, CPLD logic 1.x) or
an emulator: the ROM is MBC1, 128 KiB. It no longer fits the 32 KiB
ROM-only cartridge that 1.x ran on.

### Added

- 522 new puzzles, 602 in all: seven groups of 86, with 6x6 at one and two
  stars, 7x7 at two and three, and 8x8 at two, three and four. They were
  generated and rated by a solver that never guesses; each has exactly one
  solution and no two are the same, also mirrored, rotated or transposed.
- Saving in the cartridge's flash: the best times, the puzzle left
  unsolved (its digits and clock) and the music setting, written after
  every change. The save is a log in two 4 KiB sectors at the top of bank
  7; switched off at any moment, the game comes back with the state before
  or after the last change. Without a writable flash (emulators, the
  browser) the same state lasts until switching off.
- A puzzle left unsolved is kept from its first digit: the grid marks it
  with a dot and STARTED, and opened again it has its digits and clock.
  The menus open at it after switching on.
- `tools/savefile.py` decodes the save area from a cartridge dump
  (`cartflash read`).
- Below the groups, the title scrolls down to STATISTICS and ABOUT.
  Statistics shows the puzzles solved, the fastest, average and total of
  their best times, and each group's progress; about has the credits, the
  source code's address and the license.

### Changed

- The ROM is MBC1, 128 KiB in 8 banks: bank 0 holds the code that runs
  every frame and on interrupts, the panel and the menus share banks with
  their graphics, the puzzles take banks 4 and 5, and bank 7 holds the
  save.
- QUIT TO MENU no longer asks: the puzzle is kept. START OVER forgets it,
  and a digit in another puzzle replaces it.
- The title shows a row a size, with a card for each difficulty, and the
  stars count out of four. The overview after a solved puzzle has a line
  for each of the seven groups.
- Puzzles are stored as 32-byte records (the digits and a mask of the
  givens), for up to 1024 puzzles.

## [1.1.0] - unreleased

### Added

- Cartridge sticker concepts and printable artwork with a solver-checked
  Kakuro board, plus reproducible label and intro artwork exports.

### Changed

- Compress only the opening artwork and map with ZX0, saving 1,269 ROM
  bytes including the decoder. Expand directly into video memory before
  the fade-in, preserving the artwork, prompt and music timing.
- Lay out the title's cards as a table: a size a row, a difficulty a
  column, and 6x6 (only two stars) as one card across its row. The unused
  one-star 6x6 card is gone.
- Show a group's puzzles 20 to a page, with a dot a page under the cells;
  past the left or right edge is the page before or after. Number puzzles
  within their group, on the grid, the pause panel and the overview.
- Replace the opening screen with the four-colour maple, sun and Kakuro
  artwork, a centered blinking PRESS START, and music starting with the fade-in.

## [1.0.0] - 2026-10-25

### Added

- Kakuro for the Game Boy in a 32 KiB ROM-only cartridge, in colour on the
  Game Boy Color (paper and ink: navy lines on cream, terracotta sums,
  entered digits in blue ink, given ones on sand) and in shades on the
  others.
- 80 puzzles from kakuro-8bit, 6x6 to 8x8, in groups of size and
  difficulty; where a puzzle had more than one solution, givens from its
  stored solution were added until it has exactly one. 6x6 with one star is
  a group without puzzles yet.
- A start screen: the logo filled in a letter at a time over a zen garden
  seen from above, PRESS START; a border round it and the title.
- The title: the groups as six cards under the logo, each with its size,
  its difficulty out of three stars and a bar of the puzzles solved. A
  group opens its puzzles as cells (solved ones with a check mark) beside
  the chosen puzzle's preview, best time and state.
- The board of 16x16-dot cells with 3x5-dot sums; digit entry with a sprite
  keypad; a panel with the combinations of the cursor's runs as strips of
  cells (the digits already placed dark, the combinations that no longer
  fit light) and the digits the cell can take; a pause menu with a hint (+30 seconds), starting over, the music
  on or off and quitting.
- A solved puzzle leads on a wave, line by line, to an overview: the time
  (a banner for a new best), and the number solved in all and per group,
  with bars.
- Background music, a tune and a bass on channels 2 and 3, and sound
  effects.
- Nothing is saved (no battery RAM): best times last until switching off,
  and a puzzle left unsolved is not kept, so quitting asks first.
- A website to play it in the browser, in binjgb, as a Game Boy or a Game
  Boy Color, with the keyboard, on-screen buttons or a gamepad.
- `make test`: every puzzle solved in PyBoy through the buttons, with the
  puzzle in memory and the board on screen checked against the puzzle
  files, and the menus, quitting and the Color's palettes checked.
