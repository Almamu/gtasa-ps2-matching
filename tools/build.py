#!/usr/bin/env python3
"""Assembles splat's output, links it with splat's linker script and checks the result against the disc's executable.

    python tools/build.py            # build + compare SLES_525.41 and the .PM overlays
    python tools/build.py main mc    # only some targets
    python tools/build.py --split    # run splat first
    python tools/build.py --analyze  # rerun the analysis split and regenerate the per-symbol config first
    python tools/build.py --nonmatching  # link every decompiled unit (config/units/), matching or not

The linker script places every segment at its file offset (AT(...)), so `objcopy -O binary` of the linked ELF
reproduces the original file byte for byte when the disassembly is complete and correct.
"""
import argparse
import bisect
import hashlib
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
import mwobj  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PREFIX = "mips64el-unknown-linux-gnuabi64-"
# spimdisasm prints o32 register names ($t4-$t7 = r12-r15), which gas only accepts for o32/o64; the encoding
# is the same as the EABI the game was built with
AS_FLAGS = ["-EL", "-march=r5900", "-mabi=o64", "-G", "0", "-no-pad-sections", "-I", str(ROOT / "include")]
# the game's compiler (docs/compiler.md), from tools/fetch-compilers.py
MWCC = "tools/compilers/mwcps2-3.0b52-030722/mwccps2.exe"
EE_GCC = "ee-gcc2.95.3-136"
EE_GCC_COMPILERS = {
    EE_GCC: "2.95.3",
    "ee-gcc2.9-991111": "2.9-ee-991111",
    "ee-gcc2.9-991111-01-dtls13010": "2.9-ee-991111-01",
}
EE_GCC_DEFAULT_FLAGS = "-O2"
EE_GCC_FLAGS = ["-ffunction-sections", "-fdata-sections", "-Iinclude", "-Isrc",
                "-Ideps/sdk-3.0.3/rtlibs/ee/gcc/ee/include", "-Ideps/sdk-3.0.3/rtlibs/ee/include"]
# -gccinc: "..." includes look in the including file's folder first, as the PC version's sources expect
# include/ first (our own), then the PS2 SDK's newlib and gcc headers (the build tools' zip has them)
# Metrowerks' Standard Library as CodeWarrior for PS2 R3.04 ships it (MSL C++ 0x8100, the game's std::vector), over
# the SDK's C library: MSL C's PS2 <cstddef> and the like are its newlib headers'
MSL = "deps/codewarrior-ps2-r3.04/PS2_Support/Msl"
# -inline level=8: the IDE's "Inline Depth" 8 (not "Smart"), the game's project setting (docs/compiler.md). It comes
# before a unit's flags, so that a unit's own `-inline level=N` (the last one counts) overrides it
MWCC_INLINE = ["-inline", "level=8"]
MWCC_FLAGS = ["-nostdinc", "-gccinc", "-wchar_t", "on", "-str", "noreuse", "-Iinclude",
              f"-I{MSL}/MSL_C++/MSL_MIPS/Include", f"-I{MSL}/MSL_C++/MSL_Common/Include",
              f"-I{MSL}/MSL_C/MSL_MIPS/Include/PS2/cname", "-Ideps/sdk-3.0.3/rtlibs/ee/gcc/ee/include",
              "-Ideps/sdk-3.0.3/rtlibs/ee/gcc/lib/gcc-lib/ee/3.2-ee-040921/include", "-Isrc",
              "-Ideps/sdk-3.0.3/rtlibs/ee/include", "-prefix", "ps2_prefix.h"]
DEFAULT_CFLAGS = "-O4,p"
# the VU microcode (src/**/*.dsm, a unit's `compiler: ee-dvp-as`): Sony's VU assembler from the SDK, a 32-bit Linux
# executable. It's run through the 32-bit glibc's loader (the devenv's $EE_GCC_GLIBC; /lib/ld-linux.so.2 elsewhere),
# which needs no execute bit on it (the build tools' zip has none).
VU_ASSEMBLER = "ee-dvp-as"
DVP_AS = "deps/sdk-3.0.3/rtlibs/ee/gcc/bin/ee-dvp-as"

TARGETS = {
    "main": {
        "analysis": ROOT / "config/analysis/SLES_525.41.yaml",
        "yaml": ROOT / "config/SLES_525.41.yaml",
        "original": ROOT / "iso/SLES_525.41",
        "asm": ROOT / "asm/main",
        "build": ROOT / "build/main",
        "linker": ROOT / "linker/main",
        "ld": "SLES_525.41.ld",
        "out": "SLES_525.41",
        # MW defines _gp as the start of .sdata + 0x7FF0; derive it so it follows .sdata when code moves
        "gp": "small_VRAM + 0x7FF0",
        "ld_extra": ["-T", str(ROOT / "config/SLES_525.41.syms.ld")],
        # tools/auto-match.py's names and folded functions' other names
        "auto": ROOT / "config/symbol_addrs.auto.txt",
        "aliases": ROOT / "config/symbol_aliases.auto.txt",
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
        "linker": ROOT / f"linker/{_n}",
        "ld": f"{_n}.ld",
        "out": f"{_pm}.PM",
        "gp": None,
        "ld_extra": ["--just-symbols", str(ROOT / "build/main/SLES_525.41.elf")],
        # the code follows the 0x40 byte header at the start of the overlay slot
        "vram": [(0x0088D9C0, "_overlay_load + 0x40")],
        "auto": ROOT / f"config/symbol_addrs.{_n}.auto.txt",
        "aliases": ROOT / f"config/symbol_aliases.{_n}.auto.txt",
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
    return sec.group(1), lowest_bit_alignment(addr, sec.group(1) != ".text")


# Objects are rebuilt when their source's content changes, not its time: a fresh checkout (pipelines, with the
# objects cached) touches every file. The key also covers what post-processes them (this script, mwobj.py).
OBJECTS_MANIFEST = ROOT / "build/asm-objects.json"
TOOLS_KEY = hashlib.sha1(b"".join(f.read_bytes() for f in (Path(__file__), Path(mwobj.__file__))) +
                         " ".join(AS_FLAGS).encode()).hexdigest()


def object_key(src: Path) -> str:
    return hashlib.sha1(src.read_bytes() + TOOLS_KEY.encode()).hexdigest()


def assemble(src: Path, obj: Path, known: dict[str, str]) -> tuple[str, str, bool]:
    """(object, key, whether it was assembled): skipped when the manifest has the object with this key"""
    rel, key = str(obj.relative_to(ROOT)), object_key(src)
    if obj.exists() and known.get(rel) == key:
        return rel, key, False
    obj.parent.mkdir(parents=True, exist_ok=True)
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
    return rel, key, True


EF_MIPS_ABI, E_MIPS_ABI_EABI64 = 0x0000F000, 0x00004000


def mark_eabi64(obj: Path) -> None:
    """gas only takes spimdisasm's register names with -mabi=o64, but the game (and Metrowerks' objects) are
    EABI64, and ld refuses to mix the two. The encoding is the same: relabel the object's ABI."""
    data = bytearray(obj.read_bytes())
    flags = int.from_bytes(data[0x24:0x28], "little")  # e_flags, ELF32
    data[0x24:0x28] = ((flags & ~EF_MIPS_ABI) | E_MIPS_ABI_EABI64).to_bytes(4, "little")
    obj.write_bytes(data)


OVERLAY_SLOT = (0x0088D980, 0x008A5200)
MAIN_TEXT = (0x00100000, 0x005A2280)
AUTO = re.compile(r"^(\S+) = (0x[0-9A-Fa-f]+);", re.M)


def auto_symbols(build: Path, out: Path, aliases: Path, overlay_names: bool = False) -> None:
    """splat's undefined_*_auto.txt as PROVIDEs: some of their symbols are defined by objects too (a plain
    assignment would silently override those and pin them to their original address). Addresses in the
    overlay slot are written relative to it, so they follow it. `overlay_names` (main's link): an overlay's
    function main's data names (a vtable's slot: COctTree's in CLOTHES.PM) is a plain assignment, over the weak
    copy a main unit compiling the same file has (main's OctTree.cpp unit places only its data)."""
    lines = []
    for name in ("undefined_syms_auto.txt", "undefined_funcs_auto.txt"):
        for sym, val in AUTO.findall((build / name).read_text()):
            addr = int(val, 16)
            plain = False
            if OVERLAY_SLOT[0] <= addr < OVERLAY_SLOT[1]:
                val = f"_overlay_load + 0x{addr - OVERLAY_SLOT[0]:X}"
                plain = overlay_names
            lines.append(f"{sym} = {val};" if plain else f"PROVIDE({sym} = {val});")
    # folded functions' other names (tools/auto-match.py): a plain assignment, over the weak copies units have
    # (an overlay's own, relative to the slot as well)
    if aliases.exists():
        for sym, val in AUTO.findall(aliases.read_text()):
            addr = int(val, 16)
            if OVERLAY_SLOT[0] <= addr < OVERLAY_SLOT[1]:
                val = f"_overlay_load + 0x{addr - OVERLAY_SLOT[0]:X}"
            lines.append(f"{sym} = {val};")
    if overlay_names:
        # the overlays' functions main's units of their files point at (overlay_places)
        for sym, addr in sorted(main_overlay_copies().items()):
            lines.append(f"{sym} = _overlay_load + 0x{addr - OVERLAY_SLOT[0]:X};")
    out.write_text("\n".join(lines) + "\n")


# splat's own linker script symbols (segment and section bounds), which aren't the game's
SPLAT_SYMBOL = re.compile(r"_(ROM_START|ROM_END|VRAM|VRAM_END|(TEXT|DATA|RODATA|BSS|SBSS|SDATA|CTOR)_(START|END|SIZE))$")


def export_symbols(elf: Path, out: Path) -> None:
    """main's symbols, for the overlays' analysis: their references into main get main's names. One name per
    address (a given name over an address-made one), without splat's bookkeeping symbols or the asm's
    `.NON_MATCHING` markers: splat refuses symbols that overlap. Variables carry their size, so an overlay refers to
    a place inside one as name+offset (a member of g_fxMan, a placed table's entry); the names inside one (the labels
    of asm files a placed variable covers, tools/build.py prepare_unit) are left out for that."""
    res = subprocess.run([PREFIX + "nm", "--defined-only", "-g", "-S", str(elf)], capture_output=True, text=True,
                         check=True)
    by_addr: dict[int, list[str]] = {}
    sizes: dict[int, int] = {}
    for line in res.stdout.splitlines():
        fields = line.split()
        addr, kind, sym = fields[0], fields[-2], fields[-1]
        a = int(addr, 16)
        if kind not in "TDBRS" or a >= OVERLAY_SLOT[0] or sym.endswith(".NON_MATCHING") or SPLAT_SYMBOL.search(sym):
            continue
        by_addr.setdefault(a, []).append(sym)
        if len(fields) == 4 and kind != "T":
            sizes[a] = max(sizes.get(a, 0), int(fields[1], 16))
    lines = ["// Generated by tools/build.py from the main executable's link, for the overlays"]
    end = 0  # the end of the last variable with a size
    for a in sorted(by_addr):
        if a < end:
            continue  # inside the variable before it
        names = sorted(by_addr[a], key=lambda n: (bool(re.match(r"(func|D|jtbl|vu)_[0-9A-F]+$", n)), n))
        size = sizes.get(a, 0)
        end = max(end, a + size)
        lines.append(f"{names[0]} = 0x{a:08X}; // absolute:True" + (f" size:0x{size:X}" if size else ""))
    out.write_text("\n".join(lines) + "\n")


def main_symbols_for_overlays(elf: Path, out_dir: Path) -> Path:
    """main's executable without the names main gives to addresses in the overlay slot (the overlay functions main
    calls, named by tools/auto-match.py or splat): those are the overlay's to define, which an overlay's unit does
    once it matches them (two definitions otherwise)"""
    res = subprocess.run([PREFIX + "nm", "--defined-only", str(elf)], capture_output=True, text=True, check=True)
    strip = [sym for addr, kind, sym in (l.split(maxsplit=2) for l in res.stdout.splitlines())
             if kind == "A" and OVERLAY_SLOT[0] <= int(addr, 16) < OVERLAY_SLOT[1]]
    out = out_dir / "main_symbols.elf"
    names = out_dir / "main_symbols.strip.txt"
    names.write_text("".join(f"{s}\n" for s in strip))
    run([PREFIX + "objcopy", f"--strip-symbols={names}", str(elf), str(out)])
    return out


UNITS_DIR = ROOT / "config/units"
# a unit file's fields, in this order (anything else after them, sorted)
UNIT_FIELDS = ("src", "compiler", "flags", "matched", "constants", "shared", "copies", "borrows", "own")


def unit_path(target: str, src: str) -> Path:
    """config/units/<target>/<the source's path under src/>.yaml; a source outside src/ (Metrowerks' runtime, compiled
    from deps/codewarrior-ps2-r3.04's sources) by its whole path"""
    rel = Path(src).relative_to("src") if Path(src).is_relative_to("src") else Path(src)
    return UNITS_DIR / target / (str(rel) + ".yaml")


_UNIT_CACHE: dict[Path, tuple[int, dict]] = {}


def _load_unit(path: Path) -> dict:
    import yaml
    mtime = path.stat().st_mtime_ns
    cached = _UNIT_CACHE.get(path)
    if cached is None or cached[0] != mtime:
        loader = getattr(yaml, "CSafeLoader", yaml.SafeLoader)
        cached = _UNIT_CACHE[path] = (mtime, yaml.load(path.read_text(), Loader=loader) or {})
    return cached[1]


def read_unit(path: Path) -> dict:
    """a unit's file (a copy, to change and write_unit)"""
    import copy
    return copy.deepcopy(_load_unit(path))


def units(target: str) -> list[dict]:
    """the decompiled units of a target (config/units/<target>/), by source path (not to be changed: read_unit for
    that). Nothing depends on their order: each matched symbol takes its asm's place in the linker script, which is
    in address order."""
    folder = UNITS_DIR / target
    found = [_load_unit(p) for p in sorted(folder.rglob("*.yaml"))] if folder.exists() else []
    return sorted(found, key=lambda u: u["src"])


def dump_unit(unit: dict) -> str:
    """a unit's file, deterministic: fields in UNIT_FIELDS' order, lists sorted, maps sorted by key, addresses in
    hex. Independent changes to different fields or entries merge without conflicts."""
    import yaml
    def norm(v):
        if isinstance(v, dict):
            return {k: norm(v[k]) for k in sorted(v, key=mwobj.key_order)}
        if isinstance(v, list):
            return sorted(v)
        return v
    ordered = {k: norm(unit[k]) for k in UNIT_FIELDS if unit.get(k)}
    ordered |= {k: norm(unit[k]) for k in sorted(unit) if k not in UNIT_FIELDS and unit[k]}
    text = yaml.safe_dump(ordered, sort_keys=False, width=120)
    # addresses in hex (YAML reads 0x... as a number too)
    return re.sub(r"^( +[^\s-].*: )(\d+)$", lambda m: f"{m.group(1)}0x{int(m.group(2)):08X}", text, flags=re.M)


def write_unit(target: str, unit: dict) -> bool:
    """Write a unit, preserving explicit compiler selection before its first match (and a unit that only places
    constants: main's of an overlay's file, tools/auto-match.py's write_main_data)."""
    path = unit_path(target, unit["src"])
    if not unit.get("matched") and not unit.get("constants") and not unit.get("compiler"):
        if path.exists():
            path.unlink()
            return True
        return False
    text = dump_unit(unit)
    if path.exists() and path.read_text() == text:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)
    return True


def default_unit_flags(unit: dict) -> str:
    return EE_GCC_DEFAULT_FLAGS if unit.get("compiler") in EE_GCC_COMPILERS else DEFAULT_CFLAGS


def dvp_as_command() -> list[str]:
    glibc = os.environ.get("EE_GCC_GLIBC")
    loader = Path(glibc) / "ld-linux.so.2" if glibc else Path("/lib/ld-linux.so.2")
    if not loader.exists():
        raise SystemExit(f"{DVP_AS} needs a 32-bit glibc ({loader} is missing): run this from the devenv shell")
    return [str(loader), *(["--library-path", glibc] if glibc else []), str(ROOT / DVP_AS)]


VUDATA_SYMBOL = re.compile(r"^([0-9a-f]{8}) [DdT] (\S+)$", re.M)


def assemble_vu(src: Path, obj: Path) -> dict[str, bytes]:
    """Assemble a VU source with ee-dvp-as into an object of a section per DMA chain (.rodata.<name>, like the
    others' -fdata-sections): ee-dvp-as puts a source's `.text` in .vutext and its `.data` in .vudata, with its
    own overlay tables beside them, and a `.section .data` in .data. The stock linker command file places .vutext
    after .text (the chains at 0x5A2280), .vudata after .data (basky.dsm's skyStartVif1Chain) and .data in file
    order (PS2PDSRegistry.dsm's chains); a source uses one of them. Each global label starts a chain, which runs
    to the next one. Returns name -> bytes."""
    obj.parent.mkdir(parents=True, exist_ok=True)
    dvp, blob, wrapper = (obj.with_name(obj.name + ext) for ext in (".dvp.o", ".bin", ".s"))
    run([*dvp_as_command(), "-I", str(src.parent), "-o", str(dvp), str(src)])
    run([PREFIX + "objcopy", "-O", "binary", "-j", ".vutext", "-j", ".vudata", "-j", ".data", str(dvp), str(blob)])
    data = blob.read_bytes()
    nm = subprocess.run([PREFIX + "nm", "-g", "--defined-only", str(dvp)], capture_output=True, text=True, check=True)
    starts = sorted((int(a, 16), name) for a, name in VUDATA_SYMBOL.findall(nm.stdout))
    chains, lines = {}, []
    for i, (a, name) in enumerate(starts):
        end = starts[i + 1][0] if i + 1 < len(starts) else len(data)
        chains[name] = data[a:end]
        lines += [f'.section .rodata.{name}, "a"', ".balign 16", f".global {name}", f".type {name}, @object",
                  f"{name}:", f'.incbin "{blob}", {a}, {end - a}', f".size {name}, {end - a}"]
    wrapper.write_text("\n".join(lines) + "\n")
    run([PREFIX + "as", *AS_FLAGS, "-o", str(obj), str(wrapper)])
    mark_eabi64(obj)
    return chains


def ee_gcc_command(compiler: str, root: Path | None = None) -> list[str]:
    """the driver of an ee-gcc (EE_GCC_COMPILERS): a native build if the compiler has one, else the Windows one
    under wibo. Its paths are relative to the repository (to run from there), or under `root` if given (to run
    from another directory: tools/gccsim compiles in its dump folder, where the compiler writes its dumps)"""
    folder = Path("tools/compilers") / compiler
    if root is not None:
        folder = root / folder
    native = folder / "bin/ee-gcc"
    if native.is_file():
        return [str(native), "-B", f"{folder}/bin/"]
    return ["wibo", str(folder / "bin/ee-gcc.exe"), "-B", f"{folder}/lib/gcc-lib/ee/{EE_GCC_COMPILERS[compiler]}/"]


def mwcc_command(src: str, flags: list[str]) -> tuple[list[str], dict[str, str]]:
    """the Metrowerks compiler's command line for a source with a unit's flags, up to the output and source
    arguments (`-o OBJ SRC` follow), and its environment: mwccps2.exe under wibo, its paths relative to the
    repository (to run from there; tools/mwsim runs it under gdb)"""
    lang = ["-lang", "c++"] if src.endswith((".cpp", ".cp")) else []
    return ["wibo", MWCC, "-c", *MWCC_INLINE, *flags, *lang, *MWCC_FLAGS], {**os.environ, "MWCIncludes": "."}


def compile_unit(unit: dict, obj: Path, nonmatching: bool) -> None:
    obj.parent.mkdir(parents=True, exist_ok=True)
    src = unit["src"]
    compiler = unit.get("compiler")
    if compiler == VU_ASSEMBLER:
        assemble_vu(ROOT / src, obj)
        return
    defines = ["-DNONMATCHING"] if nonmatching else []
    output = str(obj.relative_to(ROOT))
    flags = shlex.split(unit.get("flags") or default_unit_flags(unit))
    if compiler in EE_GCC_COMPILERS:
        command = ee_gcc_command(compiler)
        # compiled to assembly first: the initialised small variables' sections need renaming for the assembler
        # (mwobj.gcc_small_data_asm)
        asm = obj.with_suffix(".s")
        run([*command, "-S", *flags, *EE_GCC_FLAGS, *defines, src, "-o", str(asm.relative_to(ROOT))])
        text, small_data = mwobj.gcc_small_data_asm(asm.read_text(encoding="latin-1"))
        if small_data is not None:
            asm.write_text(text, encoding="latin-1")
        run([*command, "-c", *flags, *EE_GCC_FLAGS, str(asm.relative_to(ROOT)), "-o", output])
        mwobj.prepare_gcc_object(obj, small_data)
    elif compiler:
        raise SystemExit(f"{src}: unsupported compiler {compiler}")
    else:
        command, env = mwcc_command(src, flags)
        run([*command, *defines, "-o", output, src], env=env)


_YAML_CACHE: dict[Path, tuple[int, object]] = {}


def load_yaml(path: Path):
    """a parsed YAML file, parsed again only once it changes: the per-symbol configs take seconds, and every unit
    asks for them"""
    import yaml
    mtime = path.stat().st_mtime_ns
    cached = _YAML_CACHE.get(path)
    if cached is None or cached[0] != mtime:
        loader = getattr(yaml, "CSafeLoader", yaml.SafeLoader)
        cached = _YAML_CACHE[path] = (mtime, yaml.load(path.read_text(), Loader=loader))
    return cached[1]


_ADDR_CACHE: dict[tuple, dict[str, int]] = {}


def symbol_addresses(t: dict) -> dict[str, int]:
    """name -> address, from the target's symbol_addrs files (a copy: callers add to it)"""
    paths = load_yaml(t["yaml"])["options"]["symbol_addrs_path"]
    files = [ROOT / path for path in ([paths] if isinstance(paths, str) else paths)]
    key = (t["yaml"], *((f, f.stat().st_mtime_ns if f.exists() else 0) for f in files))
    if key in _ADDR_CACHE:
        return dict(_ADDR_CACHE[key])
    out = {}
    for f in files:
        for line in f.read_text().splitlines() if f.exists() else []:
            if m := re.match(r"\s*(\S+)\s*=\s*(0x[0-9A-Fa-f]+)\s*;", line):
                out[m.group(1)] = int(m.group(2), 16)
    _ADDR_CACHE[key] = out
    return dict(out)


def asm_objects(t: dict) -> dict[int, tuple[str, str]]:
    """address -> (asm file the per-symbol config makes for it, the section it defines)"""
    cfg = load_yaml(t["yaml"])
    asm = t["asm"].relative_to(ROOT)
    out = {}
    for seg in cfg["segments"]:
        if not isinstance(seg, dict):
            continue
        for sub in seg["subsegments"]:
            if isinstance(sub, list):
                rom, kind, name = sub[:3]
                vram = seg["vram"] + rom - seg["start"]
            else:
                kind, name, vram = sub["type"], sub["name"], sub["vram"]
            if kind == "asm":
                out[vram] = (f"{asm}/{name}.s", ".text")
            elif kind in ("data", "rodata", "sdata", "sbss", "bss", "ctor"):
                out[vram] = (f"{asm}/data/{name}.{kind}.s", f".{kind}")
    return out


def copy_name(sym: str, addr: int) -> str:
    """the name of a constant's second copy, at `addr`"""
    return f"{mwobj.section_suffix(sym)}$0x{addr:08X}"  # no @ in a global: ld reads it as a symbol version


def own_name(sym: str) -> str:
    """the name an overlay's own copy of an inline function the main executable has too goes by in the overlay's
    link (main's name is main's copy there)"""
    return f"{sym}$overlay"


def overlay_copy_name(sym: str, overlay: str) -> str:
    """the name main's link gives an overlay's function that main's data points at, where main has the name at
    another address (or not at all)"""
    return f"{sym}${overlay}"


def overlay_constant_name(overlay: str, addr: int) -> str:
    """the name main's link gives an overlay's constant that main's data points at (a string of its own)"""
    return f"{overlay}$0x{addr:08X}"


def overlay_places(src: str) -> tuple[dict[str, tuple[str, int]], dict[str, tuple[str, int]]]:
    """main's unit of an overlay's file (its code weak and never placed, write_main_data in tools/auto-match.py):
    what the overlay's unit of the file places in the overlay, which the file's data in main points at. Functions,
    name -> (overlay, address), those main has no symbol at that address for: CCutsceneObject's vtable's slot 21
    is the cutscene overlay's own CEntity::FlagToDestroyWhenNextProcessed (0x890A50), not main's (0x18FB60). And
    constants, the overlay unit's key -> (overlay, address): ClothesBuilder.cpp's torsoTxdName, in main's .sdata,
    points at its string "player_torso" in CLOTHES.PM's data. Main's unit object refers to each under
    overlay_copy_name or overlay_constant_name, which main's link defines (auto_symbols)."""
    functions, constants = {}, {}
    main_addrs = symbol_addresses(TARGETS["main"])
    path = unit_path("main", src)
    mine = (read_unit(path).get("matched") or []) if path.exists() else []
    if any(MAIN_TEXT[0] <= main_addrs.get(s, 0) < MAIN_TEXT[1] for s in mine):
        return functions, constants  # (a file main has code of too: its code's calls are main's)
    for overlay, t in TARGETS.items():
        if overlay == "main" or not unit_path(overlay, src).exists():
            continue
        addrs = symbol_addresses(t)
        unit = read_unit(unit_path(overlay, src))
        for s in unit.get("matched") or []:
            a = addrs.get(s)
            if a is not None and OVERLAY_SLOT[0] <= a < OVERLAY_SLOT[1] and main_addrs.get(s) != a:
                functions[s] = (overlay, a)
        for k, a in (unit.get("constants") or {}).items():
            if OVERLAY_SLOT[0] <= a < OVERLAY_SLOT[1]:
                constants[k] = (overlay, a)
    return functions, constants


def main_overlay_copies() -> dict[str, int]:
    """overlay_copy_name and overlay_constant_name -> address, for every main unit of an overlay's file
    (overlay_places)"""
    out = {}
    for u in units("main"):
        if u.get("matched") or u.get("constants"):
            functions, constants = overlay_places(u["src"])
            out.update({overlay_copy_name(s, o): a for s, (o, a) in functions.items()})
            out.update({overlay_constant_name(o, a): a for o, a in constants.values()})
    return out


def unit_constants(unit: dict) -> dict[str, int]:
    """the unit's constants by address, their copies (tools/auto-match.py's `copies`: function -> constants the game
    has a second copy of for it) included, and an overlay's own copies of inline functions main has (`own`)"""
    constants = unit.get("constants") or {}
    copies = {
        copy_name(s.split(":")[0], a): a
        for syms in (unit.get("copies") or {}).values()
        for s, a in syms.items()
        if constants.get(s.split(":")[0]) != a
    }
    own = {own_name(s): a for s, a in (unit.get("own") or {}).items()}
    return {**constants, **copies, **own}


def resolve_unit(unit: dict, refs: dict[str, dict[int, str]]) -> dict:
    """the unit with its constants' keys (mwobj.constant_key: a relocation that refers to each, which doesn't depend
    on Metrowerks' numbering) turned into the compiled object's names for them; one load's key `function:0xOFF` becomes
    `constant:function:off`"""
    def fail(key: str):
        raise SystemExit(f"{unit['src']}: no relocation {key} in the compiled object (the code naming that constant "
                         f"changed): run tools/auto-match.py {unit['src']} again")

    def name(key: str) -> str:
        try:
            return mwobj.resolve_key(key, refs)
        except KeyError:
            fail(key)

    def load(key: str) -> str:
        try:
            found = mwobj.resolve_load(key, refs)
        except KeyError:
            fail(key)
        return name(key) if found is None else f"{found[0]}:{found[1]}:{found[2]:x}"

    out = dict(unit)
    for field in ("constants", "shared"):
        if unit.get(field):
            out[field] = {name(k): a for k, a in unit[field].items()}
    for field in ("copies", "borrows"):
        if unit.get(field):
            out[field] = {name(f): {load(k): a for k, a in m.items()} for f, m in unit[field].items()}
    return out


# Metrowerks' linker starts some variables at a multiple of 64 bytes that their object only asks 16 of (the
# game's arrays of CRenderer, gIOPAudioStatus): the bytes before one are padding, which a variable placed in front of
# it doesn't cover. A variable at a multiple of 64 is aligned to 64 so that it stays there. (Code stays at 16 at most;
# everything at its original address doesn't move either way.)
DATA_ALIGNMENT = 64


def lowest_bit_alignment(addr: int, data: bool = False) -> int:
    cap = DATA_ALIGNMENT if data else 16
    return min(cap, addr & -addr) if addr else cap


UNNAMED = re.compile(r"(D|jtbl)_[0-9A-F]{8}$")


def span_end(objects: dict, starts: list[int], by_addr: dict[int, str], addr: int, size: int,
             padded_end: bool = True) -> int:
    """where the asm files a placed variable covers end: those it spans (splat split it at its members), and in
    .bss the unnamed ones in the padding up to the next file (labels code's pointers made past an array's last
    element: m_nMusicTrackIndexHistory's at +0x10C, jpeg.cpp's gJpegStoreImage's right at its end), when that next
    file is where the variable's end aligns to, as tools/auto-match.py's constant_fits checks"""
    end = addr + size
    kind = objects.get(addr, (None, None))[1]
    if kind not in (".bss", ".sbss"):
        return end
    i = bisect.bisect_left(starts, end)
    if i == len(starts):
        return end
    align = lowest_bit_alignment(starts[i], True)
    at_end = starts[i] == end and objects[starts[i]][1] == kind and \
        UNNAMED.match(by_addr.get(starts[i], f"D_{starts[i]:08X}"))
    if (end + align - 1) & ~(align - 1) == starts[i] and not at_end:
        return end  # (its padding has none)
    gap = end
    while i < len(starts) and starts[i] < (end + DATA_ALIGNMENT - 1) & ~(DATA_ALIGNMENT - 1) and \
            objects[starts[i]][1] == kind and UNNAMED.match(by_addr.get(starts[i], f"D_{starts[i]:08X}")):
        gap = starts[i] + 1
        i += 1
    if gap == end:
        return end
    if i == len(starts):
        # nothing after them: the padding at the end of an overlay's .bss, which the link script's ALIGN(0x80) makes
        # (jpeg.cpp's gJpegLoadImage, JPEG.PM's last variable); main's .bss ends with no such alignment
        # (`padded_end`): its last file (0x88D950, after AtomicMaterialPipelines_overlay.cpp's
        # gTexturedTrianglesAlternateNormalCluster) keeps its bytes, which _overlay_load follows
        return gap if padded_end else end
    align = lowest_bit_alignment(starts[i], True)
    return gap if (end + align - 1) & ~(align - 1) == starts[i] else end


def span_names(t: dict) -> dict[int, str]:
    """address -> name, for span_end: the names files go by, and the units' constants (a file a constant takes the
    place of isn't padding another variable covers, though its asm name is D_XXXXXXXX)"""
    target = next(k for k, v in TARGETS.items() if v is t)
    addrs = symbol_addresses(t)
    by_addr = {a: n for n, a in addrs.items()}
    for unit in units(target):
        for name, a in unit_constants(unit).items():
            if UNNAMED.match(by_addr.get(a, "D_00000000")):
                by_addr[a] = name
        # nor is a variable a unit lists, whatever name the address goes by here (AtomicMaterialPipelines_overlay.cpp's
        # gSpriteQuadsAlternateUser3Cluster, right after its gSpriteQuadsAlternateXyzCluster; DefaultPipelinePS2.cpp's
        # gDefaultSkinAtomicPipeline, which symbol_addrs.overlay-refs.txt can call D_0066C42C)
        for name in unit.get("matched") or []:
            if name in addrs and UNNAMED.match(by_addr.get(addrs[name], "D_00000000")):
                by_addr[addrs[name]] = f"{name} (placed)"
    return by_addr


def prune_matched(t: dict, target: str) -> int:
    """delete the asm splat writes for symbols that units match: it's never linked"""
    addrs, objects = symbol_addresses(t), asm_objects(t)
    n = 0
    for unit in units(target):
        places = [addrs[sym] for sym in unit.get("matched") or []] + list(unit_constants(unit).values())
        for addr in places:
            asm, _ = objects[addr]
            for f in (ROOT / asm, ROOT / "build" / (asm + ".o")):
                if f.exists():
                    f.unlink()
                    n += f.suffix == ".s"
    return n


LIBRARIES_DIR = ROOT / "config/libraries"


def archive_members(path: Path):
    """(name, bytes) of every object in an ar archive (GNU's long names included)"""
    data = path.read_bytes()
    if data[:8] != b"!<arch>\n":
        raise SystemExit(f"{path}: not an ar archive")
    pos, names = 8, b""
    while pos + 60 <= len(data):
        header = data[pos:pos + 60]
        name, size = header[:16].decode().strip(), int(header[48:58].decode())
        body = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if name == "//":
            names = body
        elif name not in ("/", "/SYM64/", "__.SYMDEF"):
            if name.startswith("/") and name[1:].isdigit():
                start = int(name[1:])
                name = names[start:names.index(b"\n", start)].decode()
            yield name.rstrip("/"), body


def library_objects(target: str) -> list[tuple[str, str, Path, dict[str, int]]]:
    """the library objects linked from their archives (config/libraries/<target>/, tools/match-libraries.py):
    (archive, member, where the build extracts it, section -> address)"""
    folder = LIBRARIES_DIR / target
    out = []
    for path in sorted(folder.glob("*.yaml")) if folder.exists() else []:
        cfg = load_yaml(path)
        for member, sections in cfg["members"].items():
            obj = ROOT / "build" / target / "libraries" / path.stem / member
            out.append((cfg["archive"], member, obj, sections))
    return out


def library_alignment(addr: int, section: str, align: int) -> int:
    """a library section's alignment: at least what its address implies, as an asm file's (the game's link padded
    libkernl's klib.o's .data to 8, which asks for 1), and its object's where its address keeps that (gcc's 64 of
    tlbtrap.o's .text, past the 16 the asm's rule stops at; others at less are where the link put them)"""
    implied = lowest_bit_alignment(addr, section != ".text")
    return max(implied, align) if align and addr % align == 0 else implied


SHT_RELA = 4


def locals_first(o: mwobj.Object) -> None:
    """Put the symbol table's local symbols before its global ones and count them in its sh_info, as ELF wants and
    today's ld insists: the SDK's old gas counts its own short (cdvd011.o's gcc2_compiled.) and puts a static
    function among the globals (libc's mallocr.o's malloc_extend_top). Relocations follow their symbols."""
    for t, sh in enumerate(o.sections):
        if sh[1] != mwobj.SHT_SYMTAB:
            continue
        n = sh[5] // mwobj.SYM.size
        entries = [bytes(o.data[sh[4] + i * mwobj.SYM.size:sh[4] + (i + 1) * mwobj.SYM.size]) for i in range(n)]
        order = sorted(range(n), key=lambda i: (entries[i][12] >> 4 != 0, i))
        new = {old: i for i, old in enumerate(order)}
        for i, old in enumerate(order):
            o.data[sh[4] + i * mwobj.SYM.size:sh[4] + (i + 1) * mwobj.SYM.size] = entries[old]
        sh[7] = sum(e[12] >> 4 == 0 for e in entries)
        for rel in o.sections:
            if rel[1] in (mwobj.SHT_REL, SHT_RELA) and rel[6] == t:
                size = 8 if rel[1] == mwobj.SHT_REL else 12
                for k in range(rel[5] // size):
                    at = rel[4] + k * size + 4
                    info, = struct.unpack_from("<I", o.data, at)
                    struct.pack_into("<I", o.data, at, new[info >> 8] << 8 | info & 0xFF)


def extract_libraries(target: str) -> list[tuple[Path, dict[str, tuple[int, int, int]]]]:
    """Extract the target's library objects from their archives, each section aligned for its address
    (library_alignment), with the asm's names (prepare_library). Returns (object, section -> (address, size,
    alignment))."""
    t = TARGETS[target]
    members: dict[str, dict[str, bytes]] = {}

    def extract(obj: Path, data: bytes, sections: dict[str, int]) -> tuple[Path, dict[str, tuple[int, int, int]]]:
        obj.parent.mkdir(parents=True, exist_ok=True)
        obj.write_bytes(data)
        o = mwobj.Object(obj)
        locals_first(o)
        placed = {}
        for i, sh in enumerate(o.sections):
            if i and (name := o.section_name(i)) in sections:
                sh[8] = library_alignment(sections[name], name, sh[8])
                placed[name] = (sections[name], sh[5], sh[8])
        o.save()
        prepare_library(obj, placed, t)
        return obj, placed

    jobs = []
    for archive, member, obj, sections in library_objects(target):
        if archive not in members:
            members[archive] = dict(archive_members(ROOT / archive))
        if member not in members[archive]:
            raise SystemExit(f"{archive} has no {member} (config/libraries/{target}/)")
        jobs.append((obj, members[archive][member], sections))
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        return list(pool.map(lambda j: extract(*j), jobs))


def library_runs(t: dict, placed: list[tuple[int, int, int, str, object]]) -> tuple[list, list]:
    """Group placed library sections, (address, size, alignment, section, tag), into runs: sections of a kind (code,
    data, .bss) back to back (up to the next one's alignment), which take the place of the asm files they cover
    together (a file can straddle two objects' sections: a library's __ps2_libinfo__ after the one before's data).
    A run starts where an asm file does and ends where one does, up to its alignment. Returns ([(start, [tags],
    covered asm addresses)], [(tag, why)])."""
    def kind(section: str) -> str:
        return {".text": "code", ".bss": "bss"}.get(section, "data")
    objects = asm_objects(t)
    starts = sorted(objects)
    runs, problems = [], []
    for p in sorted(placed, key=lambda p: p[0]):
        if runs and runs[-1][1] > p[0]:
            problems.append((p[4], f"0x{p[0]:08X} overlaps the section before"))
            continue
        if runs:
            end = runs[-1][1]
            gap = bisect.bisect_left(starts, end) == bisect.bisect_left(starts, p[0])  # no asm file in between
            if (end + p[2] - 1) & -p[2] == p[0] and gap and kind(runs[-1][2][-1][3]) == kind(p[3]):
                runs[-1][1] = p[0] + p[1]
                runs[-1][2].append(p)
                continue
        runs.append([p[0], p[0] + p[1], [p]])
    out = []
    for start, end, members in runs:
        i, j = bisect.bisect_left(starts, start), bisect.bisect_left(starts, end)
        data = objects.get(start, (None, ".text"))[1] != ".text"
        if start not in objects:
            problems.append((members[0][4], f"0x{start:08X}: no asm file starts there"))
            continue
        if any((objects[a][1] == ".text") != (not data) for a in starts[i:j]):
            problems.append((members[0][4], f"0x{start:08X}: covers asm of another kind"))
            continue
        if j < len(starts):
            align = lowest_bit_alignment(starts[j], data)
            if (end + align - 1) & -align != starts[j]:
                problems.append((members[-1][4], f"0x{end:08X}: ends inside 0x{starts[j - 1]:08X}'s asm file"))
                continue
        out.append((start, [p[4] for p in members], starts[i:j]))
    return out, problems


def placed_libraries(t: dict, libs: list[tuple[Path, dict[str, tuple[int, int, int]]]]) -> list:
    """library_runs of the extracted objects' sections, tagged (object, section); a problem stops the build"""
    placed = [(a, size, align, s, (obj, s)) for obj, sections in libs for s, (a, size, align) in sections.items()]
    runs, problems = library_runs(t, placed)
    if problems:
        (obj, s), why = problems[0]
        raise SystemExit(f"{obj.relative_to(ROOT)}({s}): {why} (tools/match-libraries.py)")
    return runs


def prepare_library(obj: Path, sections: dict[str, tuple[int, int, int]], t: dict) -> None:
    """Give the object the names the asm files it replaces have (code still in asm refers to them): a global at each
    covered file's address that the object doesn't define there under that name (a static of its, or our own
    name for it)."""
    addrs = symbol_addresses(t)
    by_addr = {a: n for n, a in addrs.items()}
    objects = asm_objects(t)
    starts = sorted(objects)
    o = mwobj.Object(obj)
    exported = set()
    index = {o.section_name(i): i for i in range(1, o.shnum)}
    for _, name, info, shndx, off in o.symbols():
        if info >> 4 in (mwobj.STB_GLOBAL, mwobj.STB_WEAK) and shndx:
            exported.add(name)
    aliases = []
    for s, (a, size, _) in sections.items():
        if s not in index:
            continue
        for b in starts[bisect.bisect_left(starts, a):bisect.bisect_left(starts, a + size)]:
            code = objects[b][1] == ".text"
            label = by_addr.get(b, f"func_{b:08X}" if code else f"D_{b:08X}")
            if label not in exported:
                aliases.append(f"{label}={s}:{b - a},global,{'function' if code else 'object'}")
    if aliases:
        run([PREFIX + "objcopy", *[f for x in aliases for f in ("--add-symbol", x)], str(obj)])


def link_libraries(script: str, t: dict, runs: list) -> str:
    """Put each run of library sections (placed_libraries) in place of the asm files it covers: where the first one's
    own section is (an overlay's script lists every file in each output section)."""
    objects = asm_objects(t)
    lines = script.splitlines(keepends=True)
    where: dict[str, list[tuple[int, str]]] = {}
    for n, line in enumerate(lines):
        if m := re.match(r"^\s*build/([^\n]+?)\.o\((\.\w+)\);\n", line):
            where.setdefault(m.group(1), []).append((n, m.group(2)))
    for start, tags, covered in runs:
        first = next((n for n, section in where.get(objects[start][0], []) if section == objects[start][1]), None)
        if first is None:
            raise SystemExit(f"0x{start:08X}: its asm isn't in the linker script")
        for a in covered:
            for n, _ in where.pop(objects[a][0], []):
                lines[n] = ""
        lines[first] = "".join(f"        {obj.relative_to(ROOT)}({s});\n" for obj, s in tags)
    return "".join(lines)


def prune_libraries(t: dict, runs: list) -> int:
    """delete the asm splat writes for what the library objects take the place of (link_libraries)"""
    objects = asm_objects(t)
    n = 0
    for _, _, covered in runs:
        for a in covered:
            asm = objects[a][0]
            for f in (ROOT / asm, ROOT / "build" / (asm + ".o")):
                if f.exists():
                    f.unlink()
                    n += f.suffix == ".s"
    return n


def header_sources(t: dict) -> list[Path]:
    """the generated headers (tools/gen-headers.py) that take the place of the config's databin segments"""
    return sorted((t["asm"] / "headers").glob("*.s"))


def prune_header_wrappers(t: dict) -> None:
    """splat writes an .incbin of the original bytes for each header (a databin segment); the generated header
    replaces it, so neither it nor its .bin is kept"""
    for src in header_sources(t):
        (t["asm"] / "data" / src.name).unlink(missing_ok=True)
        for blob in (ROOT / "assets").glob(f"{src.stem}.*"):
            blob.unlink()


def link_headers(script: str, t: dict) -> str:
    for src in header_sources(t):
        generated = f"build/{src.relative_to(ROOT)}.o("
        wrapper = f"build/{(t['asm'] / 'data' / src.name).relative_to(ROOT)}.o("
        if wrapper not in script:
            raise SystemExit(f"{src.relative_to(ROOT)}: the linker script has no {wrapper[:-1]} to replace")
        script = script.replace(wrapper, generated)
    return script


def link_units(script: str, t: dict, unit_objs: list[tuple[dict, Path, dict]], nonmatching: bool,
               covering: set[str] | None = None) -> str:
    """Put each unit's symbols in place of their asm in the linker script: the matched ones (all of them in the
    non-matching build), each from its own section of the unit's object (mwobj.split_sections). `covering` collects
    the asm files a placed symbol covers after its own (the matching build's)."""
    covering = set() if covering is None else covering
    addrs, objects = symbol_addresses(t), asm_objects(t)
    starts = sorted(objects)
    by_addr = span_names(t)
    # Keep object placements in script order and index them by object. Each
    # placement owns its leading whitespace, as in the generated linker script.
    fragments = []
    placements = {}
    cursor = 0
    for match in re.finditer(r"^(\s*)build/([^\n]+?)\.o\((\.\w+)\);\n", script, re.M):
        fragments.append(script[cursor:match.start()])
        index = len(fragments)
        indent, asm, section = match.groups()
        placements.setdefault(asm, []).append((section, index, indent))
        fragments.append(match.group())
        cursor = match.end()
    fragments.append(script[cursor:])
    for unit, obj, sections in unit_objs:
        rel = obj.relative_to(ROOT)
        placed = sections if nonmatching else {s: sections[s] for s in unit.get("matched") or []}
        constants = unit_constants(unit)
        # what may cover the asm files after its own: constants and the symbols the unit matches (a variable listed
        # by hand, whose members code reaches, was split there by the analysis); not the non-matching build's others
        spanning = set(constants) | set(unit.get("matched") or [])
        section_sizes = mwobj.section_sizes(obj)
        if missing := [s for s in constants if s not in sections]:
            raise SystemExit(f"{unit['src']}: doesn't define {', '.join(missing[:3])}: the source changed since "
                             f"tools/auto-match.py matched it; run it again")
        placed = {**placed, **{s: sections[s] for s in constants}}
        last_by_kind = {}
        for sym, section in placed.items():
            if sym not in sections:
                raise SystemExit(f"{unit['src']}: doesn't define {sym}")
            if sym in constants:
                addrs[sym] = constants[sym]
            if sym not in addrs:
                if nonmatching:
                    continue  # placed after the unit's others, below
                raise SystemExit(f"{unit['src']}: {sym} has no address: name it in config/symbol_addrs.txt")
            asm, own = objects.get(addrs[sym], (None, None))
            if asm is None:
                if nonmatching:
                    continue
                raise SystemExit(f"{unit['src']}: 0x{addrs[sym]:08X} ({sym}) isn't the start of an asm file")
            entries = placements.get(asm, [])
            entry = next((entry for entry in entries if entry[0] == own), None)
            if entry is None and nonmatching:
                continue  # an inline function another unit's copy already took the place of
            if entry is None:
                raise SystemExit(f"{unit['src']}: {asm} ({sym}) isn't in the linker script")
            _, index, indent = entry
            # Drop the asm object from all sections so ld only loads the compiled unit.
            for _, other, _ in placements.pop(asm):
                fragments[other] = ""
            fragments[index] = f"{indent}{rel}({section});\n"
            # the asm files a variable covers after its first (splat split it at its members): prepare_unit gives
            # their labels to the offsets in it
            if sym in spanning:
                end = span_end(objects, starts, by_addr, addrs[sym], section_sizes[section], t is not TARGETS["main"])
                i = bisect.bisect_right(starts, addrs[sym])
                while i < len(starts) and starts[i] < end:
                    covered, _ = objects[starts[i]]
                    for _, other, _ in placements.pop(covered, []):
                        fragments[other] = ""
                    if not nonmatching:
                        covering.add(covered)
                    i += 1
            if nonmatching:
                kind = section.split(".")[1]
                last_by_kind[kind] = max(last_by_kind.get(kind, index), index)
        if nonmatching:
            # what the unit defines that the game doesn't have at an address of its own: after its last placed
            # symbol of the same kind (anything of a kind with none placed is left out)
            for kind, index in last_by_kind.items():
                fragments[index] += f"        {rel}(.{kind}.*);\n"
    return "".join(fragments)


def prepare_unit(unit: dict, obj: Path, t: dict, nonmatching: bool) -> tuple[dict, dict[str, str]]:
    """Split the compiled object into a section per symbol. In the matching build, give each matched symbol the
    alignment of its original address and weaken the rest, which the asm still defines. Returns the unit with its
    constants under the object's names (resolve_unit), and symbol -> section."""
    if unit.get("compiler") == VU_ASSEMBLER:
        # (assemble_vu: a section per chain, no relocations, nothing else defined)
        sections = {s.removeprefix(".rodata."): s for s in mwobj.section_sizes(obj) if s.startswith(".rodata.")}
        if not nonmatching:
            addrs = symbol_addresses(t)
            mwobj.set_alignment(obj, {sections[s]: lowest_bit_alignment(addrs[s], True)
                                      for s in unit.get("matched") or [] if s in sections and s in addrs})
        return unit, sections
    mwobj.rename_symbols(obj)  # template instances' names (mwobj.linker_name)
    # the config names numbered constants by a relocation to each: resolved before anything here redirects relocations
    unit = resolve_unit(unit, mwobj.relocation_map(obj))
    sections = mwobj.split_sections(obj)
    mwobj.weaken_inline_copies(obj)
    # an overlay's own copies of inline functions the main executable has too (CLink::Insert: tools/auto-match.py's
    # `own`, placed by the unit listing them): every unit of the overlay calls the overlay's, under a name of its own
    # (main's name is main's copy in the overlay's link)
    target = next(k for k, v in TARGETS.items() if v is t)
    own = {s: own_name(s) for u in units(target) for s in u.get("own") or {} if s in sections}
    if own:
        mwobj.rename_symbols(obj, own)
        sections.update({own[s]: sections.pop(s) for s in own})
    if target == "main":
        # main's unit of an overlay's file: its data points at the overlay's functions and strings (overlay_places)
        functions, constants = overlay_places(unit["src"])
        theirs = {s: overlay_copy_name(s, o) for s, (o, _) in functions.items()}
        if theirs:
            mwobj.rename_symbols(obj, theirs)
            sections.update({theirs[s]: sections.pop(s) for s in theirs if s in sections})
        if constants:
            refs = mwobj.relocation_map(obj)
            literals = {}
            for key, (o, a) in constants.items():
                try:
                    sym = mwobj.resolve_key(key, refs)
                except KeyError:
                    continue  # (what refers to it isn't in main's object)
                if sym not in (unit.get("constants") or {}):
                    literals[sym] = overlay_constant_name(o, a)
            mwobj.externalize(obj, literals)
    addrs = symbol_addresses(t)
    # constants the game has a second copy of for one function (two copies of a float the compiler pools into
    # one): a copy of the constant in a section of its own, which that function's relocations go to
    # (a key constant:function:offset is one load's copy: the same literal loaded from two addresses in a function,
    # or in a static function it calls)
    # one load's borrow (a key constant:function:offset) first: the function's other loads of it may be a copy's
    by_addr_ = {a: n for n, a in addrs.items()}
    for f, syms in (unit.get("borrows") or {}).items():
        for key, a in syms.items():
            if ":" in key:
                s, fn, off = key.split(":")
                if fn in sections:
                    mwobj.externalize(obj, {s: by_addr_.get(a, f"D_{a:08X}")}, sections[fn], int(off, 16))
    copies = []
    for f, syms in (unit.get("copies") or {}).items():
        for key, a in syms.items():
            s, fn, off = (key.split(":") + [f, None])[:3] if ":" in key else (key, f, None)
            if s in sections and fn in sections:
                copies.append((s, fn, a, None if off is None else int(off, 16)))
    if copies:
        data = mwobj.data_symbols(obj)
        canonical = unit.get("constants") or {}
        args = []
        for n, (s, a) in enumerate(sorted({(s, a) for s, _, a, _ in copies})):
            section = sections[s]
            if canonical.get(s) != a:
                blob = obj.with_name(f"{obj.name}.copy{n}.bin")
                blob.write_bytes(data[s][2])
                section = f"{section}.copy{n}"
                args += ["--add-section", f"{section}={blob}",
                         "--set-section-flags", f"{section}=alloc,load,readonly,data,contents"]
                sections[copy_name(s, a)] = section
            # A per-load override to the canonical address uses an alias in its existing section.
            # The different name keeps the later function-wide override from rewriting that load.
            args += ["--add-symbol", f"{copy_name(s, a)}={section}:0,global,object"]
        run([PREFIX + "objcopy", *args, str(obj)])
        for s, f, a, off in sorted(copies, key=lambda c: c[3] is None):  # one load's before a function's
            mwobj.retarget(obj, s, copy_name(s, a), sections[f], off)
    constants = unit_constants(unit)
    # the asm file a constant replaces named it D_XXXXXXXX (or as config/symbol_addrs*.txt says), which code still
    # in asm refers to: the unit's object gets that name for it too
    by_addr = {a: n for n, a in addrs.items()}
    def asm_name(s: str, a: int) -> str:
        is_code = sections[s].startswith(".text")
        return f"{by_addr.get(a, f'func_{a:08X}' if is_code else f'D_{a:08X}')}={sections[s]}:0,global," + \
            ("function" if is_code else "object")
    # A compiler-exported symbol with the retail name already supplies that name.
    # Local symbols still need a global alias for references from assembly.
    exported = {name for _, name, info, index, _ in mwobj.Object(obj).symbols()
                if index and info >> 4 in (mwobj.STB_GLOBAL, mwobj.STB_WEAK)}
    aliases = [asm_name(s, a) for s, a in constants.items()
               if s in sections and not (s in exported and by_addr.get(a) == s)]
    # a variable splat split at its members covers the asm files after its first: their names, at their offsets
    # (a constant's, or a matched symbol's: tools/build.py link_units drops those files, as it does a constant's)
    sizes = mwobj.section_sizes(obj)
    objects = asm_objects(t)
    starts = sorted(objects)
    spanning = dict(constants)
    spanning.update({s_: addrs[s_] for s_ in unit.get("matched") or [] if s_ in addrs and s_ not in spanning})
    named = span_names(t)
    for s_, a in spanning.items():
        if s_ not in sections:
            continue
        i = bisect.bisect_right(starts, a)
        end = span_end(objects, starts, named, a, sizes.get(sections[s_], 0), t is not TARGETS["main"])
        while i < len(starts) and starts[i] < end:
            b = starts[i]
            label = by_addr.get(b, f'D_{b:08X}')
            if label not in exported:  # (the object's own global of that name is the label)
                aliases.append(f"{label}={sections[s_]}:{b - a},global,object")
            i += 1
    if aliases:
        run([PREFIX + "objcopy", *[f for a in aliases for f in ("--add-symbol", a)], str(obj)])
    # literals the linker merged with another file's (tools/auto-match.py's shared constants): that file places
    # them under the asm's name for the address, which this file's references go to
    # (first those one function uses where the file has the constant elsewhere: the rest go to the file's)
    for f, syms in (unit.get("borrows") or {}).items():
        for key, a in syms.items():
            if ":" not in key and f in sections:
                mwobj.externalize(obj, {key: by_addr.get(a, f"D_{a:08X}")}, sections[f])
    if shared := unit.get("shared"):
        mwobj.externalize(obj, {s: by_addr.get(a, f"D_{a:08X}") for s, a in shared.items()})
    if nonmatching:
        mwobj.raise_data_alignment(obj)
        return unit, sections
    matched = set(unit.get("matched") or [])
    def is_data(section: str) -> bool:
        return not section.startswith((".text", ".init"))
    alignment = {sections[s]: lowest_bit_alignment(addrs[s], is_data(sections[s]))
                 for s in matched if s in sections and s in addrs}
    alignment |= {sections[s]: lowest_bit_alignment(a, is_data(sections[s])) for s, a in constants.items()
                  if s in sections}
    mwobj.set_alignment(obj, alignment)
    mwobj.weaken(obj, set(sections) - matched)
    # an inline copy or template instance this unit places: every other unit using it has a weak copy, in a section
    # that isn't placed (discarded), so this one has to be the definition the linker takes
    mwobj.strengthen(obj, matched | set(constants))  # inline functions' strings (@STRING@...) too
    if target == "main":
        # The retained constructor table references these compiler-local functions from a different object.
        startup = sorted(s for s in matched if sections[s].startswith(".init."))
        if startup:
            run([PREFIX + "objcopy", *[arg for s in startup for arg in ("--globalize-symbol", s)], str(obj)])
    # a file's static variable the unit lists by its name (config/symbol_addrs.txt names it): code still in asm
    # refers to it by that name
    statics = sorted(s for s in matched if s in sections and s not in exported and not sections[s].startswith(".text")
                     and s in addrs and s not in constants)  # (a constant's has its asm name already)
    if statics:
        run([PREFIX + "objcopy", *[arg for s in statics for arg in ("--globalize-symbol", s)], str(obj)])
    return unit, sections


def build(name: str, t: dict, split: bool, analyze: bool, nonmatching: bool = False) -> bool:
    if analyze:
        print(f"[{name}] splat (analysis)")
        run(["splat", "split", str(t["analysis"])])
        run([sys.executable, str(ROOT / "tools/gen-split.py"), str(t["analysis"]), str(t["yaml"])])
    if split or analyze:
        print(f"[{name}] splat")
        run(["splat", "split", str(t["yaml"])])
        if n := prune_matched(t, name):
            print(f"[{name}] removed the asm of {n} matched symbol(s)")
        if n := prune_libraries(t, placed_libraries(t, extract_libraries(name))):
            print(f"[{name}] removed the asm of {n} symbol(s) linked from library archives")
        prune_header_wrappers(t)

    sources = sorted(t["asm"].rglob("*.s"))
    known = json.loads(OBJECTS_MANIFEST.read_text()) if OBJECTS_MANIFEST.exists() else {}
    # splat's linker script names objects as build/<path of .s>.o
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        jobs = [pool.submit(assemble, s, ROOT / "build" / (str(s.relative_to(ROOT)) + ".o"), known) for s in sources]
        results = [j.result() for j in jobs]
    built = sum(r[2] for r in results)
    print(f"[{name}] assembled {built} of {len(sources)} files (the rest unchanged)")
    if built:
        known.update({rel: key for rel, key, _ in results})
        OBJECTS_MANIFEST.parent.mkdir(parents=True, exist_ok=True)
        OBJECTS_MANIFEST.write_text(json.dumps(known, sort_keys=True))

    # decompiled units replace the asm of their functions
    out_dir = t["build"] / "nonmatching" if nonmatching else t["build"]
    out_dir.mkdir(parents=True, exist_ok=True)
    def unit_object(unit: dict) -> tuple[dict, Path, dict]:
        # (an overlay's objects apart from main's: the same file can be a unit of both, prepared differently)
        obj = (ROOT / "build" / ("nonmatching" if nonmatching else "") / ("" if name == "main" else name) /
               (unit["src"] + ".o")).resolve()
        compile_unit(unit, obj, nonmatching)
        resolved, sections = prepare_unit(unit, obj, t, nonmatching)
        return resolved, obj, sections

    # each compile is its own process (the compiler under wibo): all of them at once, in the units' order
    todo = [u for u in units(name) if nonmatching or u.get("matched") or u.get("constants")]
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        unit_objs = list(pool.map(unit_object, todo))
    if unit_objs:
        print(f"[{name}] compiled {len(unit_objs)} unit(s)")

    ld = t["linker"] / t["ld"]
    script = ld.read_text()
    # overlays take _gp from the main executable
    script = re.sub(r"^(\s*)_gp = 0x[0-9A-Fa-f]+;", rf"\1_gp = {t['gp']};" if t["gp"] else "", script, flags=re.M)
    for fixed, expr in t.get("vram", []):
        script, n = re.subn(rf"^(\s*\.\w+) 0x{fixed:X} :", rf"\1 {expr} :", script, flags=re.M)
        assert n == 1, f"{ld}: no section at 0x{fixed:X}"
    script = link_headers(script, t)
    if name == "main":
        # Main's text ends on a 0x80 boundary before the VU data.
        script = script.replace("        text_TEXT_END = .;", "        . = ALIGN(0x80);\n        text_TEXT_END = .;")
    else:
        # an overlay's code, initialised data and .bss each end padded to 0x80 (all eight's): the asm's last file has
        # the padding, a unit's object in its place doesn't
        script = re.sub(rf"^(\s*)({re.escape(name)}_(TEXT|DATA|BSS)_END = \.;)", r"\1. = ALIGN(0x80);\n\1\2", script,
                        flags=re.M)
        # The initializer code follows read-only data aligned to 0x80. Apply this before replacing its asm.
        addrs, objects = symbol_addresses(t), asm_objects(t)
        placed_inits = {
            addrs[s] for unit, _, sections in unit_objs for s in unit.get("matched", [])
            if sections[s].startswith(".init.")
        }
        ctor_asm = t["asm"] / "data/ctors.ctor.s"
        first_init = min(placed_inits, default=None)
        if ctor_asm.exists() and (m := re.search(r"\.word (\S+)", ctor_asm.read_text())):
            first_init = addrs.get(m[1], first_init)
            if d := re.fullmatch(r"D_([0-9A-F]{8})", m[1]):
                first_init = int(d[1], 16)
        asm, _ = objects.get(first_init, (None, None))
        if asm:
            script = re.sub(rf"^(\s*)(build/{re.escape(asm)}\.o\()", r"\1. = ALIGN(0x80);\n\1\2", script,
                            count=1, flags=re.M)
        if placed_inits:
            # Compiled .init sections can omit the padding immediately before the constructor table.
            ctor_start = min(addr for addr, (_, section) in objects.items() if section == ".ctor")
            align = lowest_bit_alignment(ctor_start)
            script = script.replace(f"        {name}_RODATA_END = .;",
                                    f"        . = ALIGN({align});\n        {name}_RODATA_END = .;")
    covering: set[str] = set()
    script = link_units(script, t, unit_objs, nonmatching, covering)
    if libraries := extract_libraries(name):
        script = link_libraries(script, t, placed_libraries(t, libraries))
        print(f"[{name}] linked {len(libraries)} object(s) from library archives")
    if (split or analyze) and not nonmatching:
        # the asm a placed variable covers after its own file is never linked either (tools/progress.py counts a
        # missing file after a placed one as part of it)
        for asm in covering:
            for f in (ROOT / asm, ROOT / "build" / (asm + ".o")):
                f.unlink(missing_ok=True)
    patched = out_dir / (t["ld"] + ".patched")
    patched.write_text(script)

    elf = out_dir / (t["out"] + ".elf")
    out = out_dir / t["out"]
    print(f"[{name}] linking")
    auto = t["build"] / "auto_symbols.ld"
    auto_symbols(t["linker"], auto, t["aliases"], name == "main")
    ld_extra = t["ld_extra"]
    if nonmatching:
        # overlays link against the non-matching main executable
        ld_extra = [str(ROOT / "build/main/nonmatching/SLES_525.41.elf") if x.endswith("SLES_525.41.elf") else x
                    for x in ld_extra]
    if "--just-symbols" in ld_extra:
        i = ld_extra.index("--just-symbols") + 1
        ld_extra = [*ld_extra[:i], str(main_symbols_for_overlays(Path(ld_extra[i]), out_dir)), *ld_extra[i + 1:]]
    # the headers' sizes (tools/gen-headers.py)
    header_syms = t["linker"] / "header_symbols.ld"
    ld_extra = [*ld_extra, *(["-T", str(header_syms)] if header_syms.exists() else [])]
    run([PREFIX + "ld", "-EL", "-m", "elf32ltsmip", "-T", str(patched), *ld_extra, "-T", str(auto),
         "-Map", str(out_dir / (t["out"] + ".map")), "--no-check-sections", "-o", str(elf)])
    run([PREFIX + "objcopy", "-O", "binary", str(elf), str(out)])

    if nonmatching:
        print(f"[{name}] built {out.relative_to(ROOT)} (non-matching build: not compared)")
        return True

    if name == "main":
        export_symbols(elf, t["build"] / "main_symbols.txt")

    got = out.read_bytes()
    sha1 = hashlib.sha1(got).hexdigest()
    if not t["original"].exists():
        # no game files (pipelines): check against the sha1 the config records
        import yaml
        want_sha1 = load_yaml(t["yaml"])["sha1"]
        if sha1 == want_sha1:
            print(f"[{name}] OK  {out.relative_to(ROOT)} matches ({sha1}, no original to compare: sha1 only)")
            return True
        print(f"[{name}] MISMATCH  sha1 {sha1}, want {want_sha1} (no original here to find the first difference)")
        return False
    want = t["original"].read_bytes()
    if got == want:
        print(f"[{name}] OK  {out.relative_to(ROOT)} matches ({sha1})")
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
