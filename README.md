# GTA San Andreas (PS2, SLES-52541) — matching decompilation

A byte-matching decompilation of the PAL release (`SLES_525.41`, `SYSTEM.CNF` version 1.03), for research.

The game builds as the original was built: every source compiled (Metrowerks CodeWarrior for PS2 for the game,
ee-gcc for RenderWare and the PS2 driver code, Sony's VU assembler for the microcode), the SDK libraries' objects
taken from their archives as they shipped, and one whole-object link by Metrowerks' linker with CodeWarrior's stock
PS2 linker command file. The nine files it writes are the shipped ones byte for byte:

| File | Functions | Status |
|---|---|---|
| `SLES_525.41` | 11,046 | matching |
| 8 overlays (`*.PM`) | 720 | all matching |

(the game's own functions; the libraries linked as shipped aren't counted). See [docs/layout.md](docs/layout.md) for
what's in the executables, [docs/compiler.md](docs/compiler.md) for how the compilers were identified, and
[CONTRIBUTING.md](CONTRIBUTING.md) for working on it.

## Setup

Needs Nix with [devenv](https://devenv.sh) (`direnv allow` with direnv). The shell provides GNU make, GNU binutils
for MIPS (`mips64el-unknown-linux-gnuabi64-*`), `wibo` (runs the Windows compilers) and Python for the tools.

### Build tools

The compilers (Metrowerks for the game, ee-gcc 2.95.3 for RenderWare), the parts of the PS2 SDK the build uses and
Metrowerks' Standard Library and runtime are packed in `gtasa-ps2-buildtools.zip` (`python tools/package-deps.py`,
reproducible; its sha256 is in `tools/deps-zip.sha256`). Unzip it in the repository's root, and fetch the MPEG
overlay's two older compilers:

    curl -fLo build/gtasa-ps2-buildtools.zip "https://gtasa.alma.mu/gtasa-ps2-buildtools.zip?v=$(cut -c1-16 tools/deps-zip.sha256)"
    echo "$(cat tools/deps-zip.sha256)  build/gtasa-ps2-buildtools.zip" | sha256sum --check && unzip -o build/gtasa-ps2-buildtools.zip
    python tools/fetch-compilers.py ee-gcc2.9-991111 ee-gcc2.9-991111-01-dtls13010

When a new zip is uploaded, commit its `tools/deps-zip.sha256` with it.

### The game

The build needs no game files. The tools that compare with the original (`tools/elfdiff.py`, the compiler-research
tools) need the disc extracted into `iso/` (never committed):

    7zz x -oiso SLES-52541.iso

## Building

    make -j check     # build/SLES_525.41 and build/*.PM, checked against the shipped files' sha1s: nine OK
    make -j elf       # the same link with its symbols and link map, in build/elf/

The Makefile's inputs are under `link/`: the linker command file, each link's objects in the original's order
(`objects.mk`), the sources' compilers and flags (`flags.mk`) and the few names no object defines (`absolute.s`).
CI (`.github/workflows/build.yml`) runs `make -j check` from the build tools' zip on every push.

### Source tree

`src/Game` and `src/RenderWare` started as the PC version's matching decompilation (gtasa-pc-matching, commit
`aa073d60a`), the same codebase the PS2 game was built from, and are now the PS2's: PS2 differences are made in place,
not behind `#ifdef GTA_PS2`, and PC-only code (Direct3D, DirectInput, Win32) is removed. Game code is compiled with
Metrowerks CodeWarrior for PS2 3.0 build 52, `-O4,p` by default (docs/compiler.md), with `include/ps2_prefix.h`
prefixed onto every file: it maps the MSVC extensions the PC sources use (`__int64`, `__forceinline`, calling
conventions), with plain `char` unsigned and C++ exceptions off as the game was built. The VU microcode is `.dsm`
sources next to the code that uploads it.

### Progress

`make elf && python tools/progress.py` shows how much code and data the game's sources build, from the link map and
`link/objects.mk`. `--decompilationl FILE` writes it in [decompilati.onl](https://decompilati.onl)'s format: CI's
build job writes that report from the link it just checked, and `.github/workflows/progress.yml` posts it there after
a successful build of `main`, with the project's API key in the `DECOMPILATIONL_API_KEY` repository secret.

The libraries linked as shipped aren't counted: the objects `link/objects.mk` takes from Sony's SDK archives
(`lib/...`: libc, libm and libgcc, libcdvd and the other EE libraries, MPEG.PM's libipu, libmpeg and libsdr), crt0
and Metrowerks' runtime (`obj/deps/...`). Nor is what the linker makes itself (overlay headers, alignment between
sections). As `make check` reproduces every file, all the counted code is matching and linked; data is done but for
what the sources reach only through `link/absolute.s` (`gPDSPipelineRegistry`'s 20 bytes, named at an address
inside `gPDSPluginGlobals`).

### Finding what broke the build

When `make check` fails, `make elf && python tools/elfdiff.py` compares the link with the original (`iso/`) per
symbol, by the names in `link/symbols.txt` (the original's symbols, from the matching link): what changed size or
bytes, what moved, what's gone or new, changed first. After renaming symbols in a build that still matches,
`python tools/elfdiff.py --write-map` refreshes `link/symbols.txt`; CI checks it still names the build.

### Sony's SDK

The game links SDK Release 3.0's libraries (`PsIIlibpad 3000`...), newlib's libc and libm and libgcc as they
shipped, and so does the build: `link/objects.mk` lists the members it takes from their archives in `deps/sdk-3.0/`
(gitignored; the build tools' zip has them). The SDK 3.0.3 CD (July 2005), extracted to `deps/sdk-3.0.3/rtlibs/`,
gives the headers, crt0.s and `ee-dvp-as`; its libpad (3020) and libmc (3030) are newer than the game's.

### Tools

| Tool | |
|---|---|
| `tools/progress.py` | progress from the make build (above) |
| `tools/elfdiff.py` | the build against the original, per symbol (above); `--write-map` writes `link/symbols.txt` |
| `tools/mwcc-regalloc.py`, `tools/mwsim/` | Metrowerks' register colouring and scheduling, read out of mwccps2.exe under gdb and replayed |
| `tools/mwcc-cse.py`, `tools/mwcc-irodump.py` | Metrowerks' local CSE and peephole stages, and its IR optimiser's own dump |
| `tools/gcc-regalloc.py`, `tools/gccsim/` | ee-gcc 2.95's register allocators and scheduler, replayed from its RTL dumps |
| `tools/try-compilers.py`, `tools/probes/` | a C file compiled with every candidate compiler and flag set, scored against the game |
| `tools/gta3-names.py` | names proposed from GTA III PS2's unstripped executable |
| `tools/disasm-range.py`, `tools/elfinfo.py` | a range of an executable disassembled; the executables as images |
| `tools/fetch-compilers.py`, `tools/package-deps.py` | the compilers from decomp.me's archives; the build tools' zip |

The research tools take each source's compiler and flags from the Makefile (`tools/makeinfo.py`), so they compile
exactly as `make` does. CONTRIBUTING.md describes what they've shown.

## Not done yet

- The IOP modules (`CDSTREAM.IRX`, `IOPAUDIO.IRX`) aren't built.
- Workarounds that steer the compilers where the original's code isn't known yet are marked `TODO(#N)` in the
  sources, each with its issue.
