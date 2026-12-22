#!/usr/bin/env python3
"""Finds the PC version's functions in the PS2 game by compiling them, and names what they use.

    python tools/auto-match.py src/Game/Core/Clock.cpp ...      # or no files: every file that compiles
    python tools/auto-match.py --target cutscene [files]        # an overlay's code (default: every file)

Each source file is compiled with the game's compiler (at -O4,p and -O4: the flags differ per file, the one
that matches more is kept), and each of its global functions is looked for in the main executable's code,
byte for byte with relocated fields masked. One found at exactly one function start is a match, and the
original's relocated fields then give the addresses of everything it references: the functions it calls,
the variables it reads (%hi/%lo, $gp). Those become names (config/symbol_addrs.auto.txt), the matched
functions go into the file's unit (config/units/main/<file>.yaml), and `tools/build.py --split` then has to rebuild the
executable byte for byte: the final check.

The file's anonymous constants (floats, string literals) and static variables a match uses are placed by
address too (the unit's `constants`), once their bytes are the original's and they fit the asm file they
replace.

`--target <overlay>` searches an overlay's code instead (every file by default): its units go in
config/units/<overlay>/ and its names in config/symbol_addrs.<overlay>.auto.txt; its references into main need main's
names (build/main/main_symbols.txt). Not matched yet: functions that call static functions, inline copies (weak symbols, one per file), and
functions under 4 instructions.
"""
import argparse
import collections
import importlib.util
import os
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
own_name = build.own_name

OBJDUMP = build.PREFIX + "objdump"
AUTO = ROOT / "config/symbol_addrs.auto.txt"
GP = 0x0066B1F0  # main's, which the overlays use too
TEXT = (0x00100000, 0x005A2280)
TARGET = "main"
# an overlay's whole slot, from its MWo3 header (its code, data and .bss): names outside it are main's
SLOT = None
FLAG_SETS = ["-O4,p", "-O4"]
# Metrowerks' C++ extensions (anonymous structs, which the PC version's headers use) change some of the code
# (CBox::Recalc only matches without them): tried only for files that don't compile without
EXTENSIONS = " -pragma 'cpp_extensions on'"
MIN_WORDS = 4
LOCALITY = 0x400
SECTION_END_ALIGN = 0x80  # main text and the padded overlay section ends
SYMBOL = re.compile(r"^[0-9a-f]+ <(\S+)>:$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]{8})\s")
RELOC = re.compile(r"^\s*([0-9a-f]+): (R_MIPS_\w+)\s+(\S+)")
RELOC_MASK = {"R_MIPS_26": 0xFC000000, "R_MIPS_HI16": 0xFFFF0000, "R_MIPS_LO16": 0xFFFF0000,
              "R_MIPS_GPREL16": 0xFFFF0000, "R_MIPS_LITERAL": 0xFFFF0000}
AUTO_NAME = re.compile(r"(func|D|jtbl|vu)_[0-9A-F]+$")
ADDRESS_NAME = re.compile(r"(?:func|D|jtbl|vu)_([0-9A-F]{8})$")
# section boundaries the startup code uses by these names, where the game's code has a variable of its own (crt0
# clears .sbss from _fbss; CMemoryMgr::m_memUsed is .sbss's first variable): the variable's name is an alias there
LINKER_NAMES = {"_fbss", "__exception_table_start__"}
# what splat accepts as a symbol's name: Metrowerks mangles template arguments literally (CLinkList<...>)
VALID_NAME = re.compile(r"[A-Za-z_$.][A-Za-z0-9_$.]*$")


def select_target(target: str) -> None:
    """search an overlay's code instead of main's: its text (after the MWo3 header), names in its own generated
    files (config/symbol_addrs.<target>.auto.txt, symbol_aliases.<target>.auto.txt)"""
    global TARGET, TEXT, SLOT, AUTO, ALIASES
    t = build.TARGETS[target]
    TARGET, AUTO, ALIASES = target, t["auto"], t["aliases"]
    if target != "main":
        img = load_image(str(t["original"]))
        TEXT = (img.vram + 0x40, img.vram + 0x40 + img.text_size)
        SLOT = (img.vram, img.vram + len(img.data) + img.bss_size)


def overlay_providers() -> dict[tuple[str, int], set[str]]:
    """The overlay targets that define each named function in the shared slot."""
    providers = collections.defaultdict(set)
    for target, config in build.TARGETS.items():
        if target == "main":
            continue
        starts = build.asm_objects(config)
        for name, addr in build.symbol_addresses(config).items():
            if starts.get(addr, (None, None))[1] == ".text" and not AUTO_NAME.match(name):
                providers[name, addr].add(target)
    return providers


def overlay_alias(providers: dict[tuple[str, int], set[str]], name: str, existing: str, addr: int) -> bool:
    """Both names refer to functions independently established in different overlays."""
    first, second = providers.get((name, addr)), providers.get((existing, addr))
    return bool(first and second and first.isdisjoint(second))


def is_overlay(src: str) -> bool:
    return src.endswith("_overlay.cpp")


def sext16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def functions(obj: Path, gp0: int = 0):
    """{name: (words [(word, mask)], relocs [(index, type, symbol)])} and {name: binding}"""
    out = subprocess.run([OBJDUMP, "-d", "-r", "-z", str(obj)], capture_output=True, text=True, check=True).stdout
    elf = mwobj.Object(obj)
    section_objects = {elf.section_name(i): name for i, name in mwobj.rodata_section_objects(elf).items()}
    # (a variable's own section, gcc's references to it: their $gp-relative addends are a local symbol's, below)
    variable_sections = {elf.section_name(i): name for i, name in mwobj.data_section_objects(elf).items()}
    via_section = set()  # (function, relocation index)
    funcs = {}
    cur = None
    for line in out.splitlines():
        if m := SYMBOL.match(line):
            cur = funcs.setdefault(m.group(1), ([], []))
            cur_name = m.group(1)
        elif cur is not None and (m := INSN.match(line)):
            cur[0].append([int(m.group(2), 16), 0xFFFFFFFF])
        elif cur is not None and (m := RELOC.match(line)):
            cur[0][-1][1] = RELOC_MASK.get(m.group(2), 0)
            symbol = m.group(3)
            # (objdump shows a local $gp-relative one with the object's $gp offset: `.sbss+0x4000`)
            if symbol.split("+")[0] in variable_sections and symbol not in section_objects:
                via_section.add((cur_name, len(cur[1])))
                symbol = variable_sections[symbol.split("+")[0]]
            cur[1].append((len(cur[0]) - 1, m.group(2), section_objects.get(symbol, symbol)))
    table = subprocess.run([OBJDUMP, "-t", str(obj)], capture_output=True, text=True, check=True).stdout
    binding = {}  # every symbol's: g (global), w (weak), l (local)
    for line in table.splitlines():
        parts = line.split()
        if len(parts) >= 5 and parts[1] in ("g", "w", "l"):
            binding[parts[-1]] = parts[1]
    if gp0:
        # GCC's local GPREL16 addends are relative to the object's GP.
        # Compare them as ordinary symbol addends without changing the object.
        for name, (words, relocs) in funcs.items():
            for n, (i, kind, symbol) in enumerate(relocs):
                if kind == "R_MIPS_GPREL16" and (binding.get(symbol) == "l" or (name, n) in via_section):
                    word = words[i][0]
                    words[i][0] = (word & 0xFFFF0000) | ((word + gp0) & 0xFFFF)
    return funcs, binding


_COMPILED: dict[tuple[str, str], Path | None] = {}


def source_unit(src: str) -> dict:
    if Path(src).is_relative_to("src"):
        path = build.unit_path(TARGET, src)
        if path.exists():
            return build.read_unit(path)
    return {}


def source_flags(src: str) -> list[str]:
    unit = source_unit(src)
    if unit.get("compiler") in build.EE_GCC_COMPILERS:
        return [unit.get("flags") or build.default_unit_flags(unit)]
    # the unit's own first: flags none of the sets has (PlayerPed.cpp's -inline level=5) were the file's choice, and
    # only a set that matches more than they do, losing nothing, replaces them
    own = unit.get("flags")
    return [own, *(f for f in FLAG_SETS if f != own)] if own else list(FLAG_SETS)


def precompile(sources: list[str]) -> None:
    """every file at each flag set (and with the C++ extensions where one doesn't compile without), all at once:
    each compile is a process of its own, and the search that follows takes them from here"""
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        jobs = [(src, flags) for src in sources for flags in source_flags(src)]
        for job, obj in zip(jobs, pool.map(lambda j: compile_obj(*j), jobs)):
            _COMPILED[job] = obj
        retry = [(src, f + EXTENSIONS) for src in sources
                 if not source_unit(src).get("compiler") and _COMPILED[src, FLAG_SETS[0]] is None for f in FLAG_SETS]
        for job, obj in zip(retry, pool.map(lambda j: compile_obj(*j), retry)):
            _COMPILED[job] = obj


def compile_obj(src: str, flags: str) -> Path | None:
    if (src, flags) in _COMPILED:
        return _COMPILED[src, flags]
    tag = re.sub(r"[^A-Za-z0-9]+", "_", flags)
    obj = ROOT / "build/automatch" / f"{src}.{tag}.o"
    try:
        build.compile_unit({**source_unit(src), "src": src, "flags": flags}, obj, nonmatching=False)
    except SystemExit:
        return None
    mwobj.rename_symbols(obj)  # template instances' names, as the build gives them (tools/build.py prepare_unit)
    return obj


class Game:
    def __init__(self, target: str | None = None):
        """the target searched (TARGET), or main's data as another target's run sees it (write_main_data)"""
        t = build.TARGETS[target or TARGET]
        # (main's for an overlay's run: main_game)
        self.text = text = TEXT if target is None else (0x00100000, 0x005A2280)
        self.slot = SLOT if target is None else None
        img = load_image(str(t["original"]))
        self.words = struct.unpack_from(f"<{(text[1] - text[0]) // 4}I", img.data, text[0] - img.vram)
        self.index = collections.defaultdict(list)
        for i, w in enumerate(self.words):
            self.index[w].append(i)
        objects = build.asm_objects(t)
        self.starts = {a for a, (_, sec) in objects.items() if sec == ".text"}
        self.known = build.symbol_addresses(t)
        # functions placed by the vtables that name them (a vtable's entry is the address of the function in its
        # slot): code too short or too common to find by itself is matched at that address
        self.hints: dict[str, int] = {}
        self.by_addr = {a: n for n, a in self.known.items()}
        self.image = img
        self.main_image = img if self.slot is None else None
        self.main = None  # main's code, for an overlay's (in_main)
        # the asm files of data, and the address each one ends at (the next one's start)
        self.data_objects = {a: sec for a, (_, sec) in objects.items() if sec != ".text"}
        starts = sorted(objects)
        self.next_start = {a: b for a, b in zip(starts, starts[1:])}
        # an overlay's sections end padded to 0x80 (its code, its initialised data, its .bss: tools/build.py aligns
        # them so): the last file of each ends there, which no file starts
        if self.slot is None:
            # Main's text ends on a 0x80 boundary before the VU data.
            self.ends = {text[1]}
        else:
            data_end = img.vram + len(img.data)
            self.ends = {text[1], data_end, data_end + img.bss_size}
            # its static initialisers' code, after its read-only data (the first one the table names), starts at a
            # multiple of 0x80 too: the read-only data ends padded to it
            if img.ctors and img.ctors[0] != img.ctors[1]:
                self.ends.add(self.data_word(img.ctors[0]))

    def next_of(self, addr: int) -> int | None:
        """where the asm file at addr ends: the next one's start, or its section's end"""
        nxt = self.next_start.get(addr)
        end = min((e for e in self.ends if e > addr), default=None)
        if nxt is None or (end is not None and end < nxt):
            return end
        return nxt

    def alignment(self, nxt: int) -> int:
        return SECTION_END_ALIGN if nxt in self.ends else build.lowest_bit_alignment(nxt, nxt in self.data_objects)

    def constant_fits(self, addr: int, section: str, body: bytes, size: int, relocs=(), resolve=None,
                      place=None) -> bool:
        """a unit's constant or static variable can take the place of the asm file at addr: it starts one, has
        the original's bytes, and ends where it does (up to the next file's alignment, zeros in between)"""
        if self.slot and not self.slot[0] <= addr < self.slot[1]:
            return self.main_constant(addr, section, body, size, relocs)
        own = self.data_objects.get(addr)
        # the game's 0x5A2280 region is .data typed rodata (tools/gen-split.py); the literal pools are small data;
        # Metrowerks' .vtables are in .data (CCutsceneObject's, which main's unit of an overlay's file places)
        kind = {"data": "rodata", "vtables": "rodata", "lit4": "sdata", "lit8": "sdata"}
        if own is None or kind.get(own.lstrip("."), own.lstrip(".")) != \
                kind.get(section.lstrip(".").split(".")[0], section.lstrip(".").split(".")[0]):
            return False
        nxt = self.next_of(addr)
        if nxt is None:
            return False
        end = addr + size
        # splat splits a variable at each member code reaches (a static CColLine is two files): it can cover several
        # asm files of the same kind, unnamed ones (the build gives each one's name to its offset in it)
        while nxt is not None and nxt < end:
            if self.data_objects.get(nxt) != own or \
                    (nxt in self.by_addr and not AUTO_NAME.match(self.by_addr[nxt])):
                return False
            nxt = self.next_of(nxt)
        if nxt is None:
            return False
        # in .bss, unnamed files in its padding too (a label where code's pointer stops, past the last element: they
        # become offsets in it, tools/build.py span_end)
        align = self.alignment(nxt)
        if own in (".sbss", ".bss") and (end + align - 1) & ~(align - 1) != nxt:
            gap = nxt
            while gap < (end + build.DATA_ALIGNMENT - 1) & ~(build.DATA_ALIGNMENT - 1) and \
                    self.data_objects.get(gap) == own and gap not in self.ends and \
                    not (gap in self.by_addr and not AUTO_NAME.match(self.by_addr[gap])) and \
                    self.next_start.get(gap) is not None:
                gap = self.next_start[gap]
            align = build.lowest_bit_alignment(gap, True)
            if gap != nxt and (end + align - 1) & ~(align - 1) == gap:
                nxt = gap
        align = self.alignment(nxt)
        if (end + align - 1) & ~(align - 1) != nxt:
            return False  # anything else moves what follows
        if self.slot is None and own not in (".sbss", ".bss") and self.data_objects.get(nxt) in (".sbss", ".bss") \
                and end != nxt:
            # main's last initialised file before .bss: the padding to the .bss after it is no alignment of the
            # link's (its output section ends with the file, and the next section's file offset follows that)
            return False
        if own in (".sbss", ".bss"):
            return True  # no bytes to compare
        off = addr - self.image.vram
        orig = self.image.data[off:off + size]
        if relocs:
            # a jump table's entries (or a pointer): the address of what each relocation names, plus its addend
            body = bytearray(body)
            for r_off, r_type, sym in relocs:
                if r_type != 2 or r_off + 4 > size:  # R_MIPS_32
                    return False
                addend, = struct.unpack_from("<I", body, r_off)
                target = resolve(sym) if resolve else None
                if target is None and (m := ADDRESS_NAME.match(sym)):
                    # a name splat made from the address (the asm's label, or its undefined_*_auto.txt): the link
                    # resolves it there (a pipeline definition's sky2 driver clusters and callbacks)
                    target = int(m.group(1), 16)
                if target is None and place is not None:
                    # a constant of the file's this one points to (a table's anonymous strings): where the
                    # original's pointer says, once it fits there in turn
                    target = (int.from_bytes(orig[r_off:r_off + 4], "little") - addend) & 0xFFFFFFFF
                    if not place(sym, target):
                        return False
                if target is None:
                    return False
                struct.pack_into("<I", body, r_off, (target + addend) & 0xFFFFFFFF)
            body = bytes(body)
        if orig != body:
            return False
        return not any(self.image.data[end - self.image.vram:nxt - self.image.vram])

    def main_constant(self, addr: int, section: str, body: bytes, size: int, relocs) -> bool:
        """an overlay's constant or static variable the Metrowerks linker put in main's small data (overlays share
        main's $gp): it stays main's, under the name main has for the address (the unit's `shared`), once its bytes
        are main's there"""
        if addr not in self.by_addr or relocs or not section.lstrip(".").split(".")[0] in ("sdata", "sbss", "lit4", "lit8"):
            return False
        if section.startswith(".sbss"):
            return True
        if self.main_image is None:
            self.main_image = load_image(str(build.TARGETS["main"]["original"]))
        off = addr - self.main_image.vram
        return self.main_image.data[off:off + size] == body

    def word(self, addr: int) -> int:
        if self.text[0] <= addr < self.text[1]:
            return self.words[(addr - self.text[0]) // 4]
        return self.data_word(addr)

    def data_word(self, addr: int) -> int:
        off = addr - self.image.vram
        return int.from_bytes(self.image.data[off:off + 4], "little") if 0 <= off < len(self.image.data) - 3 else 0

    def find(self, name: str, words) -> list[int]:
        # the whole function: its code, and nothing after it up to the next asm file (not a longer one's start)
        if name in self.known or name in self.hints:
            addr = self.known.get(name, self.hints.get(name))
            return [addr] if self.matches(addr, words) and self.fits(addr, words) else []
        anchor = next((i for i, (w, m) in enumerate(words) if m == 0xFFFFFFFF and w), None)
        if anchor is None:
            return []
        hits = []
        for pos in self.index.get(words[anchor][0], []):
            addr = self.text[0] + (pos - anchor) * 4
            if addr in self.starts and self.matches(addr, words) and self.fits(addr, words):
                hits.append(addr)
        return hits

    def in_main(self, words) -> bool:
        """an overlay's function: the same code is at a function start in main"""
        if self.main is None:
            t = build.TARGETS["main"]
            img = load_image(str(t["original"]))
            text = (0x00100000, 0x005A2280)
            main_words = struct.unpack_from(f"<{(text[1] - text[0]) // 4}I", img.data, text[0] - img.vram)
            index = collections.defaultdict(list)
            for i, w in enumerate(main_words):
                index[w].append(i)
            starts = {(a - text[0]) // 4 for a, (_, sec) in build.asm_objects(t).items() if sec == ".text"}
            self.main = (main_words, index, starts)
        main_words, index, starts = self.main
        anchor = next((i for i, (w, m) in enumerate(words) if m == 0xFFFFFFFF and w), None)
        if anchor is None:
            return True
        for pos in index.get(words[anchor][0], []):
            start = pos - anchor
            if start in starts and start + len(words) <= len(main_words) and \
                    all((main_words[start + i] ^ w) & m == 0 for i, (w, m) in enumerate(words)):
                return True
        return False

    def matches(self, addr: int, words) -> bool:
        start = (addr - self.text[0]) // 4
        if start < 0 or start + len(words) > len(self.words):
            return False
        return all((self.words[start + i] ^ w) & m == 0 for i, (w, m) in enumerate(words))

    def references(self, addr: int, words, relocs, binding, data_syms, funcs=None, seen=None, data_relocs=None,
                   name=None):
        """(symbol -> address, constant -> address) from the original's relocated fields, or None if something
        can't be placed: the file's anonymous constants, static variables and static functions are placed by
        address like the rest (a static function once its own code is the original's there, and what it
        references can be placed too); sections aren't"""
        funcs = funcs or {}
        self.why = ''
        seen = set() if seen is None else seen
        self.reached = seen  # the static functions it calls, in turn (theirs placed with its constants)
        out, consts = {}, {}
        paired_lows = set()
        for i, kind, sym in relocs:
            local = sym.startswith("@") or binding.get(sym) == "l"
            if sym.startswith(".") or (local and sym not in data_syms and sym not in funcs):
                self.why = f'{sym}: a section or a local that is neither a constant nor a function'
                return None
            orig, comp = self.word(addr + 4 * i), words[i][0]
            if kind == "R_MIPS_26":
                pc = addr + 4 * i + 4
                value = ((orig & 0x3FFFFFF) << 2) | (pc & 0xF0000000)
                value -= (comp & 0x3FFFFFF) << 2
            elif kind == "R_MIPS_HI16":
                # One symbol can have interleaved HI/LO loads with different member offsets.
                hi_reg = (comp >> 16) & 31
                lows = [j for j, k, s in relocs if k == "R_MIPS_LO16" and s == sym]
                same_register = [j for j in lows if (words[j][0] >> 21) & 31 == hi_reg]
                lows = same_register or lows
                # A loop's back-branch delay slot can contain a %hi for the %lo at the top.
                lo = next((j for j in lows if j > i), lows[-1] if lows else None)
                if lo is None:
                    self.why = f'{sym}: %hi without its %lo'
                    return None
                value = ((orig & 0xFFFF) << 16) + sext16(self.word(addr + 4 * lo) & 0xFFFF)
                value -= ((comp & 0xFFFF) << 16) + sext16(words[lo][0] & 0xFFFF)
            elif kind == "R_MIPS_LO16":
                continue  # with its HI16
            elif kind in ("R_MIPS_GPREL16", "R_MIPS_LITERAL"):  # LITERAL: a $gp load from the literal pool
                value = GP + sext16(orig & 0xFFFF) - sext16(comp & 0xFFFF)
            else:
                self.why = f'{sym}: relocation {kind}'
                return None
            value &= 0xFFFFFFFF
            target = consts if local else out
            if target.get(sym, value) != value:
                # The game's copies of one literal may be addressed by a single GP-relative relocation or
                # a HI16/LO16 pair. Record each relocation that must be retargeted to the copy.
                if local and sym.startswith("@") and name:
                    if kind in ("R_MIPS_LITERAL", "R_MIPS_GPREL16"):
                        consts[f"{sym}:{name}:{4 * i:x}"] = value
                        continue
                    if (kind == "R_MIPS_HI16" and lo > i and (sym, lo) not in paired_lows and sym in data_syms and
                            not (data_relocs or {}).get(sym) and
                            (words[lo][0] >> 21) & 31 == (comp >> 16) & 31):
                        consts[f"{sym}:{name}:{4 * i:x}"] = value
                        consts[f"{sym}:{name}:{4 * lo:x}"] = value
                        paired_lows.add((sym, lo))
                        continue
                self.why = f'{sym}: used at two addresses'
                return None
            if kind == "R_MIPS_HI16":
                paired_lows.add((sym, lo))
            target[sym] = value
        # every %lo and %hi has to agree with the address: a %lo's low half is the address's plus our addend's, and a
        # %hi's is the high half of that with the %lo using its register (a member at another offset shows here)
        values = {**out, **consts}

        def value_at(sym: str, i: int) -> int:
            return consts.get(f"{sym}:{name}:{4 * i:x}", values[sym])

        for n, (i, kind, sym) in enumerate(relocs):
            if kind != "R_MIPS_LO16" or sym not in values:
                continue
            if (value_at(sym, i) + sext16(words[i][0] & 0xFFFF)) & 0xFFFF != self.word(addr + 4 * i) & 0xFFFF:
                self.why = f'{sym}: a %lo at +0x{4 * i:x} for another address'
                return None
        for n, (i, kind, sym) in enumerate(relocs):
            if kind != "R_MIPS_HI16" or sym not in values:
                continue
            rt = (words[i][0] >> 16) & 31
            lo = next((j for j, k, s2 in relocs[n + 1:] if k == "R_MIPS_LO16" and s2 == sym and
                       (words[j][0] >> 21) & 31 == rt), None)
            if lo is None:
                continue
            full = value_at(sym, i) + ((words[i][0] & 0xFFFF) << 16) + sext16(words[lo][0] & 0xFFFF)
            if ((full + 0x8000) >> 16) & 0xFFFF != self.word(addr + 4 * i) & 0xFFFF:
                self.why = f'{sym}: a %hi at +0x{4 * i:x} for another address'
                return None
        for key, value in list(consts.items()):
            sym = key.split(":")[0]
            if sym in data_syms:
                known = {name: addr, **out, **consts}
                resolve = lambda s: known.get(s, self.known.get(s))
                placing = set()

                def place(s: str, a: int) -> bool:
                    # (a local constant a placed one points to: placed with it, at the original's pointer)
                    if consts.get(s, a) != a or s not in data_syms or binding.get(s, "l") != "l" and \
                            not s.startswith("@"):
                        return False
                    if s in placing or s in consts:
                        return True
                    placing.add(s)
                    _, sec, b, sz = data_syms[s]
                    if not self.constant_fits(a, sec, b, sz, (data_relocs or {}).get(s, ()), resolve, place):
                        return False
                    consts[s] = known[s] = a
                    return True
                _, section, body, size = data_syms[sym]
                if not self.constant_fits(value, section, body, size, (data_relocs or {}).get(sym, ()), resolve, place):
                    self.why = f'{sym}: constant does not fit 0x{value:08X}'
                    return None
                continue
            # a static function: its code at that address, and what it references in turn
            if sym in seen:
                continue
            seen.add(sym)
            body, body_relocs = funcs[sym]
            body = trim(body)
            if value not in self.starts or not self.matches(value, body) or not self.fits(value, body):
                self.why = f'{sym}: static function is not the code at 0x{value:08X}'
                return None
            inner = self.references(value, body, body_relocs, binding, data_syms, funcs, seen, data_relocs, sym)
            if inner is None:
                self.why = f'{sym}: ' + self.why
                return None
            for table, extra in ((out, inner[0]), (consts, inner[1])):
                if any(table.get(k, v) != v for k, v in extra.items()):
                    self.why = f'{sym}: what it references clashes'
                    return None
                table.update(extra)
        return out, consts

    def fits(self, addr: int, words) -> bool:
        """code ends where the asm file at addr does (up to the next one's alignment, nops in between)"""
        nxt = self.next_of(addr)
        end = addr + 4 * len(words)
        if nxt is None or end > nxt:
            return False
        # the last function's: the next file's alignment has to take it there (an overlay's text ends padded to 0x80,
        # which tools/build.py's link aligns it to). (Between functions, the object's function has its padding at
        # the end)
        align = self.alignment(nxt)
        if nxt not in self.starts and (end + align - 1) & ~(align - 1) != nxt:
            return False
        return all(self.word(a) == 0 for a in range(end, nxt, 4) if self.text[0] <= a < self.text[1])


def trim(words):
    words = [list(w) for w in words]
    while words and words[-1][0] == 0 and words[-1][1] == 0xFFFFFFFF:
        words.pop()  # alignment padding
    return words


def named_static_matches(src, statics, consts, by_addr, previous, claimed):
    """Keep the canonical name of a verified file-local function already placed by this unit."""
    return {
        name for name in statics
        if name in previous.get(src, ()) and name in consts and by_addr.get(consts[name]) == name
        and claimed.get(name, src) == src
    }


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("sources", nargs="*")
    ap.add_argument("--target", default="main", choices=list(build.TARGETS),
                    help="the executable whose code to search (an overlay: every source file by default, matches only "
                         "accepted in its code; units in config/units/<target>/)")
    ap.add_argument("-v", "--verbose", action="store_true", help="say why each function found isn't matched")
    ap.add_argument("--fresh", action="store_true",
                    help="derive config/symbol_addrs.auto.txt anew instead of keeping its names: one derived from a "
                         "layout fixed since (a variable at a PC offset) is otherwise never corrected. Run it over "
                         "every file, then once more without it (short functions are only matched at known names)")
    args = ap.parse_args()
    if args.fresh and args.sources:
        ap.error("--fresh derives the names from every file")
    select_target(args.target)
    main_target = TARGET == "main"
    # the overlays' sources (*_overlay.cpp: code the .PM files load) are no part of main: an inline copy one of
    # them placed would link its object, whose other functions main calls in the overlay. An overlay tries every
    # file: which ones it has code of isn't known by name (only what's found in its code is taken)
    sources = args.sources or sorted(str(p) for p in (ROOT / "src/Game").rglob("*.cpp")
                                     if not main_target or not is_overlay(str(p)))
    sources = [str(Path(s).resolve().relative_to(ROOT)) for s in sources]
    if not args.sources:
        sources.extend(unit["src"] for unit in build.units(TARGET)
                       if unit.get("compiler") in build.EE_GCC_COMPILERS and unit["src"] not in sources
                       and (ROOT / unit["src"]).exists())
        sources.sort()
    game = Game()
    providers = overlay_providers() if main_target else {}
    overlay_functions = {n for n, _ in providers}
    if args.fresh:
        for n, a in read_auto_names().items():
            if game.known.get(n) == a and not any(n in other for other in other_names()):
                del game.known[n]
                if game.by_addr.get(a) == n:
                    del game.by_addr[a]

    names: dict[str, int] = {}
    main_names: dict[str, int] = {}  # (an overlay's run: names its matches give main)
    by_addr: dict[int, str] = {a: n for n, a in game.known.items()}
    unit_matches: dict[str, tuple[str, list[str]]] = {}
    main_refs: dict[str, dict[str, int]] = collections.defaultdict(dict)  # an overlay's matches' references into main
    skipped = collections.Counter()
    main_aliases = read_aliases(build.TARGETS["main"]["aliases"]) if SLOT else {}
    aliases: dict[str, int] = {} if args.fresh else read_aliases()  # derived anew too: a fold found with masked
    # relocations can be wrong (two classes' destructors differ only in their vtables)

    def vtable_hints(data_relocs, defined) -> None:
        """the game's entries of the known vtables among these: the address of each slot's function"""
        for vt, entries in data_relocs.items():
            if not vt.startswith("__vt__") or vt not in game.known:
                continue
            for off, kind, sym in entries:
                if kind != mwobj.R_MIPS_32 or sym in game.known or (defined is not None and sym not in defined):
                    continue
                a = game.data_word(game.known[vt] + off)
                if a in game.starts and (by_addr.get(a, sym) == sym or AUTO_NAME.match(by_addr[a])):
                    game.hints.setdefault(sym, a)
                    if aliases.get(sym, a) != a:
                        del aliases[sym]  # (the folds of masked code were wrong where vtables say otherwise)
                elif a in game.starts and aliases.get(sym) != a and \
                        all(game.data_word(game.known[vt] + o) == game.known[s] for o, k, s in entries
                            if k == mwobj.R_MIPS_32 and s in game.known):
                    # a fold into another named function: the one the vtable has (whose other slots agree), not the
                    # one masked code matched first (CEventInteriorUseInfo::IsValid is CEventSignalAtPed's, 3ea340)
                    game.hints.setdefault(sym, a)
                    aliases.pop(sym, None)

    # every vtable the last run's objects have: a function another file's vtable names is placed by it too (an
    # inline copy's file can come before the vtable's)
    for old_obj in (ROOT / "build/automatch").rglob("*.o"):
        if not old_obj.name.startswith("_x_"):
            try:
                vtable_hints(mwobj.data_relocations(old_obj), None)
            except Exception:
                pass

    def skip(reason: str, src: str, name: str = "", detail: str = "") -> None:
        skipped[reason] += 1
        if args.verbose and name:
            print(f"  {src}: {name}: {reason}{': ' + detail if detail else ''}")
    # inline copies and template instances other units already place (when only some files are processed)
    previous = {u["src"]: u.get("matched") or [] for u in build.units(TARGET)}
    claimed: dict[str, str] = {}
    # what the units of the files processed list: an inline copy stays with the unit that has it, whatever order the
    # files come in (a run over every file otherwise gave the first one with a copy the cutscene's
    # CEntity::FlagToDestroyWhenNextProcessed, CutsceneObject_overlay.cpp's, in a Building.cpp unit the cutscene
    # has no code of)
    listed: dict[str, str] = {}
    # constants' addresses: the Metrowerks linker merges files' literal pools (one 1.0f for all), but a file's
    # constants are its own symbols, so an address is placed by one file
    const_owner: dict[int, str] = {}
    own_owner: dict[str, tuple[int, str]] = {}  # an overlay's own copies of main's inline functions: (address, unit)
    prior_owner: dict[int, str] = {}  # the constants the files processed placed before this run
    for unit in build.units(TARGET):
        if unit["src"] not in sources and (ROOT / unit["src"]).exists() and \
                (not main_target or not is_overlay(unit["src"])):
            claimed.update({sym: unit["src"] for sym in unit.get("matched") or []})
            own_owner.update({sym: (a, unit["src"]) for sym, a in (unit.get("own") or {}).items()})
            const_owner.update({a: unit["src"] for a in build.unit_constants(unit).values()})
        elif unit["src"] in sources:
            listed.update({sym: unit["src"] for sym in unit.get("matched") or []})
            # (and its constants: a literal two of the files processed share stays with the file placing it, whatever
            # order they come in; checked below once each has run, in case its owner no longer places it)
            prior_owner.update({a: unit["src"] for a in build.unit_constants(unit).values()})
    const_owner.update({a: src for a, src in prior_owner.items() if a not in const_owner})
    precompile(sources)
    for src in sources:
        best = None
        flag_sets = source_flags(src)
        own_flags = source_unit(src).get("flags")
        use_mw_flags = not source_unit(src).get("compiler")
        for flags in flag_sets:
            obj = compile_obj(src, flags)
            if obj is None:
                if use_mw_flags and not flags.endswith(EXTENSIONS):
                    flag_sets += [f + EXTENSIONS for f in FLAG_SETS if f + EXTENSIONS not in flag_sets]
                    continue
                skipped["doesn't compile"] += 1
                break
            gp0 = mwobj.initial_gp(obj) if source_unit(src).get("compiler") in build.EE_GCC_COMPILERS else 0
            funcs, binding = functions(obj, gp0)
            data_syms = mwobj.data_symbols(obj)
            data_relocs = mwobj.data_relocations(obj)
            # the file's vtables whose address is known: each slot's entry in the game is its function's address
            vtable_hints(data_relocs, funcs)
            found = []
            ambiguous = []  # (name, words, relocs, hits): the code is in several places
            for name, (words, relocs) in funcs.items():
                # global functions, and inline copies and template instances (Metrowerks' binding 13, which
                # objdump shows as none): the game has one copy of each, claimed by the first unit found with it
                if binding.get(name, "g") != "g":
                    continue  # static functions
                words = trim(words)
                if not words:
                    continue
                hits = game.find(name, words)
                # an overlay's code is small enough for common code (a trivial destructor, a task's `return false`)
                # of any file to be in it once: code main has at a function start too isn't placed in an overlay,
                # unless a vtable or a call already put the name there
                if hits and SLOT and name not in game.hints and \
                        not SLOT[0] <= game.known.get(name, 0) < SLOT[1] and game.in_main(words):
                    skip("code main has too (too common to place in an overlay)", src, name)
                    continue
                # a short function's code is in too many places to find, but one whose name is known already (code
                # calls it) only has to be at its address
                if len(hits) != 1 or (len(words) < MIN_WORDS and name not in game.known and name not in game.hints):
                    if hits and name in binding:  # inline copies go wherever their first file put them
                        ambiguous.append((name, words, relocs, hits))
                    continue
                found.append((name, hits[0], words, relocs))
            # the linker lays a file's code out in one piece: of several places, the one among this file's other
            # functions (those found once, and those it matched before) is this one
            # (not where another function's name is: identical code there, this one an alias of it, says nothing of
            # where the file is — CGame::CanSeeOutSideFromCurrArea's address widened sprite2d.cpp's range)
            # (its code only: the variables it lists and its static initialiser, in .init after main's text, would
            # stretch the range over the library's code, whose empty stubs CWorld's empty functions then took)
            own = [a for n, a, _, _ in found if n in binding and
                   (by_addr.get(a, n) == n or AUTO_NAME.match(by_addr[a]))] + \
                  [game.known[n] for n in previous.get(src, ()) if n in game.known and n in binding and
                   TEXT[0] <= game.known[n] < TEXT[1]]

            def agrees(name, words, relocs, h, named=True) -> bool:
                """what the code at h references is where the names known already are (the functions it calls):
                identical code but for its calls (a class's Load and Save) is told apart by them"""
                if named and by_addr.get(h, name) != name and not AUTO_NAME.match(by_addr[h]):
                    return False
                result = game.references(h, words, relocs, binding, data_syms, funcs, None, data_relocs, name)
                if result is None:
                    return False
                return all(names.get(n, game.known.get(n, a)) == a for n, a in result[0].items())

            # of several places, the one whose calls agree with the names known
            told = []
            for item in ambiguous:
                name, words, relocs, hits = item
                if not any(k == "R_MIPS_26" for _, k, _ in relocs):
                    continue
                agree = [h for h in hits if agrees(name, words, relocs, h)]
                if len(agree) == 1:
                    found.append((name, agree[0], words, relocs))
                    told.append(item)
                    # (an alias from the code with its calls masked, where the calls don't agree, was wrong)
                    if aliases.get(name, agree[0]) != agree[0] and \
                            not agrees(name, words, relocs, aliases[name], named=False):
                        del aliases[name]
            ambiguous = [item for item in ambiguous if item not in told]
            if own and ambiguous:
                lo, hi = min(own) - LOCALITY, max(own) + LOCALITY
                twins = collections.defaultdict(list)
                for name, words, relocs, hits in ambiguous:
                    # (not an address another function's name has: the same code twice, the other one placed)
                    near = sorted(h for h in hits if lo <= h <= hi and (by_addr.get(h, name) == name or aliases.get(name) == h
                                                                       or AUTO_NAME.match(by_addr[h])))
                    if len(near) == 1:
                        found.append((name, near[0], words, relocs))
                    elif near and binding.get(name) == "g":
                        twins[tuple(w & m for w, m in words), tuple(near)].append((name, words, relocs))
                # functions of the file that compile alike (a cheat and its twin), as many as the places: in the
                # order the file defines them, which is the order the linker lays them out in
                for (_, near), group in twins.items():
                    if len(group) == len(near):
                        found += [(name, h, words, relocs) for (name, words, relocs), h in zip(group, near)]
            def own_copies(refs, consts):
                """an overlay's own copies of inline functions main has too (CLink::Insert, a template's): the
                overlay's link has one of its own, at an address of its own, which its code calls. {name: address}
                once each one's code is the original's there (and what it references agrees), else None"""
                own = {}
                todo = list(refs.items())
                while todo:
                    n, a = todo.pop()
                    main_addr = game.known.get(n, main_aliases.get(n))
                    if not SLOT or not SLOT[0] <= a < SLOT[1] or n not in funcs or binding.get(n, "w") != "w" or \
                            main_addr is None or SLOT[0] <= main_addr < SLOT[1] or n in own:
                        continue
                    body = trim(funcs[n][0])
                    if a not in game.starts or not game.matches(a, body) or not game.fits(a, body):
                        game.why = f"{n}: the overlay's copy is not the code at 0x{a:08X}"
                        return None
                    inner = game.references(a, body, funcs[n][1], binding, data_syms, funcs, None, data_relocs, n)
                    if inner is None:
                        game.why = f'{n}: ' + game.why
                        return None
                    for table, extra in ((refs, inner[0]), (consts, inner[1])):
                        if any(table.get(k, v) != v for k, v in extra.items()):
                            game.why = f"{n}: what the overlay's copy references clashes"
                            return None
                        table.update(extra)
                    own[n] = a
                    todo += inner[0].items()
                for n in own:
                    del refs[n]
                return own

            resolved = []
            for name, addr, words, relocs in found:
                result = game.references(addr, words, relocs, binding, data_syms, funcs, None, data_relocs, name)
                if result is None:
                    skip("uses a constant or static function that doesn't fit", src, name, game.why)
                    continue
                refs, consts = result
                statics = set(game.reached)
                own = own_copies(refs, consts)
                if own is None:
                    skip("uses a constant or static function that doesn't fit", src, name, game.why)
                    continue
                resolved.append((name, addr, refs, consts, statics, own))
            found = resolved
            if best is None or len(found) > len(best[1]) and \
                    (best[0] != own_flags or {f[0] for f in found} >= {f[0] for f in best[1]}):
                best = (flags, found, set(funcs), obj)
        if not best:
            continue  # doesn't compile: its unit (if any) is left as it is
        # a file that compiles always gets its unit refreshed, even when nothing matches any more
        flags, found, defined, obj = best
        if own_flags and flags != own_flags:
            print(f"{src}: its flags ({own_flags}) replaced by {flags}")
        accepted, constants, shared, copies, borrows, own_placed = [], {}, {}, {}, {}, {}
        # code alike another class's but for its vtable isn't a fold of it (two vtables are two places), nor is code
        # calling such a function where the other calls its own: CTaskComplexEvasiveCower's constructor, destructor
        # and Clone are CTaskComplexEvasiveStep's with the relocated fields masked, and the vtable they set (0x660D30)
        # is EvasiveStep's (its GetTaskType returns 502, TASK_COMPLEX_EVASIVE_STEP; nothing returns the cower's 512)
        foreign: set[str] = set()
        while True:
            more = {name for name, _, refs, *_ in found if name not in foreign and any(
                by_addr.get(a, n) != n and (n in foreign or n.startswith("__vt__") and by_addr[a].startswith("__vt__"))
                for n, a in refs.items())}
            if not more:
                break
            foreign |= more
        for name, addr, refs, consts, statics, own in found:
            if name in foreign:
                aliases.pop(name, None)
                skip("another class's code but for its vtable (not a fold of it)", src, name)
                continue
            # the file's constants have one address each, but the game can have a second copy of an anonymous one
            # (a float the compiler pools into one) for a function: tools/build.py gives that function a copy of
            # its own (`copies`). Not a constant another file places, nor two constants at one address
            mine = {**constants, **shared}
            const_addrs = {a: c for c, a in mine.items()}
            const_addrs.update({a: c.split(":")[0] for m in copies.values() for c, a in m.items()})
            second = {c: a for c, a in consts.items() if ":" in c or mine.get(c, a) != a}
            # (or the function's copy is a literal another file places: it refers to that file's)
            lent = {c: a for c, a in second.items() if const_owner.get(a, src) != src}
            second = {c: a for c, a in second.items() if c not in lent}
            # (two of the file's literals may both refer to one another file places: ee-gcc pools a float per
            # function, the game's link merged them into that file's)
            # (nor two of its functions' literals at one address: ee-gcc pools a float per function, the game's link
            # merged them, and the later function refers to the earlier one's like another file's, below)
            merged = {c: a for c, a in consts.items() if c.startswith("@") and c not in lent and
                      const_addrs.get(a, c).startswith("@") and const_addrs.get(a, c) != c}
            if any(const_addrs.get(a, c.split(":")[0]) != c.split(":")[0] for c, a in consts.items()
                   if c not in lent and c not in merged and
                   not (c.startswith("@") and const_owner.get(a, src) != src)) or \
                    any(not c.startswith("@") for c, a in second.items()) or \
                    any(not c.startswith("@") or TEXT[0] <= a < TEXT[1] for c, a in lent.items()):
                skip("a constant another function of the file has elsewhere", src, name,
                     ", ".join(f"{c} 0x{a:08X} (0x{mine.get(c, 0):08X}; {const_addrs.get(a, c)}, {const_owner.get(a, src)})"
                               for c, a in consts.items() if c in mine or a in const_addrs))
                continue
            consts = {c: a for c, a in consts.items() if c not in second and c not in lent}
            # the linker merged this file's literal with another file's (one 1.0f for all): that file places it, and
            # this one refers to it by the name it has there (tools/build.py's shared constants)
            borrowed = {c: a for c, a in consts.items() if const_owner.get(a, src) != src or c in merged or
                        (SLOT and not SLOT[0] <= a < SLOT[1])}  # (an overlay's in main's small data: main's)
            consts = {c: a for c, a in consts.items() if c not in borrowed}
            # ee-gcc gives each load of a float a literal of its own, the game's link one for all of a function's
            # loads of it: the first places it, the others refer to it as another file's would (shared)
            placed_at: dict[int, str] = {}
            for c, a in sorted(consts.items(), key=lambda ca: (len(ca[0]), ca[0])):
                if c.startswith("@") and placed_at.setdefault(a, c) != c:
                    borrowed[c] = a
            consts = {c: a for c, a in consts.items() if c not in borrowed}
            named_statics = named_static_matches(src, statics, consts, by_addr, previous, claimed)
            # code has one owner: a static function at an address another file's static function or a named function
            # has, or a function at a static function's address (callbacks differ only in the relocated fields)
            if any(TEXT[0] <= a < TEXT[1] for a in borrowed.values()) or \
                    any(TEXT[0] <= a < TEXT[1] and by_addr.get(a) and not AUTO_NAME.match(by_addr[a])
                        for n, a in consts.items() if n not in named_statics) or \
                    addr in const_owner:
                skip("code another file places differently", src, name)
                continue
            if claimed.get(name, listed.get(name, src)) != src:
                skip("an inline copy another file places", src, name)
                continue
            proposed = {name: addr, **refs}
            # (a folded function's other name main's link assigns, config/symbol_aliases.auto.txt, is main's: an
            # overlay's reference to it resolves against main's symbols)
            proposed = {n: a for n, a in proposed.items() if not SLOT or main_aliases.get(n) != a or n == name}
            if not all(VALID_NAME.match(n) for n in proposed):
                skip("a name splat can't take (template arguments)", src, name)
                continue
            # an overlay's references into main go to main's names (its link takes main's symbols): where main
            # has only a func_/D_ name (or none) at the address and the name nowhere else, the overlay's match
            # gives main that name (written to main's generated names: main's split then exports it)
            if SLOT and (unnamed := [n for n, a in proposed.items()
                                     if not SLOT[0] <= a < SLOT[1] and game.known.get(n) != a]):
                stuck = [n for n in unnamed if n in game.known or main_names.get(n, proposed[n]) != proposed[n] or
                         not AUTO_NAME.match(by_addr.get(proposed[n], "D_0"))]
                if stuck:
                    skip("references main by a name main doesn't have there", src, name,
                         ", ".join(f"{n}=0x{proposed[n]:08X} ({by_addr.get(proposed[n])})" for n in stuck[:3]))
                    continue
                for n in unnamed:
                    main_names[n] = proposed[n]
                    by_addr[proposed[n]] = n
            # the Metrowerks linker folds identical functions into one copy (every CPool<...>::Flush is
            # 0x301870): a function whose address another name already has is an alias of it, which
            # config/symbol_aliases.auto.txt gives the linker (splat takes one name an address)
            def linked_alias(n: str, a: int) -> bool:
                existing = by_addr.get(a)
                if existing is None or existing == n or AUTO_NAME.match(existing):
                    return False
                if names.get(n, game.known.get(n, aliases.get(n, a))) != a:
                    return False
                if existing in LINKER_NAMES:
                    return True
                if TEXT[0] <= a < TEXT[1]:
                    # (not a function an overlay's code has: that's the overlay's own copy, which its link defines
                    # (INIT.PM's constructors of VehiclePipelinePS2.cpp's CPools): main's alias of it, which
                    # main's symbols give the overlay's link, would be a second definition there)
                    return n not in overlay_functions
                # The same entry offset can have a different name in each overlay. Main must link
                # both call names, while splat still needs a single label for the shared address.
                return overlay_alias(providers, n, existing, a)
            if linked_alias(name, addr):
                aliases[name] = addr
                skip("identical code another function places (an alias of it)", src, name, by_addr[addr])
                continue
            # an alias comes from code that matched with its relocated fields masked (the destructors of two
            # classes differ only in their vtables'): a call from matched code says where the name really is
            for n, a in refs.items():
                if aliases.get(n, a) != a and names.get(n, a) == a and game.known.get(n, a) == a:
                    del aliases[n]
            clash = [f"{n}=0x{a:08X} vs " + (f"0x{names.get(n, game.known.get(n, aliases.get(n))):08X}"
                                              if names.get(n, game.known.get(n, aliases.get(n, a))) != a
                                              else f"{by_addr.get(a)}")
                     for n, a in proposed.items()
                     if not linked_alias(n, a) and (names.get(n, a) != a or game.known.get(n, a) != a or
                                              aliases.get(n, a) != a or
                                              (by_addr.get(a, n) != n and not AUTO_NAME.match(by_addr[a])))]
            # an overlay's own copy of an inline function main has: one address, which no other name has
            clash += [f"{n}=0x{a:08X} (the overlay's copy) vs " +
                      (f"0x{own_owner[n][0]:08X}" if own_owner.get(n, (a,))[0] != a else f"{by_addr.get(a)}")
                      for n, a in own.items()
                      if own_owner.get(n, (a,))[0] != a or
                      (by_addr.get(a, own_name(n)) != own_name(n) and not AUTO_NAME.match(by_addr[a]))]
            if clash:
                skip("name or address taken differently", src, name, "; ".join(clash[:3]))
                continue
            for n, a in own.items():
                if own_owner.setdefault(n, (a, src))[1] == src:
                    own_placed[n] = a
                by_addr[a] = own_name(n)
            for n, a in proposed.items():
                if linked_alias(n, a):
                    aliases[n] = a
                    continue
                names[n] = a
                by_addr[a] = n
            accepted.extend(n for n in sorted(named_statics) if n not in accepted)
            accepted.append(name)
            if SLOT:  # (its own variables among them: write_main_data)
                main_refs[src].update({n: a for n, a in refs.items() if not SLOT[0] <= a < SLOT[1]})
            claimed.update({n: src for n in named_statics | {name}})
            const_owner.update({a: src for a in [*consts.values(), *second.values()]})
            constants.update(consts)
            shared.update(borrowed)
            if second:
                copies[name] = second
                # the static functions it calls use the same copies (their constants resolved with its own)
                inherited_copies = {c: a for c, a in second.items() if ":" not in c}
                if inherited_copies:
                    for st in statics:
                        copies.setdefault(st, {}).update(inherited_copies)
            if lent:
                borrows[name] = lent
                for st in statics:  # (as its copies, the static functions it calls use these too)
                    borrows.setdefault(st, {}).update({c: a for c, a in lent.items() if ":" not in c})
        unit_matches[src] = (flags, accepted, defined, constants, shared, copies, borrows, own_placed, obj)
        if accepted:
            found_names = {entry[0] for entry in found} | set(accepted)
            print(f"{src} ({flags}): {len(accepted)} of {len(found_names)} found functions")

    reclaim_orphans(unit_matches, prior_owner, const_owner)
    write_names(names, game, args.fresh)
    if main_names:
        write_main_names(main_names)
    storage_owners = {game.known[n]: owner for n, owner in claimed.items() if n in game.known}
    storage_owners.update({a: src for a, src in own_owner.values()})
    storage_owners.update(const_owner)
    write_units(unit_matches, game, TARGET, storage_owners, aliases, main_refs)
    write_aliases(aliases, names, game)
    total = sum(len(v[1]) for v in unit_matches.values())
    print(f"{total} functions matched in {sum(1 for v in unit_matches.values() if v[1])} files; {len(names)} names; skipped: {dict(skipped)}")


ALIASES = ROOT / "config/symbol_aliases.auto.txt"


def reclaim_orphans(unit_matches: dict, prior_owner: dict[int, str], const_owner: dict[int, str]) -> None:
    """A literal a processed file borrowed from the processed file that placed it before this run, which no longer
    does (its function stopped matching, or uses the literal no more): the first file referring to it places it now,
    and the others keep borrowing it from that one"""
    def places(src: str, a: int) -> bool:
        _, _, _, constants, _, copies, _, _, _ = unit_matches[src]
        return a in constants.values() or any(a in m.values() for m in copies.values())

    orphans = {a for a, owner in prior_owner.items()
               if const_owner.get(a) == owner and owner in unit_matches and not places(owner, a)}
    if not orphans:
        return
    for src, (_, _, _, constants, shared, copies, borrows, _, _) in unit_matches.items():
        for c, a in list(shared.items()):
            if a in orphans and const_owner.get(a) != src and not places(const_owner[a], a):
                del shared[c]
                constants[c] = a
                const_owner[a] = src
                print(f"{src}: places {c} at 0x{a:08X} ({prior_owner[a]} no longer does)")
        for f, lent in borrows.items():
            for c, a in list(lent.items()):
                if a in orphans and const_owner.get(a) != src and not places(const_owner[a], a):
                    del lent[c]
                    if constants.get(c, a) == a:
                        constants[c] = a
                    else:
                        copies.setdefault(f, {})[c] = a
                    const_owner[a] = src
                    print(f"{src}: places {c} at 0x{a:08X} ({prior_owner[a]} no longer does)")
        for f in [f for f, lent in borrows.items() if not lent]:
            del borrows[f]


def read_aliases(path: Path | None = None) -> dict[str, int]:
    path = path or ALIASES
    out = {}
    if path.exists():
        for l in path.read_text().splitlines():
            if m := re.match(r"(\S+) = (0x[0-9A-Fa-f]+);", l):
                out[m.group(1)] = int(m.group(2), 16)
    return out


def write_aliases(aliases: dict[str, int], names: dict[str, int], game: Game) -> None:
    """second names of folded functions, for tools/build.py's linker script: not splat's (one name an address)"""
    keep = {n: a for n, a in aliases.items() if n not in names and n not in game.known}
    lines = ["// Generated by tools/auto-match.py: the names of functions the Metrowerks linker folded into an identical",
             "// one, at its address (the linker script assigns them; splat takes one name an address)"]
    lines += [f"{n} = 0x{a:08X};" for n, a in sorted(keep.items(), key=lambda kv: (kv[1], kv[0]))]
    ALIASES.write_text("\n".join(lines) + "\n")


def read_auto_names() -> dict[str, int]:
    old = {}
    if AUTO.exists():
        for l in AUTO.read_text().splitlines():
            if (m := re.match(r"(\S+) = (0x[0-9A-Fa-f]+);", l)) and VALID_NAME.match(m.group(1)):
                old[m.group(1)] = int(m.group(2), 16)
    return old


def other_names() -> list[set[str]]:
    """the names the symbol files other than the generated ones give"""
    out = []
    for f in sorted((ROOT / "config").glob("symbol_addrs*.txt")):
        if f != AUTO and not f.name.endswith(".auto.txt"):
            out.append({m.group(1) for l in f.read_text().splitlines()
                        if (m := re.match(r"\s*(\S+)\s*=\s*0x[0-9A-Fa-f]+", l))})
    return out


def write_main_names(main_names: dict[str, int]) -> None:
    """names an overlay's matches give main (where main had only func_/D_ ones): into main's generated names, and
    out of the generated files that called the addresses func_/D_"""
    main_auto = ROOT / "config/symbol_addrs.auto.txt"
    taken = set(main_names.values())
    for f in sorted((ROOT / "config").glob("symbol_addrs.*.txt")):
        if f.name.endswith(".auto.txt"):
            continue
        lines = f.read_text().splitlines()
        kept = [l for l in lines if not ((m := re.match(r"\s*(\S+)\s*=\s*(0x[0-9A-Fa-f]+)", l)) and
                                         AUTO_NAME.match(m.group(1)) and int(m.group(2), 16) in taken)]
        if len(kept) != len(lines):
            f.write_text("\n".join(kept) + "\n")
    lines = main_auto.read_text().splitlines()
    head = [l for l in lines if l.startswith("//")]
    body = {}
    for l in lines:
        if m := re.match(r"(\S+) = (0x[0-9A-Fa-f]+);", l):
            body[m.group(1)] = int(m.group(2), 16)
    body = {n: a for n, a in body.items() if a not in taken or n in main_names}
    body.update(main_names)
    out = head + [f"{n} = 0x{a:08X};{' // type:func' if 0x00100000 <= a < 0x005A2280 else ''}"
                  for n, a in sorted(body.items(), key=lambda kv: (kv[1], kv[0]))]
    main_auto.write_text("\n".join(out) + "\n")
    print(f"{len(main_names)} names given to main")


def write_names(names: dict[str, int], game: Game, fresh: bool = False) -> None:
    """Write newly matched names and replace address-based placeholders with their canonical names."""
    new = {n: a for n, a in names.items() if n not in game.known}
    taken = set(new.values())
    for f in sorted((ROOT / "config").glob("symbol_addrs.*.txt")):
        if f == AUTO or f.name.endswith(".auto.txt"):
            continue
        lines = f.read_text().splitlines()
        kept = [l for l in lines if not ((m := re.match(r"\s*(\S+)\s*=\s*(0x[0-9A-Fa-f]+)", l)) and
                                         AUTO_NAME.match(m.group(1)) and int(m.group(2), 16) in taken)]
        if len(kept) != len(lines):
            f.write_text("\n".join(kept) + "\n")
    old = {} if fresh else read_auto_names()
    old.update(new)
    canonical_addresses = {a for n, a in names.items() if not AUTO_NAME.fullmatch(n)}
    if TARGET == "main":
        lines = ["// Generated by tools/auto-match.py: names of the PC version's symbols, from the functions found in the",
                 "// game and what they reference"]
    else:
        lines = [f"// Generated by tools/auto-match.py --target {TARGET}: names of the PC version's symbols, from the "
                 "functions found in the", "// overlay and what they reference"]
    for n, a in sorted(old.items(), key=lambda kv: (kv[1], kv[0])):
        if a in canonical_addresses and AUTO_NAME.fullmatch(n):
            continue
        kind = " // type:func" if TEXT[0] <= a < TEXT[1] else ""
        lines.append(f"{n} = 0x{a:08X};{kind}")
    AUTO.write_text("\n".join(lines) + "\n")


def stable_keys(obj: Path, matched: list[str], constants: dict, shared: dict, copies: dict, borrows: dict):
    """the unit's constants under keys that don't depend on Metrowerks' numbering (mwobj.constant_key: a relocation
    from the unit's matched code or placed constants to each); one load's `constant:function:off` becomes
    `<function>:0x<off>`"""
    refs = mwobj.relocation_map(obj)
    prefer = {*matched, *constants, *copies, *borrows}

    def key(sym: str) -> str:
        k = mwobj.constant_key(sym, refs, prefer)
        if k is None:
            raise SystemExit(f"{obj}: nothing refers to {sym}, which a match places")
        return k

    def load(k: str) -> str:
        if ":" not in k:
            return key(k)
        _, fn, off = k.split(":")
        return f"{key(fn)}:0x{int(off, 16):x}"
    return ({key(s): a for s, a in constants.items()}, {key(s): a for s, a in shared.items()},
            {key(f): {load(k): a for k, a in m.items()} for f, m in copies.items()},
            {key(f): {load(k): a for k, a in m.items()} for f, m in borrows.items()})


def initializers(game: "Game", obj: Path, constants: dict[str, int],
                 shared: dict[str, int], target: str, blocked: frozenset[int], aliases: dict[str, int],
                 copies: dict[str, dict[str, int]], borrows: dict[str, dict[str, int]]) -> set[str]:
    """Match named startup code and validate its constructor table entry."""
    named = {name for name in game.known if name.startswith("__sinit_")}
    if not named:
        return set()
    if target == "main":
        # Main's constructor pointers share one retained assembly section.
        begin = next((addr for addr, section in game.data_objects.items() if section == ".ctor"), None)
        end = game.next_of(begin) if begin is not None else None
        if end is None:
            return set()
        table = {game.data_word(addr) for addr in range(begin, end, 4)}
    elif game.image.ctors and game.image.ctors[0] != game.image.ctors[1]:
        begin, end = game.image.ctors
    else:
        return set()
    elf = mwobj.Object(obj)
    candidates = [name for _, name, _, index, _ in elf.symbols()
                  if name in named
                  and 0 < index < elf.shnum and elf.section_name(index) == ".init"]
    if not candidates:
        return set()
    funcs, binding = functions(obj)
    data = mwobj.data_symbols(obj)
    relocations = mwobj.data_relocations(obj)
    names = {**aliases, **build.symbol_addresses(build.TARGETS["main"]), **game.known}

    def verified_folds(refs: dict[str, int]) -> dict[str, int] | None:
        folds = {}
        for symbol, address in refs.items():
            if names.get(symbol) == address:
                continue
            existing = game.by_addr.get(address)
            if (target != "main" or symbol in names or not existing or AUTO_NAME.fullmatch(existing) or
                    symbol not in funcs or address not in game.starts):
                return None
            body, relocations_to_check = funcs[symbol]
            body = trim(body)
            if not game.matches(address, body) or not game.fits(address, body):
                return None
            found = game.references(address, body, relocations_to_check, binding, data, funcs,
                                    data_relocs=relocations, name=symbol)
            if found is None or found[1] or any(names.get(n) != a for n, a in found[0].items()):
                return None
            folds[symbol] = address
        return folds

    def verified_literal(symbol: str, address: int) -> bool:
        return (symbol.startswith("@") and mwobj.is_numbered(symbol) and
                data[symbol][1] in (".rodata", ".sdata", ".lit4", ".lit8") and
                not relocations.get(symbol) and address not in game.by_addr)

    def can_place_storage(symbol: str, address: int) -> bool:
        return symbol in data and (game.known.get(symbol) == address or verified_literal(symbol, address))

    matched = set()
    for name in candidates:
        entry = ".p" + name
        addr = names[name]
        if target == "main":
            if addr not in table or addr not in game.starts:
                continue
            # The compiler can repeat a padded .ctor symbol name. Main keeps the retail
            # table, so its object only needs a unique pointer to the initializer.
            entries = [symbol for symbol, value in data.items()
                       if value[1] == ".ctor" and relocations.get(symbol) == [(0, mwobj.R_MIPS_32, name)]]
            if len(entries) != 1:
                continue
            entry = entries[0]
        else:
            pointer = names.get(entry, 0)
            if not begin <= pointer < end or game.data_word(pointer) != addr:
                continue
            if game.data_objects.get(addr) != ".rodata" or game.data_objects.get(pointer) != ".ctor":
                continue
        entry_data = data.get(entry)
        if entry_data is None or entry_data[1:] != (".ctor", bytes(4), 4):
            continue
        if relocations.get(entry) != [(0, mwobj.R_MIPS_32, name)]:
            continue
        words, relocs = funcs.get(name, ([], []))
        limit = game.next_of(addr)
        if not words or limit is None or addr + len(words) * 4 > limit:
            continue
        if any((game.word(addr + i * 4) ^ word) & mask for i, (word, mask) in enumerate(words)):
            continue
        if any(game.word(a) for a in range(addr + len(words) * 4, limit, 4)):
            continue
        refs = game.references(addr, words, relocs, binding, data, funcs, data_relocs=relocations, name=name)
        if refs is None or (folds := verified_folds(refs[0])) is None:
            continue
        local = refs[1]
        borrowed = {n: a for n, a in local.items() if target != "main" and not SLOT[0] <= a < SLOT[1]}
        if any(shared.get(n, a) != a for n, a in borrowed.items()):
            continue
        pending = {n: a for n, a in local.items() if n not in borrowed and constants.get(n) != a}
        # references() already verified the object's contents, extent and alignment. Main startup can be the
        # only code that uses a local object, so place an unclaimed named object or anonymous literal with it.
        if pending:
            if target != "main" or len(set(pending.values())) != len(pending):
                continue
            placed_addresses = set(constants.values())
            function_copies = {(key.split(":", 1)[0], a)
                               for literals in copies.values() for key, a in literals.items()}
            copied_addresses = {a for _, a in function_copies}
            if any(not can_place_storage(n, a) or a in placed_addresses or
                   (a in copied_addresses and (n, a) not in function_copies)
                   for n, a in pending.items()):
                continue
            startup_borrows = {n: a for n, a in pending.items() if a in blocked}
            startup_copies = {n: a for n, a in pending.items()
                              if (n in constants or n in shared or (n, a) in function_copies)
                              and n not in startup_borrows}
            # A startup literal may already belong to another unit, or be a distinct copy of a value the
            # compiler pooled with a runtime literal. Redirect only this initializer's relocations.
            if any(not verified_literal(n, a) for n, a in (startup_borrows | startup_copies).items()):
                continue
            if startup_borrows:
                borrows.setdefault(name, {}).update(startup_borrows)
            if startup_copies:
                copies.setdefault(name, {}).update(startup_copies)
            constants.update({n: a for n, a in pending.items() if n not in startup_borrows and n not in startup_copies})
        shared.update(borrowed)
        aliases.update(folds)
        names.update(folds)
        matched.add(name)
        if target != "main":
            matched.add(entry)
    return matched


def overlay_pointer_data(game: "Game", obj: Path, functions: list[str], matched: set[str],
                         constants: dict[str, int], shared: dict[str, int],
                         blocked: frozenset[int] = frozenset()) -> set[str]:
    """Verify named pointer tables (a listed `char *names[]`: its anonymous strings, placed where the game's
    pointers say) and, in an overlay, literal data reached through named main pointers. Main's run too (its
    0x5A2280 data is typed rodata, tools/gen-split.py): its strings are the unit's constants, unless another unit
    places that address (`blocked`)."""
    # (and a listed pointer in small data: CColAccel::mp_cCacheName's string)
    tables = {name for name in matched if game.data_objects.get(game.known[name]) in (".rodata", ".sdata")}
    if not tables:
        return set()
    data = mwobj.data_symbols(obj)
    relocs = mwobj.data_relocations(obj)
    tables &= relocs.keys() & data.keys()
    if not tables:
        return set()

    low, high = SLOT or (0, 1 << 32)  # (main's strings are all its own)
    placed = {**constants, **shared}
    names = {**game.known, **placed}

    def place_literal(name: str, address: int, pending: dict[str, int]) -> bool:
        # an anonymous literal, or a static table the file's (a `static const char *aDoorAnimations[]` a listed
        # table points at), its own pointers placed in turn
        if name not in data or address in blocked:
            return False
        if not name.startswith("@") and (data[name][0] != 0 or name in game.known):
            return False
        if placed.get(name, address) != address or pending.get(name, address) != address:
            return False
        if name in pending:
            return True  # (a table several entries point at)
        _, section, body, size = data[name]
        pending[name] = address
        if not game.constant_fits(address, section, body, size, relocs.get(name, ()), names.get,
                                  lambda n, a: place_literal(n, a, pending)):
            del pending[name]
            return False
        return True

    def keep_literals(pending: dict[str, int]) -> None:
        for name, address in pending.items():
            (constants if low <= address < high else shared)[name] = address
        placed.update(pending)
        names.update(pending)

    rejected = set()
    for name in sorted(tables):
        _, section, body, size = data[name]
        pending = {}
        if game.constant_fits(names[name], section, body, size, relocs[name], names.get,
                              lambda n, a: place_literal(n, a, pending)):
            keep_literals(pending)
        else:
            rejected.add(name)

    refs = mwobj.relocation_map(obj)
    pointers = {name for fn in functions for name in refs.get(fn, {}).values()
                if name in data and name in names and data[name][1] == ".sdata" and not low <= names[name] < high}
    if not pointers:
        return rejected
    if game.main_image is None:
        game.main_image = load_image(str(build.TARGETS["main"]["original"]))
    image = game.main_image
    for name in sorted(pointers):
        entries = relocs.get(name, [])
        if len(entries) != 1 or entries[0][:2] != (0, mwobj.R_MIPS_32) or data[name][3] != 4:
            continue
        off = names[name] - image.vram
        if not 0 <= off <= len(image.data) - 4:
            continue
        raw = int.from_bytes(image.data[off:off + 4], "little")
        addend = int.from_bytes(data[name][2], "little")
        address = (raw - addend) & 0xFFFFFFFF
        pending = {}
        if low <= address < high and place_literal(entries[0][2], address, pending):
            keep_literals(pending)
    return rejected


def check_listed_data(game: "Game", obj: Path, src: str, listed: set[str], rejected: set[str],
                      placed: dict[str, int]) -> None:
    """Warn about the variables a unit lists by hand (`matched`) that the file doesn't define, or whose bytes (or, in
    .bss, size) don't fit the game's asm file at their address: otherwise only the build's comparison finds them.
    A warning, no more: they stay listed (a table of pointers to what the link resolves can fail this and still
    build right). overlay_pointer_data has checked the pointer tables (`rejected`: the ones that failed)."""
    data = mwobj.data_symbols(obj)
    relocs = mwobj.data_relocations(obj)
    names = {**game.known, **placed}
    # (main's unit of an overlay's file: its data's pointers to what the overlay's unit places go to the overlay's
    # copy, tools/build.py overlay_places: as the game's words have them)
    resolve = (lambda symbol: None) if TARGET == "main" and is_overlay(src) else names.get
    for name in sorted(listed):
        address = game.known.get(name)
        if address is None:
            continue
        if name not in data:
            print(f"{src}: warning: {name}, listed by hand, isn't a variable the file defines")
            continue
        _, section, body, size = data[name]
        # (a pointer to what has no name here, a vtable's folded or aliased function, an anonymous string: as the
        # game's word has it)
        if name in rejected or not game.constant_fits(address, section, body, size, relocs.get(name, ()), resolve,
                                                      lambda symbol, target: True):
            print(f"{src}: warning: {name}, listed by hand, doesn't fit the game's asm file at 0x{address:08X} "
                  f"({section}, {size} bytes: bytes, size or section differ)")


# the file-local strings that name a file and that no code refers to: RenderWare's RCS ids (`static const char
# rcsid[]`, "@@(#)$Id: ...") and the PS2 SDK libraries' version (`__ps2_libinfo__`, "PsIIlibsdr  3000")
FILE_IDS = {"rcsid": b"@@", "__ps2_libinfo__": b"PsII"}


def file_ids(game: "Game", obj: Path, constants: dict[str, int], blocked: frozenset[int]) -> dict[str, int]:
    """The file's RCS id or library version (FILE_IDS), which no code refers to: placed where the game has its
    bytes, once they are there just once and fit the asm file starting there"""
    data = mwobj.data_symbols(obj)
    placed = {}
    for name, prefix in FILE_IDS.items():
        if name not in data or name in constants:
            continue
        binding, section, body, size = data[name]
        if binding != STB_LOCAL or not body.startswith(prefix):
            continue
        image = game.image
        found = []
        start = image.data.find(body)
        while start >= 0:
            found.append(image.vram + start)
            start = image.data.find(body, start + 1)
        if len(found) != 1 or found[0] in blocked or found[0] in constants.values():
            continue
        if game.constant_fits(found[0], section, body, size):
            placed[name] = found[0]
    return placed


def local_table_functions(game, obj, constants, shared, blocked, gp0):
    """Place named file-local code referenced by verified data tables."""
    data = mwobj.data_symbols(obj)
    relocations = mwobj.data_relocations(obj)
    tables = constants.keys() & data.keys() & relocations.keys()
    if not tables:
        return {}

    funcs, binding = functions(obj, gp0)
    names = {**game.known, **shared, **constants}
    occupied = set(constants.values()) | set(shared.values()) | blocked
    placed = {}
    for table in sorted(tables):
        _, section, body, size = data[table]
        entries = relocations[table]
        if not game.constant_fits(constants[table], section, body, size, entries, names.get):
            continue
        for offset, kind, symbol in entries:
            if kind != mwobj.R_MIPS_32 or binding.get(symbol) != "l" or symbol not in funcs:
                continue
            addend, = struct.unpack_from("<I", body, offset)
            address = (game.data_word(constants[table] + offset) - addend) & 0xFFFFFFFF
            if (address not in game.starts or address in occupied or
                    game.by_addr.get(address) != symbol or game.known.get(symbol) != address):
                continue
            words, refs = funcs[symbol]
            words = trim(words)
            if not words or not game.matches(address, words) or not game.fits(address, words):
                continue
            verified = game.references(address, words, refs, binding, data, funcs,
                                       data_relocs=relocations, name=symbol)
            if verified is None:
                continue
            externals, dependencies = verified
            if (any(names.get(name) != addr for name, addr in externals.items()) or
                    any(constants.get(name) != addr for name, addr in dependencies.items())):
                continue
            placed[symbol] = address
            occupied.add(address)
    return placed


_MAIN_GAME = None
STB_LOCAL = 0


def main_game() -> Game:
    """main's data, as an overlay's run checks its variables there against (write_main_data)"""
    global _MAIN_GAME
    if _MAIN_GAME is None:
        _MAIN_GAME = Game("main")
    return _MAIN_GAME


def overlay_shared(src: str) -> dict[str, int]:
    """what the overlays' units of a file take from main (their `shared`)"""
    out = {}
    for target in build.TARGETS:
        path = build.unit_path(target, src)
        if target != "main" and path.exists():
            out.update(build.read_unit(path).get("shared") or {})
    return out


def overlay_main_constants(src: str, unit: dict) -> dict[str, int]:
    """the constants main's unit of a file places for the file's overlay code (write_main_data): those an overlay's
    unit of the file takes from main"""
    shared = overlay_shared(src)
    return {k: a for k, a in (unit.get("constants") or {}).items() if shared.get(k) == a}


def write_main_data(src: str, obj: Path, unit: dict, raw_shared: dict[str, int], shared: dict[str, int],
                    refs: dict[str, int], raw_constants: dict[str, int]) -> bool:
    """An overlay's file has small data in main: the overlays share main's $gp, and the game's link put the file's
    small variables and literals in main's .sdata/.sbss (OctTree.cpp's ms_level, the credits' short strings). Main's
    unit of the same file places them (its `constants`, and its named variables in `matched`), which the overlay's
    unit takes from main (its `shared`, and main's names): those no other main unit places, once each fits the asm
    file at its address in main. `raw_shared` is `shared` under the object's names (stable_keys keeps the order)."""
    game = main_game()
    data = mwobj.data_symbols(obj)
    relocs = mwobj.data_relocations(obj)
    path = build.unit_path("main", src)
    main_unit = build.read_unit(path) if path.exists() else {"src": src}
    others = set()
    for other in build.units("main"):
        if other["src"] != src:
            others.update(game.known[s] for s in other.get("matched") or [] if s in game.known)
            others.update(build.unit_constants(other).values())

    literals: dict[str, int] = {}  # what the variables point to (torsoDffName's "torso"): placed with them
    # the overlay's functions and constants the file's data in main points at (CCutsceneObject's vtable,
    # ClothesBuilder.cpp's torsoTxdName: tools/build.py's overlay_places, which main's link follows); `raw_constants`
    # are the overlay unit's constants under the object's names
    overlay_addrs = build.symbol_addresses(build.TARGETS[TARGET])
    main_text = any(build.MAIN_TEXT[0] <= game.known.get(s, 0) < build.MAIN_TEXT[1]
                    for s in main_unit.get("matched") or [])
    in_slot = lambda a: build.OVERLAY_SLOT[0] <= a < build.OVERLAY_SLOT[1]
    theirs = {} if main_text else {
        **{s: a for s, a in raw_constants.items() if in_slot(a)},
        **{s: overlay_addrs[s] for s in unit.get("matched") or [] if in_slot(overlay_addrs.get(s, 0))}}

    def resolve(sym: str) -> int | None:
        return theirs[sym] if sym in theirs else game.known.get(sym)

    def fits(sym: str, a: int) -> bool:
        if sym not in data or a in others:
            return False
        _, section, body, size = data[sym]
        before = dict(literals)
        if game.constant_fits(a, section, body, size, relocs.get(sym, ()), resolve, place):
            return True
        literals.clear()
        literals.update(before)
        return False

    def place(sym: str, a: int) -> bool:
        if sym in literals:
            return literals[sym] == a
        if not sym.startswith("@") or sym not in data:
            return False
        literals[sym] = a
        return fits(sym, a)

    previous = {**(unit.get("shared") or {}), **shared}  # (the overlay unit's before this run and now)
    constants = {k: a for k, a in (main_unit.get("constants") or {}).items() if previous.get(k) != a}
    constants.update({key: a for (sym, a), key in zip(raw_shared.items(), shared)
                      if (sym.startswith("@") or data.get(sym, (1,))[0] == STB_LOCAL) and fits(sym, a)})
    variables = {n for n, a in refs.items()
                 if n in data and data[n][0] != STB_LOCAL and game.known.get(n) == a and fits(n, a)}
    main_unit["matched"] = sorted(set(main_unit.get("matched") or []) | variables)
    placed = set(constants.values())
    literals = {sym: a for sym, a in literals.items() if a not in placed}
    if literals:
        constants.update(stable_keys(obj, main_unit["matched"], literals, {}, {}, {})[0])
    if constants:
        main_unit["constants"] = constants
    else:
        main_unit.pop("constants", None)
    if not path.exists():
        if not main_unit["matched"] and not constants:
            return False
        # (compiled as the overlay's: a file main has code of keeps its own flags)
        main_unit.update({k: unit[k] for k in ("flags", "compiler") if unit.get(k)})
    return build.write_unit("main", main_unit)


def write_units(unit_matches: dict, game: "Game", target: str, storage_owners: dict[int, str],
                aliases: dict[str, int], main_refs: dict[str, dict[str, int]]) -> None:
    """each processed file's unit (config/units/<target>/<file>.yaml): only those, so a run over some files leaves
    every other unit's file as it is"""
    changed = 0
    for src, (flags, funcs, defined, constants, shared, copies, borrows, own, obj) in unit_matches.items():
        path = build.unit_path(target, src)
        unit = build.read_unit(path) if path.exists() else {"src": src}
        if flags != build.default_unit_flags(unit):
            unit["flags"] = flags
        else:
            unit.pop("flags", None)
        # the file's functions as found now (a match that no longer holds goes); its variables, listed by hand, stay
        # (a function the file no longer defines goes: it was deleted from the source)
        kept = [s for s in unit.get("matched") or [] if s not in defined and not s.startswith(("__sinit_", ".p__sinit_")) and
                s in game.known and not TEXT[0] <= game.known[s] < TEXT[1]]  # (variables have a data address)
        blocked = frozenset(a for a, owner in storage_owners.items() if owner != src) if target == "main" else frozenset()
        startup = initializers(game, obj, constants, shared, target, blocked, aliases, copies, borrows)
        if target == "main":
            storage_owners.update({a: src for a in constants.values()})
            storage_owners.update({a: src for literals in copies.values() for a in literals.values()})
        if startup and target == "main":
            print(f"{src}: {len(startup)} main initializer(s) matched")
        elif startup:
            print(f"{src}: {len(startup) // 2} overlay initializer(s) and table entries matched")
        named_data = set(kept)
        ids = file_ids(game, obj, constants, blocked)
        constants.update(ids)
        if target == "main":
            storage_owners.update({a: src for a in ids.values()})
        # (main's run too, for its string tables listed by hand. An overlay's table whose strings don't fit is
        # dropped; main's are kept: a vtable or a table of named pointers can fail this check and still link right,
        # and the build's comparison decides)
        rejected = overlay_pointer_data(game, obj, funcs, named_data, constants, shared, blocked)
        check_listed_data(game, obj, src, named_data, rejected, {**constants, **shared})
        if target != "main":
            named_data -= rejected
        if target != "main":
            blocked = {a for a, owner in storage_owners.items() if owner != src}
            blocked.update(own.values())
            gp0 = mwobj.initial_gp(obj) if unit.get("compiler") in build.EE_GCC_COMPILERS else 0
            local_code = local_table_functions(game, obj, constants, shared, blocked, gp0)
            constants.update(local_code)
            storage_owners.update({a: src for a in local_code.values()})
            if local_code:
                print(f"{src}: {len(local_code)} local table function(s) matched")
        unit["matched"] = sorted(named_data | set(funcs) | startup)
        raw_shared, raw_constants = dict(shared), dict(constants)
        constants, shared, copies, borrows = stable_keys(obj, unit["matched"], constants, shared, copies, borrows)
        if target == "main":
            # (what main's unit places for the file's overlay code, write_main_data, stays)
            constants = {**overlay_main_constants(src, unit), **constants}
        else:
            changed += write_main_data(src, obj, unit, raw_shared, shared, main_refs.get(src, {}),
                                       raw_constants)
        # the anonymous constants and static variables they use, by address (keyed by a relocation to each), those
        # another file places (merged literals: this file's references go to that file's), second copies of a
        # constant and other files' copies by the function using them, and an overlay's own copies of inline
        # functions main has too (tools/build.py's own_name)
        for field, value in (("constants", constants), ("shared", shared), ("copies", copies),
                             ("borrows", borrows), ("own", own)):
            if value:
                unit[field] = value
            else:
                unit.pop(field, None)
        if target == "main" and is_overlay(src):
            unit["matched"] = kept  # (the overlays' sources are no part of main, but for their data there)
        changed += build.write_unit(target, unit)
    # units whose source is gone
    for unit in build.units(target):
        if not (ROOT / unit["src"]).exists():
            build.unit_path(target, unit["src"]).unlink()
            changed += 1
    print(f"{changed} unit file(s) written")


if __name__ == "__main__":
    main()
