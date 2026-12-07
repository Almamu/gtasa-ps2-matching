# GTA San Andreas (PS2, SLES-52541) — matching decompilation

A byte-matching decompilation of the PAL release (`SLES_525.41`, `SYSTEM.CNF` version 1.03), for research.

The whole game is disassembled into **one file per function and per variable**, with every reference written as
a symbol rather than an address, and the linker script places each object at its original address. So:

- the disassembly rebuilds the original executables byte for byte;
- any function or variable can be replaced by C/C++ independently of the rest, by many people at once;
- a replacement that doesn't match yet (different size) still links into a working executable, since everything
  after it moves and every reference follows.

| Target | Functions | Files | Status |
|---|---|---|---|
| `SLES_525.41` | 11,851 | 27,904 | matching |
| 8 overlays (`*.PM`) | 862 | 1,847 | all matching |

See [docs/layout.md](docs/layout.md) for what's in the executables and how it was worked out.

## Setup

Needs Nix with [devenv](https://devenv.sh) (`direnv allow` with direnv). The shell provides Python with splat and
spimdisasm (`requirements.txt`) and GNU binutils for MIPS (`mips64el-unknown-linux-gnuabi64-*`).

Put the disc image at `SLES-52541.iso` and extract it into `iso/` (neither is ever committed):

    7zz x -oiso SLES-52541.iso

## Building

    python tools/build.py --analyze   # first time: full pipeline (~4 min)
    python tools/build.py --split     # after editing config/*.yaml: rerun splat
    python tools/build.py             # assemble, link, compare (incremental)
    python tools/build.py main mc     # only some targets

Each target ends `OK ... matches (<sha1>)` or `MISMATCH` with the first differing offset. Outputs are in
`build/<target>/` (`.elf`, raw output, `.map`). `asm/` (and the header bytes in `assets/`) is committed, since it is the
shared state of the work: rerunning splat rewrites it, so check `git diff asm/` afterwards. `build/` is never
committed, and a fresh clone needs `--split` once to get the linker scripts.

## How it's put together

1. **Analysis** — `config/analysis/*.yaml` splits each executable into its big regions (text, data, ...); splat
   (with spimdisasm) disassembles them and finds every function and variable, into `build/analysis/`.
2. **Per-symbol config** — `tools/gen-split.py` turns that into `config/<target>.yaml`, with one subsegment per
   symbol, in original order:

       - [0x180, asm, text/func_00100000]
       - [0x188, asm, text/_start]

3. **Split** — splat writes `asm/<target>/text/<function>.s` and `asm/<target>/data/<region>/<variable>.<section>.s`,
   and a linker script listing every object in order (`build/<target>/<target>.ld`).
4. **Build** — `tools/build.py` assembles each file into its own object and gives it the alignment of its
   original address (gas would force 16), links, and compares.

The main executable's `_gp` is derived from `.sdata` and the overlay slot (`_overlay_load`) from the end of `.bss`,
so they follow when things move. Overlays are linked against the main executable's symbols (`--just-symbols`) and
placed at `_overlay_load + 0x40`.

### Decompiling a function

Change its line in `config/<target>.yaml` from `asm` to `c` (or `cpp`) and write `src/<name>.c`; consecutive
symbols that make a translation unit can be merged into one line. **Compiling C isn't wired up yet**. The compiler is
Metrowerks CodeWarrior for PS2 3.0 build 52, at `-O4,p` or `-O4` depending on the file (see docs/compiler.md,
`tools/fetch-compilers.py`).

`tools/build.py --analyze` regenerates `config/<target>.yaml` from scratch and would undo those edits. Use
`--split` once work starts on a target.

### Symbol files (`config/`)

| File | |
|---|---|
| `symbol_addrs.txt` | hand-named symbols (`_start`, `main`, `exit`, `two_over_pi`, ...) |
| `symbol_addrs.jtbl.txt` | switch tables with their sizes, from each `sltiu` bound check (`tools/gen-jtbl-sizes.py`) |
| `symbol_addrs.funcs.txt` | functions reached only through pointers that spimdisasm had merged (`tools/gen-missed-funcs.py`) |
| `symbol_addrs.vu.txt` | VU1 microcode chains, whose words must never become symbols (`tools/gen-vu-blobs.py`) |
| `symbol_addrs.overlay-refs.txt` | main's addresses only overlays reference (`tools/gen-overlay-refs.py`) |
| `symbol_addrs.<overlay>.txt` | per-overlay names |
| `SLES_525.41.syms.ld` | linker symbols derived from the layout (`_overlay_load`, `_end`) |

### Checks

- `tools/check-placement.py build/<target>/<file>.map` — objects not at their original address.
- `tools/check-raw-pointers.py asm/<target>` — data words that are still raw addresses. They match, but they won't
  follow what they point to when things move. The overlays have none left. The main executable has ~300: mostly
  halfword pairs and ASCII fragments that only look like addresses, but some need a manual look.

## Not done yet

- IOP modules (`CDSTREAM.IRX`, `IOPAUDIO.IRX`) aren't set up.
- The ELF header and overlay headers are copied as binary; for non-matching builds they'd need generating
  (sizes, entry point).
- Compiling C/C++ in the build: the compiler is identified (Metrowerks 3.0 build 52, see docs/compiler.md) but
  `tools/build.py` doesn't run it yet.
- Data boundaries come from spimdisasm's heuristics. Some "variables" are fragments of one, and false
  references inside data may remain.
