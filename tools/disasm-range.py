#!/usr/bin/env python3
"""Quick ad-hoc disassembly of a vram range of the main ELF or an overlay: disasm-range.py <file> <start> <end>"""
import struct
import sys

import rabbitizer

from elfinfo import load_image

path, start, end = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3], 0)
img = load_image(path)
for addr in range(start, end, 4):
    word = struct.unpack_from("<I", img.data, addr - img.vram)[0]
    insn = rabbitizer.Instruction(word, addr, rabbitizer.InstrCategory.R5900)
    print(f"{addr:08X}: {word:08X}  {insn.disassemble()}")
