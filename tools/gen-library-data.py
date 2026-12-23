#!/usr/bin/env python3
"""Find the variables and constants that belong to the libraries linked as shipped (Sony's SDK, libc, libgcc,
crt0, Metrowerks' runtime) and write their addresses to config/library_data.txt, which tools/progress.py leaves
out of the counts like the libraries' code (progress.library_code). What the objects linked from their archives
(config/libraries/) take the place of is theirs: all an overlay's (MPEG.PM's libipu, libmpeg, libsdr) is that.

The libraries are linked after the game, so their data is in a few blocks of each section (BLOCKS), with some of
the game's interleaved (the game code linked between libcdvd and libpad brings its own). Inside the blocks, an asm
file is the libraries' when library code references it (libc's ctype table, say, which the game uses too), or
when nothing does and it lies between two that are (strings, padding), or is a library's version string
(`__ps2_libinfo__`, "PsIIlibcdvd 3000": no code refers to it, and the game code linked before libpad's
brings its own data). Outside them, references from library
code to data are constants splat took for addresses.
"""
import bisect
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402
import mwobj  # noqa: E402

spec = importlib.util.spec_from_file_location("progress", ROOT / "tools/unit-progress.py")
progress = importlib.util.module_from_spec(spec)
spec.loader.exec_module(progress)

BLOCKS = {
    "main": [
        (0x00627780, 0x0062B400),  # .rodata: libcdvd (from its __ps2_libinfo__), libgcc ... libc
        (0x006524A0, 0x00655670),  # .rodata: libpad ... libc (ctype, locale)
        (0x00663180, 0x00663200),  # .data: Metrowerks' runtime
        (0x0066CEC0, 0x0066D040),  # .bss: crt0's _args (the link put crt0.o's .bss after the first game file's)
        (0x0086A940, 0x008754C0),  # .bss
    ],
}
REFERENCE = re.compile(r"(?:%(?:hi|lo|gp_rel)\(|\.word\s+)([A-Za-z_][A-Za-z0-9_]*)")
AUTO_ADDRESS = re.compile(r"(?:D_|jtbl_|func_)([0-9A-F]{8})$")
OUT = ROOT / "config/library_data.txt"


def library_data(target: str) -> list[int]:
    t = build.TARGETS[target]
    objects, addrs = build.asm_objects(t), build.symbol_addresses(t)
    data = sorted(a for a, (_, sec) in objects.items() if sec != ".text")

    def owner(name: str) -> int | None:
        a = addrs.get(name)
        if a is None and (m := AUTO_ADDRESS.match(name)):
            a = int(m.group(1), 16)
        if a is None:
            return None
        i = bisect.bisect_right(data, a) - 1
        return data[i] if i >= 0 else None

    def in_blocks(a: int) -> bool:
        return any(lo <= a < hi for lo, hi in BLOCKS.get(target, []))

    # who references each data file: library code, game code, or other data (followed below)
    by_code: dict[int, set[str]] = {}
    by_data: dict[int, set[int]] = {}
    for a, (path, sec) in objects.items():
        p = ROOT / path
        if not p.exists():
            continue  # built from source: game code
        for name in REFERENCE.findall(p.read_text()):
            o = owner(name)
            if o is None or o == a:
                continue
            if sec == ".text":
                by_code.setdefault(o, set()).add("lib" if progress.is_library(target, a) else "game")
            else:
                by_data.setdefault(o, set()).add(a)
    # the library objects linked from their archives (config/libraries/): what they take the place of is theirs, and
    # what they refer to is referred to by library code
    linked = set()
    libraries = build.extract_libraries(target)
    for _, _, covered in build.placed_libraries(t, libraries):
        linked.update(covered)
    for obj, _ in libraries:
        o = mwobj.Object(obj)
        for name in {n for _, n, info, shndx, _ in o.symbols() if shndx == 0 and n}:
            if (owner_ := owner(name)) is not None:
                by_code.setdefault(owner_, set()).add("lib")
    # what code built from source references is named in config/symbol_addrs.auto.txt
    for line in (ROOT / "config/symbol_addrs.auto.txt").read_text().splitlines():
        if (m := re.search(r"^(\S+) = ", line)) and (o := owner(m.group(1))) is not None:
            by_code.setdefault(o, set()).add("game")

    def users(o: int, seen: frozenset = frozenset()) -> set[str]:
        out = set(by_code.get(o, ()))
        for d in by_data.get(o, ()):
            if d not in seen:
                out |= users(d, seen | {o})
        return out

    candidates = [o for o in data if in_blocks(o) or o in linked]
    kind = {o: users(o) | ({"lib"} if o in linked else set()) for o in candidates}
    # what the units place is the game's, whoever refers to it (a matched function's jump table has no asm left to
    # refer to it)
    for o in progress.matched_addresses(target, addrs):
        if o in kind:
            kind[o] = kind[o] | {"game"}
    from elfinfo import load_image
    image = load_image(str(t["original"]))
    result = []
    for i, o in enumerate(candidates):
        if "lib" in kind[o]:
            result.append(o)
        elif not kind[o] and image.data[o - image.vram:o - image.vram + 4] == b"PsII":
            result.append(o)
        elif not kind[o]:
            before = next((kind[c] for c in reversed(candidates[:i]) if kind[c]), set())
            after = next((kind[c] for c in candidates[i + 1:] if kind[c]), set())
            if "lib" in before and "lib" in after:
                result.append(o)
    return result


def main() -> None:
    lines = ["# The libraries' data (Sony's SDK, libc, libgcc, crt0, Metrowerks' runtime): asm files that",
             "# tools/progress.py doesn't count. Generated by tools/gen-library-data.py.", ""]
    # (an overlay's libraries' data is what its objects linked from archives take the place of: MPEG.PM's)
    for target in [t for t in build.TARGETS if t in BLOCKS or build.library_objects(t)]:
        found = library_data(target)
        lines.append(f"{target}:")
        lines += [f"  - 0x{a:08X}" for a in found]
        print(f"[{target}] {len(found)} library data files")
    OUT.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
