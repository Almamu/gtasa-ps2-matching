#!/usr/bin/env python3
"""Compare what a draft computes with what the game computes, register numbers aside: the first step on any draft.

    python tools/semantic-audit.py SRC FUNC [--target T] [-a]
    python tools/semantic-audit.py --all [--target T] [-v]

Compiles SRC (with its unit's compiler and flags, -DNONMATCHING) and turns FUNC's code and the game's into tokens that
keep everything but register numbers: the opcode, every immediate and shift amount, stack offsets (`0x3AC(sp)`), $zero,
$sp, $gp and $ra, call targets by name, and each symbol reference by what it refers to. Our relocations name the
symbol; the game's lui/addiu and lui/load pairs (and $gp offsets) are resolved to an address and named from the linked
ELF and the symbol_addrs files (`ThePaths+0x804`). Anonymous constants (Metrowerks' @NNNN, gcc's section-relative
.rodata/.sdata) compare by their value (`val:0.5`), since the numbers aren't shared between units. Branch targets are
left out, so code that moved still compares equal.

It prints the tokens only the game has and those only ours has (a multiset difference): each one is a candidate
semantic error in the draft (a wrong constant, member offset or array element, a shift kind, an extra or missing
operation, another callee), to check against the source before looking at placement, scheduling or register numbering.
A clean result ("no differences") means the draft does the same operations as the game and what's left is order and
registers. Pairs of tokens that differ only by position (a load order swap) cancel out; -a also prints difflib's
aligned non-equal regions, where moved code and same-operation swaps show.

FUNC is a link name, its unmangled prefix (`GenerateOneRandomCar`), or the game's address (`0x1c0640`,
`func_001C0640`): then the function in the object that the symbol files place there. A function no symbol file
names takes its address from the source: its own func_XXXXXXXX name, or the draft's `#define NAME func_XXXXXXXX` for
the matching build (p2defineapi.c's static _NodeCreate); --addr gives one by hand. --all audits every function
progress.py counts as unmatched in the target (all targets without --target), each found in the unit that owns the
matched functions around it, and prints one line each, smallest first (-v adds the differences).
"""
import argparse
import bisect
import collections
import difflib
import importlib.util
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import build as B  # noqa: E402
import mwobj  # noqa: E402
import rabbitizer  # noqa: E402

spec = importlib.util.spec_from_file_location("auto_match", ROOT / "tools/auto-match.py")
am = importlib.util.module_from_spec(spec)
spec.loader.exec_module(am)

HIDDEN = ("D_", "jtbl_", "flt_", "dbl_", "func_", ".", "$", "_gp", "anon_")  # names that say nothing about the object
R5900 = rabbitizer.InstrCategory.R5900


class Names:
    """the target's addresses as names: the linked ELF's symbols (main's too for an overlay) and the symbol files"""

    def __init__(self, target: str, game):
        t = B.TARGETS[target]
        self.game = game
        self.by_addr: dict[int, str] = {}
        self.sizes: dict[str, int] = {}
        self.main = None
        elves = [Path(t["build"]) / (t["out"] + ".elf")]
        if target != "main":
            elves.append(Path(t["build"]) / "main_symbols.elf")
        for elf in elves:
            if not elf.exists():
                continue
            out = subprocess.run([B.PREFIX + "nm", "-S", str(elf)], capture_output=True, text=True).stdout
            for line in out.splitlines():
                p = line.split()
                if len(p) == 3:
                    self._add(int(p[0], 16), p[2])
                elif len(p) == 4:
                    self._add(int(p[0], 16), p[3])
                    self.sizes[p[3]] = int(p[1], 16)
        for name, addr in game.known.items():
            self._add(addr, name)
        self.by_name = {v: k for k, v in self.by_addr.items()}
        self.by_name.update(game.known)
        self.sorted = sorted(self.by_addr)

    def _add(self, addr: int, name: str) -> None:
        if addr not in self.by_addr or self.by_addr[addr].startswith(HIDDEN):
            self.by_addr[addr] = name

    def value(self, addr: int) -> str:
        image = self.game.image
        if not 0 <= addr - image.vram < len(image.data) - 3 and self.game.slot is not None:
            # an overlay's reference to main's data
            if self.main is None:
                self.main = am.main_game()
            image = self.main.image
            if 0 <= addr - image.vram < len(image.data) - 3:
                return valstr(self.main.data_word(addr))
            return "bss"
        if not 0 <= addr - image.vram < len(image.data) - 3:
            return "bss"  # an unnamed variable without an initialiser: ours unplaced compares as the same
        return valstr(self.game.data_word(addr))

    def data(self, addr: int) -> str:
        """an address as name+offset, or an anonymous constant's value"""
        name = self.by_addr.get(addr, "")
        if name.startswith("jtbl_"):
            return "table"
        if name.startswith(("@", "anon_")):
            return self.value(addr)
        if name and not name.startswith(HIDDEN):
            return name
        i = bisect.bisect_right(self.sorted, addr) - 1
        if i >= 0:
            base = self.sorted[i]
            nm = self.by_addr[base]
            # (inside the object: an unnamed constant after a named variable is a value)
            if not nm.startswith(HIDDEN + ("@",)) and addr - base < self.sizes.get(nm, 0x2000):
                return f"{nm}+{addr - base:#x}"
        return self.value(addr)

    def region(self, addr: int) -> str:
        """the named object an address falls in, for a lui (its offset is the paired instruction's business)"""
        if self.by_addr.get(addr, "").startswith(("@", "anon_", "jtbl_")):
            return "local"
        i = bisect.bisect_right(self.sorted, addr) - 1
        while i >= 0 and self.by_addr[self.sorted[i]].startswith(HIDDEN + ("@",)):
            i -= 1
        if i >= 0 and addr - self.sorted[i] < 0x100000:
            return self.by_addr[self.sorted[i]]
        return f"{addr:#x}"


def valstr(w: int) -> str:
    f = struct.unpack("<f", struct.pack("<I", w))[0]
    return f"val:{f:.7g}" if 1e-30 < abs(f) < 1e30 or w == 0 else f"val:{w:#x}"


def regs_blind(s: str) -> str:
    s = re.sub(r"\$f\d+", "F", s)
    s = re.sub(r"\$vf\d+", "VF", s)
    s = re.sub(r"\$vi\d+", "VI", s)
    s = re.sub(r"\$(zero|sp|gp|ra)\b", lambda m: m.group(1), s)
    return re.sub(r"\$\w+", "R", s)


def sext16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


class Ours:
    """our object's symbols: anonymous constants and section-relative references read from its own data"""

    def __init__(self, obj: Path, names: Names):
        self.names = names
        self.dsyms = mwobj.data_symbols(obj)
        elf = mwobj.Object(obj)
        self.sections = {}
        self.relocated: dict[str, set[int]] = collections.defaultdict(set)  # offsets a relocation fills, by section
        for i in range(1, elf.shnum):
            sh = elf.sections[i]
            if sh[1] != 8:  # not SHT_NOBITS
                self.sections[elf.section_name(i)] = bytes(elf.data[sh[4]:sh[4] + sh[5]])
            if sh[1] == 9:  # SHT_REL: a jump table's or a pointer's entries
                for k in range(sh[5] // 8):
                    self.relocated[elf.section_name(sh[7])].add(struct.unpack_from("<I", elf.data, sh[4] + 8 * k)[0])
        self.symbols = {}  # name -> (section index, value): strings and other untyped constants too
        self.by_index = {}
        for i in range(1, elf.shnum):
            sh = elf.sections[i]
            self.by_index[i] = (elf.section_name(i), bytes(elf.data[sh[4]:sh[4] + sh[5]]) if sh[1] != 8 else b"")
        for _, name, info, shndx, off in elf.symbols():
            if 0 < shndx < elf.shnum:
                self.symbols.setdefault(name, (shndx, struct.unpack_from("<I", elf.data, off + 4)[0]))
        self.tables = {n for n, r in mwobj.data_relocations(obj).items() if r and any(e[0] == 0 for e in r)}

    def data(self, sym: str, addend: int) -> str:
        base = sym.split("+")[0]
        if base.startswith("@") and base in self.tables and addend == 0:
            return "table"
        if base.startswith(".") and addend in self.relocated.get(base, ()):
            return "table"
        if base.startswith("@") and base in self.dsyms and len(self.dsyms[base][2]) > addend:
            return valstr(struct.unpack_from("<I", (self.dsyms[base][2] + bytes(4))[addend:addend + 4])[0])
        if base in self.names.by_name:
            return self.names.data(self.names.by_name[base] + addend)
        if m := re.fullmatch(r"(?:D|jtbl|flt|dbl)_([0-9A-Fa-f]{8})", base):
            return self.names.data(int(m.group(1), 16) + addend)
        if base.startswith(".") and base in self.sections and 0 <= addend <= len(self.sections[base]) - 4:
            return valstr(struct.unpack_from("<I", self.sections[base], addend)[0])
        if base in self.dsyms and len(self.dsyms[base][2]) >= 4 + addend:
            return valstr(struct.unpack_from("<I", self.dsyms[base][2], addend)[0])
        if base in self.symbols:
            shndx, value = self.symbols[base]
            sec, data = self.by_index[shndx]
            if not data:
                return "bss"
            if value + addend < len(data):
                data = data + bytes(4)
                if value + addend in self.relocated.get(sec, ()):
                    return "table"
                return valstr(struct.unpack_from("<I", data, value + addend)[0])
        return f"SYM:{base}+{addend:#x}"

    def callee(self, sym: str) -> str:
        """a call's target as the game's names have it (`func_003331D8__Fie` is the game's func_003331D8)"""
        if sym in self.names.by_name:
            return self.names.by_addr.get(self.names.by_name[sym], sym)
        m = re.match(r"func_([0-9A-Fa-f]{8})", sym)
        if m:
            addr = int(m.group(1), 16)
            return self.names.by_addr.get(addr, f"{addr:#x}")
        return sym

    def region(self, sym: str) -> str:
        base = sym.split("+")[0]
        if base.startswith(("@", ".")) or base not in self.names.by_name:
            return "local"
        return self.names.region(self.names.by_name[base])


ALTERNATIVE: dict[str, str] = {}  # a game token naming a variable -> the same with its value


def game_data(op: str, names: Names, addr: int) -> str:
    """the game's reference to data, remembering its value: our unit may have its own constant with that value, which
    the original's linker merged with the variable (a {1, 1, 1, 1} initialiser is FullLight's words in the game)"""
    token = f"{op} %lo({names.data(addr)})"
    if not token.startswith(f"{op} %lo(val:"):
        ALTERNATIVE[token] = f"{op} %lo({names.value(addr)})"
    return token


def difference(g: list, o: list) -> tuple[collections.Counter, collections.Counter]:
    """the tokens only the game has and those only ours has, a name matching our constant of the same value"""
    cg, co = collections.Counter(g), collections.Counter(o)
    only_g, only_o = cg - co, co - cg
    for token in list(only_g):
        alt = ALTERNATIVE.get(token)
        while alt and only_g[token] and only_o[alt]:
            only_g[token] -= 1
            only_o[alt] -= 1
    return +only_g, +only_o


def tokens(ws, start: int, names: Names, rel=None, ours: Ours | None = None, gp: int = am.GP) -> list[str]:
    out = []
    hi: dict = {}  # the game's: register -> its lui's value
    for i, w in enumerate(ws):
        ins = rabbitizer.Instruction(w, start + 4 * i, R5900)
        op = ins.getOpcodeName()
        if op in ("jal", "j"):
            if rel is not None and i in rel:
                out.append(f"{op} {ours.callee(rel[i][1])}")
            else:
                t = ins.getInstrIndexAsVram()
                out.append(f"{op} {names.by_addr.get(t, hex(t))}")
            continue
        if ins.isBranch():
            out.append(op)
            continue
        args = ins.disassemble().partition(" ")[2].strip()
        if rel is not None:
            if i in rel:
                kind, sym = rel[i]
                addend = sext16(w & 0xFFFF)
                if kind == "R_MIPS_HI16":
                    out.append(f"{op} %hi")
                elif kind in ("R_MIPS_LO16", "R_MIPS_GPREL16", "R_MIPS_LITERAL"):
                    out.append(f"{op} %lo({ours.data(sym, addend)})")
                else:
                    out.append(f"{op} {kind}({sym})")
                continue
            out.append(f"{op} {regs_blind(args)}".strip())
            continue
        # the game's: pair each lui with the first instruction using its register as a base or addiu source
        if op == "lui":
            r = ins.rt
            val = (w & 0xFFFF) << 16
            target = None
            for j in range(i + 1, min(i + 40, len(ws))):
                jn = rabbitizer.Instruction(ws[j], start + 4 * j, R5900)
                jop = jn.getOpcodeName()
                try:
                    if (jn.doesLoad() or jn.doesStore()) and jn.rs == r:
                        target = val + sext16(ws[j] & 0xFFFF)
                        break
                    if jop == "addiu" and jn.rs == r:
                        target = val + sext16(ws[j] & 0xFFFF)
                        break
                    if jop == "ori" and jn.rs == r:
                        break
                    if jn.modifiesRt() and jn.rt == r and not jn.doesStore():
                        break
                    if jn.modifiesRd() and jn.rd == r:
                        break
                except Exception:
                    pass
            if target is not None and 0x100000 <= target < 0x2000000:
                out.append("lui %hi")
            else:
                out.append(f"{op} {regs_blind(args)}")
                continue
            hi[r] = val
            continue
        base = None
        try:
            if ins.doesLoad() or ins.doesStore() or op == "addiu":
                base = ins.rs
        except Exception:
            pass
        if base is not None and base in hi:
            addr = hi[base] + sext16(w & 0xFFFF)
            out.append(game_data(op, names, addr))
            try:
                if ins.modifiesRt() and ins.rt in hi and ins.rt != base:
                    del hi[ins.rt]
            except Exception:
                pass
            if op == "addiu" and ins.rt == base:
                del hi[base]
            continue
        if base is not None and base.name == "gp" and gp:
            out.append(game_data(op, names, gp + sext16(w & 0xFFFF)))
            continue
        try:
            if ins.modifiesRt() and ins.rt in hi:
                del hi[ins.rt]
            if ins.modifiesRd() and ins.rd in hi:
                del hi[ins.rd]
        except Exception:
            pass
        out.append(f"{op} {regs_blind(args)}".strip())
    return out


class Audit:
    def __init__(self, target: str):
        if target != "main":
            am.select_target(target)
        self.target = target
        self.game = am.Game()
        self.names = Names(target, self.game)
        self.objects: dict[str, tuple] = {}

    def compile(self, src: str):
        if src in self.objects:
            return self.objects[src]
        unit = next(u for u in B.units(self.target) if u["src"] == src)
        obj = ROOT / "build/semantic-audit" / f"{Path(src).name}.{os.getpid()}.o"
        if obj.exists():
            obj.unlink()
        B.compile_unit(unit, obj, nonmatching=True)
        gp0 = mwobj.initial_gp(obj) if unit.get("compiler") in B.EE_GCC_COMPILERS else 0
        funcs, _ = am.functions(obj, gp0)
        ours = Ours(obj, self.names)
        for f in (obj, obj.with_suffix(".s")):
            f.unlink(missing_ok=True)
        self.objects[src] = (funcs, ours)
        return self.objects[src]

    @staticmethod
    def aliases(src: str) -> dict[str, int]:
        """Addresses the source gives names that no symbol file has: a function named for its address (func_XXXXXXXX,
        before it has a symbol_addrs entry) and a draft's `#define NAME func_XXXXXXXX` (the matching build's name for a
        static the NONMATCHING one defines, p2defineapi.c's _NodeCreate)."""
        text = (ROOT / src).read_text(errors="replace")
        out = {f"func_{a.upper()}": int(a, 16) for a in re.findall(r"\bfunc_([0-9A-Fa-f]{8})\b", text)}
        for name, a in re.findall(r"^\s*#\s*define\s+(\w+)\s+func_([0-9A-Fa-f]{8})\s*$", text, re.M):
            out.setdefault(name, int(a, 16))
        return out

    def address(self, src: str, name: str) -> int | None:
        if name in self.game.known:
            return self.game.known[name]
        aliases = self.aliases(src)
        return aliases.get(name, aliases.get(name.split("__")[0]))

    def find(self, funcs: dict, func: str, src: str, addr: int | None = None) -> tuple[str, int]:
        m = re.fullmatch(r"(?:0x|func_)([0-9A-Fa-f]+)", func)
        if m:
            addr = int(m.group(1), 16)
            for name in funcs:
                if self.address(src, name) == addr:
                    return name, addr
            raise LookupError(f"no function in the object is placed at {addr:#x}")
        name = next((n for n in funcs if n == func), None) or \
            next((n for n in funcs if n.split("__")[0] == func or n.startswith(func + "__") or
                  (len(func) > 8 and n.startswith(func))), None)
        if name is None:
            raise LookupError(f"{func}: not in the object")
        if addr is None:
            addr = self.address(src, name)
        if addr is None:
            raise LookupError(f"{name}: no address in the symbol files or the source (--addr gives one)")
        return name, addr

    def run(self, src: str, func: str, addr: int | None = None):
        funcs, ours = self.compile(src)
        name, addr = self.find(funcs, func, src, addr)
        words, relocs = funcs[name]
        words = am.trim(words)
        rel = {i: (k, s) for i, k, s in relocs}
        nxt = self.game.next_of(addr)
        n = (nxt - addr) // 4
        while n and self.game.word(addr + 4 * (n - 1)) == 0:
            n -= 1
        g = tokens([self.game.word(addr + 4 * i) for i in range(n)], addr, self.names)
        o = tokens([w for w, _ in words], addr, self.names, rel, ours)
        return name, addr, g, o


def report(name: str, addr: int, g: list, o: list, aligned: bool) -> None:
    only_g, only_o = difference(g, o)
    print(f"{name} @ {addr:#x}: game {len(g)}, ours {len(o)}")
    if not only_g and not only_o:
        print("  no differences: the same operations, in another order or other registers")
    for t, c in sorted(only_g.items()):
        print(f"  game only {c:3}  {t}")
    for t, c in sorted(only_o.items()):
        print(f"  ours only {c:3}  {t}")
    if aligned:
        sm = difflib.SequenceMatcher(None, g, o, autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == "equal":
                continue
            print(f"-- {tag} game {addr + 4 * i1:#x}..{addr + 4 * i2:#x} ours [{j1}:{j2}]")
            for k in range(max(i2 - i1, j2 - j1)):
                gl = g[i1 + k] if i1 + k < i2 else ""
                ol = o[j1 + k] if j1 + k < j2 else ""
                print(f"   {gl:45} | {ol}")


def unmatched(target: str):
    """(address, words, owning unit candidates) of the target's unmatched functions"""
    import importlib.util
    _s = importlib.util.spec_from_file_location("progress", Path(__file__).resolve().parent / "unit-progress.py")
    progress = importlib.util.module_from_spec(_s)
    _s.loader.exec_module(progress)
    t = B.TARGETS[target]
    addrs = B.symbol_addresses(t)
    matched = progress.matched_addresses(target, addrs)
    owners = sorted((addrs[s], u["src"]) for u in B.units(target) for s in u.get("matched") or [] if s in addrs)
    keys = [a for a, _ in owners]
    for vram, size, kind in progress.symbol_sizes(t):
        if kind in progress.CODE and not progress.is_library(target, vram) and vram not in matched:
            i = bisect.bisect_left(keys, vram)
            cands = []
            for j in (i - 1, i):
                if 0 <= j < len(owners) and owners[j][1] not in cands:
                    cands.append(owners[j][1])
            yield vram, size // 4, cands


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src", nargs="?")
    ap.add_argument("func", nargs="?")
    ap.add_argument("--target", "-t", default=None)
    ap.add_argument("-a", "--aligned", action="store_true", help="also print the aligned non-equal regions")
    ap.add_argument("--all", action="store_true", help="audit every unmatched function")
    ap.add_argument("-v", "--verbose", action="store_true", help="with --all: print each function's differences")
    ap.add_argument("--addr", type=lambda s: int(s, 16),
                    help="FUNC's address in the game (hex), for a function no symbol file or source name places")
    args = ap.parse_args()
    if not args.all:
        if not args.src or not args.func:
            ap.error("SRC and FUNC, or --all")
        audit = Audit(args.target or "main")
        report(*audit.run(args.src, args.func, args.addr), args.aligned)
        return
    rows = []
    for target in [args.target] if args.target else list(B.TARGETS):
        audit = None
        for vram, size, cands in unmatched(target):
            audit = audit or Audit(target)
            result = None
            errors = []
            for src in cands:
                try:
                    result = (src, *audit.run(src, f"0x{vram:x}"))
                    break
                except (LookupError, SystemExit, Exception) as e:
                    errors.append(f"{src}: {e}")
            rows.append((size, target, vram, result, errors))
    for size, target, vram, result, errors in sorted(rows, key=lambda r: r[0]):
        if result is None:
            print(f"{target:8} {vram:#x} {size:5}  not found ({'; '.join(errors) or 'no unit around it'})")
            continue
        src, name, addr, g, o = result
        only_g, only_o = difference(g, o)
        dg, do = sum(only_g.values()), sum(only_o.values())
        state = "clean" if not dg and not do else f"game-only {dg}, ours-only {do}"
        print(f"{target:8} {vram:#x} {size:5}  {state:28} {name}  ({src})")
        if args.verbose and (dg or do):
            for t, c in sorted(only_g.items()):
                print(f"        game only {c:3}  {t}")
            for t, c in sorted(only_o.items()):
                print(f"        ours only {c:3}  {t}")


if __name__ == "__main__":
    main()
