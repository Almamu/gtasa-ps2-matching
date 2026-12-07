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

Game code is compiled with Metrowerks CodeWarrior for PS2 3.0 build 52 (docs/compiler.md), fetched with
`python tools/fetch-compilers.py mwcps2-3.0b52-030722` and run under `wibo`.

1. Name the function and the variables it uses in `config/symbol_addrs.txt` with their Metrowerks-mangled
   names (`NormaliseGameClock__6CClockFv`, `ms_nGameClockSeconds__6CClock`) and rerun splat
   (`tools/build.py --split`), so the asm refers to them by name. Overlays take the main executable's names from
   its last build (`build/main/main_symbols.txt`), so split every target, main first, after renaming in main.
2. Write the source under `src/`, following the PC version's layout (`src/Game/Core/Clock.cpp`). Shared types
   are in `include/types.h`.
3. Add it to `config/units.yaml` with the range of functions it replaces (`text: [first, end)`), the range of
   variables it defines in each data section (`sbss:`, `sdata:`, `bss:`, `data:`, `rodata:`) and, when the
   file needs them, its flags (default `-O4,p`). Define variables in their original order: Metrowerks emits
   them in definition order, and the build gives each at least 4 byte alignment, as Metrowerks' linker did.
4. `python tools/try-compilers.py src/... name=0xADDR --compilers mwcps2-3.0b52-030722 --diff` compares a
   function with the original while working on it.
5. Once the unit is byte-identical, set `matching: true` and run `tools/build.py --split`. Its ranges in
   `config/<target>.yaml` become a single `cpp` line (functions) and `.sbss`-style lines (variables), so splat
   stops writing asm for them and links the unit's object instead; delete the asm files it no longer writes
   (`git rm`). The whole executable must still match.

Units that don't match yet stay `matching: false`. The matching build keeps the original asm for them, and
`python tools/build.py --nonmatching` compiles **every** unit with `-DNONMATCHING` and links them all into
`build/<target>/nonmatching/` (not compared), for testing code that doesn't match yet. Use
`#ifdef NONMATCHING` for code that only works, or only exists, in that build.

Non-matching units leave the per-symbol config alone: `--nonmatching` swaps their objects into the linker
script instead. To take a matched unit back to asm, restore its lines in `config/<target>.yaml` (from git) and
rerun `--split`. `tools/build.py --analyze` regenerates that config from scratch (matched units are then applied
again on the next `--split`).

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
- A variable can only move into a unit if the asm has it in a file of its own. Variables that start
  unaligned in initialised data share a file with the one before them (`tools/gen-split.py`), like
  `CClock::daysInMonth` at `0x5F9C27`, and stay in the asm, declared `extern`.
- Data boundaries come from spimdisasm's heuristics. Some "variables" are fragments of one, and false
  references inside data may remain.
