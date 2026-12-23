#!/usr/bin/env python3
"""Proposes names for SA's symbols from GTA III PS2's unstripped executable (SLES_503.30, PAL).

    make elf                                  # the matched ELF and link map it reads
    python tools/gta3-names.py [--null-test] [--gta3 build/gta3/SLES_503.30] [--out build/nm/gta3-candidates.tsv]

It needs GTA III PAL's executable (SLES_503.30, from that game's disc; not in the repository) at
build/gta3/SLES_503.30, or a worktree's main checkout's, or --gta3. The candidates are proposals to review: the
high-confidence ones for Sony SDK, newlib/libgcc, sky2 and RenderWare code; game C++ names mostly differ by version.

GTA III was built with the same toolchain family (MW MIPS C 2.4.1 for the game, gcc for the RenderWare 3.1/3.2
libraries) and shipped with its .symtab and the .relmain relocations, so it names a lot of the code SA shares
with it: the sky2 driver, the RW core/world/plugins and the game classes that survived into SA. The binary is
read as data only.

Method:
  1. Anchors: symbols whose (mangled) name is unique in both executables, then Class::function (or C names)
     unique on both sides whose signature changed. SA's side is the matched build's ELF and its linker map
     (build/elf/SLES_525.41.elf and its .xMAP: `make elf` first).
  2. References per function, in instruction order: calls (jal / tail j) and data/function-address references.
     GTA III's come from .relmain (LO16, GPREL16, LITERAL; R_MIPS_32 for pointers in data; section-relative
     ones resolved from the linked instruction), SA's from a lui/addiu/load/store and gp tracker over the code
     and the words of its data objects (the tracker finds 98% of GTA III's relocated references).
  3. Propagation, each matched pair voting for unmatched ones:
       - call / data-ref / pointer-table slot alignment: both reference lists aligned around the matched
         entries (difflib); equal-length unmatched runs between them pair up position by position;
       - co-reference: most counterparts of a symbol's referrers reference the same GTA III symbol (jaccard);
       - link order: an unmatched run between two matched neighbours of equal length on both sides;
       - sole unmatched referrer of a matched symbol on each side; a string referenced by one function on
         each side; unique opcode fingerprints (registers/immediates masked, >= 12 instructions) and unique
         identical code (only addresses masked; a short one counts fully only for a syscall stub).
  4. Score: the votes' weights plus the masked-opcode similarity (scaled down for functions under 8
     instructions); high confidence = mutual best, a margin over the runner-up, and enough evidence from at
     least two independent sources (or a strong one). Accepted pairs become anchors for the next round.
  5. Validation: the anchors are hidden 5-fold and re-derived from the rest (gta3-anchors.tsv lists each
     one's held-out proposal); --null-test scores with shuffled anchors to measure chance acceptances.

Writes <out> (sa_address, sa_current_name, gta3_name, gta3_address, confidence, evidence, sa_status, area),
sorted high first.
"""
import argparse
import difflib
import hashlib
import random
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLACEHOLDER = re.compile(r"^(func|D|jtbl|unk|vu|lbl|switchD|sub)_[0-9A-Fa-f]{6,8}(_[0-9A-Za-z]+)?$")


# ---------------------------------------------------------------------------------------------------- ELF

class Elf:
    def __init__(self, path: Path):
        self.path = path
        raw = path.read_bytes()
        if raw[:4] != b"\x7fELF":
            raise SystemExit(f"{path}: not an ELF")
        self.raw = raw
        shoff, = struct.unpack_from("<I", raw, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", raw, 0x2E)
        secs = []
        for i in range(shnum):
            secs.append(struct.unpack_from("<IIIIIIIIII", raw, shoff + i * shentsize))
        names_off = secs[shstrndx][4]
        self.sections = []
        for s in secs:
            name = raw[names_off + s[0]:raw.index(b"\0", names_off + s[0])].decode()
            self.sections.append(dict(name=name, type=s[1], flags=s[2], addr=s[3], off=s[4], size=s[5],
                                      link=s[6], info=s[7], entsize=s[9]))
        # loadable bytes: every allocated PROGBITS section with an address
        self.segs = sorted((s["addr"], s["addr"] + s["size"], s["off"]) for s in self.sections
                           if s["type"] == 1 and s["addr"] and s["flags"] & 2)
        self.ranges = sorted((s["addr"], s["addr"] + s["size"]) for s in self.sections
                             if s["type"] in (1, 8) and s["addr"] and s["flags"] & 2)
        self.symbols = []  # (name, value, size, type, bind, shndx), in table order
        self.files = []    # (index into symbols, file name)
        for s in self.sections:
            if s["type"] != 2:
                continue
            strtab = self.sections[s["link"]]
            for i in range(s["size"] // 16):
                n, v, sz, info, _, shn = struct.unpack_from("<IIIBBH", raw, s["off"] + i * 16)
                o = strtab["off"] + n
                name = raw[o:raw.index(b"\0", o)].decode("latin-1")
                if info & 15 == 4:
                    self.files.append((len(self.symbols), name))
                self.symbols.append((name, v, sz, info & 15, info >> 4, shn))
        self.rels = []  # (offset, type, symbol index)
        for s in self.sections:
            if s["type"] == 9:
                for i in range(s["size"] // 8):
                    off, info = struct.unpack_from("<II", raw, s["off"] + i * 8)
                    self.rels.append((off, info & 0xFF, info >> 8))

    def contains(self, addr: int) -> bool:
        return any(a <= addr < b for a, b in self.ranges)

    def word(self, addr: int):
        for a, b, off in self.segs:
            if a <= addr and addr + 4 <= b:
                return struct.unpack_from("<I", self.raw, off + addr - a)[0]
        return None

    def bytes_at(self, addr: int, n: int) -> bytes:
        for a, b, off in self.segs:
            if a <= addr < b:
                n = min(n, b - addr)
                return self.raw[off + addr - a:off + addr - a + n]
        return b""


# ---------------------------------------------------------------------------------------------------- decoding

def okey(w: int) -> int:
    """the instruction's opcode with registers and immediates masked"""
    if w == 0:
        return 0
    op = w >> 26
    if op == 0:
        return 0x1000 | (w & 63)
    if op == 1:
        return 0x2000 | ((w >> 16) & 31)
    if op in (0x10, 0x11, 0x12):
        rs = (w >> 21) & 31
        return (op << 12) | (rs << 6) | ((w & 63) if rs >= 0x10 else 0)
    if op == 0x1C:
        f = w & 63
        return 0x1C0000 | (f << 5) | (((w >> 6) & 31) if f in (8, 9, 0x28, 0x29) else 0)
    return 0x300000 | op


def rkey(w: int) -> int:
    """the instruction with only its address fields masked (jump targets, lui and gp-relative immediates)"""
    op = w >> 26
    if op in (2, 3):
        return op << 26
    if op == 0x0F or (op not in (0, 1, 0x10, 0x11, 0x12, 0x1C) and (w >> 21) & 31 == 28):
        return w & 0xFFFF0000
    return w


def sext(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


LOADSTORE = set(range(0x20, 0x40)) | {0x1A, 0x1B, 0x1E, 0x1F}


def track_refs(words, start: int, gp: int):
    """[(instruction index, kind, target address)] of a function's calls and %hi/%lo / gp-relative
    references, by a forward scan that remembers which registers hold a lui's value"""
    hi = {}
    out = []
    end = start + 4 * len(words)
    for i, w in enumerate(words):
        op = w >> 26
        rs, rt, rd = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        imm = w & 0xFFFF
        if op == 3:
            out.append((i, "call", (start & 0xF0000000) | ((w & 0x3FFFFFF) << 2)))
            for r in list(hi):
                if r < 16 or r > 23:
                    del hi[r]
            continue
        if op == 2:
            t = (start & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
            if not (start <= t < end):
                out.append((i, "call", t))
            continue
        if op == 0x0F:
            hi[rt] = imm << 16
            continue
        if op in (0x09, 0x0D, 0x19) and rs in hi:  # addiu / ori / daddiu
            a = hi[rs] + sext(imm) if op != 0x0D else hi[rs] | imm
            out.append((i, "data", a & 0xFFFFFFFF))
            hi.pop(rt, None)
            continue
        if op in (0x09, 0x19) and rs == 28:
            out.append((i, "data", (gp + sext(imm)) & 0xFFFFFFFF))
            hi.pop(rt, None)
            continue
        if op in LOADSTORE:
            if rs in hi:
                out.append((i, "data", (hi[rs] + sext(imm)) & 0xFFFFFFFF))
            elif rs == 28:
                out.append((i, "data", (gp + sext(imm)) & 0xFFFFFFFF))
            if op < 0x28 or op in (0x1A, 0x1B, 0x1E, 0x37):  # loads (lq, ld, ldl, ldr) write rt
                hi.pop(rt, None)
            continue
        if op == 0 and (w & 63) in (0x21, 0x2D) and (rs in hi or rt in hi) and rs != rt:
            v = hi.get(rs, hi.get(rt))
            hi[rd] = v  # base + index: the %lo still applies to the lui's value
            continue
        # anything else that writes a GPR forgets it
        if op == 0:
            hi.pop(rd, None)
        elif op not in (0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17, 0x01) and op < 0x20:
            hi.pop(rt, None)
    return out


# ---------------------------------------------------------------------------------------------------- symbols

class Sym:
    __slots__ = ("id", "name", "addr", "size", "kind", "local", "file", "okeys", "rkeys", "refs", "ptrs",
                 "string", "side")

    def __init__(self, side, idx, name, addr, size, kind, local, file=""):
        self.side, self.id, self.name, self.addr, self.size, self.kind = side, idx, name, addr, size, kind
        self.local, self.file = local, file
        self.okeys = ()
        self.rkeys = ()
        self.refs = []      # [(kind, target Sym)]
        self.ptrs = []      # data object: [target Sym] of its pointer words
        self.string = None


class Side:
    def __init__(self, tag):
        self.tag = tag
        self.syms = []
        self.by_name = defaultdict(list)
        self.starts = []
        self.order = []

    def add(self, *a, **k):
        s = Sym(self.tag, len(self.syms), *a, **k)
        self.syms.append(s)
        self.by_name[s.name].append(s)
        return s

    def index(self):
        self.order = sorted(self.syms, key=lambda s: (s.addr, -s.size))
        self.starts = [s.addr for s in self.order]
        self.at = {}
        for s in self.order:
            self.at.setdefault(s.addr, s)
        # a zero-size symbol spans up to the next one
        for i, s in enumerate(self.order):
            if s.size == 0:
                j = i + 1
                while j < len(self.order) and self.order[j].addr == s.addr:
                    j += 1
                s.size = (self.order[j].addr - s.addr) if j < len(self.order) else 4

    def lookup(self, addr):
        import bisect
        i = bisect.bisect_right(self.starts, addr) - 1
        while i >= 0:
            s = self.order[i]
            if s.addr <= addr < s.addr + max(s.size, 1):
                # prefer the first symbol at that address
                return self.at.get(s.addr, s)
            if addr - s.addr > 0x10000:
                return None
            i -= 1
        return None


def read_string(elf, addr):
    b = elf.bytes_at(addr, 256)
    n = b.find(b"\0")
    if n < 4:
        return None
    s = b[:n]
    if all(32 <= c < 127 or c in (9, 10, 13) for c in s):
        return s.decode()
    return None


def load_gta3(path: Path) -> tuple[Side, Elf]:
    elf = Elf(path)
    side = Side("g3")
    main = next(s for s in elf.sections if s["name"] == "main")
    lo, hi = main["addr"], main["addr"] + main["size"]
    heap = next((s["addr"] for s in elf.sections if s["name"] == "heap"), hi)
    elf.segs = [(lo, hi, main["off"])]
    symmap = {}
    gp = 0
    for i, (name, v, sz, typ, bind, shn) in enumerate(elf.symbols):
        if name == "_gp":
            gp = v
        # objects past `main` are its .bss (the heap section starts at the end of it)
        if typ not in (1, 2) or not (lo <= v < (hi if typ == 2 else heap)) or not name:
            continue
        s = side.add(name, v, sz, "F" if typ == 2 else "O", bind == 0)
        symmap[i] = s
    side.index()
    side.gp = gp
    # code: opcodes; references from the relocations
    funcs = [s for s in side.syms if s.kind == "F"]
    for f in funcs:
        words = [elf.word(f.addr + 4 * k) or 0 for k in range(f.size // 4)]
        f.okeys = tuple(okey(w) for w in words)
        f.rkeys = tuple(rkey(w) for w in words)
    rels_by_off = sorted(elf.rels)
    import bisect
    offs = [r[0] for r in rels_by_off]
    for f in funcs:
        a = bisect.bisect_left(offs, f.addr)
        b = bisect.bisect_left(offs, f.addr + f.size)
        last_hi = {}
        for off, typ, si in rels_by_off[a:b]:
            w = elf.word(off) or 0
            if typ == 5:
                last_hi[si] = (w & 0xFFFF) << 16
                continue
            t = symmap.get(si)
            if t is None:
                # against a section or a NOTYPE label (.dma.N): the linked instruction holds the address
                if typ == 4:
                    v = (off & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
                elif typ in (7, 8):
                    v = gp + sext(w & 0xFFFF)
                elif typ == 6 and si in last_hi:
                    v = (last_hi[si] + sext(w & 0xFFFF)) & 0xFFFFFFFF
                else:
                    v = elf.symbols[si][1]
                t = side.lookup(v)
                if t is None:
                    continue
            if typ == 4:
                f.refs.append((off, "call", t))
            elif typ in (6, 7, 8):
                f.refs.append((off, "data", t))
        f.refs.sort(key=lambda r: r[0])
        f.refs = [(k, t) for _, k, t in f.refs]
    # data: R_MIPS_32 words inside objects
    for off, typ, si in rels_by_off:
        if typ != 2:
            continue
        o = side.lookup(off)
        t = symmap.get(si)
        if t is None:
            t = side.lookup(elf.word(off) or 0)
        if o is None or o.kind != "O" or t is None:
            continue
        o.ptrs.append((off, t))
    for s in side.syms:
        if s.kind == "O":
            s.ptrs = [t for _, t in sorted(s.ptrs, key=lambda p: p[0])]
            s.string = read_string(elf, s.addr)
    return side, elf


def map_files(path: Path):
    """the object path (link/objects.mk's) of an address of main, from the link map (mwldps2's xMAP)"""
    import bisect
    sys.path.insert(0, str(ROOT / "tools"))
    import linkmap
    if not path.exists():
        return lambda a: ""
    full = {Path(o).name: o for objs in linkmap.object_lists().values() for o in objs}
    lm = linkmap.read_xmap(path)
    out = sorted((e.address, e.address + n, full.get(e.obj, e.obj))
                 for e, n in linkmap.spans(lm.entries["main"], lm.extents["main"][1]) if n)
    starts = [o[0] for o in out]

    def find(a):
        i = bisect.bisect_right(starts, a) - 1
        return out[i][2] if i >= 0 and out[i][0] <= a < out[i][1] else ""
    return find


def load_sa(path: Path) -> tuple[Side, Elf]:
    elf = Elf(path)
    side = Side("sa")
    find = map_files(path.with_name(path.name + ".xMAP"))
    if any(s["name"] == "main" for s in elf.sections):  # mwldps2's: one section for main, its .bss after it
        elf.ranges.append((0x100000, 0x88D980))
    gp = 0
    for i, (name, v, sz, typ, bind, shn) in enumerate(elf.symbols):
        if name == "_gp":
            gp = v
        if typ not in (1, 2) or shn == 0xFFF1 or not name or not elf.contains(v):
            continue
        side.add(name, v, sz, "F" if typ == 2 else "O", bind == 0, find(v))
    side.index()
    side.gp = gp
    text = next(s for s in elf.sections if s["name"] in (".text", "main"))
    for f in side.syms:
        if f.kind != "F":
            continue
        words = [elf.word(f.addr + 4 * k) or 0 for k in range(f.size // 4)]
        f.okeys = tuple(okey(w) for w in words)
        f.rkeys = tuple(rkey(w) for w in words)
        for _, k, a in track_refs(words, f.addr, gp):
            t = side.lookup(a)
            if t is not None and t is not f:
                f.refs.append((k, t))
    starts = {s.addr: s for s in side.order}
    for s in side.syms:
        if s.kind != "O":
            continue
        s.string = read_string(elf, s.addr)
        if s.string is None and s.size <= 0x4000:
            for k in range(0, s.size - 3, 4):
                w = elf.word(s.addr + k)
                t = starts.get(w) if w and w >= text["addr"] else None
                if t is not None:
                    s.ptrs.append(t)
    return side, elf


# ---------------------------------------------------------------------------------------------------- demangling

BASIC = {"v": "void", "c": "char", "s": "short", "i": "int", "l": "long", "x": "long long", "f": "float",
         "d": "double", "r": "long double", "b": "bool", "w": "wchar_t", "e": "..."}
OPS = {"ct": "", "dt": "~", "as": "operator=", "eq": "operator==", "ne": "operator!=", "pl": "operator+",
       "mi": "operator-", "ml": "operator*", "dv": "operator/", "apl": "operator+=", "ami": "operator-=",
       "amu": "operator*=", "adv": "operator/=", "vc": "operator[]", "cl": "operator()", "nw": "operator new",
       "dl": "operator delete", "nwa": "operator new[]", "dla": "operator delete[]", "lt": "operator<",
       "gt": "operator>", "le": "operator<=", "ge": "operator>=", "ng": "operator-", "nt": "operator!",
       "rf": "operator->", "md": "operator%", "aa": "operator&&", "oo": "operator||", "ad": "operator&",
       "or": "operator|", "er": "operator^", "co": "operator~", "ls": "operator<<", "rs": "operator>>",
       "pp": "operator++", "mm": "operator--", "aor": "operator|=", "aad": "operator&=", "aer": "operator^=",
       "als": "operator<<=", "ars": "operator>>=", "amd": "operator%=", "vt": "vtable", "cm": "operator,"}


class _D:
    def __init__(self, s):
        self.s, self.i, self.args = s, 0, []

    def num(self):
        j = self.i
        while self.i < len(self.s) and self.s[self.i].isdigit():
            self.i += 1
        if j == self.i:
            raise ValueError
        return int(self.s[j:self.i])

    def name(self):
        if self.s[self.i] == "Q":
            self.i += 1
            if self.s[self.i] == "_":
                self.i += 1
                n = self.num()
                self.i += 1
            else:
                n = int(self.s[self.i])
                self.i += 1
            return "::".join(self.name() for _ in range(n))
        n = self.num()
        r = self.s[self.i:self.i + n]
        if len(r) != n:
            raise ValueError
        self.i += n
        return r

    def type(self):
        pre, c = "", self.s[self.i]
        quals = []
        while c in "CUSV":
            quals.append({"C": "const ", "U": "unsigned ", "S": "signed ", "V": "volatile "}[c])
            self.i += 1
            c = self.s[self.i]
        pre = "".join(quals)
        if c in "PR":
            self.i += 1
            if self.s[self.i] == "F":
                return pre + self.functype("*" if c == "P" else "&")
            return pre + self.type() + ("*" if c == "P" else "&")
        if c == "A":
            self.i += 1
            n = self.num()
            self.i += 1
            return self.type() + f"[{n}]"
        if c == "F":
            return self.functype("")
        if c == "T":
            self.i += 1
            k = int(self.s[self.i])
            self.i += 1
            return self.args[k]
        if c in BASIC:
            self.i += 1
            return pre + BASIC[c]
        if c.isdigit() or c == "Q":
            return pre + self.name()
        raise ValueError

    def functype(self, ptr):
        self.i += 1  # F
        saved, self.args = self.args, []
        a = self.arglist(stop="_")
        self.i += 1
        ret = self.type()
        self.args = saved
        return f"{ret} ({ptr})({a})"

    def arglist(self, stop=None):
        out = []
        while self.i < len(self.s) and (stop is None or self.s[self.i] != stop):
            if self.s[self.i] == "N":
                self.i += 1
                cnt, k = int(self.s[self.i]), int(self.s[self.i + 1])
                self.i += 2
                for _ in range(cnt):
                    out.append(self.args[k])
                    self.args.append(self.args[k])
                continue
            t = self.type()
            out.append(t)
            self.args.append(t)
        return ", ".join("" if a == "void" and len(out) == 1 else a for a in out)


def demangle(m: str) -> str:
    base, dot, suffix = m.partition(".")
    if dot and base:
        return demangle(base) + "." + suffix
    s = base
    try:
        start = 2 if s.startswith("__") else 0
        k = s.find("__", start + 1 if start else 1)
        while k > 0 and k + 2 < len(s) and not (s[k + 2].isdigit() or s[k + 2] in "QFC"):
            k = s.find("__", k + 1)
        if k <= 0 or k + 2 >= len(s):
            return m
        fn, rest = s[:k], s[k + 2:]
        if start == 2:
            fn = OPS.get(fn[2:], fn)
        d = _D(rest)
        cls = ""
        if rest[0].isdigit() or rest[0] == "Q":
            cls = d.name()
        const = ""
        if d.i < len(rest) and rest[d.i] == "C":
            const = " const"
            d.i += 1
        if fn == "vtable":
            return f"{cls}::vtable"
        if fn == "":
            fn = cls.split("::")[-1]
        elif fn == "~":
            fn = "~" + cls.split("::")[-1]
        if d.i >= len(rest):
            return f"{cls}::{fn}" if cls else m
        if rest[d.i] != "F":
            return m
        d.i += 1
        args = d.arglist()
        return (f"{cls}::" if cls else "") + f"{fn}({args}){const}"
    except (ValueError, IndexError, KeyError):
        return m


# ---------------------------------------------------------------------------------------------------- matching

def has_syscall(f) -> bool:
    return any(w & 0xFC00003F == 0x0C for w in f.rkeys)


def similarity(a, b):
    if not a or not b:
        return 0.0
    if len(a) > 1500 or len(b) > 1500:
        a, b = a[:1500], b[:1500]
    return difflib.SequenceMatcher(None, a, b, autojunk=False).ratio()


def nameable(s: Sym) -> bool:
    return not (s.name.startswith("@") or s.name.startswith(".") or s.name.startswith("_$")
                or s.string is not None)


class Matcher:
    def __init__(self, sa: Side, g3: Side):
        self.sa, self.g3 = sa, g3
        self.callers_sa = defaultdict(set)
        self.callers_g3 = defaultdict(set)
        for side, callers in ((sa, self.callers_sa), (g3, self.callers_g3)):
            for f in side.syms:
                for _, t in f.refs:
                    callers[t.id].add(f.id)
                for t in f.ptrs:
                    callers[t.id].add(f.id)
        self._sim = {}
        # strings: content -> referencing functions
        self.str_sa = self._strings(sa)
        self.str_g3 = self._strings(g3)
        # exact fingerprints
        self.fp_pairs = []
        hs = defaultdict(list)
        hg = defaultdict(list)
        for side, h in ((sa, hs), (g3, hg)):
            for f in side.syms:
                if f.kind == "F" and len(f.okeys) >= 12:
                    h[hashlib.md5(bytes(str(f.okeys), "ascii")).digest()].append(f)
        for k, v in hs.items():
            if len(v) == 1 and len(hg.get(k, ())) == 1:
                self.fp_pairs.append((v[0], hg[k][0]))
        # identical code apart from addresses, unique on both sides (syscall stubs differ only by number)
        self.code_pairs = []
        hs, hg = defaultdict(list), defaultdict(list)
        for side, h in ((sa, hs), (g3, hg)):
            for f in side.syms:
                if f.kind == "F" and len(f.rkeys) >= 3:
                    h[f.rkeys].append(f)
        for k, v in hs.items():
            if len(v) == 1 and len(hg.get(k, ())) == 1:
                self.code_pairs.append((v[0], hg[k][0]))
        # link order: functions (and data) of an object file stay in source order in both games
        self.layout = {}
        for side in (sa, g3):
            for kind in "FO":
                seq = [s for s in side.order if s.kind == kind and side.at[s.addr] is s]
                self.layout[side.tag, kind] = (seq, {x.id: i for i, x in enumerate(seq)})

    @staticmethod
    def _strings(side):
        out = defaultdict(set)
        for f in side.syms:
            for _, t in f.refs:
                if t.string is not None and len(t.string) >= 5:
                    out[t.string].add(f.id)
        return out

    def sim(self, s, g):
        k = (s.id, g.id)
        if k not in self._sim:
            self._sim[k] = similarity(s.okeys, g.okeys)
        return self._sim[k]

    def votes(self, m: dict, exclude=frozenset()):
        """{(sa id, g3 id): {evidence key: (weight, text)}} from the pairs in m (sa id -> g3 id); symbols in
        exclude are treated as unknown"""
        m = {s: g for s, g in m.items() if s not in exclude}
        minv = {g: s for s, g in m.items()}
        V = defaultdict(dict)
        sa, g3 = self.sa.syms, self.g3.syms

        def vote(s, g, key, w, text):
            if s.kind != g.kind or s.id in m or g.id in minv or not nameable(g):
                return
            if s.string is not None:
                return
            d = V[(s.id, g.id)]
            if key not in d or d[key][0] < w:
                d[key] = (w, text)

        def align(ls, lg, src, what):
            ts = [("M", m[t.id]) if t.id in m else ("u", "s", i) for i, t in enumerate(ls)]
            tg = [("M", t.id) if t.id in minv else ("u", "g", i) for i, t in enumerate(lg)]
            sm = difflib.SequenceMatcher(None, ts, tg, autojunk=False)
            ops = sm.get_opcodes()
            for n, (tag, i1, i2, j1, j2) in enumerate(ops):
                if tag != "replace" or i2 - i1 != j2 - j1:
                    continue
                bracketed = (n == 0 or ops[n - 1][0] == "equal") and (n == len(ops) - 1 or ops[n + 1][0] == "equal")
                w = 1.0 if (bracketed and i2 - i1 <= 4) or (i2 - i1 == 1) else 0.5
                for k in range(i2 - i1):
                    a, b = ls[i1 + k], lg[j1 + k]
                    if a.id in m or b.id in minv:
                        continue
                    vote(a, b, (src, what, i1 + k), w, f"{what} #{i1 + k + 1} of {src}")

        for s_id, g_id in m.items():
            s, g = sa[s_id], g3[g_id]
            if s.kind == "F":
                cs = [t for k, t in s.refs if k == "call"]
                cg = [t for k, t in g.refs if k == "call"]
                align(cs, cg, g.name, "call")
                ds = [t for k, t in s.refs if k == "data" and t.string is None]
                dg = [t for k, t in g.refs if k == "data" and t.string is None]
                # one reference per symbol run (a lui pair and the matching %lo count once)
                ds = [t for i, t in enumerate(ds) if i == 0 or ds[i - 1] is not t]
                dg = [t for i, t in enumerate(dg) if i == 0 or dg[i - 1] is not t]
                align(ds, dg, g.name, "data ref")
            elif s.ptrs and g.ptrs:
                align(s.ptrs, g.ptrs, g.name, "slot")
            # sole unmatched caller / referrer
            us = [i for i in self.callers_sa[s_id] if i not in m]
            ug = [i for i in self.callers_g3[g_id] if i not in minv]
            if len(us) == 1 and len(ug) == 1:
                vote(sa[us[0]], g3[ug[0]], ("caller", g_id), 0.7, f"sole unmatched referrer of {g.name}")
        for s_id, g_id in m.items():
            s, g = sa[s_id], g3[g_id]
            seq_s, pos_s = self.layout["sa", s.kind]
            seq_g, pos_g = self.layout["g3", g.kind]
            if s_id not in pos_s or g_id not in pos_g:
                continue
            i, j = pos_s[s_id], pos_g[g_id]
            run_s, run_g = [], []
            while i + 1 + len(run_s) < len(seq_s) and seq_s[i + 1 + len(run_s)].id not in m and len(run_s) < 9:
                run_s.append(seq_s[i + 1 + len(run_s)])
            while j + 1 + len(run_g) < len(seq_g) and seq_g[j + 1 + len(run_g)].id not in minv and len(run_g) < 9:
                run_g.append(seq_g[j + 1 + len(run_g)])
            ns = i + 1 + len(run_s)
            ng = j + 1 + len(run_g)
            closed = ns < len(seq_s) and ng < len(seq_g) and m.get(seq_s[ns].id) == seq_g[ng].id
            if closed and run_s and len(run_s) == len(run_g) and (s.kind == "F" or len(run_s) <= 4):
                nxt = seq_g[ng].name
                for k, (a, b) in enumerate(zip(run_s, run_g)):
                    vote(a, b, ("layout",), 1.0, f"layout #{k + 1} between {g.name} and {nxt}")
            elif s.kind == "F" and run_s and run_g:
                vote(run_s[0], run_g[0], ("layout",), 0.5, f"layout: follows {g.name}")
        # co-reference: the counterparts of an unmatched symbol's referrers mostly reference the same symbol
        targets_g = {}
        for s_id, refs in self.callers_sa.items():
            if s_id in m or sa[s_id].string is not None:
                continue
            rg = {m[r] for r in refs if r in m}
            if len(rg) < 2:
                continue
            cnt = defaultdict(int)
            for r in rg:
                if r not in targets_g:
                    g = g3[r]
                    targets_g[r] = {t.id for _, t in g.refs} | {t.id for t in g.ptrs}
                for t in targets_g[r]:
                    if t not in minv:
                        cnt[t] += 1
            s = sa[s_id]
            for t, k in cnt.items():
                if k < 2:
                    continue
                g = g3[t]
                mg = sum(1 for r in self.callers_g3[t] if r in minv)
                jac = k / (len(rg) + mg - k)
                if jac >= 0.5:
                    vote(s, g, ("coref",), min(2.0, 0.5 * k), f"{k} counterpart referrers shared (jaccard {jac:.2f})")
        for text, fs in self.str_sa.items():
            fg = self.str_g3.get(text)
            if fg and len(fs) == 1 and len(fg) == 1:
                s, g = sa[next(iter(fs))], g3[next(iter(fg))]
                t = text if len(text) <= 40 else text[:37] + "..."
                vote(s, g, ("str", text), 2.0, f"string {t!r}")
        for s, g in self.fp_pairs:
            vote(s, g, ("fp",), 2.0, f"unique exact fingerprint ({len(s.okeys)} insns)")
        for s, g in self.code_pairs:
            # a short accessor's code is a coincidence waiting to happen; a syscall stub carries its number
            w = 2.0 if len(s.rkeys) >= 8 or has_syscall(s) else 1.0
            vote(s, g, ("code",), w, f"unique identical code ({len(s.rkeys)} insns)")
        return V

    def score(self, V):
        """best proposal per sa id: (g3 id, score, sim, evidence texts, high?) and the per-g3 best"""
        best_s = defaultdict(list)
        best_g = defaultdict(list)
        for (s_id, g_id), ev in V.items():
            sc = sum(w for w, _ in ev.values())
            nsrc = len({k[0] for k in ev})
            s, g = self.sa.syms[s_id], self.g3.syms[g_id]
            sm = self.sim(s, g) if s.kind == "F" else None
            # a short function's shape says little
            n = min(len(s.okeys), len(g.okeys))
            total = sc + (2 * sm * min(1.0, n / 8) if sm is not None else 0)
            if s.kind == "F" and n >= 2 and s.rkeys == g.rkeys:
                total += 1.0
            best_s[s_id].append((total, g_id, sc, sm, ev, nsrc))
            best_g[g_id].append((total, s_id))
        out = {}
        for s_id, lst in best_s.items():
            lst.sort(key=lambda x: -x[0])
            total, g_id, sc, sm, ev, nsrc = lst[0]
            second = lst[1][0] if len(lst) > 1 else 0.0
            gl = sorted(best_g[g_id], key=lambda x: -x[0])
            mutual = gl[0][1] == s_id and (len(gl) == 1 or gl[1][0] < total)
            s, g = self.sa.syms[s_id], self.g3.syms[g_id]
            margin = second <= 0.6 * total
            if s.kind == "F":
                same_code = s.rkeys == g.rkeys and len(s.rkeys) >= 2
                strong = same_code or any(k[0] in ("str", "fp", "code") for k in ev)
                ok = ((sc >= 2 and sm >= 0.5 and (nsrc >= 2 or strong)) or (sc >= 1 and sm >= 0.75)
                      or (sc >= 3 and sm >= 0.3 and nsrc >= 2))
                if min(len(s.okeys), len(g.okeys)) < 8:
                    ok = (sc >= 2 and sm >= 0.5 and len(ev) >= 2) or \
                         (same_code and sc >= 1 and (has_syscall(s) or len(ev) >= 2))
            else:
                ratio = min(s.size, g.size) / max(s.size, g.size, 1)
                ok = ((sc >= 2 and ratio >= 0.5 and nsrc >= 2) or (sc >= 3 and nsrc >= 2)
                      or (sc >= 1 and ratio == 1.0 and s.size >= 8))
            texts = [t for _, t in sorted(ev.values(), key=lambda e: -e[0])]
            out[s_id] = dict(g=g_id, score=total, votes=sc, sim=sm, ev=texts, high=bool(ok and mutual and margin),
                             second=second)
        return out


# ---------------------------------------------------------------------------------------------------- SA name status

def invented_names() -> set:
    out = set()
    tok = re.compile(r"[A-Za-z_][A-Za-z0-9_:]*")
    for p in list((ROOT / "docs/names").glob("*.txt")):
        for line in p.read_text(errors="replace").splitlines():
            if "nvent" in line and "=" in line:
                out.add(line.split("=")[0].strip())
    for d in ("src", "include"):
        for p in (ROOT / d).rglob("*"):
            if p.suffix not in (".c", ".cpp", ".h", ".hpp", ".inl"):
                continue
            for line in p.read_text(errors="replace").splitlines():
                if "nvent" in line:
                    out.update(t.split("::")[-1] for t in tok.findall(line))
    return out


def renamed_addresses() -> set:
    p = ROOT / "build/nm/renamed-placeholders.txt"
    if not p.exists():
        return set()
    return {int(x.split("_")[1], 16) for x in p.read_text().split() if "_" in x}


def status(s: Sym, invented: set, renamed: set) -> str:
    if PLACEHOLDER.match(s.name):
        return "placeholder"
    if s.addr in renamed:
        return "renamed-today"
    base = s.name.split("__")[0] if not s.name.startswith("__") else s.name
    if s.name in invented or base in invented:
        return "invented"
    return "named"


def area(s: Sym, g: Sym | None) -> str:
    """sky2 (the PS2 driver), rw (core, world, plugins, toolkits), game (C++), sdk (Sony libraries, newlib,
    libgcc): SA's object file when it is decompiled source, else the GTA III name"""
    f = s.file
    n = g.name if g else s.name
    if "/RenderWare/driver/sky2/" in f:
        return "sky2"
    if "/src/RenderWare/" in f:
        return "rw"
    if "/src/Game/" in f:
        return "game"
    sky = re.compile(r"^(_?rwSky|_?Sky|sky|swe|_swe|open\w*VU1|close\w*VU1|addCopyVU1|_rwDMA|_SkyBuild|RpSky|RxSky|"
                     r"RwSky|_rpSky|rpSky|gifTag|_rwRabins|matrixASM|vectorASM|spriteSetup|saGStandards|"
                     r"contCmd128|sweLocal)")
    if sky.match(n):
        return "sky2"
    if re.match(r"^_?(Rw|Rp|Rt|Rx|_rw|_rp|_rt|_rx|rw|rp|rt|rx)[A-Z_a-z]", n):
        return "rw"
    if re.search(r"__(Q\d|\d+[A-Za-z])", n) or "::" in demangle(n):
        return "game"
    return "sdk"


# ---------------------------------------------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    # a worktree under build/worktrees/ finds the main checkout's copy
    gta3 = next((str(d / "build/gta3/SLES_503.30") for d in (ROOT, *ROOT.parents)
                 if (d / "build/gta3/SLES_503.30").exists()), str(ROOT / "build/gta3/SLES_503.30"))
    ap.add_argument("--gta3", default=gta3)
    ap.add_argument("--sa", default=str(ROOT / "build/elf/SLES_525.41.elf"))
    ap.add_argument("--out", default=str(ROOT / "build/nm/gta3-candidates.tsv"))
    ap.add_argument("--rounds", type=int, default=8)
    ap.add_argument("--null-test", action="store_true",
                    help="also score with the anchors' counterparts shuffled: high-confidence pairs it still finds "
                         "measure how much the thresholds accept by chance")
    args = ap.parse_args()
    for what, path, hint in (("GTA III's executable", args.gta3, "copy SLES_503.30 from the GTA III PAL disc there"),
                             ("SA's matched ELF", args.sa, "run `make elf` first")):
        if not Path(path).exists():
            raise SystemExit(f"{path}: {what} is missing ({hint})")

    g3, g3elf = load_gta3(Path(args.gta3))
    sa, _ = load_sa(Path(args.sa))

    # anchors: unique names on both sides (placeholders excluded)
    anchors = {}
    for name, ls in sa.by_name.items():
        lg = g3.by_name.get(name)
        if len(ls) == 1 and lg and len(lg) == 1 and not PLACEHOLDER.match(name) and ls[0].kind == lg[0].kind \
                and nameable(lg[0]):
            anchors[ls[0].id] = lg[0].id
    exact = set(anchors)
    # then the same Class::function (or C name) with a different signature, unique on both sides
    bs, bg = defaultdict(list), defaultdict(list)
    for side, b in ((sa, bs), (g3, bg)):
        for x in side.syms:
            if nameable(x) and not PLACEHOLDER.match(x.name):
                b[x.kind, base_name(x.name)].append(x)
    used = set(anchors.values())
    for k, ls in bs.items():
        lg = bg.get(k)
        if len(ls) == 1 and lg and len(lg) == 1 and ls[0].id not in anchors and lg[0].id not in used:
            anchors[ls[0].id] = lg[0].id
    mt = Matcher(sa, g3)
    log = []

    def p(*a):
        print(*a)
        log.append(" ".join(str(x) for x in a))

    p(f"GTA III: {sum(s.kind == 'F' for s in g3.syms)} functions, {sum(s.kind == 'O' for s in g3.syms)} objects;"
      f" SA (main): {sum(s.kind == 'F' for s in sa.syms)} functions, {sum(s.kind == 'O' for s in sa.syms)} objects")
    p(f"anchors: {len(exact)} exact names ({sum(sa.syms[s].kind == 'F' for s in exact)} functions), "
      f"{len(anchors) - len(exact)} more by Class::function with another signature")
    by_area = defaultdict(int)
    for s_id, g_id in anchors.items():
        by_area[area(sa.syms[s_id], g3.syms[g_id])] += 1
    p(f"anchors by area: {dict(by_area)}")
    sims = sorted(mt.sim(sa.syms[s], g3.syms[g]) for s, g in anchors.items() if sa.syms[s].kind == "F")
    p(f"anchor function opcode similarity: median {sims[len(sims) // 2]:.2f}, "
      f"{sum(x >= 0.5 for x in sims)}/{len(sims)} >= 0.5")
    # the SA side's reference tracker against GTA III's relocations, on GTA III's code
    tot = agree_refs = 0
    for f in g3.syms:
        if f.kind != "F" or not f.refs:
            continue
        words = [g3elf.word(f.addr + 4 * k) or 0 for k in range(f.size // 4)]
        got = {(g3.lookup(a).id if g3.lookup(a) else None) for _, _, a in track_refs(words, f.addr, g3.gp)}
        want = {t.id for _, t in f.refs}
        tot += len(want)
        agree_refs += len(want & got)
    p(f"reference tracker vs GTA III relocations: {agree_refs}/{tot} referenced symbols found "
      f"({agree_refs / max(tot, 1):.3f})")

    # ---- validation: hide each fold of anchors, re-derive them from the rest
    ids = sorted(anchors)
    random.Random(1).shuffle(ids)
    folds = [set(ids[k::5]) for k in range(5)]
    held = {}
    for fold in folds:
        sc = mt.score(mt.votes(anchors, exclude=fold))
        for s_id in fold:
            if s_id in sc:
                held[s_id] = sc[s_id]
    for label, group in (("exact-name", exact), ("signature-differs", set(anchors) - exact)):
        got = [s for s in group if s in held]
        hit = [s for s in got if held[s]["g"] == anchors[s]]
        hh = [s for s in got if held[s]["high"]]
        hhit = [s for s in hh if held[s]["g"] == anchors[s]]
        p(f"validation, {label} anchors hidden 5-fold: {len(got)}/{len(group)} re-derived; top-1 agrees "
          f"{len(hit)}/{len(got)}; high-confidence agrees {len(hhit)}/{len(hh)}")
        for s_id in hh:
            if held[s_id]["g"] != anchors[s_id]:
                r = held[s_id]
                p(f"  high-confidence miss: SA {sa.syms[s_id].name} @{sa.syms[s_id].addr:08X} -> "
                  f"{g3.syms[r['g']].name}, anchored to {g3.syms[anchors[s_id]].name}; {'; '.join(r['ev'][:3])}")
    with open(Path(args.out).with_name("gta3-anchors.tsv"), "w") as fh:
        fh.write("sa_address\tsa_name\tgta3_name\tgta3_address\tkind\theld_out_proposal\theld_out_conf\tagrees\n")
        for s_id in sorted(anchors, key=lambda i: sa.syms[i].addr):
            s, g = sa.syms[s_id], g3.syms[anchors[s_id]]
            r = held.get(s_id)
            hp = g3.syms[r["g"]].name if r else ""
            fh.write(f"{s.addr:08X}\t{s.name}\t{g.name}\t{g.addr:08X}\t{'exact' if s_id in exact else 'base'}\t"
                     f"{hp}\t{('high' if r['high'] else 'low') if r else ''}\t"
                     f"{'' if not r else ('yes' if r['g'] == anchors[s_id] else 'NO')}\n")

    if args.null_test:
        rnd = random.Random(2)
        shuffled = {}
        for kind in "FO":
            ks = [s for s in anchors if sa.syms[s].kind == kind]
            vs = [anchors[s] for s in ks]
            rnd.shuffle(vs)
            shuffled.update(zip(ks, vs))
        sc = mt.score(mt.votes(shuffled))
        nh = sum(r["high"] for r in sc.values())
        real = mt.score(mt.votes(anchors))
        same = sum(1 for s_id, r in sc.items() if r["high"] and s_id in real and real[s_id]["g"] == r["g"])
        p(f"null test (anchor counterparts shuffled): {nh} high-confidence pairs vs "
          f"{sum(r['high'] for r in real.values())} with the real anchors; {same} of them also proposed by the real "
          f"anchors (evidence that needs no anchor: strings, unique code)")

    # ---- propagation
    m = dict(anchors)
    accepted = {}
    for rnd in range(args.rounds):
        sc = mt.score(mt.votes(m))
        used = set(m.values())
        n = 0
        for s_id, r in sorted(((s, r) for s, r in sc.items() if r["high"]), key=lambda x: -x[1]["score"]):
            if r["g"] in used:
                continue
            used.add(r["g"])
            m[s_id] = r["g"]
            accepted[s_id] = dict(r, round=rnd + 1)
            n += 1
        p(f"round {rnd + 1}: {n} new high-confidence pairs")
        if not n:
            break
    final = mt.score(mt.votes(m))

    invented = invented_names()
    renamed = renamed_addresses()
    rows = [(s_id, r, "high") for s_id, r in accepted.items()]
    rows += [(s_id, r, "low") for s_id, r in final.items() if s_id not in m]
    out = []
    counts = defaultdict(lambda: defaultdict(int))
    for s_id, r, conf in rows:
        s, g = sa.syms[s_id], g3.syms[r["g"]]
        st = status(s, invented, renamed)
        ar = area(s, g)
        rel = "same" if s.name == g.name else "same-base" if base_name(s.name) == base_name(g.name) else "differs"
        counts[conf][ar] += 1
        counts[conf + "-status"][st] += 1
        counts[conf + "-rel"][rel] += 1
        counts[conf + "-target"][f"{ar}/{'target' if st != 'named' else 'named'}"] += 1
        dem = demangle(g.name)
        gname = dem if dem == g.name else f"{dem} [{g.name}]"
        sim = f" + fingerprint {r['sim']:.2f}" if r["sim"] is not None else ""
        ev = "; ".join(r["ev"][:4]) + (f" (+{len(r['ev']) - 4} more)" if len(r["ev"]) > 4 else "") + sim
        if conf == "high":
            ev += f" [round {r['round']}]"
        out.append((conf != "high", st not in ("placeholder", "invented", "renamed-today"), -r["score"],
                    f"{s.addr:08X}", s.name, gname, f"{g.addr:08X}", f"{conf} {r['score']:.1f}", ev, st, ar, rel))
    out.sort()
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    with open(args.out, "w") as fh:
        fh.write("sa_address\tsa_current_name\tgta3_name\tgta3_address\tconfidence\tevidence\tsa_status\tarea"
                 "\trelation\n")
        for row in out:
            fh.write("\t".join(str(x) for x in row[3:]) + "\n")
    for conf in ("high", "low"):
        p(f"{conf}-confidence proposals: {sum(counts[conf].values())}; by area {dict(counts[conf])}; "
          f"by SA name status {dict(counts[conf + '-status'])}; relation to the SA name {dict(counts[conf + '-rel'])}")
        p(f"  area/target (placeholder, invented or renamed today) vs already named: "
          f"{dict(sorted(counts[conf + '-target'].items()))}")

    # names given from memory of the RW SDK
    p("names given from memory:")
    for name in MEMORY_NAMES:
        ls = [x for x in sa.syms if x.name == name or base_name(x.name) == name]
        lg = [x for x in g3.syms if x.name == name or base_name(x.name) == name]
        if not ls:
            p(f"  {name}: not in the SA build")
            continue
        for x in ls:
            if x.id in anchors:
                r = held.get(x.id)
                ho = (f"held out -> {g3.syms[r['g']].name} ({'high' if r['high'] else 'low'})" if r else "held out -> no evidence")
                p(f"  {name} @{x.addr:08X}: anchor to GTA III {g3.syms[anchors[x.id]].name} "
                  f"@{g3.syms[anchors[x.id]].addr:08X}; {ho}")
            elif x.id in m:
                g = g3.syms[m[x.id]]
                p(f"  {name} @{x.addr:08X}: GTA III has {'it' if lg else 'no such name'}; propagation (high) maps it to "
                  f"{g.name} @{g.addr:08X}: {'; '.join(accepted[x.id]['ev'][:3])}")
            elif x.id in final:
                r = final[x.id]
                g = g3.syms[r["g"]]
                p(f"  {name} @{x.addr:08X}: GTA III has {'it' if lg else 'no such name'}; low-confidence proposal "
                  f"{g.name} @{g.addr:08X}: {'; '.join(r['ev'][:3])}")
            else:
                p(f"  {name} @{x.addr:08X}: GTA III has {'it at ' + ', '.join(f'{y.addr:08X}' for y in lg) if lg else 'no such name'};"
                  f" no evidence links them")
    Path(args.out + ".validation.txt").write_text("\n".join(log) + "\n")
    print(f"wrote {args.out}")


MEMORY_NAMES = ["gifTag128", "skyUploadedCode", "skyUserSwitch1", "skyUserSwitch2", "skyClipVect1", "skyClipVect2",
                "skyCClipVect1", "skyCClipVect2", "skyTexCacheAccessRaster", "_rwDMAOpenGIFPkt", "_rwDMAOpenVIFPkt",
                "_rwDMAAddPURef", "RegisterPS2Pipeline", "GetPS2Pipeline", "RpPDSRegisterPipe", "RpPDSGetPipe"]


def base_name(name: str) -> str:
    return demangle(name).split("(")[0]


if __name__ == "__main__":
    main()
