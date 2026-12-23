"""The make build's facts for the compiler-research tools (tools/mwsim, tools/gccsim, mwcc-cse, mwcc-irodump): the
sources each link compiles (link/objects.mk), each one's compiler and flags (link/flags.mk), the compilers' command
lines (the Makefile's, through `make -s print VARS=...`), and the original's symbols (`make elf`'s ELF and
link/symbols.txt). A unit is a compiled source: {"src", "target", "compiler" (None for Metrowerks'), "flags"}."""
import functools
import os
import shlex
import struct
import subprocess
from pathlib import Path

import linkmap

ROOT = linkmap.ROOT
PREFIX = "mips64el-unknown-linux-gnuabi64-"
TARGETS = {g: {"out": f, "original": ROOT / "iso" / f, "elf": linkmap.ELF if g == "main" else ROOT / "build/elf" / f}
           for g, f in linkmap.TARGETS.items()}
# the EE GCCs the Makefile knows (EE_GCC_VERSION.<compiler>): their gcc-lib folder's version
EE_GCC_COMPILERS = {"ee-gcc2.95.3-136": "2.95.3", "ee-gcc2.9-991111": "2.9-ee-991111",
                    "ee-gcc2.9-991111-01-dtls13010": "2.9-ee-991111-01"}


def make_vars(*names: str) -> list[str]:
    """the Makefile's values of these variables (link/flags.mk's included)"""
    out = subprocess.run(["make", "-s", "--no-print-directory", "print", f"VARS={' '.join(names)}"], cwd=ROOT,
                         capture_output=True, text=True, check=True).stdout.split("\n")
    return out[:len(names)]


@functools.cache
def _common() -> dict[str, str]:
    names = ("MWCC", "MWCC_COMMON_FLAGS", "MWCC_DEFAULT_FLAGS", "EE_GCC_COMMON_FLAGS", "EE_GCC_DEFAULT_FLAGS")
    return dict(zip(names, make_vars(*names)))


def __getattr__(name: str):
    if name == "MWCC":
        return _common()["MWCC"]
    if name == "EE_GCC_FLAGS":  # what every EE GCC compile adds after a source's flags
        return shlex.split(_common()["EE_GCC_COMMON_FLAGS"])
    raise AttributeError(name)


@functools.cache
def _units() -> dict[str, list[dict]]:
    srcs = {g: [o[4:-2] for o in objs if o.startswith("obj/src/")] for g, objs in linkmap.object_lists().items()}
    every = [s for ss in srcs.values() for s in ss]
    values = make_vars(*(f"COMPILER.{s}" for s in every), *(f"FLAGS.{s}" for s in every))
    compiler = dict(zip(every, values[:len(every)]))
    flags = dict(zip(every, values[len(every):]))
    return {g: [{"src": s, "target": g, "compiler": compiler[s] or None, "flags": flags[s] or None} for s in ss]
            for g, ss in srcs.items()}


def units(target: str | None = None) -> list[dict]:
    """a link's compiled sources (all of them without `target`), in link order"""
    return [u for g, us in _units().items() if target in (None, g) for u in us]


def default_unit_flags(unit: dict) -> str:
    c = _common()
    return c["EE_GCC_DEFAULT_FLAGS"] if unit.get("compiler") in EE_GCC_COMPILERS else c["MWCC_DEFAULT_FLAGS"]


def unit_flags(unit: dict) -> list[str]:
    return shlex.split(unit.get("flags") or default_unit_flags(unit))


def mwcc_command(src: str, flags: list[str]) -> tuple[list[str], dict[str, str]]:
    """the Makefile's Metrowerks command for a source with these flags, up to the output and source (`-o OBJ SRC`
    follow), and its environment: mwccps2.exe under wibo, its paths relative to the repository (run it from there)"""
    lang = ["-lang", "c++"] if src.endswith((".cpp", ".cp")) else []
    c = _common()
    return (["wibo", c["MWCC"], "-c", "-inline", "level=8", *flags, *lang, *shlex.split(c["MWCC_COMMON_FLAGS"])],
            {**os.environ, "MWCIncludes": "."})


def ee_gcc_command(compiler: str, root: Path | None = None) -> list[str]:
    """an EE GCC's driver as the Makefile runs it (ee_gcc): a native build if tools/compilers has one, else the
    Windows one under wibo; its paths under `root` if given (to run from another folder)"""
    folder = Path("tools/compilers") / compiler
    if root is not None:
        folder = root / folder
    if (folder / "bin/ee-gcc").is_file():
        return [str(folder / "bin/ee-gcc"), "-B", f"{folder}/bin/"]
    return ["wibo", str(folder / "bin/ee-gcc.exe"), "-B", f"{folder}/lib/gcc-lib/ee/{EE_GCC_COMPILERS[compiler]}/"]


@functools.cache
def symbol_addresses(target: str) -> dict[str, int]:
    """a target's symbols by their link name (mangled) -> address: `make elf`'s ELF's (the build matches, so they're
    the original's), else link/symbols.txt's (demangled)"""
    elf = linkmap.ELF
    if not elf.exists():
        return {e.name: e.address for e in linkmap.read_symbols()[0][target]}
    d = elf.read_bytes()
    shoff, = struct.unpack_from("<I", d, 0x20)
    shnum, shstrndx = struct.unpack_from("<HH", d, 0x30)
    shs = [struct.unpack_from("<10I", d, shoff + 40 * i) for i in range(shnum)]
    names = shs[shstrndx][4]

    def sname(sh):
        return d[names + sh[0]:d.index(b"\0", names + sh[0])].decode()
    want = "main" if target == "main" else f"{target}.pm"
    index = next(i for i, sh in enumerate(shs) if sname(sh) == want)
    out = {}
    for sh in shs:
        if sh[1] != 2:  # SHT_SYMTAB
            continue
        strtab = shs[sh[6]][4]
        for k in range(sh[5] // 16):
            nm, val, _, _, _, shndx = struct.unpack_from("<IIIBBH", d, sh[4] + 16 * k)
            if shndx == index and nm:
                out.setdefault(d[strtab + nm:d.index(b"\0", strtab + nm)].decode(), val)
    return out


@functools.cache
def function_starts(target: str) -> list[int]:
    """where the original's functions start (link/symbols.txt), sorted"""
    return sorted({e.address for e in linkmap.read_symbols()[0][target] if e.section in linkmap.CODE_SECTIONS})
