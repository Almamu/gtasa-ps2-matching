#!/usr/bin/env python3
"""Why `make check` fails: the make build's link (`make elf`) against the original, per symbol.

    make elf && python tools/elfdiff.py          # what differs from the original, first differences first
    python tools/elfdiff.py --target init --all  # every difference in INIT.PM
    python tools/elfdiff.py --no-bytes           # only where the symbols are (no iso/ needed)
    python tools/elfdiff.py --write-map          # refresh link/symbols.txt from a build that matches

The original executables are stripped, so their names come from link/symbols.txt: every name the matching link
gives them, with its address, size, section and object. Each one is looked up in the new link map
(build/elf/SLES_525.41.elf.xMAP) by its target, object and name, and reported when it is gone from the link, has
moved, changed size or (with iso/: the shipped SLES_525.41 and .PM files) has other bytes than the original's at its
address. Code that moved but whose instructions are the same but for what relocations fill in is reported as moved,
not as different: the first symbol that differs or moves is usually the cause, and everything after it in its
section has moved with it. Bytes the names don't cover (string literals, the literal pool) are compared too: the
first differing runs of each target, with the entry of the new map they're in.

After renaming a symbol (in a build that still matches), refresh the map with --write-map and commit it: CI checks
(--no-bytes) that it still names the build.
"""
import argparse
import collections
import hashlib
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import linkmap  # noqa: E402
from linkmap import ROOT, TARGETS, Entry  # noqa: E402

ELF_DIR = ROOT / "build/elf"
NO_BYTES = {".bss", ".sbss", ".vubss"}


def built(group: str) -> Path:
    return linkmap.ELF if group == "main" else ELF_DIR / TARGETS[group]


def matches_shipped() -> list[str]:
    """why the build isn't one --write-map can take: make's outputs against link/SLES_525.41.sha1, and make elf's
    against make's (the same link but for its symbols)"""
    problems = []
    for line in (ROOT / "link/SLES_525.41.sha1").read_text().split("\n"):
        if not line.strip():
            continue
        sha, name = line.split()
        out = ROOT / "build" / name
        if not out.exists() or hashlib.sha1(out.read_bytes()).hexdigest() != sha:
            problems.append(f"build/{name} isn't the shipped file (run `make check`)")
    if not problems:
        if linkmap.load_segments(linkmap.ELF)[0][1] != linkmap.load_segments(ROOT / "build/SLES_525.41")[0][1]:
            problems.append("build/elf/SLES_525.41.elf isn't build/SLES_525.41's link (run `make elf`)")
        for g in list(TARGETS)[1:]:
            if built(g).read_bytes() != (ROOT / "build" / TARGETS[g]).read_bytes():
                problems.append(f"build/elf/{TARGETS[g]} isn't build/{TARGETS[g]} (run `make elf`)")
    return problems


def pair(old: list[Entry], new: list[Entry]) -> tuple[list[tuple[Entry, Entry | None]], list[Entry]]:
    """each map symbol with the new link's of the same object and name (names an object has more than once, in
    order), and the new link's that the map doesn't have"""
    by_key = collections.defaultdict(list)
    for e in new:
        if not linkmap.is_label(e):
            by_key[(e.obj, e.name)].append(e)
    pairs = []
    for o in old:
        found = by_key.get((o.obj, o.name))
        pairs.append((o, found.pop(0) if found else None))
    return pairs, sorted((e for es in by_key.values() for e in es), key=lambda e: e.address)


def describe(o: Entry, n: Entry | None, shift: int, orig: linkmap.Image | None,
             ours: linkmap.Image | None) -> tuple[str, str] | None:
    """(what kind of difference, the details) of a map symbol against the new link's (where its target loads `shift`
    from the original's), None when it's the same: `changed` (its size, or its bytes where it is), `moved` (else:
    pointers in moved data differ with it), `refers to moved` (code at its address that differs only in what
    relocations fill in), `gone`"""
    if n is None:
        return "gone", "gone from the link"
    notes, kind = [], None
    moved = n.address - shift != o.address
    if moved:
        notes.append(f"moved {n.address - shift - o.address:+#x} to {n.address:08X}")
        kind = "moved"
    if n.size != o.size:
        notes.append(f"size {o.size:#x} -> {n.size:#x}")
        kind = "changed"
    if orig and ours and o.section not in NO_BYTES and o.size:
        a, b = orig.read(o.address, o.size), ours.read(n.address, n.size)
        if a is not None and b is not None and a != b:
            code = o.section in linkmap.CODE_SECTIONS
            if linkmap.same_code(a, b) if code else linkmap.same_data(a, b):
                if not notes:
                    notes.append("the same but for what relocations fill in (what it refers to moved)")
                    kind = "refers to moved"
            else:
                k = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
                notes.append(f"bytes differ from +{k:#x}")
                if not moved or o.section in linkmap.CODE_SECTIONS:
                    kind = "changed"
    return (kind, ", ".join(notes)) if notes else None


def byte_runs(orig: linkmap.Image, ours: linkmap.Image, limit: int, keep) -> list[tuple[int, int]]:
    """the first runs of differing words at the same place (from the load address) that keep(address) takes, but for
    words that are both addresses (pointers to what moved)"""
    a, b = orig.data, ours.data
    n = min(len(a), len(b)) & ~3
    words = memoryview(a)[:n].cast("I"), memoryview(b)[:n].cast("I")
    out, i = [], 0
    while i < n // 4 and len(out) < limit:
        x, y = words[0][i], words[1][i]
        if x != y and not (linkmap.is_address(x) and linkmap.is_address(y)):
            j = i + 1
            while j < n // 4 and words[0][j] != words[1][j]:
                j += 1
            if keep(ours.base + 4 * i):
                out.append((ours.base + 4 * i, 4 * (j - i)))
            i = j
        else:
            i += 1
    return out


def owner(spans: list[tuple[Entry, int]], address: int) -> Entry | None:
    for e, n in spans:
        if e.address <= address < e.address + max(n, 1):
            return e
    return None


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--target", choices=list(TARGETS), action="append", help="only these (default: all)")
    ap.add_argument("--all", action="store_true", help="every difference, not the first 20 of each kind")
    ap.add_argument("--no-bytes", action="store_true", help="don't compare bytes (iso/ isn't needed)")
    ap.add_argument("--write-map", action="store_true", help="write link/symbols.txt from this build")
    args = ap.parse_args()

    lm = linkmap.read_xmap()
    if args.write_map:
        if problems := matches_shipped():
            raise SystemExit("not writing link/symbols.txt:\n  " + "\n  ".join(problems))
        print(f"link/symbols.txt: {linkmap.write_symbols(lm)} symbols")
        return

    symbols, extents = linkmap.read_symbols()
    iso = ROOT / "iso"
    with_bytes = not args.no_bytes
    if with_bytes and not (iso / "SLES_525.41").exists():
        print("iso/ has no SLES_525.41: comparing where the symbols are only (--no-bytes)")
        with_bytes = False
    limit = None if args.all else 20
    differs = False
    for g in args.target or TARGETS:
        # an overlay loads after main (the LCF's AFTER(main)): when main's size changes, its addresses all shift
        shift = lm.extents[g][0] - extents[g][0]
        size = lm.extents[g][1] - lm.extents[g][0]
        orig = ours = None
        same_file = True
        if with_bytes:
            orig, ours = linkmap.Image(g, iso / TARGETS[g]), linkmap.Image(g, built(g))
            same_file = (iso / TARGETS[g]).read_bytes() == built(g).read_bytes() if g != "main" else \
                linkmap.load_segments(iso / TARGETS[g]) == linkmap.load_segments(built(g))
        pairs, new = pair(symbols[g], lm.entries[g])
        found = [(o, n, d) for o, n in pairs if (d := describe(o, n, shift, orig, ours))]
        head = f"{TARGETS[g]}: {len(pairs)} symbols"
        if with_bytes:
            head += ", the original's bytes" if same_file else ", bytes differ"
        notes = []
        if shift:
            notes.append(f"loads at {lm.extents[g][0]:08X}, {shift:+#x} from the original's (main's size changed): "
                         "its symbols are compared by where they are from there")
        if size != extents[g][1] - extents[g][0]:
            notes.append(f"its memory size is {size:#x}, the original's {extents[g][1] - extents[g][0]:#x}")
        # the bytes no name covers (literals, the literal pool, the linker's), while nothing has moved
        runs = []
        if with_bytes and not same_file and not any(d[0] in ("moved", "gone") for *_, d in found):
            spans = linkmap.spans(lm.entries[g], lm.extents[g][1])

            def unnamed(a: int) -> bool:
                e = owner(spans, a)
                return e is None or linkmap.is_label(e)
            runs = byte_runs(orig, ours, limit or 1 << 30, unnamed)
        if same_file and not found and not new and not notes:
            print(head + ", all in place")
            continue
        differs = True
        print(f"{head}; {len(found)} differ, {len(new)} new")
        for line in notes:
            print("  " + line)
        kinds = collections.Counter(d[0] for *_, d in found)
        if kinds:
            print("  " + ", ".join(f"{k}: {c}" for k, c in kinds.most_common()))
        by_obj = collections.Counter(o.obj for o, *_ in found)
        if len(by_obj) > 1:
            print("  most in: " + ", ".join(f"{k} {c}" for k, c in by_obj.most_common(8)))
        # what changed first, then what moved: the first of each is usually the cause
        found.sort(key=lambda f: (f[2][0] != "changed", f[2][0] != "gone", f[0].address))
        for o, n, d in found[:limit]:
            print(f"  {o.address:08X} {o.section:8} {o.name}  ({o.obj}): {d[1]}")
        if limit is not None and len(found) > limit:
            print(f"  ... {len(found) - limit} more (--all)")
        for e in new[:limit]:
            print(f"  {e.address:08X} {e.section:8} {e.name}  ({e.obj}): new, not in link/symbols.txt")
        if limit is not None and len(new) > limit:
            print(f"  ... {len(new) - limit} more new (--all)")
        if runs:
            print("  bytes no symbol names that differ:")
            for a, n in runs[:limit]:
                e = owner(spans, a)
                print(f"    {a:08X} {n:#x} bytes, in " + (f"{e.name} ({e.obj})" if e else "the linker's"))
        elif with_bytes and not same_file and not found and not new:
            print("  the symbols are the original's: what differs is outside them (headers, the linker's)")
    sys.exit(1 if differs else 0)


if __name__ == "__main__":
    main()
