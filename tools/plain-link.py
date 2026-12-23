#!/usr/bin/env python3
"""How far a plain link is from the original: every source compiled as it is and linked as a whole object by
Metrowerks' linker in one run, main and the eight overlays, the way the game was built.

tools/build.py matches the executables by placing every function and variable at its original address with GNU ld,
which needs a per-symbol linker script, numbered constants named by their relocations and object surgery. The
original was one mwldps2 link of whole objects (the stock CodeWarrior PS2 linker command file: one main segment,
one overlay group of MWo3 overlays at 0x88D980). Once a plain link reproduces the executables, the build can be a
Makefile and a committed LCF; this measures what's left: per section and per target, where it lands, how many
symbols are at their original address and how many have the original's bytes, and the literal pool (mwld's
LITERAL, which it builds itself: its entries, duplicates and sharing come out of the link, not the sources).

    python tools/plain-link.py           # compile, link, report (build/plain-link/report.txt)
    python tools/plain-link.py --no-compile

- Metrowerks units compile as they are; EE GCC units as whole files (no -ffunction-sections/-fdata-sections, no
  small-data surgery); VU sources with ee-dvp-as's own sections (.vutext/.vudata/.vubss).
- Library objects come from their archives untouched (config/libraries/<target>/). crt0 is the SDK's crt0.s, built as
  the stationery does (crt0_object). What neither provides (library data not yet matched: libc's environ, impure
  data, ctype table, the soft-float constants, and a few small-data words) is the original's bytes, with its names,
  where it was.
- The link writes SLES_525.41.elf (with the link's symbols, which the report reads) and, without them (-keep off),
  SLES_525.41 and the eight .PM files: the shipped files, compared with iso/ at the report's end.
- The link order is the original's: the files by where their code (else their first data) was.
- Dead stripping is on, as in the original (the original has no unreferenced Metrowerks function; the folded
  names, config/symbol_aliases*.auto.txt, are the identical copies it stripped). The original's bytes carry no
  relocations, so what they refer to is made a root (FORCE_ACTIVE, or a .word in a section of its own for names
  the LCF parser can't take), with main and each overlay's entry. An EE GCC object is stripped by section, not by
  function (the manual says mwld never strips a non-CodeWarrior object; this mwldps2 drops its sections nothing
  refers to, and keeps the rest whole): ee-gcc writes one .text per file, so an unreferenced function the original
  has (GetRasterTex1) is kept as part of its file's .text, and a function the link drops from a GCC unit is in a
  section the original's file didn't have (a file of its own), which is the source's to fix, not a root's. A
  handwritten function's top-level asm names a `.text.<name>` for tools/build.py's per-symbol link; here the unit
  is compiled to assembly and that directive made `.text`, so the asm stays in its file's .text where it stands.
- A source both main and an overlay build from (a unit in each) is linked once, where most of its code is: the
  original had a file for each.
"""
import argparse
import bisect
import collections
import difflib
import importlib.util
import json
import os
import re
import shlex
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
_spec = importlib.util.spec_from_file_location("progress", Path(__file__).resolve().parent / "progress.py")
P = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(P)
B = P.build
import mwobj  # noqa: E402

ROOT = B.ROOT
OUT = ROOT / "build/plain-link"
MWLD = "tools/compilers/mwcps2-3.0b52-030722/mwldps2.exe"
OVERLAYS = ["mpeg", "credits", "init", "clothes", "jpeg", "fileload", "mc", "cutscene"]  # MWo3 ids 1..8
SLOT = B.OVERLAY_SLOT[0]
IMAGE = 0x56B280  # the main PT_LOAD's file size, at file offset 0x180 for vram 0x100000
FILEOFF = 0x180 - 0x100000
# the original's sections (docs/layout.md), in the stock LCF's order: the VU chains (.vutext) right after the code,
# .data ending with writable tables (cheat.cpp's, TexturedTrianglesAlternatePipelinePS2.cpp's VU1 programs that its
# code fills in), then .vudata (basky.dsm's 128-aligned skyStartVif1Chain), then .rodata from AnimManagerData.cpp's
# jump table at 0x64B700. The literal pool ends at 0x663DB8, and .sdata starts at the ALIGN(0x80) after it (zeros
# between)
REGIONS = [(0x100000, ".text"), (0x5A2280, ".vutext"), (0x5EECE0, ".data"), (0x64B600, ".vudata"), (0x64B700, ".rodata"),
           (0x657F00, ".init"), (0x65B500, ".ctor"), (0x65B6E8, ".vtables"), (0x663180, ".exception"),
           (0x663200, "LITERAL"), (0x663E00, ".sdata"), (0x66B280, ".sbss"), (0x66CD80, ".bss"), (SLOT, None)]
POOL = (0x663200, 0x663DB8)
GP = 0x66B1F0
# what the LCF defines
LCF_NAMES = {"_gp", "_end", "end", "__static_init", "__static_init_end", "__exception_table_start__",
             "__exception_table_end__", "_stack_size", "_stack", "_heap_size", "_fbss", "__bss_start", "__bss_end",
             "__data_start", "__data_end", "_overlay_group_addresses", "_overlay_load"}
SECTIONS = (".text", ".data", ".rodata", ".sdata", ".sbss", ".bss", ".init", ".ctor", ".vtables", ".lit4", ".lit8",
            ".vudata", ".vutext", ".rdata")


def region(a: int) -> str | None:
    return REGIONS[bisect.bisect_right([r[0] for r in REGIONS], a) - 1][1]


def run(cmd: list, **kw) -> None:
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace", **kw)
    if r.returncode:
        raise RuntimeError(f"{shlex.join(map(str, cmd))}\n{r.stdout}\n{r.stderr}")


def base_section(sec: str) -> str:
    return next((s for s in SECTIONS if sec == s or sec.startswith(s + ".")), sec)


def assemble(src: Path) -> Path:
    obj = src.with_suffix(".o")
    run([B.PREFIX + "as", *B.AS_FLAGS, "-o", str(obj), str(src)])
    B.mark_eabi64(obj)
    return obj


# ---------------------------------------------------------------- objects

def all_units() -> tuple[list[tuple[str, dict]], list[tuple[str, dict, str]]]:
    """[(target, unit)], each source once, and the sources more than one target builds from (where each went)"""
    by_src = collections.defaultdict(dict)
    for t in B.TARGETS:
        for u in B.units(t):
            by_src[u["src"]][t] = u
    out, shared = [], []
    for src, ts in by_src.items():
        if len(ts) > 1:
            addrs = {t: B.symbol_addresses(B.TARGETS[t]) for t in ts}
            code = {t: sum(1 for s in ts[t].get("matched") or [] if s in addrs[t] and
                           (t != "main" or addrs[t][s] < 0x5A2280)) for t in ts}
            t = max(ts, key=lambda k: (code[k], k != "main"))
            shared.append((src, code, t))
        else:
            t, = ts
        out.append((t, ts[t]))
    return out, shared


def obj_path(u: dict) -> Path:
    return OUT / "obj" / (u["src"] + ".o")


TOP_LEVEL_SECTION = re.compile(r'\.section \.text\.[\w.$]+, \\?"ax\\?", @progbits')


def compile_one(u: dict) -> tuple[str, str | None]:
    # always compiled (about 10 s for everything): a test of the source's time misses the headers it includes
    src, obj = u["src"], obj_path(u)
    obj.parent.mkdir(parents=True, exist_ok=True)
    rel = str(obj.relative_to(ROOT))
    compiler = u.get("compiler")
    flags = shlex.split(u.get("flags") or B.default_unit_flags(u))
    try:
        if compiler == B.VU_ASSEMBLER:
            run([*B.dvp_as_command(), "-I", str((ROOT / src).parent), "-o", rel, src], cwd=ROOT)
        elif compiler in B.EE_GCC_COMPILERS:
            gflags = [f for f in B.EE_GCC_FLAGS if f not in ("-ffunction-sections", "-fdata-sections")]
            if TOP_LEVEL_SECTION.search((ROOT / src).read_text(errors="replace")):
                # a handwritten function's top-level asm names its section, `.text.<name>`, as -ffunction-sections
                # would, for tools/build.py's per-symbol link; a whole object has it in .text where the asm stands
                # (between the functions ee-gcc writes before and after it), as the original's source had it
                asm = obj.with_suffix(".s")
                run([*B.ee_gcc_command(compiler), "-S", *flags, *gflags, src, "-o", str(asm.relative_to(ROOT))],
                    cwd=ROOT)
                asm.write_text(TOP_LEVEL_SECTION.sub(".text", asm.read_text(errors="replace")))
                run([*B.ee_gcc_command(compiler), "-c", *flags, *gflags, str(asm.relative_to(ROOT)), "-o", rel],
                    cwd=ROOT)
            else:
                run([*B.ee_gcc_command(compiler), "-c", *flags, *gflags, src, "-o", rel], cwd=ROOT)
        else:
            cmd, env = B.mwcc_command(src, flags)
            run([*cmd, "-o", rel, src], env=env, cwd=ROOT)
    except RuntimeError as e:
        return src, str(e)[-2000:]
    plain_text_sections(obj)
    return src, None


def plain_text_sections(obj: Path) -> None:
    """Some sources' top-level asm puts a function in a `.text.<name>` section, which GROUP(ROOT) (.text) doesn't
    take: call it .text (its name cut short in the string table)"""
    o = mwobj.Object(obj)
    sh = o.sections[o.shstrndx]
    changed = False
    for i in range(o.shnum):
        n = o.section_name(i)
        if n.startswith((".text.", ".rel.text.")):
            o.data[sh[4] + o.sections[i][0] + (9 if n.startswith(".rel") else 5)] = 0
            changed = True
    if changed:
        obj.write_bytes(o.data)


def read_syms(path: Path) -> tuple[list[tuple], set[str]]:
    """the object's named symbols, (name, binding, type, section name, value, size), and its undefined names"""
    o = mwobj.Object(path)
    out, undef = [], set()
    for _, name, info, shndx, off in o.symbols():
        _, value, size, _, _, _ = mwobj.SYM.unpack_from(o.data, off)
        if not name or info & 15 == mwobj.STT_SECTION:
            continue
        if shndx == 0:
            undef.add(name)
        elif shndx < o.shnum or shndx == 0xFFF2:  # SHN_COMMON: defined by the link
            out.append((name, info >> 4, info & 15, o.section_name(shndx) if shndx < o.shnum else "COMMON",
                        value, size))
    return out, undef


def libraries() -> list[tuple[str, Path, dict[str, tuple[int, int]]]]:
    """the library objects (config/libraries/<target>/), extracted as they are:
    (target, object, section -> (address, size))"""
    out, members = [], {}
    for t in B.TARGETS:
        for archive, member, _, sections in B.library_objects(t):
            if archive not in members:
                members[archive] = dict(B.archive_members(ROOT / archive))
            obj = OUT / "libraries" / ("" if t == "main" else t) / Path(archive).stem / member
            obj.parent.mkdir(parents=True, exist_ok=True)
            obj.write_bytes(members[archive][member])
            o = mwobj.Object(obj)
            sizes = {o.section_name(i): o.sections[i][5] for i in range(1, o.shnum)}
            out.append((t, obj, {s: (a, sizes.get(s, 0)) for s, a in sections.items()}))
    return out


CRT0 = "deps/sdk-3.0.3/rtlibs/ee/lib/crt0.s"
ASM = "tools/compilers/mwcps2-3.0b52-030722/asm_r5900_elf.exe"
REGINFO = OUT / "obj/crt0_reginfo.o"


def crt0_object() -> tuple[Path, dict[str, int]]:
    """the SDK's crt0.s, as CodeWarrior's stationery builds it (the LCF's `crt0.s (.text)`): preprocessed without
    __GNUC__ (the game's crt0 has no _init/_fini calls) and assembled by Metrowerks' assembler (`move` as `or`, as
    the game has it); its .text at 0x100000 and _args (.bss) where the original's are"""
    pre, obj = OUT / "obj/crt0.s", OUT / "obj/crt0.o"
    pre.parent.mkdir(parents=True, exist_ok=True)
    run([*B.ee_gcc_command(B.EE_GCC), "-E", "-P", "-x", "assembler-with-cpp", "-U__GNUC__", CRT0, "-o",
         str(pre.relative_to(ROOT))], cwd=ROOT)
    run(["wibo", str(ROOT / ASM), "-o", obj.name, pre.name], cwd=pre.parent)
    # Metrowerks' assembler writes no .reginfo, which the stationery's LCF takes from crt0 (`crt0.s (.reginfo)`) and
    # the linker ORs into the executable's: the original's has every FPR (crt0 is the only code that clears
    # $f26-$f31) and crt0's GPRs. ee-gcc's assembler gives crt0's (-mips2: R5900 code that `move` doesn't widen),
    # as an object of that section alone (the code stays the Metrowerks one)
    gnu = OUT / "obj/crt0_gnu.o"
    run([*B.ee_gcc_command(B.EE_GCC), "-c", "-Wa,-mips2", "-x", "assembler", str(pre.relative_to(ROOT)), "-o",
         str(gnu.relative_to(ROOT))], cwd=ROOT)
    run([B.PREFIX + "objcopy", *[a for s in (".text", ".rel.text", ".data", ".bss", ".mdebug") for a in ("-R", s)],
         str(gnu), str(REGINFO)])
    return obj, {".bss": B.symbol_addresses(B.TARGETS["main"])["_args"]}


# ---------------------------------------------------------------- the original's bytes, for what nothing builds

def blob_runs(addrs: dict[str, int], covered: list[tuple[int, int]], provided: set[str]) -> list[list]:
    """runs of the main executable no unit or library object provides: [region, start, end, [(addr, name)]].
    Unnamed scraps outside the libraries are padding and literals the objects bring themselves; an address one of
    the objects defines under another of its names (an alias: _fbss is m_memUsed) is theirs too."""
    t = B.TARGETS["main"]
    matched = P.matched_addresses("main", addrs)
    objects = B.asm_objects(t)
    names = collections.defaultdict(list)
    for n, a in addrs.items():
        names[a].append(n)
    lib_data = P.library_data().get("main", set())
    image = (ROOT / "iso/SLES_525.41").read_bytes()
    covered.sort()
    starts = [c[0] for c in covered]
    runs, prev = [], False
    for vram, size, kind in P.symbol_sizes(t):
        hit = vram in matched or any(n in provided for n in names.get(vram, []))
        # a placed variable covers the asm files after it that it absorbed (tools/progress.py)
        if not hit and prev and kind in P.DATA | P.BSS and vram in objects and not (ROOT / objects[vram][0]).exists():
            hit = True
            matched.add(vram)
        prev = hit
        i = bisect.bisect_right(starts, vram) - 1
        if hit or POOL[0] <= vram < POOL[1] or (i >= 0 and vram < covered[i][1]):
            continue
        reg = region(vram)
        if reg in (".ctor", ".exception", None):  # the linker writes these tables
            continue
        lib = P.is_library("main", vram) or vram in lib_data
        named = [n for n in names.get(vram, []) if not re.match(r"(D|jtbl|func)_[0-9A-F]{8}$", n)]
        # (zeros up to 0x7C are a section's ALIGN(0x80): .sdata's start after the literal pool)
        if not lib and not named and (size <= 0x40 or size < 0x80 and region(vram) not in (".sbss", ".bss")
                                      and not any(image[vram + FILEOFF:vram + FILEOFF + size])):
            continue
        # unnamed zeros under 8 bytes between library objects are the next object's alignment (mprec.o's .rodata
        # after locale.o's, 0x00654DF4): the link pads there itself
        if lib and not named and size < 8 and region(vram) not in (".sbss", ".bss") \
                and not any(image[vram + FILEOFF:vram + FILEOFF + size]):
            continue
        if runs and runs[-1][0] == reg and runs[-1][2] == vram:
            runs[-1][2] += size
        else:
            # the LCF aligns every section of these groups to 8 (ALIGNALL(0x8)): a run that starts off it starts
            # with the object's bytes before it (environ.o's initial environment at 0x0062AC88, ahead of environ),
            # unless another object has them
            lo = vram
            if reg in (".data", ".rodata", ".vudata") and lo % 8 and not (i >= 0 and covered[i][1] > lo - lo % 8) \
                    and not (runs and runs[-1][2] > lo - lo % 8):
                lo -= lo % 8
            runs.append([reg, lo, vram + size, []])
        runs[-1][3] += [(vram, n) for n in names.get(vram, [])]
    return runs


SECTION_DIRECTIVE = {".text": '.section .text,"ax",@progbits', ".data": '.section .data,"aw",@progbits',
                     ".vudata": '.section .vudata,"aw",@progbits', ".vutext": '.section .vutext,"ax",@progbits', ".rodata": '.section .rodata,"a",@progbits',
                     ".vtables": '.section .vtables,"aw",@progbits', ".init": '.section .init,"ax",@progbits',
                     ".sdata": '.section .sdata,"aw",@progbits', ".sbss": '.section .sbss,"aw",@nobits',
                     ".bss": '.section .bss,"aw",@nobits'}


def write_blob(blob: list, defined: set[str], raw: dict[str, str]) -> tuple[Path, str]:
    """an object of the original's bytes for a blob_runs run, with its names; returns it and its first name"""
    reg, lo, hi, syms = blob
    nobits = reg in (".sbss", ".bss")
    image = ROOT / "iso/SLES_525.41"

    def fill(a, b):
        return f".space {b - a}" if nobits else f'.incbin "{image}", {a + FILEOFF}, {b - a}'
    align = 16 if lo % 16 == 0 else 8 if lo % 8 == 0 else 4
    lines = [SECTION_DIRECTIVE[reg], f".balign {align}"]
    pos, first, written = lo, None, []
    for a, n in sorted(set(syms)):
        n = raw.get(n, n)
        if n in defined:
            continue
        if a > pos:
            lines.append(fill(pos, a))
            pos = a
        lines += [f'.globl "{n}"', f'.type "{n}", {"@function" if reg == ".text" else "@object"}', f'"{n}":']
        defined.add(n)
        written.append((a, n))
        first = first or n
    if hi > pos:
        lines.append(fill(pos, hi))
    if nobits:  # sized, so the report measures the section to its end
        ends = sorted({a for a, _ in written} | {hi})
        lines += [f'.size "{n}", {ends[ends.index(a) + 1] - a}' for a, n in written]
    if first is None:
        first = f"blob_{lo:08X}"
        lines.insert(2, f".globl {first}\n{first}:")
    src = OUT / "blobs" / f"blob_{lo:08X}.s"
    src.parent.mkdir(parents=True, exist_ok=True)
    src.write_text("\n".join(lines) + "\n")
    obj = assemble(src)
    # gas gives a MIPS section at least 16-byte alignment: the blob's is its start's, as its object's was
    run([B.PREFIX + "objcopy", "--set-section-alignment", f"{reg}={align}", str(obj)])
    return obj, first


def blob_references(blobs: list[list], addrs: dict[str, dict[str, int]], defined: set[str],
                    raw: dict[str, str]) -> set[str]:
    """The dead-strip roots: main, each overlay's entry (the code at the slot + 0x80, which main jumps to), and what
    the original's bytes kept in the link (blob_runs) refer to: their calls and their words that are an address of
    something named. Those bytes carry no relocations for mwld to follow."""
    image = (ROOT / "iso/SLES_525.41").read_bytes()
    by_addr = collections.defaultdict(list)
    for t, a in addrs.items():
        for n, v in a.items():
            if t == "main" or SLOT <= v < B.OVERLAY_SLOT[1]:
                by_addr[v].append(raw.get(n, n))
    targets = {SLOT + 0x80}
    for reg, lo, hi, _ in blobs:
        if reg in (".sbss", ".bss"):
            continue
        for a in range(lo & ~3, hi - 3, 4):
            w, = struct.unpack_from("<I", image, a + FILEOFF)
            targets.add(w)
            if reg == ".text" and w >> 26 == 3:  # jal
                targets.add((a & 0xF0000000) | (w & 0x3FFFFFF) << 2)
    out = {"main"}
    for a in targets:
        out.update(n for n in by_addr.get(a, ()) if n in defined)
    return out


# ---------------------------------------------------------------- link order and LCF

def first_addresses(syms: list[tuple], addrs: dict[str, int]) -> dict[str, int]:
    """section -> where the object's symbols there were; for code, the median of its own functions (an inline
    copy sits with whichever file the link kept it from)"""
    found = collections.defaultdict(list)
    for name, bind, typ, sec, value, size in syms:
        a = addrs.get(mwobj.linker_name(name))
        if a is not None and not (bind == 13 and base_section(sec) == ".text"):
            found[base_section(sec)].append(a)
    return {s: sorted(v)[len(v) // 2] if s == ".text" else min(v) for s, v in found.items()}


def place_by_copies(units: list, items: dict, syms: dict, addrs: dict) -> None:
    """A file with no function the original has, whose unit places inline copies (DummyPed.cpp: the original strips
    the rest, the copies the link kept from it stay), goes where those copies were, unless that's between two of
    another file's functions (a copy its unit lists that is another file's: the link keeps the first)."""
    owner = {}
    for t, u in units:
        if t == "main":
            owner.update({addrs["main"][mwobj.linker_name(n)]: u["src"] for n, bind, typ, sec, value, size in syms[u["src"]]
                          if bind != 13 and base_section(sec) == ".text" and mwobj.linker_name(n) in addrs["main"]})
    starts = sorted(owner)
    for t, u in units:
        if t != "main" or ".text" in items[u["src"]]:
            continue
        kept = set(u.get("matched") or [])
        a = sorted(addrs["main"][mwobj.linker_name(n)] for n, bind, typ, sec, value, size in syms[u["src"]]
                   if bind == 13 and base_section(sec) == ".text" and mwobj.linker_name(n) in kept)
        if not a:
            continue
        i = bisect.bisect_left(starts, a[len(a) // 2])
        if 0 < i < len(starts) and owner[starts[i - 1]] == owner[starts[i]]:
            continue
        items[u["src"]][".text"] = a[len(a) // 2]


def link_order(items: dict[str, dict[str, int]], anon: dict[str, int] | None = None) -> list[str]:
    """the files by where their code was; files without code after the last one whose data is before theirs in any of
    their sections (a file's first section alone can miss a neighbour with nothing named there), else (no other file
    has a named symbol there: an overlay's data is mostly anonymous) by where the files' first anonymous data (their
    units' constants, `anon`) was"""
    anon = anon or {}
    order = sorted((f for f in items if ".text" in items[f]), key=lambda f: items[f][".text"])
    for f in sorted((f for f in items if ".text" not in items[f]), key=lambda f: min(items[f].values(), default=0)):
        if not items[f]:
            order.append(f)
            continue
        j = 0
        for i, o in enumerate(order):
            if any(items[o].get(sec, 1 << 40) < a for sec, a in items[f].items()):
                j = i + 1
        if j == 0 and f in anon:
            a = min(min(items[f].values()), anon[f])
            for i, o in enumerate(order):
                if anon.get(o, 1 << 40) < a:
                    j = i + 1
        order.insert(j, f)
    return order


def anonymous_data(u: dict, t: str) -> int | None:
    """where the unit's first anonymous data (its constants: literals, statics) was, outside the code"""
    if t == "main":
        found = [a for a in (u.get("constants") or {}).values() if region(a) not in (".text", None)]
    else:
        text = struct.unpack_from("<4s7I", (ROOT / "iso" / B.TARGETS[t]["out"]).read_bytes())[3]
        found = [a for a in (u.get("constants") or {}).values() if a >= SLOT + 0x40 + text]
    return min(found, default=None)


def lcf(force_active: set[str]) -> str:
    """the stock CodeWarrior PS2 LCF (Stationery/PlayStation2_App's, with the overlay group the prelinker writes)"""
    def group(g: str, kinds: str) -> str:
        return "".join(f"\t\t.\t= ALIGN(0x80);\n\t\tALIGNALL(0x8);\n\t\tGROUP({g})\t({k})\n" for k in kinds.split())
    mem = "".join(f"\t{o}.pm\t(RWXO)\t: ORIGIN = AFTER(main),\tLENGTH = 0x0\t>\t{o.upper()}.PM\n" for o in OVERLAYS)
    fa = ",\n".join(f"\t{n}" for n in sorted(force_active))
    out = f"""MEMORY
{{
\tmain\t(RWX)\t: ORIGIN = 0x100000,\tLENGTH = 0x0
{mem}\theap\t(RW)\t: ORIGIN = AFTER(main, {", ".join(o + ".pm" for o in OVERLAYS)}),\tLENGTH = 0x0
}}

FORCE_ACTIVE
{{
{fa}
}}

KEEP_SECTION
{{
\t.vutext,
\t.vudata,
\t.vubss,
\t.mwkeep
}}

SECTIONS
{{
\t_heap_size\t= -1;
\t_stack\t= -1;
\t_stack_size\t= 0x00004000;
\t_align_segment\t= 0x80;

\t.main\t:
\t{{
\t\t.\t= ALIGN(0x80);\n\t\tcrt0.o\t(.text)\n\t\t.\t= ALIGN(0x10);\n\t\tALIGNALL(0x8);\n\t\tGROUP(ROOT)\t(.text)\n\t\tWRITEW\t0x0;
\t\tWRITEW\t0x0;
{group("ROOT", ".vutext")}\t\tcrt0.o\t(.reginfo)\n\t\t__data_start\t= .;
{group("ROOT", ".data .vudata .rodata .rdata")}\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\tGROUP(ROOT)\t(.init)
\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\t__static_init\t= .;
\t\tGROUP(ROOT)\t(.ctor)
\t\t__static_init_end\t= .;
\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\t*\t(.vtables)
\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\t*\t(.exception)
\t\t.\t= ALIGN(0x10);
\t\t__exception_table_start__\t= .;
\t\tALIGNALL(0x4);
\t\tEXCEPTION
\t\t__exception_table_end__\t= .;
\t\t*\t(.gcc_except_table)
\t\t.\t= ALIGN(0x10);
\t\t_overlay_group_addresses\t= .;
\t\tWRITEW ADDR(.main);
\t\tWRITEW 0x{SLOT:X};\t# the overlay group (-og)
\t\t__data_end\t= .;
\t\t__data_size\t= __data_end - __data_start;
\t\t_gp\t= ALIGN(128) + 0x7FF0;
\t\t.\t= ALIGN(0x80);
\t\tALIGNALL(0x8);
\t\tLITERAL
\t\t.\t= ALIGN(0x80);
\t\tALIGNALL(0x4);
\t\t*\t(.sdata)
\t\t.\t= ALIGN(0x80);
\t\t_fbss\t= .;
\t\tALIGNALL(0x4);
\t\t*\t(.sbss)
\t\tALIGNALL(0x4);
\t\t*\t(.scommon)
\t\tALIGNALL(0x4);
\t\t*\t(SCOMMON)
\t\t__bss_start\t= .;
{group("ROOT", ".bss")}\t\tALIGNALL(0x8);
\t\tGROUP(ROOT)\t(.common)
\t\tALIGNALL(0x8);
\t\tGROUP(ROOT)\t(COMMON)
{group("ROOT", ".vubss")}\t\tALIGNALL(0x8);
\t\t__bss_end\t= .;
\t\t__bss_size\t= __bss_end - __bss_start;
\t\t.\t= ALIGN(_align_segment);
\t\t_overlay_load\t= .;
\t}}\t>\tmain
"""
    for o in OVERLAYS:
        g = f"{o}.pm"
        name = "".join(f"\t\tWRITEB 0x{c:02X};\n" for c in g.encode().ljust(32, b"\0"))
        out += f"""
\t.{o}\t:
\t{{
\t\t_{o}_text_size\t= 0;
\t\t_{o}_data_size\t= 0;
\t\t_{o}_bss_size\t= 0;
\t\t_{o}_static_init\t= 0;
\t\t_{o}_static_init_end\t= 0;
\t\tWRITEB 0x4D;
\t\tWRITEB 0x57;
\t\tWRITEB 0x6F;
\t\tWRITEB 0x33;
\t\tWRITEW OVERLAYID(.{o});
\t\tWRITEW ADDR(.{o});
\t\tWRITEW _{o}_text_size;
\t\tWRITEW _{o}_data_size;
\t\tWRITEW _{o}_bss_size;
\t\tWRITEW _{o}_static_init;
\t\tWRITEW _{o}_static_init_end;
{name}\t\t_{o}_text_start\t= .;
{group(g, ".text")}\t\tWRITEW\t0x0;
\t\tWRITEW\t0x0;
{group(g, ".vutext")}\t\t_{o}_text_end\t= .;
\t\t_{o}_text_size\t= _{o}_text_end - _{o}_text_start;
\t\t_{o}_data_start\t= .;
{group(g, ".data .vudata .rodata .rdata")}\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\tGROUP({g})\t(.init)
\t\t.\t= ALIGN(0x10);
\t\tALIGNALL(0x4);
\t\t_{o}_static_init\t= .;
\t\tGROUP({g})\t(.ctor)
\t\t_{o}_static_init_end\t= .;
\t\t.\t= ALIGN(0x80);
\t\t_{o}_data_end\t= .;
\t\t_{o}_data_size\t= _{o}_data_end - _{o}_data_start;
\t\t_{o}_bss_start\t= .;
{group(g, ".bss")}\t\tALIGNALL(0x8);
\t\tGROUP({g})\t(.common)
\t\tALIGNALL(0x8);
\t\tGROUP({g})\t(COMMON)
{group(g, ".vubss")}\t\tALIGNALL(0x8);
\t\t_{o}_bss_end\t= .;
\t\t_{o}_bss_size\t= _{o}_bss_end - _{o}_bss_start;
\t\t.\t= ALIGN(_align_segment);
\t}}\t>\t{g}
"""
    return out + "\n\t.heap\t:\n\t{\n\t\tend\t= .;\n\t\t_end\t= .;\n\t\t*\t(.mwkeep)\n\t}\t>\theap\n}\n"


# ---------------------------------------------------------------- report

def segments(path: Path) -> list[tuple[int, bytes, int]]:
    d = path.read_bytes()
    phoff, = struct.unpack_from("<I", d, 0x1C)
    phnum, = struct.unpack_from("<H", d, 0x2C)
    out = []
    for i in range(phnum):
        typ, off, va, _, fsz, msz, _, _ = struct.unpack_from("<8I", d, phoff + i * 32)
        if typ == 1:
            out.append((va, d[off:off + fsz], msz))
    return out


def elf_symbols(path: Path) -> list[tuple[int, int, int, int, str]]:
    """(value, size, type, binding, name) of the output's symbol table"""
    d = path.read_bytes()
    shoff, = struct.unpack_from("<I", d, 0x20)
    shnum, = struct.unpack_from("<H", d, 0x30)
    shs = [struct.unpack_from("<10I", d, shoff + 40 * i) for i in range(shnum)]
    out = []
    for sh in shs:
        if sh[1] == 2:
            st = shs[sh[6]]
            for k in range(sh[5] // 16):
                nm, val, size, info, _, _ = struct.unpack_from("<IIIBBH", d, sh[4] + 16 * k)
                out.append((val, size, info & 15, info >> 4, d[st[4] + nm:d.index(b"\0", st[4] + nm)].decode()))
    return out


def same_code(a: bytes, b: bytes) -> bool:
    """the same instructions, but for what relocations fill in (a jump's target, an immediate)"""
    if len(a) != len(b):
        return False
    for k in range(0, len(a) - 3, 4):
        x, y = struct.unpack_from("<I", a, k)[0], struct.unpack_from("<I", b, k)[0]
        if x != y and not (x >> 26 == y >> 26 in (2, 3) or x & 0xFFFF0000 == y & 0xFFFF0000):
            return False
    return True


def map_layout(text: str) -> dict[str, tuple[int, int]]:
    """section -> (start, end) of main's sections in the link map"""
    first, last = {}, {}
    for line in text.splitlines():
        if line.startswith("# .") and line[3:].strip() != "main":
            break
        if m := re.match(r"^  ([0-9A-F]{8}) ([0-9A-F]{8}) (\.\w+)\s", line):
            a, n, k = int(m.group(1), 16), int(m.group(2), 16), m.group(3)
            first.setdefault(k, a)
            last[k] = max(last.get(k, 0), a + n)
        elif m := re.match(r"^  ([0-9A-F]{8}) ([0-9A-F]{8})\s+Literal", line):
            first["LITERAL"], last["LITERAL"] = int(m.group(1), 16), int(m.group(1), 16) + int(m.group(2), 16)
    return {k: (first[k], last[k]) for k in first}


LOADS = {0x08, 0x09, 0x1E, 0x1F, 0x20, 0x21, 0x23, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2B, 0x31, 0x35, 0x37, 0x39,
         0x3D, 0x3F}


def gp_refs(code: bytes, base: int, gp: int, lo: int, hi: int) -> list[tuple[int, int]]:
    """(address, target) of the $gp-relative accesses into [lo, hi)"""
    out = []
    for i in range(0, len(code) - 3, 4):
        w, = struct.unpack_from("<I", code, i)
        if (w >> 21) & 31 == 28 and w >> 26 in LOADS:
            t = gp + (w & 0xFFFF) - ((w & 0x8000) << 1)
            if lo <= t < hi:
                out.append((base + i, t))
    return out


def owner(funcs: list[tuple[int, str]]):
    funcs.sort()
    keys = [f[0] for f in funcs]
    return lambda a: funcs[bisect.bisect_right(keys, a) - 1][1] if keys and a >= keys[0] else "?"


def pool_entries(refs: list[tuple[int, int, str]], image: bytes, base: int, lo: int, hi: int) -> list:
    """[(value, files referring to it)] of each word of the pool"""
    users = collections.defaultdict(set)
    for _, t, f in refs:
        users[t & ~3].add(f)
    return [(image[a - base:a - base + 4], frozenset(users.get(a, ()))) for a in range(lo, hi, 4)]


def original_pool() -> list:
    image = (ROOT / "iso/SLES_525.41").read_bytes()[0x180:0x180 + IMAGE]
    refs = []
    for t in B.TARGETS:
        addrs = B.symbol_addresses(B.TARGETS[t])
        srcof = {addrs[s]: Path(u["src"]).name for u in B.units(t) for s in u.get("matched") or [] if s in addrs}
        look = owner([(a, srcof.get(a, "?")) for a in set(addrs.values())])
        if t == "main":
            code = [(0x100000, image[:0x5A2280 - 0x100000]), (0x657F00, image[0x657F00 - 0x100000:0x65B500 - 0x100000])]
        else:
            pm = (ROOT / "iso" / B.TARGETS[t]["out"]).read_bytes()
            code = [(SLOT + 0x40, pm[0x40:0x40 + struct.unpack_from("<I", pm, 12)[0]])]
        refs += [(a, tg, look(a)) for base, c in code for a, tg in gp_refs(c, base, GP, *POOL)]
    return pool_entries(refs, image, 0x100000, *POOL)


def our_pool(out: Path, image: bytes, text_map: str) -> tuple[list, tuple[int, int]]:
    gp = int(re.search(r"#>([0-9A-F]{8})\s+_gp\b", text_map).group(1), 16)
    ds = int(re.search(r"#>([0-9A-F]{8})\s+__data_start\b", text_map).group(1), 16)
    lo, hi = map_layout(text_map)["LITERAL"]
    funcs = collections.defaultdict(list)
    seg = "main"
    for line in text_map.splitlines():
        if line.startswith("# ."):
            seg = line[3:].strip()
        elif m := re.match(r"^  ([0-9A-F]{8}) [0-9A-F]{8} \.(?:text|init)\s+.+?\t\((.+)\.o\)$", line):
            funcs[seg].append((int(m.group(1), 16), m.group(2)))
    init = [a for a, _ in funcs["main"] if a >= ds]
    code = [(0x100000, image[:ds - 0x100000])]
    if init:
        end = int(re.search(r"#>([0-9A-F]{8})\s+__static_init\b", text_map).group(1), 16)
        code.append((min(init), image[min(init) - 0x100000:end - 0x100000]))
    look = owner(funcs["main"])
    refs = [(a, tg, look(a)) for base, c in code for a, tg in gp_refs(c, base, gp, lo, hi)]
    for t in OVERLAYS:
        pm = (out / B.TARGETS[t]["out"]).read_bytes()
        load, size = struct.unpack_from("<II", pm, 8)
        lk = owner(funcs[t])
        refs += [(a, tg, lk(a)) for a, tg in gp_refs(pm[0x40:0x40 + size], load + 0x40, gp, lo, hi)]
    return pool_entries(refs, image, 0x100000, lo, hi), (lo, hi)


def pool_report(orig: list, ours: list) -> list[str]:
    def f(v):
        return f"{struct.unpack('<f', v)[0]:.6g}"
    lines = []
    for label, p in (("original", orig), ("plain link", ours)):
        vals = collections.Counter(v for v, _ in p)
        share = collections.Counter(len(u) for _, u in p)
        lines.append(f"  {label:10}: {len(p)} words, {len(vals)} values; most copies "
                     + ", ".join(f"{f(v)} x{c}" for v, c in vals.most_common(6))
                     + f"; files per entry {dict(sorted(share.items()))}")
    vo, vn = collections.Counter(v for v, _ in orig), collections.Counter(v for v, _ in ours)
    lines.append("  values only the original has: " + (", ".join(f"{f(v)} x{c}" for v, c in (vo - vn).items()) or "-"))
    lines.append("  values only the link has:     " + (", ".join(f"{f(v)} x{c}" for v, c in (vn - vo).items()) or "-"))
    same = sum(b.size for b in difflib.SequenceMatcher(None, orig, ours, autojunk=False).get_matching_blocks())
    vsame = sum(b.size for b in difflib.SequenceMatcher(None, [v for v, _ in orig], [v for v, _ in ours],
                                                        autojunk=False).get_matching_blocks())
    lines.append(f"  in the original's order: {vsame} of {len(orig)} values, {same} with the same files referring")
    return lines


def report(out: Path, addrs: dict[str, int]) -> str:
    elf = out / "SLES_525.41.elf"
    va, image, msz = segments(elf)[0]
    text_map = (out / "SLES_525.41.elf.xMAP").read_text(errors="replace")
    layout = map_layout(text_map)
    ours = {}
    for v, size, typ, bind, n in elf_symbols(elf):
        if bind:
            ours.setdefault(mwobj.linker_name(n), (v, size, typ))
    orig = (ROOT / "iso/SLES_525.41").read_bytes()[0x180:0x180 + IMAGE]
    lines = [f"main: file 0x{len(image):X} (original 0x{IMAGE:X}), memory 0x{msz:X} (original 0x{SLOT - 0x100000:X})",
             f"{'section':10} {'original':>8} {'size':>7} {'link':>8} {'size':>7} {'delta':>7} {'symbols':>8} "
             f"{'in place':>8} {'same bytes':>10}"]
    for i, (start, name) in enumerate(REGIONS[:-1]):
        end = POOL[1] if name == "LITERAL" else REGIONS[i + 1][0]  # the pool, without .sdata's alignment
        n = at = same = 0
        for s, a in addrs.items():
            if start <= a < end and s in ours:
                v, size, typ = ours[s]
                n += 1
                at += v == a
                if name not in (".sbss", ".bss") and size and v + size <= 0x100000 + len(image):
                    o, m = orig[a - 0x100000:a - 0x100000 + size], image[v - 0x100000:v - 0x100000 + size]
                    same += same_code(o, m) if typ == mwobj.STT_FUNC or name == ".init" else o == m
        lo, hi = layout.get(name, (0, 0))
        where = f"{lo:8X} {hi - lo:7X} {hi - lo - (end - start):+7X}" if name in layout else f"{'-':>8} {'':>7} {'':>7}"
        lines.append(f"{name:10} {start:8X} {end - start:7X} {where} {n:8} {at:8} {same:10}")
    lines += ["", "overlays (MWo3 header: text, data, bss):"]
    for t in OVERLAYS:
        fn = B.TARGETS[t]["out"]
        a, b = (ROOT / "iso" / fn).read_bytes(), (out / fn).read_bytes()
        ha, hb = struct.unpack_from("<4s7I", a), struct.unpack_from("<4s7I", b)
        lines.append(f"  {fn:12} original {ha[3]:6X} {ha[4]:5X} {ha[5]:5X}   link {hb[3]:6X} {hb[4]:5X} {hb[5]:5X}"
                     f"   {'same sizes' if ha[3:6] == hb[3:6] else 'sizes differ'}")
    lines += ["", "literal pool (LITERAL):"]
    lines += pool_report(original_pool(), our_pool(out, image, text_map)[0])
    lines += ["", "the outputs against iso/ (whole files):"]
    for fn in ["SLES_525.41", *(B.TARGETS[t]["out"] for t in OVERLAYS)]:
        a, b = (ROOT / "iso" / fn).read_bytes(), (out / fn).read_bytes()
        diff = sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))
        lines.append(f"  {fn:12} " + ("identical" if a == b else f"{diff} bytes differ (sizes {len(a):#x}, {len(b):#x})"))
    return "\n".join(lines) + "\n"


LINKED = ROOT / "config/linked.yaml"
XMAP_LINE = re.compile(r"^  ([0-9A-F]{8}) ([0-9A-F]{8}) (\.\S+)\s+.*\t\((.+)\)$")


def xmap_code(text: str) -> dict[str, dict[int, dict[str, int]]]:
    """per group of the link map (main, an overlay): code address -> {object: size} of the functions there"""
    out, group = collections.defaultdict(lambda: collections.defaultdict(dict)), None
    for line in text.splitlines():
        if line.startswith("# ."):
            group = line[3:].strip()
        elif group and (m := XMAP_LINE.match(line)) and m[3] in (".text", ".vutext", ".init") and int(m[2], 16):
            out[group][int(m[1], 16)].setdefault(m[4], int(m[2], 16))
    return out


def unit_code(t: str, u: dict, addrs: dict[str, int], code: set[int]) -> set[int]:
    """the counted code addresses (tools/progress.py's) a unit places in its target"""
    placed = {addrs[s] for s in u.get("matched") or [] if s in addrs} | set(B.unit_constants(u).values())
    return {a for a in placed if a in code and not P.is_library(t, a)}


def linked_units(out: Path) -> dict[str, list[str]]:
    """the units the plain link reproduces, per target: every function a unit places is in the link at its original
    address (an overlay's: its offset in the overlay) with the original's bytes but for the fields relocations fill
    in (same_code), from a compiled unit: its own object, or for an inline copy another unit's identical one, which
    is the copy the linker keeps. Code only: decompilati.onl's code.linked (objdiff's complete_code)"""
    groups = xmap_code((out / "SLES_525.41.elf.xMAP").read_text(errors="replace"))
    image = segments(out / "SLES_525.41.elf")[0][1]
    orig_main = (ROOT / "iso/SLES_525.41").read_bytes()[0x180:0x180 + IMAGE]
    compiled = {Path(u["src"]).name + ".o" for t in B.TARGETS for u in B.units(t)}

    def size_at(entries: dict[str, int], obj: str) -> int | None:
        if obj in entries:
            return entries[obj]
        return next((n for o, n in entries.items() if o in compiled), None)

    result = {}
    for t in B.TARGETS:
        tt = B.TARGETS[t]
        addrs = B.symbol_addresses(tt)
        code = {v for v, _, kind in P.symbol_sizes(tt) if kind in P.CODE}
        if t == "main":
            ours, orig, delta, base, group = image, orig_main, 0, 0x100000, groups["main"]
        else:
            ours, orig = (out / tt["out"]).read_bytes(), (ROOT / "iso" / tt["out"]).read_bytes()
            load, orig_load = struct.unpack_from("<I", ours, 8)[0], struct.unpack_from("<I", orig, 8)[0]
            delta, base, group = load - orig_load, orig_load, groups[t]
        done = []
        for u in B.units(t):
            mine = unit_code(t, u, addrs, code)
            obj = Path(u["src"]).name + ".o"
            if mine and all((n := size_at(group.get(a + delta, {}), obj)) and
                            same_code(orig[a - base:a - base + n], ours[a - base:a - base + n])
                            for a in mine):
                done.append(u["src"])
        result[t] = sorted(done)
    return result


def write_linked(linked: dict[str, list[str]]) -> None:
    lines = ["# generated by tools/plain-link.py: the units the plain link reproduces (every function each places at",
             "# its original address with the original's code); tools/progress.py reports their code as linked"]
    for t, srcs in linked.items():
        lines.append(f"{t}:" + ("" if srcs else " []"))
        lines += [f"- {s}" for s in srcs]
    LINKED.write_text("\n".join(lines) + "\n")


# ---------------------------------------------------------------- link

def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--no-compile", action="store_true", help="link the objects already compiled")
    ap.add_argument("--roots", help="dead-strip roots, comma separated, instead of what the original's bytes in the link refer "
                         "to; `all`: every global the original has")
    args = ap.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)

    units, shared = all_units()
    (OUT / "shared_sources.txt").write_text("".join(f"{s} {c} -> {t}\n" for s, c, t in shared))
    if not args.no_compile:
        with ThreadPoolExecutor(os.cpu_count()) as ex:
            errors = [(s, e) for s, e in ex.map(compile_one, [u for _, u in units]) if e]
        for s, e in errors:
            print(f"{s}: compile failed\n{e}")
        if errors:
            sys.exit(1)

    addrs = {t: B.symbol_addresses(B.TARGETS[t]) for t in B.TARGETS}
    for t in B.TARGETS:
        al = B.TARGETS[t]["aliases"]
        for s, a in B.AUTO.findall(al.read_text()) if al.exists() else []:
            addrs[t].setdefault(s, int(a, 16))
    items, objects, syms = {}, {}, {}
    defined, undef, raw = set(), set(), {}

    def take(key, path, ss, un, where):
        items[key], objects[key], syms[key] = where, path, ss
        undef.update(un)
        for n, bind, *_ in ss:
            defined.update([n] if bind else [])
            raw.setdefault(mwobj.linker_name(n), n)
    group, anon = {}, {}
    for t, u in units:
        ss, un = read_syms(obj_path(u))
        where = first_addresses(ss, {**addrs["main"], **addrs[t]})
        # the unit's constants (its anonymous data and statics) say where its data was too
        for a in (u.get("constants") or {}).values():
            if (sec := region(a)) in (".data", ".rodata", ".sdata", ".sbss", ".bss"):
                where[sec] = min(where.get(sec, a), a)
        take(u["src"], obj_path(u), ss, un, where)
        group[u["src"]] = t
        if (a := anonymous_data(u, t)) is not None:
            anon[u["src"]] = a
    place_by_copies(units, items, syms, addrs)
    covered = []
    for t, obj, sections in libraries():
        ss, un = read_syms(obj)
        take(str(obj.relative_to(OUT)), obj, ss, un, {s: a for s, (a, _) in sections.items()})
        group[str(obj.relative_to(OUT))] = t
        if t == "main":
            covered += [(a, a + n) for a, n in sections.values()]
    obj, where = crt0_object()
    ss, un = read_syms(obj)
    take("crt0.s", obj, ss, un, where)
    group["crt0.s"] = "main"
    o = mwobj.Object(obj)
    sizes = {o.section_name(i): o.sections[i][5] for i in range(1, o.shnum)}
    covered += [(a, a + sizes[s]) for s, a in {**where, ".text": 0x100000}.items()]
    for n in undef:
        raw.setdefault(mwobj.linker_name(n), n)
    roots, tail = set(), []
    blobs = blob_runs(addrs["main"], covered, {mwobj.linker_name(n) for n in defined})
    for blob in blobs:
        obj, first = write_blob(blob, defined, raw)
        key = str(obj.relative_to(OUT))
        # small data after every overlay's (0x0066CD18's .sbss, past CUTSCENE's) came in with the last overlay: the
        # link puts the overlays' small data after main's
        last = max((a for k, v in items.items() if group.get(k) in OVERLAYS for s, a in v.items() if s == blob[0]),
                   default=None) if blob[0] in (".sdata", ".sbss") else None
        g = OVERLAYS[-1] if last is not None and last < blob[1] else "main"
        if g != "main":
            tail.append(key)
        items[key], objects[key], group[key] = {blob[0]: blob[1]}, obj, g
        roots.add(first)

    # what's still undefined: at its original address; small data the code reaches by $gp has to be in this
    # link's small data; names the original lacks (PC code in functions the link strips) at 0
    undef -= defined | LCF_NAMES
    absolute, small = [], []
    starts = sorted(set(addrs["main"].values()))
    for n in sorted(undef):
        ln = mwobj.linker_name(n)
        a = next((addrs[t][ln] for t in ["main", *OVERLAYS] if ln in addrs[t]), 0)
        if a and region(a) in ("LITERAL", ".sdata", ".sbss"):
            size = min(8, starts[bisect.bisect_right(starts, a)] - a)
            body = f".space {size}" if region(a) == ".sbss" else \
                f'.incbin "{ROOT / "iso/SLES_525.41"}", {a + FILEOFF}, {size}'
            small += [SECTION_DIRECTIVE[".sbss" if region(a) == ".sbss" else ".sdata"], ".balign 4",
                      f'.globl "{n}"', f'"{n}":', body]
        else:
            absolute.append(f'.globl "{n}"\n.set "{n}", 0x{a:08X}')
    (OUT / "blobs").mkdir(exist_ok=True)
    (OUT / "blobs/absolute.s").write_text("\n".join(absolute + small) + "\n")
    extra = [assemble(OUT / "blobs/absolute.s")]

    if args.roots and args.roots != "all":
        roots |= set(args.roots.split(","))
    elif not args.roots:
        roots |= blob_references(blobs, addrs, defined, raw)
    else:
        for key, ss in syms.items():
            t = group[key]
            known = addrs["main"] if t == "main" else {**addrs["main"], **addrs[t]}
            roots.update(n for n, bind, *_ in ss if bind and mwobj.linker_name(n) in known)
    roots.add("_start")
    # FORCE_ACTIVE can't take C++ names (<, >, commas): those are kept by a reference from a section of their own
    simple = {n for n in roots if re.fullmatch(r"[A-Za-z_.$][A-Za-z0-9_.$]*", n)}
    (OUT / "blobs/keep.s").write_text('.section .mwkeep,"aw",@progbits\n' +
                                      "".join(f'.word "{n}"\n' for n in sorted(roots - simple)))
    extra.append(assemble(OUT / "blobs/keep.s"))
    (OUT / "link.lcf").write_text(lcf(simple))

    main_items = {k: v for k, v in items.items() if group[k] == "main"}
    order = link_order(main_items, anon)
    (OUT / "order_main.txt").write_text("\n".join(order) + "\n")
    cmd = ["wibo", str(ROOT / MWLD), "-nostdlib", "-m", "_start", "-map", "-keep", "on", "-dead",
           "-o", "SLES_525.41.elf", "link.lcf", *[str(objects[k]) for k in order], *map(str, extra), str(REGINFO),
           "-og", f"overlays,0x{SLOT:X}"]
    for o in OVERLAYS:
        files = sorted(link_order({k: v for k, v in items.items() if group[k] == o}, anon), key=lambda k: k in tail)
        cmd += ["-ol", f"{o}.pm", *[str(objects[k]) for k in files]]
    # the link's command line, for tools/gen-make-inputs.py (the Makefile's object lists)
    (OUT / "link.json").write_text(json.dumps(cmd, indent=0) + "\n")
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace", cwd=OUT)
    (OUT / "link.log").write_text(r.stdout + r.stderr)
    if r.returncode:
        sys.exit(f"mwldps2 failed: {OUT / 'link.log'}\n{(r.stdout + r.stderr)[:3000]}")
    # the shipped executable: the same link without the link's local symbols (-keep off), which leaves the ELF the
    # original is, byte for byte: no symbols or relocations, unnamed segment sections, .comment and .reginfo
    # (SLES_525.41.elf, with them, is the one the report reads)
    keep = cmd.index("-keep")
    run([*cmd[:keep + 1], "off", *cmd[keep + 2:cmd.index("-o") + 1], "SLES_525.41", *cmd[cmd.index("-o") + 2:]],
        cwd=OUT)
    text = report(OUT, addrs["main"])
    (OUT / "report.txt").write_text(text)
    print(text, end="")
    write_linked(linked_units(OUT))


if __name__ == "__main__":
    main()
