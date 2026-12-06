"""PyBoy driver for the screenshot and test scripts.

Runs the ROM headless (a ROM-only cartridge: every run starts from power-on
with nothing played), presses buttons the way a player would, and reads and
writes the game's variables through the symbols in build/kakuro.noi.
"""
from __future__ import annotations

import re
import warnings
from pathlib import Path

warnings.filterwarnings("ignore")
from pyboy import PyBoy  # noqa: E402

# A neutral grey ramp for screenshots (white .. black), and the green of
# the original Game Boy's screen.
SHADES = (0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000)
GREEN = (0xE0F8D0, 0x88C070, 0x346856, 0x081820)


DIRECTIONS = ("up", "down", "left", "right")


def move_model(n: int, white: list[bool], cur: int, direction: str) -> int | None:
    """The cursor rule of game.c: the nearest white cell straight ahead,
    else the closest in the quarter plane before the cursor; None if none."""
    r, c = divmod(cur, n)
    for j in range(2 * n + 1):
        o = (j + 1) // 2 if j & 1 else -(j // 2)
        for k in range(1, n):
            if abs(o) > k:
                continue
            rr, cc = {"up": (r - k, c + o), "down": (r + k, c + o),
                      "left": (r + o, c - k), "right": (r + o, c + k)}[direction]
            if 0 <= rr < n and 0 <= cc < n and white[rr * n + cc]:
                return rr * n + cc
    return None


class Game:
    def __init__(self, rom: str | Path, palette=SHADES, cgb: bool = False, sound: bool = False):
        """cgb: run it on a Game Boy Color (else on the original, in shades)."""
        rom = Path(rom)
        self.symbols = {}
        noi = rom.with_suffix(".noi")
        for m in re.finditer(r"^DEF (\w+) 0x([0-9A-F]+)", noi.read_text(), re.M):
            self.symbols[m.group(1)] = int(m.group(2), 16)
        self.pb = PyBoy(str(rom), window="null", sound_emulated=sound, color_palette=palette, cgb=cgb)
        self.pb.set_emulation_speed(0)
        self.input_reads = 0                    # calls of input_update(), for press_seen()
        self.pb.hook_register(0, self.addr("input_update"), self._input_read, None)

    def _input_read(self, _context) -> None:
        self.input_reads += 1

    # --- time and buttons ---------------------------------------------------
    def wait(self, frames: int = 1) -> None:
        self.pb.tick(frames, True)

    def press(self, button: str, hold: int = 2, after: int = 4) -> None:
        self.pb.button(button, hold)
        self.wait(hold + after)

    def press_seen(self, button: str) -> None:
        """A quick press, then waits until the game has read the buttons
        with it let go. input.c only takes a change for a press: the same
        button again, before the game saw it released, would be the same
        press held, however long the game was busy meanwhile."""
        self.pb.button(button, 2)
        self.wait(3)                            # let go after 2
        reads = self.input_reads
        for _ in range(60):
            if self.input_reads > reads:
                return
            self.wait(1)
        raise AssertionError(f"{button}: the game did not read the buttons for 60 frames")

    def presses(self, button: str, count: int, after: int = 4) -> None:
        for _ in range(count):
            self.press(button, after=after)

    def settle(self) -> None:
        """Waits until a new screen is up: faded out, loaded, faded in."""
        mem = self.pb.memory
        for _ in range(120):
            if mem[0xFF47] != 0xE4 or not mem[0xFF40] & 0x80:
                break
            self.wait(1)
        steady = 0
        for _ in range(1200):
            steady = steady + 1 if mem[0xFF47] == 0xE4 and mem[0xFF40] & 0x80 else 0
            if steady == 10:
                break
            self.wait(1)

    def boot(self) -> None:
        """From power-on past the start screen to the title."""
        self.settle()
        self.to_screen("start")

    def to_screen(self, button: str) -> None:
        """Presses a button that leads to another screen and waits for it."""
        self.pb.button(button, 2)
        self.settle()

    # --- playing ------------------------------------------------------------
    def white(self) -> list[bool]:
        n = self.byte("n")
        return [bool(self.byte("cell", i) & 0x80) for i in range(n * n)]

    def goto(self, target: int) -> None:
        """Moves the cursor to cell `target` with the fewest D-pad presses,
        checking every step against move_model()."""
        n, white = self.byte("n"), self.white()
        start = self.byte("cur")
        paths = {start: []}
        queue = [start]
        while queue and target not in paths:
            here = queue.pop(0)
            for d in DIRECTIONS:
                there = move_model(n, white, here, d)
                if there is not None and there not in paths:
                    paths[there] = paths[here] + [(d, there)]
                    queue.append(there)
        assert target in paths, f"cell {target} cannot be reached from {start}"
        for d, there in paths[target]:
            self.press_seen(d)
            assert self.byte("cur") == there, (d, self.byte("cur"), there)

    def enter(self, digit: int) -> None:
        """Opens the keypad, walks to `digit` (1-9, 0 to wipe) and presses A."""
        self.press("a", after=3)
        key = self.byte("key")
        want = digit or 10
        if key == 10 and want != 10:
            self.press("up", after=2)
            key = 8
        if want == 10:
            col, row = 1, 3
        else:
            col, row = (want - 1) % 3, (want - 1) // 3
        kc, kr = (key - 1) % 3, (key - 1) // 3
        if key != 10:
            for _ in range(abs(col - kc)):
                self.press("right" if col > kc else "left", after=2)
            for _ in range(abs(row - kr)):
                self.press("down" if row > kr else "up", after=2)
        assert self.byte("key") == want, (self.byte("key"), want)
        self.press("a", after=3)

    # --- memory -------------------------------------------------------------
    def addr(self, name: str) -> int:
        return self.symbols["_" + name]

    def byte(self, name: str, offset: int = 0) -> int:
        return self.pb.memory[self.addr(name) + offset]

    def word(self, name: str) -> int:
        a = self.addr(name)
        return self.pb.memory[a] | self.pb.memory[a + 1] << 8

    def bytes(self, name: str, count: int) -> list[int]:
        a = self.addr(name)
        return [self.pb.memory[a + k] for k in range(count)]

    def reg(self, address: int) -> int:
        return self.pb.memory[address]

    # --- output -------------------------------------------------------------
    def shot(self, path: str | Path) -> None:
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        self.pb.screen.image.convert("RGB").save(path)

    def screen_rgb(self):
        return self.pb.screen.image.convert("RGB")

    def poke(self, name: str, offset: int, value: int) -> None:
        self.pb.memory[self.addr(name) + offset] = value

    def stop(self) -> None:
        self.pb.stop(save=False)


class FlashCart:
    """The ATF1502 flash cartridge's save area for a Game, in place of the
    flash: PyBoy has none, and the game's flash commands (flash_cmd.s, run
    from work RAM) would only reach its MBC1. A hook on the one call into
    them (flash.c's flash_run) does their work on `area` instead, shows it
    in ROM bank 7 at 0x6000-0x7FFF, and skips the call.

    Like the flash, it refuses to program a byte that is not erased, and
    checks that the bank is the save bank, odd as the unlock needs. Attach
    it before the first frame: the game looks for the flash at power-on."""

    BANK, START = 7, 0x6000

    def __init__(self, game: Game, area: bytes | None = None):
        self.game, self.errors = game, []
        self.area = bytearray(area if area is not None else b"\xff" * 0x2000)
        self.erases = self.programmed = 0
        ram = game.addr("flash_ram")
        rom = bytes(game.pb.memory[0, 0x0000:0x3FFF])     # PyBoy reads up to 0x3FFF here
        call = bytes([0xCD, ram & 0xFF, ram >> 8])
        self.call = rom.find(call)
        assert self.call > 0 and rom.find(call, self.call + 1) < 0, "no single call into flash_ram"
        game.pb.memory[self.BANK, self.START:self.START + len(self.area)] = list(self.area)
        game.pb.hook_register(0, self.call, self._command, None)

    def _show(self, off: int, n: int) -> None:
        self.game.pb.memory[self.BANK, self.START + off:self.START + off + n] = list(self.area[off:off + n])

    def _command(self, _context) -> None:
        g, mem = self.game, self.game.pb.memory
        cmd, addr = g.byte("fl_cmd"), g.word("fl_addr")
        bank = mem[g.symbols["__current_bank"]]
        status = 0
        if bank != self.BANK:
            self.errors.append(f"flash command {cmd:#04x} in bank {bank}")
        if cmd == 0x90:
            g.poke("fl_id", 0, 0xBF)
            g.poke("fl_id", 1, 0xB5)            # SST39SF010
        elif cmd == 0x80:
            off = (addr - self.START) & ~0xFFF
            self.area[off:off + 0x1000] = b"\xff" * 0x1000
            self._show(off, 0x1000)
            self.erases += 1
        elif cmd == 0xA0:
            src, n, off = g.word("fl_src"), g.byte("fl_len"), addr - self.START
            if not 0 <= off <= len(self.area) - n or not n:
                self.errors.append(f"program {n} bytes at {addr:#06x}")
                status = 2
            else:
                for k in range(n):
                    if self.area[off + k] != 0xFF:
                        self.errors.append(f"program over {self.area[off + k]:#04x} at {addr + k:#06x}")
                    self.area[off + k] &= mem[src + k]
                self._show(off, n)
                self.programmed += n
        else:
            self.errors.append(f"unknown flash command {cmd:#04x}")
        g.poke("fl_status", 0, status)
        g.pb.register_file.PC = self.call + 3   # past the call
