#!/usr/bin/env python3
"""Assembles splat's output, links it with splat's linker script and checks the result against the disc's executable.

    python tools/build.py            # build + compare SLES_525.41 and the .PM overlays
    python tools/build.py main mc    # only some targets
    python tools/build.py --split    # run splat first
    python tools/build.py --analyze  # rerun the analysis split and regenerate the per-symbol config first
    python tools/build.py --nonmatching  # link every decompiled unit (config/units.yaml), matching or not

The linker script places every segment at its file offset (AT(...)), so `objcopy -O binary` of the linked ELF
reproduces the original file byte for byte when the disassembly is complete and correct.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PREFIX = "mips64el-unknown-linux-gnuabi64-"
# spimdisasm prints o32 register names ($t4-$t7 = r12-r15), which gas only accepts for o32/o64; the encoding
# is the same as the EABI the game was built with
AS_FLAGS = ["-EL", "-march=r5900", "-mabi=o64", "-G", "0", "-no-pad-sections", "-I", str(ROOT / "include")]
# the game's compiler (docs/compiler.md), from tools/fetch-compilers.py
MWCC = "tools/compilers/mwcps2-3.0b52-030722/mwccps2.exe"
MWCC_FLAGS = ["-nostdinc", "-Iinclude", "-Isrc"]
DEFAULT_CFLAGS = "-O4,p"
UNITS = ROOT / "config/units.yaml"

TARGETS = {
    "main": {
        "analysis": ROOT / "config/analysis/SLES_525.41.yaml",
        "yaml": ROOT / "config/SLES_525.41.yaml",
        "original": ROOT / "iso/SLES_525.41",
        "asm": ROOT / "asm/main",
        "build": ROOT / "build/main",
        "ld": "SLES_525.41.ld",
        "out": "SLES_525.41",
        # MW defines _gp as the start of .sdata + 0x7FF0; derive it so it follows .sdata when code moves
        "gp": "small_VRAM + 0x7FF0",
        "ld_extra": ["-T", str(ROOT / "config/SLES_525.41.syms.ld")],
    },
}
# MWo3 overlays: loaded at main's _overlay_load and linked against main's symbols (its functions, data and _gp)
for _pm in ("MPEG", "CREDITS", "INIT", "CLOTHES", "JPEG", "FILELOAD", "MC", "CUTSCENE"):
    _n = _pm.lower()
    TARGETS[_n] = {
        "analysis": ROOT / f"config/analysis/{_n}.yaml",
        "yaml": ROOT / f"config/{_n}.yaml",
        "original": ROOT / f"iso/{_pm}.PM",
        "asm": ROOT / f"asm/{_n}",
        "build": ROOT / f"build/{_n}",
        "ld": f"{_n}.ld",
        "out": f"{_pm}.PM",
        "gp": None,
        "ld_extra": ["--just-symbols", str(ROOT / "build/main/SLES_525.41.elf")],
        # the code follows the 0x40 byte header at the start of the overlay slot
        "vram": (0x0088D9C0, "_overlay_load + 0x40"),
    }


def run(cmd: list[str], **kw) -> None:
    res = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, **kw)
    if res.returncode != 0:
        sys.stderr.write(f"$ {' '.join(map(str, cmd))}\n{res.stdout}{res.stderr}")
        raise SystemExit(1)


SECTIONS = (".text", ".data", ".rodata", ".sdata", ".sbss", ".bss", ".ctor")
# first address comment splat writes in a symbol: /* ROM VRAM WORD */, /* ROM VRAM */ or /* VRAM */ for .bss
FIRST_ADDR = re.compile(r"^\s*/\* (?:[0-9A-F]+ )?([0-9A-F]{8})\b", re.M)
SECTION = re.compile(r"^\.section (\.\w+)", re.M)


def original_alignment(src: Path) -> tuple[str, int] | None:
    """the section a splat asm file defines, and the alignment its original address implies (lowest set bit,
    at most 16)"""
    text = src.read_text()
    m, sec = FIRST_ADDR.search(text), SECTION.search(text)
    if not m or not sec:
        return None
    addr = int(m.group(1), 16)
    return sec.group(1), min(16, addr & -addr) if addr else 16


def assemble(src: Path, obj: Path) -> None:
    obj.parent.mkdir(parents=True, exist_ok=True)
    # objects also depend on this script, which post-processes them
    if obj.exists() and obj.stat().st_mtime >= max(src.stat().st_mtime, Path(__file__).stat().st_mtime):
        return
    run([PREFIX + "as", *AS_FLAGS, "-o", str(obj), str(src)])
    # gas aligns .text/.data/.bss to 16 whatever they hold, which would move every function or variable that
    # was only 8 (or 4, or 1) aligned in the original once each is an object of its own. Give each the
    # alignment of its original address: it lands exactly there when matching, and keeps sane alignment when
    # things move. Compiled objects keep whatever their compiler gave them.
    # The other sections gas creates anyway are empty, and get 1 so they don't pad what follows them.
    found = original_alignment(src)
    if found is not None:
        section, align = found
        flags = [f for s in SECTIONS for f in ("--set-section-alignment", f"{s}={align if s == section else 1}")]
        run([PREFIX + "objcopy", *flags, str(obj)])
    mark_eabi64(obj)


EF_MIPS_ABI, E_MIPS_ABI_EABI64 = 0x0000F000, 0x00004000


def mark_eabi64(obj: Path) -> None:
    """gas only takes spimdisasm's register names with -mabi=o64, but the game (and Metrowerks' objects) are
    EABI64, and ld refuses to mix the two. The encoding is the same: relabel the object's ABI."""
    data = bytearray(obj.read_bytes())
    flags = int.from_bytes(data[0x24:0x28], "little")  # e_flags, ELF32
    data[0x24:0x28] = ((flags & ~EF_MIPS_ABI) | E_MIPS_ABI_EABI64).to_bytes(4, "little")
    obj.write_bytes(data)


OVERLAY_SLOT = (0x0088D980, 0x008A5200)
AUTO = re.compile(r"^(\S+) = (0x[0-9A-Fa-f]+);", re.M)


def auto_symbols(build: Path, out: Path) -> None:
    """splat's undefined_*_auto.txt as PROVIDEs: some of their symbols are defined by objects too (a plain
    assignment would silently override those and pin them to their original address). Addresses in the
    overlay slot are written relative to it, so they follow it."""
    lines = []
    for name in ("undefined_syms_auto.txt", "undefined_funcs_auto.txt"):
        for sym, val in AUTO.findall((build / name).read_text()):
            addr = int(val, 16)
            if OVERLAY_SLOT[0] <= addr < OVERLAY_SLOT[1]:
                val = f"_overlay_load + 0x{addr - OVERLAY_SLOT[0]:X}"
            lines.append(f"PROVIDE({sym} = {val});")
    out.write_text("\n".join(lines) + "\n")


def export_symbols(elf: Path, out: Path) -> None:
    """main's symbols, for the overlays' analysis: their references into main get main's names"""
    res = subprocess.run([PREFIX + "nm", "--defined-only", "-g", str(elf)], capture_output=True, text=True, check=True)
    lines = ["// Generated by tools/build.py from the main executable's link, for the overlays"]
    for line in res.stdout.splitlines():
        addr, kind, sym = line.split()
        if kind in "TDBRS" and int(addr, 16) < OVERLAY_SLOT[0]:
            lines.append(f"{sym} = 0x{addr.upper()}; // absolute:True")
    out.write_text("\n".join(lines) + "\n")


def units(target: str, nonmatching: bool) -> list[dict]:
    """the decompiled units of a target that this build links: the matching ones, or all of them"""
    import yaml
    listed = (yaml.safe_load(UNITS.read_text()) or {}).get(target) or []
    return [u for u in listed if nonmatching or u.get("matching")]


def compile_unit(unit: dict, obj: Path, nonmatching: bool) -> None:
    obj.parent.mkdir(parents=True, exist_ok=True)
    src = unit["src"]
    flags = (unit.get("flags") or DEFAULT_CFLAGS).split()
    lang = ["-lang", "c++"] if src.endswith(".cpp") else []
    defines = ["-DNONMATCHING"] if nonmatching else []
    run(["wibo", MWCC, "-c", *flags, *lang, *MWCC_FLAGS, *defines, "-o", str(obj.relative_to(ROOT)), src],
        env={**os.environ, "MWCIncludes": "."})


UNIT_SECTIONS = ("text", "data", "rodata", "sdata", "sbss", "bss")
ASM_OBJECT = re.compile(r"^\s*build/(asm/\S+\.s)\.o\((\.\w+)\);\n", re.M)
SHT_PROGBITS, SHT_NOBITS, SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR = 1, 8, 0x1, 0x2, 0x4


def align_unit_data(obj: Path) -> None:
    """Metrowerks puts each variable in a section of its own, aligned to its size; its linker lays them out at
    least 4 bytes apart (the game's .sbss: 1-byte variables 4 bytes apart). GNU ld would pack them, so raise
    the alignment of the object's data sections to 4."""
    data = bytearray(obj.read_bytes())
    shoff, shentsize, shnum = (int.from_bytes(data[o:o + n], "little") for o, n in ((0x20, 4), (0x2E, 2), (0x30, 2)))
    for i in range(shnum):
        sh = shoff + i * shentsize
        sh_type, sh_flags = (int.from_bytes(data[sh + o:sh + o + 4], "little") for o in (4, 8))
        if sh_type in (SHT_PROGBITS, SHT_NOBITS) and sh_flags & SHF_ALLOC and not sh_flags & SHF_EXECINSTR:
            align = int.from_bytes(data[sh + 0x20:sh + 0x24], "little")
            data[sh + 0x20:sh + 0x24] = max(align, 4).to_bytes(4, "little")
    obj.write_bytes(data)


def link_units(script: str, unit_objs: list[tuple[dict, Path]]) -> str:
    """replace each unit's ranges of asm objects (functions, variables) in the linker script with the unit's own
    sections"""
    if not unit_objs:
        return script
    info: dict[str, tuple[int | None, str | None]] = {}

    def asm_info(asm: str) -> tuple[int | None, str | None]:
        """an asm file's first address and the section it defines"""
        if asm not in info:
            text = (ROOT / asm).read_text()
            m, sec = FIRST_ADDR.search(text), SECTION.search(text)
            info[asm] = (int(m.group(1), 16) if m else None, sec.group(1) if sec else None)
        return info[asm]

    for unit, obj in unit_objs:
        if f"{obj.relative_to(ROOT)}(" in script:
            continue  # linked from the per-symbol config already (matching unit, see apply_units)
        replaced = []
        for key in UNIT_SECTIONS:
            if key not in unit:
                continue
            first, end = unit[key]
            # an asm object's own line: the section it defines (rodata-typed .data regions included)
            hits = [m for m in ASM_OBJECT.finditer(script)
                    if (i := asm_info(m.group(1)))[0] is not None and first <= i[0] < end and m.group(2) == i[1]]
            if not hits:
                raise SystemExit(f"{unit['src']}: no asm objects in {key} 0x{first:08X}..0x{end:08X}")
            # the range must be consecutive objects, so the unit lands where they were
            between = script[hits[0].start():hits[-1].end()]
            if len(ASM_OBJECT.findall(between)) != len(hits):
                raise SystemExit(f"{unit['src']}: {key} 0x{first:08X}..0x{end:08X} isn't one run of objects")
            indent = re.match(r"\s*", hits[0].group(0)).group(0)
            script = script[:hits[0].start()] + f"{indent}{obj.relative_to(ROOT)}(.{key});\n" + script[hits[-1].end():]
            replaced += [m.group(1) for m in hits]
        # and drop the replaced objects from every other section too: ld would still load them for those (empty)
        # sections, and with them the symbols the unit now defines
        for asm in replaced:
            script = re.sub(rf"^\s*build/{re.escape(asm)}\.o\(\.\w+\);\n", "", script, flags=re.M)
    return script


LIST_SUB = re.compile(r"^( {6})- \[(0x[0-9A-Fa-f]+), (\w+), (\S+)\]")
BSS_SUB = re.compile(r"^( {6})- \{ start: (0x[0-9A-Fa-f]+), type: (\.?s?bss), vram: (0x[0-9A-Fa-f]+), name: (\S+) \}")
SEG_KEY = re.compile(r"^    (start|vram): (0x[0-9A-Fa-f]+)")


def apply_units(yaml_path: Path, target: str) -> None:
    """Make the per-symbol config link every matching unit from its source: its functions become one c/cpp
    subsegment and its variables `.<section>` ones, which splat doesn't disassemble and links from the unit's
    object. Idempotent; run before splat so matched code has no asm."""
    lines = yaml_path.read_text().splitlines()
    for unit in units(target, nonmatching=False):
        src = Path(unit["src"])
        name = str(src.relative_to("src").with_suffix(""))
        kind = src.suffix[1:]  # c or cpp
        for key in UNIT_SECTIONS:
            if key not in unit:
                continue
            first, end = unit[key]
            seg_start = seg_vram = None
            hits = []
            for i, line in enumerate(lines):
                if m := SEG_KEY.match(line):
                    if m.group(1) == "start":
                        seg_start = int(m.group(2), 16)
                    else:
                        seg_vram = int(m.group(2), 16)
                    continue
                if m := LIST_SUB.match(line):
                    if m.group(4) == name:
                        continue  # already applied
                    vram = seg_vram + int(m.group(2), 16) - seg_start
                elif m := BSS_SUB.match(line):
                    if m.group(5) == name:
                        continue
                    vram = int(m.group(4), 16)
                else:
                    continue
                if first <= vram < end:
                    hits.append(i)
            if not hits:
                continue  # applied before
            if hits != list(range(hits[0], hits[-1] + 1)):
                raise SystemExit(f"{src}: {key} 0x{first:08X}..0x{end:08X} isn't one run of subsegments")
            m = LIST_SUB.match(lines[hits[0]]) or BSS_SUB.match(lines[hits[0]])
            indent = m.group(1)
            if key == "text":
                new = f"{indent}- [{m.group(2)}, {kind}, {name}]"
            elif key in ("sbss", "bss"):
                new = f"{indent}- {{ start: {m.group(2)}, type: .{key}, vram: 0x{first:08X}, name: {name} }}"
            else:
                new = f"{indent}- [{m.group(2)}, .{key}, {name}]"
            lines[hits[0]:hits[-1] + 1] = [new]
    yaml_path.write_text("\n".join(lines) + "\n")


def build(name: str, t: dict, split: bool, analyze: bool, nonmatching: bool = False) -> bool:
    if analyze:
        print(f"[{name}] splat (analysis)")
        run(["splat", "split", str(t["analysis"])])
        run([sys.executable, str(ROOT / "tools/gen-split.py"), str(t["analysis"]), str(t["yaml"])])
    if split or analyze:
        apply_units(t["yaml"], name)
        print(f"[{name}] splat")
        run(["splat", "split", str(t["yaml"])])

    sources = sorted(t["asm"].rglob("*.s"))
    print(f"[{name}] assembling {len(sources)} files")
    # splat's linker script names objects as build/<path of .s>.o
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        jobs = [pool.submit(assemble, s, ROOT / "build" / (str(s.relative_to(ROOT)) + ".o")) for s in sources]
        for j in jobs:
            j.result()

    # decompiled units replace the asm of their functions
    out_dir = t["build"] / "nonmatching" if nonmatching else t["build"]
    out_dir.mkdir(parents=True, exist_ok=True)
    unit_objs = []
    for unit in units(name, nonmatching):
        obj = (ROOT / "build" / ("nonmatching" if nonmatching else "") / (unit["src"] + ".o")).resolve()
        compile_unit(unit, obj, nonmatching)
        align_unit_data(obj)
        unit_objs.append((unit, obj))
    if unit_objs:
        print(f"[{name}] compiled {len(unit_objs)} unit(s)")

    ld = t["build"] / t["ld"]
    script = ld.read_text()
    # overlays take _gp from the main executable
    script = re.sub(r"^(\s*)_gp = 0x[0-9A-Fa-f]+;", rf"\1_gp = {t['gp']};" if t["gp"] else "", script, flags=re.M)
    if "vram" in t:
        fixed, expr = t["vram"]
        script, n = re.subn(rf"^(\s*\.\w+) 0x{fixed:X} :", rf"\1 {expr} :", script, flags=re.M)
        assert n == 1, f"{ld}: no section at 0x{fixed:X}"
    for unit, obj in unit_objs:
        # splat names a `.sbss`/`.data`/... subsegment's object <name>.c.o unless a c/cpp sibling in the same
        # top-level segment says otherwise, which a unit's variables (in another segment than its code) don't have
        # and the non-matching build's objects are elsewhere (build/nonmatching/)
        stem = f"build/{Path(unit['src']).with_suffix('')}"
        for linked in {f"{stem}.c.o(", f"build/{unit['src']}.o("}:
            script = script.replace(linked, f"{obj.relative_to(ROOT)}(")
    script = link_units(script, unit_objs)
    patched = out_dir / (t["ld"] + ".patched")
    patched.write_text(script)

    elf = out_dir / (t["out"] + ".elf")
    out = out_dir / t["out"]
    print(f"[{name}] linking")
    auto = t["build"] / "auto_symbols.ld"
    auto_symbols(t["build"], auto)
    ld_extra = t["ld_extra"]
    if nonmatching:
        # overlays link against the non-matching main executable
        ld_extra = [str(ROOT / "build/main/nonmatching/SLES_525.41.elf") if x.endswith("SLES_525.41.elf") else x
                    for x in ld_extra]
    run([PREFIX + "ld", "-EL", "-m", "elf32ltsmip", "-T", str(patched), *ld_extra, "-T", str(auto),
         "-Map", str(out_dir / (t["out"] + ".map")), "--no-check-sections", "-o", str(elf)])
    run([PREFIX + "objcopy", "-O", "binary", str(elf), str(out)])

    if nonmatching:
        print(f"[{name}] built {out.relative_to(ROOT)} (non-matching build: not compared)")
        return True

    if name == "main":
        export_symbols(elf, t["build"] / "main_symbols.txt")

    want = t["original"].read_bytes()
    got = out.read_bytes()
    if got == want:
        print(f"[{name}] OK  {out.relative_to(ROOT)} matches ({hashlib.sha1(got).hexdigest()})")
        return True
    first = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
    print(f"[{name}] MISMATCH  size {len(got):#x} vs {len(want):#x}, first difference at file offset {first:#x}")
    return False


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--split", action="store_true", help="run splat before building")
    ap.add_argument("--analyze", action="store_true",
                    help="rerun the analysis split and regenerate the per-symbol config (overwrites its edits)")
    ap.add_argument("--nonmatching", action="store_true",
                    help="compile every unit with -DNONMATCHING and link it, matching or not (build/<target>/nonmatching)")
    ap.add_argument("targets", nargs="*", default=list(TARGETS))
    args = ap.parse_args()
    ok = all([build(n, TARGETS[n], args.split, args.analyze, args.nonmatching) for n in args.targets])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
