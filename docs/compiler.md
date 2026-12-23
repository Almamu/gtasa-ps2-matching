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
`tools/compilers/` (never committed):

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

Inline depth 8, `-inline level=8` (the IDE's "Inline Depth" popup set to 8 rather than "Smart"), for every unit:
tools/build.py passes it ahead of a unit's flags, so a unit's own `-inline level=N` still wins (the last one counts:
PlayerPed.cpp's level=5, TaskCarUtils.cpp's level=4), as does a `#pragma inline_depth` in the source. Found from the
plain link (tools/plain-link.py), 2026-12-23: with every unit compiled at "Smart" and at level=8 and compared
function by function, no function the original has changes, but a set depth also makes Metrowerks write out a copy
of an inline it expanded at the limit, right after the function that expanded it. That gives the original's
CModelInfo::GetModelInfo after CBaseModelInfo::SetColModel (which inlines itself once, Android's
`GetModelInfo(other)->SetColModel(pColModel, false)`), and the CTaskComplexSeekEntity<>::ControlSubTask copies
train.cpp and TaskGoTo.cpp keep only match the original with it. Levels 1 and 2 and `bottomup` change hundreds of
functions; level 4 matches one function fewer than 8.

Metrowerks' C++ runtime (0x556350-0x556784: arraycondes.cpp, StaticInitializers.cp, __ptmf.c, in that order) is
compiled from CodeWarrior R3.04's sources (deps/codewarrior-ps2-r3.04/PS2_Support/Runtime/Sources), by b52 too, at
the runtime project's settings: `-O4,p -inline auto,deferred` (RuntimePS2.mcp: auto-inline, deferred codegen, which
writes each file's functions last first, as the game has them). R3.04's own MSLGCC_PS2.LIB was built by MW 2.4.1.01:
its arraycondes.o and __ptmf.o have the game's bytes, but its __initialize_cpp_rts_overlay puts the loop's closing
branch one word earlier than the game's, so the game's runtime was a 3.0 build of the same sources.

`_f_ulltof` and `_d_utod` at 0x39BCD0, among the RenderWare files, are CodeWarrior's PS2_Support/gcc_wrapper.c (the
glue between its soft-float calls and GCC's libgcc), a file of the game's own project: compiled at `-O4,p -inline
auto` (the source sets level 4 itself). Auto-inlining is what puts `_d_ulltod` inside `_d_utod`, as the game has
it, and not deferring keeps the source's order, `_f_ulltof` first. The link strips the rest of the file
(`_d_ulltod`, the `_dpf*` compares), which nothing calls.

## RenderWare 3.6: ee-gcc 2.95.3, build 136 (`ee-gcc2.95.3-136`)

RenderWare's code is mostly in `0x330000-0x3A0000` (plus plugins around `0x3C0000` and `0x4F8000`): the
functions there reference RW's source paths, and half of them start 8-aligned, where Metrowerks aligns to 16.
It isn't Metrowerks: it uses branch-likely instructions (1,926 in that range; the game's Metrowerks code never
does).

| | RW `0x330000-0x3A0000` | Sony/libc `0x530000-0x558000` | game `0x200000-0x300000` |
|---|---|---|---|
| functions | 1,425 | 801 | 1,919 |
| 16-aligned | 50% | 63% | 100% |
| `$ra` saved with | `sd` (915), never `sq` | `sd` | `sd` |
| `$s` registers saved with | `sq` (2,831) | `sd` (1,179) | `sq` |
| branch-likely | 1,926 | 525 | 0 |

RW's plugin registry functions (`tools/probes/rw_probe.c`: `_rwPluginRegistryGetPluginOffset` at `0x338D10`,
`_rwPluginRegistryAddPluginStream` at `0x338458`, `_rwPluginRegistryAddPlgnStrmlwysCB` at `0x338498`) match
byte for byte with every ee-gcc 2.95.2 and 2.95.3 build, at `-O1` to `-O3`. Among those, only **2.95.3-136**
saves `$ra` with `sd` at the bottom of the frame and the `$s` registers with `sq` above it, `$s0` highest;
the earlier builds save `$ra` with `sq` too. That is RW's frame layout exactly (and RW has no `sq $ra` at all).

The native Linux builds (2.9-990721, 2.9-991111 variants, 2.96, 3.2-030926, 3.2-040921) don't reproduce them:
the 2.9s only the trivial `0x338D10`, 2.96 and 3.2 none. 3.2-030210 can't run (it needs Cygwin internals `wibo`
doesn't provide).

### GCC units in the matching build

Add `compiler: ee-gcc2.95.3-136` to the unit YAML alongside its `src` entry. GCC uses `-O2` by default. Use the
unit's `flags` entry when the retail code needs different options. The build passes `-ffunction-sections` and
`-fdata-sections` so it can place each matched symbol independently. GCC can still pool anonymous literals. The
matcher needs a separate symbol before it can place one of those literals.
A read-only section filled by one function’s jump-table entries receives a local object symbol. The matcher checks
the relocated table bytes and records its placement by the reference from that function.
A sized local object covering a complete small-BSS section retains its local linkage. The matcher accounts for the
EE object’s initial GP when resolving the references to that object.

Run `tools/auto-match.py <source>` and then `tools/build.py --split` as for CodeWarrior units.

## Sony's libraries (SDK 3.0)

Built by Sony with its own ee-gcc: they save `$s` registers with `sd`, ascending from `0($sp)`, and `$ra` above
them, which is what ee-gcc 2.96 (SDK 3.0's compiler) and 3.2 do. But the SDK ships them as prebuilt objects
(`lib*.a`), so they're best matched against those objects directly rather than recompiled.

Some MPEG overlay routines match the earlier `ee-gcc2.9-991111` at `-O2`. CI fetches its pinned archive
separately from the buildtools zip. Install it locally with
`devenv shell -- python tools/fetch-compilers.py ee-gcc2.9-991111` and select it through the unit's
`compiler` entry.

The Windows ee-gcc builds run under upstream `wibo` (1.2.0, pinned in `devenv.nix`; nixpkgs' 0.6.14 aborts on
these Cygwin builds); the native ones are 32-bit and get pointed at nixpkgs' 32-bit glibc by
`tools/fetch-compilers.py`.

## Not checked yet

- Sony's SDK 3.0 libraries: compare the game against the SDK's own objects.
- C++ specifics (name mangling, vtable layout, exception tables) on real game classes.
