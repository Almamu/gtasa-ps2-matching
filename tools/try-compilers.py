#!/usr/bin/env python3
"""Compiles C with every Metrowerks candidate and flag set, and scores each against the original function.

    python tools/try-compilers.py probe.c func_0012A3C0=0x0012A3C0 [name=0xADDR ...] [--flags "-O4,p" ...]

Each `name=addr` pairs a function defined in the C file with its address in SLES_525.41. Words are compared
with relocated fields masked (call targets, %hi/%lo/%gp_rel), so only code generation is compared. Compilers
come from tools/fetch-compilers.py.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from elfinfo import load_image  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MWCC = ROOT / "tools/mwcc"
OBJDUMP = "mips64el-unknown-linux-gnuabi64-objdump"
DEFAULT_FLAGS = ["-O4,p", "-O4", "-O3,p", "-O2,p", "-O2"]
INSN = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]{8})\s")
RELOC = re.compile(r"^\s*([0-9a-f]+): (R_MIPS_\w+)\s")
SYMBOL = re.compile(r"^[0-9a-f]+ <(\S+)>:$")
# bits of a word a relocation fills in
RELOC_MASK = {"R_MIPS_26": 0xFC000000, "R_MIPS_HI16": 0xFFFF0000, "R_MIPS_LO16": 0xFFFF0000,
              "R_MIPS_GPREL16": 0xFFFF0000}


def functions(obj: Path) -> dict[str, list[tuple[int, int]]]:
    """function -> [(word, keep mask)] from the object's .text"""
    out = subprocess.run([OBJDUMP, "-d", "-r", "-z", str(obj)], capture_output=True, text=True, check=True).stdout
    funcs: dict[str, list[list[int]]] = {}
    cur = None
    for line in out.splitlines():
        if m := SYMBOL.match(line):
            cur = funcs.setdefault(m.group(1), [])
        elif cur is not None and (m := INSN.match(line)):
            cur.append([int(m.group(2), 16), 0xFFFFFFFF])
        elif cur is not None and (m := RELOC.match(line)):
            cur[-1][1] = RELOC_MASK.get(m.group(2), 0)
    return {k: [tuple(w) for w in v] for k, v in funcs.items()}


def score(got: list[tuple[int, int]], image, addr: int) -> tuple[int, int]:
    """(matching words, words compared)"""
    want = struct.unpack_from(f"<{len(got)}I", image.data, addr - image.vram)
    same = sum((w ^ o) & mask == 0 for (w, mask), o in zip(got, want))
    return same, len(got)


def print_diff(name: str, got: list[tuple[int, int]], image, addr: int) -> None:
    want = struct.unpack_from(f"<{len(got)}I", image.data, addr - image.vram)
    print(f"--- {name}")
    for i, ((w, mask), o) in enumerate(zip(got, want)):
        print(f"  {addr + i * 4:08X}  {w:08X}  {o:08X}  {'' if (w ^ o) & mask == 0 else '<<'}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source")
    ap.add_argument("funcs", nargs="+", help="name=0xADDR")
    ap.add_argument("--flags", action="append", help=f"flag sets to try (default: {DEFAULT_FLAGS})")
    ap.add_argument("--compilers", nargs="*", help="names under tools/mwcc (default: all)")
    ap.add_argument("--diff", action="store_true", help="print each function next to the original")
    args = ap.parse_args()

    image = load_image(str(ROOT / "iso/SLES_525.41"))
    targets = [(n, int(a, 16)) for n, a in (f.split("=") for f in args.funcs)]
    compilers = sorted(args.compilers or [p.name for p in MWCC.iterdir() if (p / "mwccps2.exe").exists()])
    src = Path(args.source).resolve()

    print(f"{'compiler':28} {'flags':8} " + " ".join(f"{n[:18]:>18}" for n, _ in targets))
    with tempfile.TemporaryDirectory() as tmp:
        for comp in compilers:
            for flags in args.flags or DEFAULT_FLAGS:
                obj = Path(tmp) / "out.o"
                obj.unlink(missing_ok=True)
                res = subprocess.run(["wibo", str(MWCC / comp / "mwccps2.exe"), "-c", *flags.split(), "-nostdinc",
                                      "-I" + str(src.parent), "-o", str(obj), str(src)],
                                     capture_output=True, text=True, cwd=tmp, env={**os.environ, "MWCIncludes": "."})
                if not obj.exists():
                    err = (res.stdout + res.stderr).strip().splitlines()
                    print(f"{comp:28} {flags:8} compile failed: {err[-1] if err else '?'}")
                    continue
                funcs = functions(obj)
                cells = []
                for name, addr in targets:
                    if name not in funcs:
                        cells.append(f"{'missing':>18}")
                        continue
                    same, n = score(funcs[name], image, addr)
                    if args.diff:
                        print_diff(name, funcs[name], image, addr)
                    cells.append(f"{'MATCH' if same == n else f'{same}/{n}':>18}")
                print(f"{comp:28} {flags:8} " + " ".join(cells))


if __name__ == "__main__":
    main()
