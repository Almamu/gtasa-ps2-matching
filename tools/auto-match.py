#!/usr/bin/env python3
"""Finds the PC version's functions in the PS2 game by compiling them, and names what they use.

    python tools/auto-match.py src/Game/Core/Clock.cpp ...      # or no files: every file that compiles

Each source file is compiled with the game's compiler (at -O4,p and -O4: the flags differ per file, the one
that matches more is kept), and each of its global functions is looked for in the main executable's code,
byte for byte with relocated fields masked. One found at exactly one function start is a match, and the
original's relocated fields then give the addresses of everything it references: the functions it calls,
the variables it reads (%hi/%lo, $gp). Those become names (config/symbol_addrs.auto.txt), the matched
functions go into the file's unit (config/units.yaml), and `tools/build.py --split` then has to rebuild the
executable byte for byte: the final check.

The file's anonymous constants (floats, string literals) and static variables a match uses are placed by
address too (the unit's `constants`), once their bytes are the original's and they fit the asm file they
replace. Not matched yet: functions that call static functions, inline copies (weak symbols, one per file), and
functions under 4 instructions.
"""
import argparse
import collections
import importlib.util
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from elfinfo import load_image  # noqa: E402
import mwobj  # noqa: E402

_spec = importlib.util.spec_from_file_location("build", ROOT / "tools/build.py")
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)

OBJDUMP = build.PREFIX + "objdump"
AUTO = ROOT / "config/symbol_addrs.auto.txt"
GP = 0x0066B1F0
TEXT = (0x00100000, 0x005A2280)
FLAG_SETS = ["-O4,p", "-O4"]
# Metrowerks' C++ extensions (anonymous structs, which the PC version's headers use) change some of the code
# (CBox::Recalc only matches without them): tried only for files that don't compile without
EXTENSIONS = " -pragma 'cpp_extensions on'"
MIN_WORDS = 4
SYMBOL = re.compile(r"^[0-9a-f]+ <(\S+)>:$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]{8})\s")
RELOC = re.compile(r"^\s*([0-9a-f]+): (R_MIPS_\w+)\s+(\S+)")
RELOC_MASK = {"R_MIPS_26": 0xFC000000, "R_MIPS_HI16": 0xFFFF0000, "R_MIPS_LO16": 0xFFFF0000,
              "R_MIPS_GPREL16": 0xFFFF0000}
AUTO_NAME = re.compile(r"(func|D|jtbl|vu)_[0-9A-F]+$")
# what splat accepts as a symbol's name: Metrowerks mangles template arguments literally (CLinkList<...>)
VALID_NAME = re.compile(r"[A-Za-z_$.][A-Za-z0-9_$.]*$")


def sext16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def functions(obj: Path):
    """{name: (words [(word, mask)], relocs [(index, type, symbol)])} and {name: binding}"""
    out = subprocess.run([OBJDUMP, "-d", "-r", "-z", str(obj)], capture_output=True, text=True, check=True).stdout
    funcs = {}
    cur = None
    for line in out.splitlines():
        if m := SYMBOL.match(line):
            cur = funcs.setdefault(m.group(1), ([], []))
        elif cur is not None and (m := INSN.match(line)):
            cur[0].append([int(m.group(2), 16), 0xFFFFFFFF])
        elif cur is not None and (m := RELOC.match(line)):
            cur[0][-1][1] = RELOC_MASK.get(m.group(2), 0)
            cur[1].append((len(cur[0]) - 1, m.group(2), m.group(3)))
    table = subprocess.run([OBJDUMP, "-t", str(obj)], capture_output=True, text=True, check=True).stdout
    binding = {}  # every symbol's: g (global), w (weak), l (local)
    for line in table.splitlines():
        parts = line.split()
        if len(parts) >= 5 and parts[1] in ("g", "w", "l"):
            binding[parts[-1]] = parts[1]
    return funcs, binding


def compile_obj(src: str, flags: str) -> Path | None:
    tag = re.sub(r"[^A-Za-z0-9]+", "_", flags)
    obj = ROOT / "build/automatch" / f"{src}.{tag}.o"
    try:
        build.compile_unit({"src": src, "flags": flags}, obj, nonmatching=False)
    except SystemExit:
        return None
    mwobj.rename_symbols(obj)  # template instances' names, as the build gives them (tools/build.py prepare_unit)
    return obj


class Game:
    def __init__(self):
        t = build.TARGETS["main"]
        img = load_image(str(t["original"]))
        self.words = struct.unpack_from(f"<{(TEXT[1] - TEXT[0]) // 4}I", img.data, TEXT[0] - img.vram)
        self.index = collections.defaultdict(list)
        for i, w in enumerate(self.words):
            self.index[w].append(i)
        objects = build.asm_objects(t)
        self.starts = {a for a, (_, sec) in objects.items() if sec == ".text"}
        self.known = build.symbol_addresses(t)
        self.image = img
        # the asm files of data, and the address each one ends at (the next one's start)
        self.data_objects = {a: sec for a, (_, sec) in objects.items() if sec != ".text"}
        starts = sorted(objects)
        self.next_start = {a: b for a, b in zip(starts, starts[1:])}

    def constant_fits(self, addr: int, section: str, body: bytes, size: int) -> bool:
        """a unit's constant or static variable can take the place of the asm file at addr: it starts one, has
        the original's bytes, and ends where it does (up to the next file's alignment, zeros in between)"""
        own = self.data_objects.get(addr)
        kind = {"data": "rodata"}  # the game's 0x5A2280 region is .data typed rodata (tools/gen-split.py)
        if own is None or kind.get(own.lstrip("."), own.lstrip(".")) != \
                kind.get(section.lstrip(".").split(".")[0], section.lstrip(".").split(".")[0]):
            return False
        nxt = self.next_start.get(addr)
        if nxt is None:
            return False
        end = addr + size
        align = build.lowest_bit_alignment(nxt)
        if size > nxt - addr or (end + align - 1) & ~(align - 1) != nxt:
            return False  # anything else moves what follows
        if own in (".sbss", ".bss"):
            return True  # no bytes to compare
        off = addr - self.image.vram
        if self.image.data[off:off + size] != body:
            return False
        return not any(self.image.data[end - self.image.vram:nxt - self.image.vram])

    def word(self, addr: int) -> int:
        return self.words[(addr - TEXT[0]) // 4]

    def find(self, name: str, words) -> list[int]:
        if name in self.known:
            addr = self.known[name]
            return [addr] if self.matches(addr, words) else []
        anchor = next((i for i, (w, m) in enumerate(words) if m == 0xFFFFFFFF and w), None)
        if anchor is None:
            return []
        hits = []
        for pos in self.index.get(words[anchor][0], []):
            addr = TEXT[0] + (pos - anchor) * 4
            if addr in self.starts and self.matches(addr, words):
                hits.append(addr)
        return hits

    def matches(self, addr: int, words) -> bool:
        start = (addr - TEXT[0]) // 4
        if start < 0 or start + len(words) > len(self.words):
            return False
        return all((self.words[start + i] ^ w) & m == 0 for i, (w, m) in enumerate(words))

    def references(self, addr: int, words, relocs, binding, data_syms):
        """(symbol -> address, constant -> address) from the original's relocated fields, or None if something
        can't be placed: the file's anonymous constants and static variables are placed by address like the
        rest; sections and static functions aren't"""
        out, consts = {}, {}
        for n, (i, kind, sym) in enumerate(relocs):
            local = sym.startswith("@") or binding.get(sym) == "l"
            if sym.startswith(".") or (local and sym not in data_syms):
                return None
            orig, comp = self.word(addr + 4 * i), words[i][0]
            if kind == "R_MIPS_26":
                pc = addr + 4 * i + 4
                value = ((orig & 0x3FFFFFF) << 2) | (pc & 0xF0000000)
                value -= (comp & 0x3FFFFFF) << 2
            elif kind == "R_MIPS_HI16":
                lo = next((j for j, k, s in relocs[n + 1:] if k == "R_MIPS_LO16" and s == sym), None)
                if lo is None:
                    return None
                value = ((orig & 0xFFFF) << 16) + sext16(self.word(addr + 4 * lo) & 0xFFFF)
                value -= ((comp & 0xFFFF) << 16) + sext16(words[lo][0] & 0xFFFF)
            elif kind == "R_MIPS_LO16":
                continue  # with its HI16
            elif kind == "R_MIPS_GPREL16":
                value = GP + sext16(orig & 0xFFFF) - sext16(comp & 0xFFFF)
            else:
                return None
            value &= 0xFFFFFFFF
            target = consts if local else out
            if target.get(sym, value) != value:
                return None
            target[sym] = value
        for sym, value in consts.items():
            _, section, body, size = data_syms[sym]
            if not self.constant_fits(value, section, body, size):
                return None
        return out, consts


def trim(words):
    words = [list(w) for w in words]
    while words and words[-1][0] == 0 and words[-1][1] == 0xFFFFFFFF:
        words.pop()  # alignment padding
    return words


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("sources", nargs="*")
    args = ap.parse_args()
    sources = args.sources or sorted(str(p) for p in (ROOT / "src/Game").rglob("*.cpp"))
    sources = [str(Path(s).resolve().relative_to(ROOT)) for s in sources]
    game = Game()

    names: dict[str, int] = {}
    by_addr: dict[int, str] = {a: n for n, a in game.known.items()}
    unit_matches: dict[str, tuple[str, list[str]]] = {}
    skipped = collections.Counter()
    # inline copies and template instances other units already place (when only some files are processed)
    claimed: dict[str, str] = {}
    for unit in build.units("main"):
        if unit["src"] not in sources:
            claimed.update({sym: unit["src"] for sym in unit.get("matched") or []})
    for src in sources:
        best = None
        flag_sets = list(FLAG_SETS)
        for flags in flag_sets:
            obj = compile_obj(src, flags)
            if obj is None:
                if not flags.endswith(EXTENSIONS):
                    flag_sets += [f + EXTENSIONS for f in FLAG_SETS if f + EXTENSIONS not in flag_sets]
                    continue
                skipped["doesn't compile"] += 1
                break
            funcs, binding = functions(obj)
            data_syms = mwobj.data_symbols(obj)
            found = []
            for name, (words, relocs) in funcs.items():
                # global functions, and inline copies and template instances (Metrowerks' binding 13, which
                # objdump shows as none): the game has one copy of each, claimed by the first unit found with it
                if binding.get(name, "g") != "g":
                    continue  # static functions
                words = trim(words)
                if len(words) < MIN_WORDS:
                    continue
                hits = game.find(name, words)
                if len(hits) != 1:
                    continue
                result = game.references(hits[0], words, relocs, binding, data_syms)
                if result is None:
                    skipped["uses a static function, or a constant that doesn't fit"] += 1
                    continue
                refs, consts = result
                found.append((name, hits[0], refs, consts))
            if best is None or len(found) > len(best[1]):
                best = (flags, found, set(funcs))
        if not best:
            continue  # doesn't compile: its unit (if any) is left as it is
        # a file that compiles always gets its unit refreshed, even when nothing matches any more
        flags, found, defined = best
        accepted, constants = [], {}
        for name, addr, refs, consts in found:
            # the file's constants have one address each: a function that wants one elsewhere (the original had
            # two copies of a string the compiler pools into one, say) or another constant at the same address
            const_addrs = {a: c for c, a in constants.items()}
            if any(constants.get(c, a) != a or const_addrs.get(a, c) != c for c, a in consts.items()):
                skipped["a constant another function of the file has elsewhere"] += 1
                continue
            if claimed.get(name, src) != src:
                skipped["an inline copy another file places"] += 1
                continue
            proposed = {name: addr, **refs}
            if not all(VALID_NAME.match(n) for n in proposed):
                skipped["a name splat can't take (template arguments)"] += 1
                continue
            if any(names.get(n, a) != a or game.known.get(n, a) != a for n, a in proposed.items()) or \
                    any(by_addr.get(a, n) != n and not AUTO_NAME.match(by_addr[a]) for n, a in proposed.items()):
                skipped["name or address taken differently"] += 1
                continue
            for n, a in proposed.items():
                names[n] = a
                by_addr[a] = n
            accepted.append(name)
            claimed[name] = src
            constants.update(consts)
        unit_matches[src] = (flags, accepted, defined, constants)
        if accepted:
            print(f"{src} ({flags}): {len(accepted)} of {len(found)} found functions")

    write_names(names, game)
    write_units(unit_matches)
    total = sum(len(v[1]) for v in unit_matches.values())
    print(f"{total} functions matched in {sum(1 for v in unit_matches.values() if v[1])} files; {len(names)} names; skipped: {dict(skipped)}")


def write_names(names: dict[str, int], game: Game) -> None:
    """the new names, minus those another symbol file has; addresses other generated files call func_/D_ lose
    that entry (splat refuses two names for an address)"""
    new = {n: a for n, a in names.items() if n not in game.known}
    taken = set(new.values())
    for f in sorted((ROOT / "config").glob("symbol_addrs.*.txt")):
        if f == AUTO:
            continue
        lines = f.read_text().splitlines()
        kept = [l for l in lines if not ((m := re.match(r"\s*(\S+)\s*=\s*(0x[0-9A-Fa-f]+)", l)) and
                                         AUTO_NAME.match(m.group(1)) and int(m.group(2), 16) in taken)]
        if len(kept) != len(lines):
            f.write_text("\n".join(kept) + "\n")
    old = {}
    if AUTO.exists():
        for l in AUTO.read_text().splitlines():
            if (m := re.match(r"(\S+) = (0x[0-9A-Fa-f]+);", l)) and VALID_NAME.match(m.group(1)):
                old[m.group(1)] = int(m.group(2), 16)
    old.update(new)
    lines = ["// Generated by tools/auto-match.py: names of the PC version's symbols, from the functions found in the",
             "// game and what they reference"]
    for n, a in sorted(old.items(), key=lambda kv: kv[1]):
        kind = " // type:func" if TEXT[0] <= a < TEXT[1] else ""
        lines.append(f"{n} = 0x{a:08X};{kind}")
    AUTO.write_text("\n".join(lines) + "\n")


def write_units(unit_matches: dict) -> None:
    import yaml
    cfg = yaml.safe_load(build.UNITS.read_text()) or {}
    units = cfg.setdefault("main", [])
    for src, (flags, funcs, defined, constants) in unit_matches.items():
        unit = next((u for u in units if u["src"] == src), None)
        if unit is None:
            if not funcs:
                continue
            unit = {"src": src}
            units.append(unit)
        if flags != build.DEFAULT_CFLAGS:
            unit["flags"] = flags
        else:
            unit.pop("flags", None)
        # the file's functions as found now (a match that no longer holds goes); its variables, listed by hand, stay
        kept = [s for s in unit.get("matched") or [] if s not in defined]
        unit["matched"] = sorted(set(kept) | set(funcs))
        # the anonymous constants and static variables they use, by address: their names are the object's own
        if constants:
            unit["constants"] = {sym: constants[sym] for sym in sorted(constants)}
        else:
            unit.pop("constants", None)
    units[:] = [u for u in units if u.get("matched")]
    header = build.UNITS.read_text().split("\nmain:")[0]
    body = yaml.safe_dump({"main": units}, sort_keys=False, width=120)
    # constants' addresses in hex (YAML reads 0x... as a number too)
    body = re.sub(r"^(    \S+: )(\d+)$", lambda m: f"{m.group(1)}0x{int(m.group(2)):08X}", body, flags=re.M)
    build.UNITS.write_text(header.rstrip() + "\n\n" + body)


if __name__ == "__main__":
    main()
