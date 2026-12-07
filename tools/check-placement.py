#!/usr/bin/env python3
"""Reports the first objects the linker didn't put at their original address, from the link map.

Only objects still named after their address (func_XXXXXXXX, D_XXXXXXXX, jtbl_, vu_) can be checked.

    python tools/check-placement.py [build/main/SLES_525.41.map]
"""
import re
import sys

ENTRY = re.compile(r"^ \.(?:text|data|rodata|sdata|sbss|bss|ctor)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) (\S+/(?:func|D|jtbl|vu)_([0-9A-F]{8})\.\S+\.o)$")

bad = 0
for line in open(sys.argv[1] if len(sys.argv) > 1 else "build/main/SLES_525.41.map"):
    m = ENTRY.match(line.rstrip())
    if m and int(m.group(2), 16) and int(m.group(1), 16) != int(m.group(4), 16):
        if bad < 5:
            print(f"{m.group(3)}: at 0x{int(m.group(1), 16):08X}, size 0x{int(m.group(2), 16):X}")
        bad += 1
print(f"{bad} misplaced objects")
sys.exit(1 if bad else 0)
