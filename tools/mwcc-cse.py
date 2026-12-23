#!/usr/bin/env python3
"""Show what Metrowerks' back end does to a function's code between code generation and allocation: the local CSE
and the peephole pass (the store-to-load forwardings, CONTRIBUTING.md), stage by stage.

    python tools/mwcc-cse.py SRC FUNC [--lines 1860-1875] [--target T] [--file COPY] [--stages gen,cse1,peep1]
                             [--changes] [--events]

Compiles SRC with its unit's flags under gdb (as tools/mwcc-irodump.py and tools/mwcc-regalloc.py do) and, for the
function whose link name contains FUNC, prints the code of the given source lines (each instruction carries the line
of the statement it came from) at these points of the per-function back end (FUN_00436b50):

    gen     code generation order, before the first local CSE (0x436d02)
    cse1    after the first local CSE (FUN_004bdd80): merged loads become copies, constants and expressions reused
    peep1   after the first peephole pass (FUN_004be0d0, 0x436d2d): a float load right after its store is a copy
    sched   the first scheduling pass's input (0x436e39, after the second local CSE and the copy propagation)
    sched1  its output, virtual registers
    alloc   after allocation, before the third local CSE (physical registers)
    peep2   after the second peephole pass (0x436efa)

Memory operands are printed as `object+offset(base)` (a negative offset into the frame is a stack local or
temporary, before the frame is laid out). --changes prints, from the second stage on, only the instructions that
went (`-`), came (`+`) or changed (`!`) since the stage before. --events lists each load the local CSE looks at and
what it found: `common load` (an earlier load of the location, made a copy), `store forwarded` (only `sd`/`sq`) or
neither, with the instruction it was matched against.
"""
import argparse
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import makeinfo as B  # noqa: E402

STAGES = [("gen", 0x436d02), ("cse1", 0x436d29), ("peep1", 0x436d4c), ("sched", 0x436e39), ("sched1", 0x436e3e),
          ("alloc", 0x436ee1), ("peep2", 0x436eff)]

GDB_SCRIPT = r'''
import gdb, json, os, struct
INF = gdb.selected_inferior()
OUT = open(os.environ['CSE_OUT'], 'w')
FUNC = os.environ['CSE_FUNC']
LINES = json.loads(os.environ['CSE_LINES'])
STAGES = json.loads(os.environ['CSE_STAGES'])
EVENTS = os.environ.get('CSE_EVENTS') == '1'
def rd(a, n): return bytes(INF.read_memory(a, n))
def u8(a): return rd(a, 1)[0]
def u32(a): return struct.unpack('<I', rd(a, 4))[0]
def i32(a): return struct.unpack('<i', rd(a, 4))[0]
def esp(): return int(gdb.parse_and_eval('$rsp')) & 0xffffffff
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def cstr(a, n=96):
    b = rd(a, n); return (b[:b.index(0)] if 0 in b else b).decode('latin-1')
_op, _nm = {}, {}
def opname(op):
    if op not in _op:
        p = u32(0x5a8488 + op * 0x2c); _op[op] = cstr(p, 32) if p else 'op%d' % op
    return _op[op]
def objname(o):
    if o not in _nm:
        try:
            n = u32(o + 8); _nm[o] = cstr(n + 0xa) if n else '?%x' % o
        except gdb.MemoryError:
            _nm[o] = '?%x' % o
        if not _nm[o]:
            _nm[o] = 't%x' % (o & 0xffff)
    return _nm[o]
def ins(i):
    op, n = struct.unpack('<Hh', rd(i + 0x28, 4))
    ops = []
    for k in range(max(0, min(n, 12))):
        b = rd(i + 0x3c + 0x16 * k, 0x16)
        kind, cls, fl = struct.unpack_from('<BBH', b, 0)
        if kind == 0:
            ops.append(('r', cls, struct.unpack_from('<h', b, 4)[0]))
        elif kind == 2:
            ops.append(('i', struct.unpack_from('<i', b, 4)[0]))
        elif kind == 3:
            hi, lo = struct.unpack_from('<iI', b, 10)
            ops.append(('i', (hi << 32) | lo))
        elif kind == 4:
            off, obj = struct.unpack_from('<iI', b, 2)
            ops.append(('m', objname(obj) if obj else '', off))
        elif kind == 6:
            ops.append(('l', u32(i + 0x3c + 0x16 * k + 2)))
        else:
            ops.append(('k', kind))
    return [i, opname(op), ops, i32(i + 0x20)]
def code():
    blocks = []
    b = u32(0x5b639c)
    while b:
        out = []
        i = u32(b + 0x14)
        while i:
            ln = i32(i + 0x20)
            if not LINES or any(lo <= ln <= hi for lo, hi in LINES):
                out.append(ins(i))
            i = u32(i)
        if out:
            blocks.append([b, out])
        b = u32(b)
    return blocks
st = {'on': False}
def emit(rec): OUT.write(json.dumps(rec) + '\n'); OUT.flush()
class B(gdb.Breakpoint):
    def __init__(self, a, f): super().__init__('*%#x' % a, internal=True); self.f = f
    def stop(self):
        try:
            self.f()
        except Exception as e:
            emit({'ev': 'error', 'text': str(e)})
        return False
def fstart():
    obj = u32(esp() + 4)
    p = u32(obj + 0x30) or u32(obj + 8)
    nm = cstr(p + 0xa) if p else ''
    st['on'] = FUNC in nm
    if st['on']:
        emit({'ev': 'func', 'name': nm})
def stage(name):
    def f():
        if st['on']:
            emit({'ev': 'stage', 'name': name, 'blocks': code()})
    return f
def load(i_esp=4):
    def f():
        if st['on'] and EVENTS:
            i = u32(esp() + 4)
            x = ins(i)
            st['load'] = None
            if not LINES or any(lo <= x[3] <= hi for lo, hi in LINES):
                st['load'] = x
                emit({'ev': 'load', 'ins': x, 'cse': u8(esp() + 8)})
    return f
def result(kind):
    def f():
        if st['on'] and EVENTS and st.get('load'):
            v = reg('eax')
            emit({'ev': kind, 'value': v})
    return f
def first():
    if st.get('armed'):
        return
    st['armed'] = True
    B(0x436b50, fstart)
    for name, a in STAGES:
        B(a, stage(name))
    if EVENTS:
        B(0x4bd630, load())
        B(0x4bd693, result('common'))
        B(0x4bd6f1, result('fwd'))
        B(0x4bd700, result('width'))
    fstart()
for c in ('set pagination off', 'set startup-with-shell off', 'set displaced-stepping off',
          'handle SIGSEGV nostop noprint pass', 'handle SIGUSR1 nostop noprint pass', 'starti'):
    gdb.execute(c)
class F(gdb.Breakpoint):
    def stop(self): first(); return False
F('*0x436b50', type=gdb.BP_HARDWARE_BREAKPOINT, internal=True)
gdb.execute('continue')
OUT.close()
'''

GPR = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
       's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']


def operand(o, physical):
    if o[0] == 'r':
        _, cls, v = o
        if cls == 0:
            return GPR[v] if v < 32 else f'v{v}'
        if cls == 1:
            return f'f{v}' if v < 32 else f'fv{v}'
        return f'c{cls}:{v}'
    if o[0] == 'i':
        return f'#{o[1]}'
    if o[0] == 'm':
        return f'{o[1]}{o[2]:+d}' if o[1] else f'{o[2]:#x}'
    if o[0] == 'l':
        return f'L_{o[1] & 0xffffff:06x}'
    return f'k{o[1]}'


def text(x):
    _, op, ops, ln = x
    rs = [operand(o, False) for o in ops]
    # loads and stores: `lwc1 fv42, lineTransform+0(sp)`
    if len(ops) >= 3 and ops[1][0] == 'm':
        rs = [rs[0], f'{rs[1]}({rs[2]})'] + rs[3:]
    return f'{op:8} {", ".join(rs)}', ln


def parse_lines(s):
    out = []
    for part in s.split(','):
        if '-' in part:
            a, b = part.split('-')
            out.append([int(a), int(b)])
        elif part:
            out.append([int(part), int(part)])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("src")
    ap.add_argument("func", help="a substring of the function's link name (`ProcessLineOfSight__10CCollision`)")
    ap.add_argument("--target", "-t", default="main")
    ap.add_argument("--file", help="compile this copy (inside the repository) with SRC's unit flags")
    ap.add_argument("--lines", default="", help="source lines, `1860-1875,1880` (default: all)")
    ap.add_argument("--stages", default="gen,cse1,peep1,sched", help="comma-separated, of: " +
                    ", ".join(n for n, _ in STAGES))
    ap.add_argument("--changes", action="store_true", help="from the second stage on, only what changed")
    ap.add_argument("--events", action="store_true", help="the local CSE's decision on each load")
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
    wanted = [s for s in args.stages.split(',') if s]
    stages = [(n, a) for n, a in STAGES if n in wanted]
    import json
    with tempfile.TemporaryDirectory() as tmp:
        script = Path(tmp) / "cse.py"
        script.write_text(GDB_SCRIPT)
        out = Path(tmp) / "out.jsonl"
        env = {**env, "CSE_OUT": str(out), "CSE_FUNC": args.func, "CSE_LINES": json.dumps(parse_lines(args.lines)),
               "CSE_STAGES": json.dumps(stages), "CSE_EVENTS": "1" if args.events else "0"}
        subprocess.run([gdb, "-nx", "--batch", "-x", str(script), "--args", *cmd, "-o", str(Path(tmp) / "x.o"), src],
                       env=env, capture_output=True, text=True)
        recs = [json.loads(l) for l in out.read_text().splitlines()] if out.exists() else []
    if not any(r['ev'] == 'func' for r in recs):
        sys.exit(f"{args.func}: no such function compiled (or the compile failed)")
    prev = None
    pending = None
    for r in recs:
        if r['ev'] == 'func':
            print(f"== {r['name']}")
            prev = None
        elif r['ev'] == 'error':
            print(f"   (gdb: {r['text']})")
        elif r['ev'] == 'load':
            pending = r
            t, ln = text(r['ins'])
            print(f"   load L{ln} {t}" + ("" if r['cse'] else "   (block without CSE)"))
        elif r['ev'] in ('common', 'fwd', 'width') and pending:
            if r['ev'] == 'common' and r['value']:
                print("      common load: made a copy")
            elif r['ev'] == 'fwd' and r['value']:
                print("      the location's last store is the register's value...")
            elif r['ev'] == 'width':
                print("      ...forwarded (sd/sq)" if r['value'] else "      ...not forwarded (not sd->ld or sq->lq)")
        elif r['ev'] == 'stage':
            print(f"-- {r['name']}")
            cur = {x[0]: text(x) for b in r['blocks'] for x in b[1]}
            if args.changes and prev is not None:
                for b in r['blocks']:
                    for x in b[1]:
                        t = cur[x[0]]
                        if x[0] not in prev:
                            print(f"   + L{t[1]:<5} {t[0]}")
                        elif prev[x[0]] != t:
                            print(f"   ! L{t[1]:<5} {t[0]}    (was {prev[x[0]][0]})")
                for a, t in prev.items():
                    if a not in cur:
                        print(f"   - L{t[1]:<5} {t[0]}")
            else:
                for b, xs in r['blocks']:
                    print(f"   block {b:#x}")
                    for x in xs:
                        t = text(x)
                        print(f"     L{t[1]:<5} {t[0]}")
            prev = cur


if __name__ == "__main__":
    main()
