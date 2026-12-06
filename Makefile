# Kakuro for the Game Boy: C with GBDK-2020.
#
# GBDK_HOME points at an unpacked GBDK-2020 release (4.5.0 or later), see
# README.md. make run uses mGBA (MGBA names its binary). The tests and
# screenshots use PyBoy (pip install pyboy pillow); PYTHON may name a virtual
# environment's interpreter that has it.

GBDK_HOME ?= $(HOME)/gbdk
LCC       = $(GBDK_HOME)/bin/lcc
PYTHON   ?= python3
CC       ?= cc
# the host test's number of puzzles
SAVE_TEST_PUZZLES = 600
MGBA     ?= mgba-qt

# MBC1, 128 KiB in 8 banks (src/banks.h), for the ATF1502AS flash cartridge;
# no battery RAM: the game saves in the cartridge's flash. In colour on the
# Game Boy Color, in shades on the others (-yc).
# Not --max-allocs-per-node: with 50000, SDCC 4.5 kept adding to a register
# it had already changed (q[3] = base + 3 became base + 5 in board.c).
LCCFLAGS = -Wl-m -Wl-j -Wm-yn"KAKURO" -Wm-yt0x01 -Wm-yo8 -Wm-yc

SOURCES = src/main.c src/game.c src/board.c src/panel.c src/menu.c src/puzzle.c src/save.c \
          src/clock.c src/input.c src/sound.c src/video.c src/wave.c src/canvas.c src/puzzles.c src/puzzle_data.c src/puzzle_data2.c \
          src/gfx.c src/gfx_game.c src/gfx_menu.c src/music.c src/flash.c
HEADERS = $(wildcard src/*.h)
ASM     = src/flash_cmd.s
OBJECTS = $(patsubst src/%.c,build/obj/%.o,$(SOURCES)) $(patsubst src/%.s,build/obj/%.o,$(ASM))
ROM     = build/kakuro.gb

.PHONY: all run puzzles gfx music listen test test-save screenshots docs sticker sticker-zen site serve clean

all: $(ROM)

src/gfx.c src/gfx_game.c src/gfx_menu.c src/gfx.h &: tools/gen_gfx.py tools/scene.py assets/intro.png
	$(PYTHON) tools/gen_gfx.py --gbcompress "$(GBDK_HOME)/bin/gbcompress"

build/obj/%.o: src/%.c $(HEADERS) Makefile
	@mkdir -p build/obj
	$(LCC) $(LCCFLAGS) -c -o $@ $<

build/obj/%.o: src/%.s Makefile
	@mkdir -p build/obj
	$(LCC) $(LCCFLAGS) -c -o $@ $<

$(ROM): $(OBJECTS)
	$(LCC) $(LCCFLAGS) -o $@ $(OBJECTS)
	@$(PYTHON) tools/romusage.py $@ build/kakuro.map

# Play it in mGBA (arrows, A = x, B = z, START = Return, SELECT = Backspace).
run: $(ROM)
	$(MGBA) $(ROM)

# Regenerate src/puzzles.[ch] and src/puzzle_data*.c from assets/puzzles
# (checks every puzzle and adds givens until each has one solution).
puzzles:
	$(PYTHON) tools/gen_puzzles.py

# Regenerate src/gfx.[ch], gfx_game.c and gfx_menu.c; the tile sheet goes
# to build/gfx_preview.png.
gfx:
	$(PYTHON) tools/gen_gfx.py --preview --gbcompress "$(GBDK_HOME)/bin/gbcompress"

# Regenerate src/music.[ch] from the notes in tools/gen_music.py.
music:
	$(PYTHON) tools/gen_music.py

# The music as the emulator plays it -> build/music.wav (one time round).
listen: $(ROM)
	$(PYTHON) tools/record_music.py $(ROM) build/music.wav

# Every puzzle loaded and solved in the emulator, with the menus.
test: $(ROM) test-save
	$(PYTHON) tools/test_game.py $(ROM)

# The save format on the host, against a simulated flash (tests/test_save.c).
test-save: build/test_save
	build/test_save

build/test_save: tests/test_save.c src/save.c src/save.h src/flash.h
	@mkdir -p build
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -Isrc -DSAVE_PUZZLES=$(SAVE_TEST_PUZZLES) -o $@ tests/test_save.c src/save.c

# Screenshots of the screens -> build/screens/*.png; docs: the README's
# pictures in Game Boy green -> docs/*.png
screenshots: $(ROM)
	$(PYTHON) tools/screenshots.py $(ROM)

docs: $(ROM)
	$(PYTHON) tools/screenshots.py $(ROM) --docs

# Printable cartridge artwork (requires rsvg-convert from librsvg2-bin).
sticker:
	$(PYTHON) tools/build_sticker.py

# Illustrated labels with the same solver-checked puzzle in each variation.
sticker-zen:
	$(PYTHON) tools/build_zen_stickers.py

# The website, the game in binjgb in the browser -> _site/ (checked);
# serve: at http://localhost:8000
site: $(ROM)
	$(PYTHON) tools/build_site.py --check

serve: site
	$(PYTHON) -m http.server 8000 --directory _site

clean:
	rm -rf build _site
