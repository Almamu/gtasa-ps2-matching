#!/usr/bin/env python3
"""Assembles splat's output, links it with splat's linker script and checks the result against the disc's executable.

    python tools/build.py            # build + compare SLES_525.41 and the .PM overlays
    python tools/build.py main mc    # only some targets
    python tools/build.py --split    # run splat first
    python tools/build.py --analyze  # rerun the analysis split and regenerate the per-symbol config first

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


def build(name: str, t: dict, split: bool, analyze: bool) -> bool:
    if analyze:
        print(f"[{name}] splat (analysis)")
        run(["splat", "split", str(t["analysis"])])
        run([sys.executable, str(ROOT / "tools/gen-split.py"), str(t["analysis"]), str(t["yaml"])])
    if split or analyze:
        print(f"[{name}] splat")
        run(["splat", "split", str(t["yaml"])])

    sources = sorted(t["asm"].rglob("*.s"))
    print(f"[{name}] assembling {len(sources)} files")
    # splat's linker script names objects as build/<path of .s>.o
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        jobs = [pool.submit(assemble, s, ROOT / "build" / (str(s.relative_to(ROOT)) + ".o")) for s in sources]
        for j in jobs:
            j.result()

    ld = t["build"] / t["ld"]
    script = ld.read_text()
    # overlays take _gp from the main executable
    script = re.sub(r"^(\s*)_gp = 0x[0-9A-Fa-f]+;", rf"\1_gp = {t['gp']};" if t["gp"] else "", script, flags=re.M)
    if "vram" in t:
        fixed, expr = t["vram"]
        script, n = re.subn(rf"^(\s*\.\w+) 0x{fixed:X} :", rf"\1 {expr} :", script, flags=re.M)
        assert n == 1, f"{ld}: no section at 0x{fixed:X}"
    patched = t["build"] / (t["ld"] + ".patched")
    patched.write_text(script)

    elf = t["build"] / (t["out"] + ".elf")
    out = t["build"] / t["out"]
    print(f"[{name}] linking")
    auto = t["build"] / "auto_symbols.ld"
    auto_symbols(t["build"], auto)
    run([PREFIX + "ld", "-EL", "-m", "elf32ltsmip", "-T", str(patched), *t["ld_extra"], "-T", str(auto),
         "-Map", str(t["build"] / (t["out"] + ".map")), "--no-check-sections", "-o", str(elf)])
    run([PREFIX + "objcopy", "-O", "binary", str(elf), str(out)])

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
    ap.add_argument("targets", nargs="*", default=list(TARGETS))
    args = ap.parse_args()
    ok = all([build(n, TARGETS[n], args.split, args.analyze) for n in args.targets])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
