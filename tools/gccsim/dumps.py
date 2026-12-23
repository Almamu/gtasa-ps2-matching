"""Compiling an ee-gcc unit with the allocators' RTL dumps, through the make build's sources, flags and compiler
command (tools/makeinfo.py: the same compile `make` does, plus `-dl -dg`)."""
import shlex
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import makeinfo as build  # noqa: E402

from . import rtl  # noqa: E402

DUMP_FLAGS = ["-dl", "-dg"]
DEFAULT_DUMP_DIR = ROOT / "build/gccsim"


@dataclass
class Unit:
    target: str
    src: str             # the unit's source, relative to the repository
    compiler: str
    flags: list


def ee_gcc_units():
    """every ee-gcc unit of every target, in target then source order"""
    res = []
    for target in build.TARGETS:
        for u in build.units(target):
            if u.get("compiler") in build.EE_GCC_COMPILERS:
                res.append(Unit(target, u["src"], u["compiler"], shlex.split(u.get("flags") or
                                                                             build.default_unit_flags(u))))
    return res


def find_unit(src):
    src = str(Path(src).resolve().relative_to(ROOT)) if Path(src).is_absolute() else str(Path(src))
    for u in ee_gcc_units():
        if u.src == src:
            return u
    raise SystemExit(f"{src}: not an ee-gcc unit (link/objects.mk, with an ee-gcc COMPILER. in link/flags.mk)")


def absolute_includes(flags):
    return [f"-I{ROOT / f[2:]}" if f.startswith("-I") and not Path(f[2:]).is_absolute() else f for f in flags]


def compile_dumps(unit, out_dir=None, source=None, compiler=None, extra=()):
    """compile the unit (or `source`, another file, with the unit's flags) with the dump flags in `out_dir`; returns
    (lreg text, greg text). The compiler writes its dumps in its working directory, so it runs in out_dir."""
    out_dir = Path(out_dir or DEFAULT_DUMP_DIR / unit.target / unit.src)
    out_dir.mkdir(parents=True, exist_ok=True)
    src = (ROOT / (source or unit.src)).resolve()
    for old in out_dir.glob("*.?reg"):
        old.unlink()
    command = build.ee_gcc_command(compiler or unit.compiler, ROOT)
    flags = absolute_includes([*unit.flags, *build.EE_GCC_FLAGS, *extra])
    # the unit's own folder, as when the copy being tried lives elsewhere
    flags.append(f"-I{(ROOT / unit.src).parent}")
    proc = subprocess.run([*command, "-S", *flags, *DUMP_FLAGS, str(src), "-o", str(out_dir / (src.name + ".s"))],
                          cwd=out_dir, capture_output=True, text=True)
    lreg = sorted(out_dir.glob("*.lreg"))
    greg = sorted(out_dir.glob("*.greg"))
    if proc.returncode or not lreg:
        raise RuntimeError(f"{unit.src}: compile failed\n{proc.stderr}")
    return lreg[0].read_text(errors="replace"), (greg[0].read_text(errors="replace") if greg else "")


def unit_functions(unit, **kw):
    lreg, greg = compile_dumps(unit, **kw)
    return rtl.load_unit_dumps(lreg, greg, kw.get('compiler') or unit.compiler)


def units_defining(name):
    """the ee-gcc units whose source mentions `name`, the ones that look like they define it first"""
    import re
    found = []
    for u in ee_gcc_units():
        try:
            text = (ROOT / u.src).read_text(errors="replace")
        except OSError:
            continue
        if name in text:
            defines = re.search(r'^[^\s#/].*\b' + re.escape(name) + r'\s*\(', text, re.M) is not None
            found.append((not defines, u))
    return [u for _, u in sorted(found, key=lambda x: x[0])]
