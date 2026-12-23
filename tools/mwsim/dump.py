"""Compiling a Metrowerks unit under gdb (gdb_dump.py) to read its register allocator's input and output, through
the make build's sources, flags and compiler command (tools/makeinfo.py: the same compile `make` does)."""
import json
import re
import shlex
import shutil
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import makeinfo as build  # noqa: E402

GDB_SCRIPT = Path(__file__).resolve().parent / "gdb_dump.py"
DEFAULT_DUMP_DIR = ROOT / "build/mwsim"


@dataclass
class Unit:
    target: str
    src: str             # the unit's source, relative to the repository
    flags: list


@dataclass
class Round:
    """one colouring of one register class: the graph at simplify, select's stack and costs, the colours"""
    graph: dict
    select: dict | None = None
    result: dict | None = None

    @property
    def cls(self):
        return self.graph['cls']

    @property
    def number(self):
        return self.graph['round']


@dataclass
class Function:
    name: str
    rounds: list = field(default_factory=list)
    after: list | None = None      # the code with the final registers (gdb_dump's "after"), if dumped
    sched: dict = field(default_factory=dict)   # 'before'/'after' the first scheduling pass, 'before2'/'after2' the
                                                # second: the code, if dumped
    dags: list = field(default_factory=list)    # each scheduled block's dependence graph as the scheduler built it
                                                # (gdb_dump's "dag", with "picks": [(instruction, cycle)]), if dumped
    optab: list | None = None                   # each opcode's unit word (the scheduler's machine model), if dumped

    def last_rounds(self):
        """class -> its last round, the one whose colours the code got"""
        return {r.cls: r for r in self.rounds}


def mwcc_units(target=None):
    """every Metrowerks unit (no `compiler:`) of every target (or one), in target then source order"""
    res = []
    for t in ([target] if target else build.TARGETS):
        for u in build.units(t):
            if not u.get("compiler"):
                res.append(Unit(t, u["src"], shlex.split(u.get("flags") or build.default_unit_flags(u))))
    return res


def find_unit(src, target=None):
    src = str(Path(src).resolve().relative_to(ROOT)) if Path(src).is_absolute() else str(Path(src))
    for u in mwcc_units(target):
        if u.src == src:
            return u
    raise SystemExit(f"{src}: not a Metrowerks unit (link/objects.mk, without a COMPILER. in link/flags.mk)")


def source_name(name):
    """the name a source spells: `CPopulation::AddPed` -> `AddPed`, `AddPed__11CPopulationFv` -> `AddPed`"""
    name = name.split('::')[-1]
    return name.split('__')[0] if '__' in name[1:] else name


def units_defining(name, target=None):
    """the Metrowerks units whose source mentions the function, the ones that look like they define it first"""
    base = source_name(name)
    found = []
    for u in mwcc_units(target):
        try:
            text = (ROOT / u.src).read_text(errors="replace")
        except OSError:
            continue
        if base in text:
            defines = re.search(r'^[^\s#/].*\b' + re.escape(base) + r'\s*\(', text, re.M) is not None
            found.append((not defines, u))
    return [u for _, u in sorted(found, key=lambda x: x[0])]


def link_filter(name):
    """what gdb_dump matches link names against: `CPopulation::AddPed` -> `AddPed__11CPopulation`"""
    if '::' in name:
        cls, meth = name.rsplit('::', 1)
        cls = cls.split('::')[-1]
        return f'{meth}__{len(cls)}{cls}'
    return name


def gdb_path():
    gdb = shutil.which("gdb")
    if not gdb:
        raise SystemExit("gdb isn't on the PATH: run this from the devenv shell (devenv.nix has it)")
    return gdb


def dump_dir(unit):
    return DEFAULT_DUMP_DIR / unit.target / unit.src


def compile_dump(unit, func='', out=None, obj=None, source=None, pcode=True, exact=False, sched=False):
    """compile the unit (or `source`, another file, with the unit's flags) under gdb, dumping the allocator for the
    functions whose link name contains `func` (all for ''); returns (dump path, object path)"""
    folder = dump_dir(unit)
    folder.mkdir(parents=True, exist_ok=True)
    stem = (re.sub(r'\W', '_', func or 'all')[:60] + (f'.{Path(source).name}' if source else '')
            + (f'.sched{int(sched)}' if sched else ''))
    out = Path(out or folder / f'{stem}.jsonl')
    obj = Path(obj or folder / f'{stem}.o')
    src = source or unit.src
    src = str(Path(src).resolve().relative_to(ROOT)) if Path(src).is_absolute() else src
    command, env = build.mwcc_command(unit.src, unit.flags)
    command[0] = shutil.which(command[0]) or command[0]
    # a copy elsewhere still finds the unit's own folder's headers first, as -gccinc does for the unit
    extra = [f"-I{Path(unit.src).parent}"] if Path(src).parent != Path(unit.src).parent else []
    env = {**env, 'MWSIM_OUT': str(out), 'MWSIM_FUNC': func, 'MWSIM_PCODE': '1' if pcode else '0',
           'MWSIM_EXACT': '1' if exact else '', 'MWSIM_SCHED': str(int(sched)) if sched else ''}
    proc = subprocess.run([gdb_path(), '-nx', '--batch', '-x', str(GDB_SCRIPT), '--args', *command, *extra,
                           '-o', str(obj), src], cwd=ROOT, env=env, capture_output=True, text=True)
    lines = (proc.stdout + proc.stderr).splitlines()
    errors = [line for line in lines if re.search(r'\b(Error|Traceback|Exception)\b|rror:', line)]
    if errors:   # the compiler's messages in full: the file, the line and the text around each caret
        errors = [line for line in lines if line.startswith('#') or re.search(r'Traceback|Exception', line)] or errors
    if errors or not obj.exists():
        raise RuntimeError(f"{src}: compile under gdb failed\n" + '\n'.join(errors[:60]))
    return out, obj


def load(path):
    """a dump's functions, each with its rounds in the order the allocator ran them"""
    funcs = []
    cur = pending = None
    optab = None
    with open(path) as f:
        for line in f:
            r = json.loads(line)
            ev = r['ev']
            if ev == 'optab':
                optab = r['units']
            elif ev == 'func':
                cur = Function(r['name'])
                cur.optab = optab
                funcs.append(cur)
            elif ev == 'graph':
                pending = Round(r)
                cur.rounds.append(pending)
            elif ev == 'select':
                pending.select = r
            elif ev == 'result':
                pending.result = r
            elif ev == 'after':
                cur.after = r['pcode']
            elif ev == 'sched':
                cur.sched[r['when']] = r['pcode']
            elif ev == 'dag':
                r['picks'] = []
                cur.dags.append(r)
            elif ev == 'pick':
                cur.dags[-1]['picks'].append((r['a'], r['c']))
    return funcs


def pick(funcs, name):
    """the dumped function `name` names: its link name, a prefix of it, or the only one containing it"""
    want = link_filter(name)
    for test in (lambda n: n == want, lambda n: n.startswith(want + '__'), lambda n: want in n):
        found = [f for f in funcs if test(f.name)]
        if len(found) == 1:
            return found[0]
        if len(found) > 1:
            raise SystemExit(f'{name}: several functions: ' + ', '.join(f.name for f in found))
    return None


def function_dump(name, src=None, target=None, source=None, pcode=True, sched=False):
    """compile the unit defining `name` (or `src`) with the dump and return (unit, Function, object path)"""
    units = [find_unit(src, target)] if src else units_defining(name, target)
    if not units:
        raise SystemExit(f'{name}: no Metrowerks unit mentions it (give --src)')
    if source and not src:
        # a copy of a unit's source: the units whose source starts as the copy does first
        text = Path(source).read_text(errors='replace')
        units.sort(key=lambda u: not text.startswith((ROOT / u.src).read_text(errors='replace')[:200]))
    failed = None
    for unit in units:
        try:
            out, obj = compile_dump(unit, link_filter(name), source=source, pcode=pcode, sched=sched)
        except RuntimeError as e:   # another unit's copy (its folder's headers aren't found from this one): next
            if not source or src:
                raise
            failed = failed or e
            continue
        func = pick(load(out), name)
        if func:
            return unit, func, obj
    if failed:
        raise failed
    raise SystemExit(f'{name}: not compiled in ' + ', '.join(u.src for u in units))


def environment_ok():
    """wibo and gdb on the PATH, and the compiler fetched"""
    if not (ROOT / build.MWCC).exists():
        raise SystemExit(f"{build.MWCC} is missing: tools/fetch-compilers.py")
    gdb_path()
    if not shutil.which("wibo"):
        raise SystemExit("wibo isn't on the PATH: run this from the devenv shell")
    return True

