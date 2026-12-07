#!/usr/bin/env python3
"""Finds functions spimdisasm merged into the one before them, from pointers to them left raw in the data.

Functions only reachable through a pointer (vtables, callback tables) aren't seen as functions when they
follow another one directly, so they're merged into it and the pointer stays a raw address. A data word that
points into .text right after a function epilogue (`jr`/`j` + delay slot, maybe nop padding) is one of those.

    python tools/gen-missed-funcs.py iso/SLES_525.41 asm/main >> config/symbol_addrs.funcs.txt
"""
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from elfinfo import load_image  # noqa: E402

TEXT_START, TEXT_END = 0x00100000, 0x005A2280
# VU1 microcode and VIF packets right after .text: its words only look like pointers by chance
VU_START, VU_END = 0x005A2280, 0x00627000
NOP = 0


def is_jump(w: int) -> bool:
    """jr $reg (returns and tail calls through a register) or j (tail calls)"""
    return (w >> 26 == 0 and w & 0x1F_FFFF == 0x08) or w >> 26 == 2


WORD = re.compile(r"/\* [0-9A-F]+ ([0-9A-F]{8}) [0-9A-F]{8} \*/ \.word (0x[0-9A-Fa-f]+)\b")


def main() -> None:
    img = load_image(sys.argv[1])
    insn = lambda a: struct.unpack_from("<I", img.data, a - img.vram)[0]  # noqa: E731

    def after_epilogue(addr: int) -> bool:
        a = addr - 4
        while a > TEXT_START and insn(a) == NOP and not is_jump(insn(a - 4)):
            a -= 4  # padding
        return is_jump(insn(a - 4))

    found = set()
    for path in sorted(Path(sys.argv[2]).rglob("*.s")):
        for line in path.open():
            m = WORD.search(line)
            if m:
                if VU_START <= int(m.group(1), 16) < VU_END:
                    continue
                val = int(m.group(2), 16)
                if TEXT_START < val < TEXT_END and val % 8 == 0 and after_epilogue(val):
                    found.add(val)
    for a in sorted(found):
        print(f"func_{a:08X} = 0x{a:08X}; // type:func")
    print(f"{len(found)} functions", file=sys.stderr)


if __name__ == "__main__":
    main()
