#!/usr/bin/env python3
"""Packs what a build needs into build/gtasa-ps2-buildtools.zip, for pipelines: the compilers and the parts of the PS2
SDK the build and the tools use. No game files.

    python tools/package-deps.py

Unzip it in the repository's root. Its sha256 is written to tools/deps-zip.sha256, which pipelines check the public
copy against: commit it with the upload of a new zip. The zip is reproducible (sorted entries, fixed timestamps):
the same files always give the same sha256.
"""
import hashlib
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "build/gtasa-ps2-buildtools.zip"
SHA256 = ROOT / "tools/deps-zip.sha256"
SDK = "deps/sdk-3.0.3/rtlibs"
GCC_LIB = f"{SDK}/ee/gcc/lib/gcc-lib/ee/3.2-ee-040921"
# Release 3.0 (2003), whose libraries are the game's: tools/build.py links their objects (config/libraries/)
SDK30 = "deps/sdk-3.0/ee"
PATHS = [
    # the game's compiler (docs/compiler.md) and RenderWare's, from decomp.me's archives (tools/fetch-compilers.py)
    "tools/compilers/mwcps2-3.0b52-030722",
    "tools/compilers/ee-gcc2.95.3-136",
    # the PS2 SDK 3.0.3 (July 2005): headers and libraries of the EE and IOP, the IOP modules, and newlib and
    # libgcc's (tools/match-sdk.py names the game's library functions from these)
    f"{SDK}/common/include",
    f"{SDK}/ee/include",
    f"{SDK}/ee/lib",
    f"{SDK}/ee/modules",
    f"{SDK}/iop/include",
    f"{SDK}/iop/lib",
    f"{SDK}/iop/modules",
    f"{SDK}/ee/gcc/ee/include",
    f"{SDK}/ee/gcc/ee/lib",
    # Sony's VU assembler (GNU as 2.12 for the dvp target, a 32-bit Linux executable): it builds the VU microcode
    # sources (src/**/*.dsm; tools/build.py runs it through the 32-bit glibc's loader, so it needs no execute bit)
    f"{SDK}/ee/gcc/bin/ee-dvp-as",
    f"{GCC_LIB}/include",
    f"{GCC_LIB}/libgcc.a",
    f"{GCC_LIB}/crti.o",
    f"{GCC_LIB}/crtn.o",
    f"{GCC_LIB}/crtbegin.o",
    f"{GCC_LIB}/crtend.o",
    # the PS2 SDK 3.0's EE libraries, newlib's and libgcc's (and its soft-float one, which tools/match-libraries.py
    # also looks in), whose objects the game links as they shipped (config/libraries/)
    f"{SDK30}/lib",
    f"{SDK30}/gcc/ee/lib",
    f"{SDK30}/gcc/lib/gcc-lib/ee/2.96-ee-001003-1",
    # Metrowerks' Standard Library and C++ runtime from CodeWarrior for PS2 R3.04 (archive.org's ps2_sdks,
    # CodeWarrior_for_PS2_3.04_MPTP1.zip: its installer's PS2_Support), which the game's std::vector comes from
    "deps/codewarrior-ps2-r3.04/PS2_Support",
]
FIXED_TIME = (1980, 1, 1, 0, 0, 0)


def main() -> None:
    files = []
    for path in PATHS:
        p = ROOT / path
        if not p.exists():
            sys.exit(f"{path} is missing (tools/fetch-compilers.py, README.md's \"Sony's SDK\")")
        files += [p] if p.is_file() else [f for f in p.rglob("*") if f.is_file()]
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(OUTPUT, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(files):
            info = zipfile.ZipInfo(str(f.relative_to(ROOT)), FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (0o755 if f.suffix.lower() in (".exe", ".dll") else 0o644) << 16
            z.writestr(info, f.read_bytes(), compresslevel=9)
    digest = hashlib.sha256(OUTPUT.read_bytes()).hexdigest()
    SHA256.write_text(digest + "\n")
    print(f"{OUTPUT.relative_to(ROOT)}: {len(files)} files, {OUTPUT.stat().st_size / 1e6:.1f} MB, sha256 {digest}")


if __name__ == "__main__":
    main()
