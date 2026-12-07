# Toolchain

## What the binaries say

- `.comment`: `MW MIPS C Compiler (2.4.1.01)` then `PlayStation2`. **This is the linker's string (`mwldps2`), not
  the compiler's.** Every PS2 Metrowerks linker from 2.3.3 (2000) to 3.0.1 build 210 (2006) writes `2.4.1.01`,
  and compilers from 2.4 to 3.0.1-020123 report it too, so it doesn't date anything. See
  [mhfu-decomp/notes/COMPILER.md](https://github.com/YggdrasziI/mhfu-decomp/blob/main/notes/COMPILER.md) and
  [mh1-xbox/docs/DECISIONS.md](https://github.com/itsbigcforme67/mh1-xbox/blob/main/docs/DECISIONS.md).
- Linked 2004-10-06 (file dates on the disc).
- Sony libraries: `PsIIlib{cdvd,dma,graph,kernl,mc,pad,scf} 3000`, plus `libipu`/`libsdr 3000` in MPEG.PM: **SDK
  3.0.0**. Sony built its libraries with its own ee-gcc, not Metrowerks.
- RenderWare Graphics 3.6 (`RenderWare/RW36Active/rwsdk/...`, sky2 driver): Criterion's prebuilt PS2 libraries,
  compiler unknown.

So at least three toolchains' output is in the executable: Rockstar's code (Metrowerks), Sony's libraries (ee-gcc),
and RenderWare (to be determined).

## Code generation fingerprint (game code)

From `asm/main/text` (all functions, so the libraries are mixed in):

| | count | |
|---|---|---|
| `sd $ra` / `sw $ra` | 7,658 / 0 | 3.0.x family; 2.4-001213 saves `$ra` with `sw` |
| `daddu` / `addu`, `or` moves | 91,265 / 6 | 3.0.x family |
| branch targets 8-aligned | 66,584 of 87,008 (77%) | `-O..,p` (optimise for speed) pads branch targets with `nop` |
| ... of them after a padding `nop` | 24,354 | per [shadow-tower-abyss](https://github.com/KiskarFisk/shadow-tower-abyss/blob/main/configure.py), 3.0b38-b52 with `,p` pad, 3.0.3 never does |

## Candidates

decomp.me's archives ([decompme/compilers](https://github.com/decompme/compilers)) have 23 PS2 Metrowerks builds.
The ones released before 2004-10-06 that fit the fingerprint are fetched by `tools/fetch-compilers.py` into
`tools/mwcc/` (never committed):

- 3.0 line: `3.0-011126`, `3.0.3-020716`, `3.0b22-020926`, `3.0b38-030307`, `3.0b50-030527`, `3.0b52-030722`
- 3.0.1 line: `3.0.1-020123`, `b44-030325`, `b51-030512`, `b74-030811`, `b75-030916`, `b87-031208`,
  `b95-040309`, `b103-040528`, `b119-040914`

Data points from other projects: Monster Hunter (2004) matches with every 3.0-line build and no 3.0.1 build
(`3.0b52-030722 -O4,p`). Persona 3 FES built RenderWare with `3.0.1b119-040914`.

Native Linux rebuilds of several of these exist ([sozud/mwcc-decomp](https://github.com/sozud/mwcc-decomp): b52,
b69, b119, b198, b210), as an alternative to running the Windows executables with `wibo`.

## Result: Metrowerks CodeWarrior for PS2 3.0, build 52 (`mwcps2-3.0b52-030722`)

Hand-decompiled game functions (`tools/probes/sa_probe.c`) compiled with every candidate and compared with the
original bytes, relocated fields masked (`tools/try-compilers.py`):

| probe | flags | matches |
|---|---|---|
| `0x22CD30` `CClock::NormaliseGameClock`, the PC version's source verbatim | `-O4,p` | 3.0 b22, b38, b50, b52 |
| `0x3D3BE0` a destructor | `-O4,p` | 3.0 b22, b38, b50, b52 |
| `0x18DF50` `strcpy` | `-O4,p` | 3.0 b38, b50, b52 |
| `0x2665C0` counting loop | `-O4` | 3.0 b22-b52, 3.0.1 b44-b103 |
| `0x26D6E0` table lookup | `-O4` | 3.0 b22-b52, 3.0-011126, 3.0.1-020123, 3.0.3 |

No 3.0.1 build, nor 3.0-011126, 3.0.1-020123 or 3.0.3, reproduces the destructor or the clock at any flags. b22
puts a loop's closing branch on an 8 byte boundary under `,p`; b38 and later put it at 4 mod 8 (delay slot
aligned), which is what `strcpy` and the other game loops looked at do.

b38, b50 and b52 give byte-identical objects for all of the above, a C++ corpus and loop variants, at `-O0` to
`-O4,p`: as far as anything shows they are the same code generator. **b52** is used, the newest of them (and
Monster Hunter's choice).

Flags differ per file: some functions only match `-O4,p` (optimise for speed: branch targets padded to 8 bytes),
others only `-O4`. Expect a per-translation-unit flag, as in other Metrowerks PS2 games.

## Not checked yet

- RenderWare 3.6 (Criterion's prebuilt libraries): the compiler they used.
- Sony's SDK 3.0 libraries: built by Sony with its ee-gcc; decomp.me's archives have ee-gcc builds of that era,
  or the code stays as asm.
- C++ specifics (name mangling, vtable layout, exception tables) on real game classes.
