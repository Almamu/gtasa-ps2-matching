#!/usr/bin/env python3
"""Dump Metrowerks' IR optimiser passes for a unit: the flowgraph, node by node, after each IRO pass.

    python tools/mwcc-irodump.py SRC [FUNC] [--target T] [--file COPY] [--last]

mwccps2.exe 3.0b52 has the IR optimiser's own dump built in, switched off: its setup (0x4d5290) clears the flag at
0x5b7fa7 and then (0x4d53a9) opens `<source>.log` only if it is set, and 0x5a5d4e makes every pass dump its result
(IrOptimizer.c's driver, 0x4d4870, names each pass: IRO_CopyAndConstantPropagation, IRO_CommonSubs, RebuildCond-
Expressions, ...). This compiles SRC with its unit's flags under gdb, sets both bytes at 0x4d53a9, and moves the log
(next to the compiled source) to build/mwsim/<name>.irolog. With FUNC (the name the log prints: `TestLineOfSight`)
only that function's dumps are printed, --last only its final one (`before IRO_Delinearize`, the tree the back end
gets). A function with a gcc-style asm volatile skips the pass loop and shows seven dumps only.

Lines read `N: EADD 399 393 <flags>`: linear node N, its operands' node numbers (in operand order; an operand's
subtree is linearised before the node, the one needing more registers first), `Operand x` a variable or constant,
`@11474` a compiler temporary, `IfNot 6 @7` / `Label @7` the statements code generation turns into branches and
p2alignl-padded labels (CONTRIBUTING.md).
"""
import argparse
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import makeinfo as B  # noqa: E402

GDB_SCRIPT = r'''
import gdb
INF = gdb.selected_inferior()
class Set(gdb.Breakpoint):
    def stop(self):
        INF.write_memory(0x5b7fa7, b'\x01')
        INF.write_memory(0x5a5d4e, b'\x01')
        return False
class First(gdb.Breakpoint):
    def stop(self):
        if not getattr(self, 'armed', False):
            self.armed = True
            Set('*0x4d53a9', internal=True)
        return False
for c in ('set pagination off', 'set startup-with-shell off', 'set displaced-stepping off',
          'handle SIGSEGV nostop noprint pass', 'handle SIGUSR1 nostop noprint pass', 'starti'):
    gdb.execute(c)
First('*0x4d5290', type=gdb.BP_HARDWARE_BREAKPOINT, internal=True)
gdb.execute('continue')
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("func", nargs="?")
    ap.add_argument("--target", "-t", default="main")
    ap.add_argument("--file", help="compile this copy (inside the repository) with SRC's unit flags")
    ap.add_argument("--last", action="store_true", help="only FUNC's last dump")
    args = ap.parse_args()

    os.chdir(ROOT)
    unit = next((u for u in B.units(args.target) if u["src"] == args.src), None)
    if unit is None:
        sys.exit(f"{args.src}: not a source {args.target} compiles (link/objects.mk)")
    flags = shlex.split(unit.get("flags") or B.default_unit_flags(unit))
    src = args.file or args.src
    cmd, env = B.mwcc_command(src, flags)
    cmd[0] = shutil.which(cmd[0])
    gdb = shutil.which("gdb")
    if gdb is None:
        sys.exit("gdb isn't on the PATH: run this from the devenv shell (devenv.nix has it)")
    log = Path(src).with_suffix(".log")
    with tempfile.TemporaryDirectory() as tmp:
        script = Path(tmp) / "irodump.py"
        script.write_text(GDB_SCRIPT)
        subprocess.run([gdb, "-nx", "--batch", "-x", str(script), "--args", *cmd, "-o", str(Path(tmp) / "x.o"), src],
                       env=env, capture_output=True, text=True)
    if not log.exists():
        sys.exit(f"no {log}: the compile failed or the dump wasn't switched on")
    out = ROOT / "build/mwsim" / (Path(src).stem + ".irolog")
    out.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(log), out)
    if not args.func:
        print(out)
        return
    sections, cur = [], None
    for line in out.open(errors="replace"):
        if line.startswith("Dumping function ") or line.startswith("Starting function "):
            name = line.split()[2]
            cur = [line] if name == args.func and line.startswith("Dumping") else None
            if cur is not None:
                sections.append(cur)
        elif cur is not None:
            cur.append(line)
    if not sections:
        sys.exit(f"{args.func}: not in {out}")
    for sec in sections[-1:] if args.last else sections:
        sys.stdout.write("".join(sec))


if __name__ == "__main__":
    main()
