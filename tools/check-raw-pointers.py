#!/usr/bin/env python3
"""Lists data words in the disassembly that are still raw addresses into the executable instead of symbols.

A build can match byte for byte with these, but they won't follow the code or data they point to once anything
moves, so the shiftable (non-matching) build breaks. Each one is either a missed reference (needs a symbol) or a
constant that happens to look like an address (fine to leave).

    python tools/check-raw-pointers.py [asm/main] [--list]
"""
import re
import sys
from collections import Counter
from pathlib import Path

LO, HI = 0x00100000, 0x008A5200  # main image + overlay slot
TEXT_END = 0x005A2280
WORD = re.compile(r"/\* [0-9A-F]+ ([0-9A-F]{8}) [0-9A-F]{8} \*/ \.word (0x[0-9A-Fa-f]+)\b")


def declared_ranges(path: Path) -> list[tuple[int, int]]:
    """symbols declared with can_reference:False: their words are known not to be pointers"""
    out = []
    for line in path.read_text().splitlines() if path.exists() else []:
        m = re.match(r"\w+ = (0x[0-9A-Fa-f]+); //.*size:(0x[0-9A-Fa-f]+).*can_reference:False", line)
        if m:
            out.append((int(m.group(1), 16), int(m.group(1), 16) + int(m.group(2), 16)))
    return out


def main() -> None:
    skip = [r for p in Path("config").glob("symbol_addrs*.txt") for r in declared_ranges(p)]
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    root = Path(args[0] if args else "asm/main")
    hits = []
    for path in sorted(root.rglob("*.s")):
        for line in path.open():
            m = WORD.search(line)
            if m:
                val = int(m.group(2), 16)
                if LO <= val < HI and val % 4 == 0 and not any(s <= int(m.group(1), 16) < e for s, e in skip):
                    hits.append((int(m.group(1), 16), val, path))
    into_text = [h for h in hits if h[1] < TEXT_END]
    print(f"{len(hits)} raw address-like words ({len(into_text)} pointing into .text)")
    for region, n in sorted(Counter(h[0] >> 16 for h in hits).items()):
        print(f"  {region << 16:08X}: {n}")
    if "--list" in sys.argv:
        for at, val, path in hits:
            print(f"{at:08X} -> {val:08X}  {path}")


if __name__ == "__main__":
    main()
