# Contributing

Several people can work on the decompilation at once. Everything that is generated is stored so that independent
work merges cleanly, and `tools/resync.py` regenerates whatever doesn't.

## Requirements

- **Your own copy of the game**: the PAL disc of GTA San Andreas, `SLES-52541` (`SYSTEM.CNF` version 1.03). Its image
  and the files extracted from it are never committed (`*.iso` and `iso/` are ignored): put the image at
  `SLES-52541.iso` and extract it with `7zz x -oiso SLES-52541.iso`. The build checks every executable against it.
- **The build tools**: the compilers (Metrowerks CodeWarrior for PS2 3.0b52, ee-gcc 2.95.3), the PS2 SDK parts (Sony's
  VU assembler `ee-dvp-as` among them) and Metrowerks' Standard Library, packed in `gtasa-ps2-buildtools.zip`. Download the copy the pipeline uses and check
  it against `tools/deps-zip.sha256`:

      mkdir -p build
      curl -fLo build/gtasa-ps2-buildtools.zip "https://gtasa.alma.mu/gtasa-ps2-buildtools.zip?v=$(cut -c1-16 tools/deps-zip.sha256)"
      echo "$(cat tools/deps-zip.sha256)  build/gtasa-ps2-buildtools.zip" | sha256sum --check && unzip -o build/gtasa-ps2-buildtools.zip

  (`python tools/package-deps.py` makes the zip from a local `deps/` and `tools/compilers/`; it's reproducible.)
- **Nix with [devenv](https://devenv.sh)**: `devenv shell` (or `direnv allow`) gives Python with splat and spimdisasm,
  GNU binutils for MIPS, `wibo`, which runs the Windows compilers, and a 32-bit glibc (`$EE_GCC_GLIBC`) for the SDK's
  32-bit Linux executables (`ee-dvp-as`). Run every tool inside it: `devenv shell -- python tools/build.py`.

## Setup

    devenv shell
    python tools/build.py --split     # splat every target, then build and compare them (all 9 end in OK)

A fresh clone needs `--split` once. `build/` holds everything built and is never committed.

## The day-to-day loop

1. **Pick a source file** (`src/Game/...`) from an issue you've claimed (see *Claiming work*): `python tools/near-misses.py` lists functions whose address is known but
   whose code doesn't match yet, closest first; `python tools/auto-match.py -v <file>` says why each of a file's
   functions isn't matched.
2. **Edit the source** for the PS2 (see the conventions below).
3. **Match it**: `python tools/auto-match.py <file>` (`--target <overlay> <file>` for an overlay's code). It
   compiles only that file and rewrites only that file's unit config, `config/units/<target>/<path under src/>.yaml`,
   and the names its matches give (added to `config/symbol_addrs*.auto.txt`).
4. **Build everything**: `python tools/build.py --split`. Every target must still end in `OK`; the split deletes the
   asm of what's now matched and rewrites the linker scripts.
5. **Commit** the source, that unit's config, the name files, and the regenerated `asm/` and `linker/`
   (`git add src config asm linker`; `git status` shows exactly what changed).

A header edit is fine: the unit configs name Metrowerks' numbered constants (`@1234`, `speed$22320`) by a relocation
that refers to them (`Update__6CClockFv+0x34`), not by their number, so other units keep building. Units whose
functions' code a header edit really changes need `tools/auto-match.py` again (the build says which).

## Claiming work

Work is tracked as GitHub issues labelled `work-item`, one per piece of work, kept up to date by
`tools/sync-issues.py` (CI runs it on every push to main once the maintainers turn it on):

- **one per source file** with functions left to match (`area:<directory>` labels, `target:<overlay>` for overlay
  code): the functions it defines that aren't matched yet, largest first;
- **one per PS2-only cluster** listed in `config/work-items.yaml` (code with no source file yet), and one each for
  RenderWare (gcc-built, waiting on a toolchain) and the static initialisers;
- **"Unassigned code"** windows: functions no source file defines yet. Working out which file one belongs to (its
  name, its callers, the files around it) is useful work too.

To take one:

1. **Assign yourself** to the issue before you start, and check nobody else is. Don't take more than you'll work on
   in the next couple of weeks.
2. **Commit and push your first code changes before opening a draft PR.** Include `Works on #<issue>` in the description.
3. **A claim lapses after 14 days without activity** (no commits pushed, no comment): anyone may then take it over,
   after leaving a comment.
4. The issue closes by itself once everything in it matches; numbers in it update on every push to main.

**Headers are shared.** A change to a header others include goes in its own small PR (label it `header`), merged
quickly, so other branches can take it early; `tools/resync.py` handles the rest after you merge main in.

Anything that isn't a work item (a tool problem, an idea) gets a normal issue.

## PS2 conventions

- The sources are the PS2's: make PS2 differences in place, never behind `#ifdef GTA_PS2`, and remove PC-only code.
- Comment what the game shows that a reader couldn't guess, citing the game's address where it shows
  (`// the flag itself, no bool (0x10a9a8)`, `// (RpAnimBlendClumpGetAssociation at 0x102460 uses ...)`).
- Names you invent (no symbol, no PC equivalent) are marked as such (`// 0x032: name invented`, `(invented name)`
  in `config/symbol_addrs.txt`), so they can be replaced when the real one turns up.
- Do not use inline assembly blocks in C or C++. Use C/C++ or compiler intrinsics. If an assembly block is required to
  reproduce the original output, open a GitHub issue to replace it and mark the block with `TODO(#<issue>)`.
  Exceptions:
  - The SDK's and RenderWare's own asm macros (`DI()`/`EI()` from `eekernel.h`, `MAKE128`) are used as they are.
  - A function the original wrote in assembly may stay assembly, as inline asm or in a separate `.s` file, when
    there's solid evidence for it: instructions gcc and Metrowerks never emit (`addi` on `$at`), or spimdisasm
    flagging it as handwritten. A comment states the evidence; no issue is needed.
- Write matching code in the style a developer of the original game would plausibly use. Avoid artificial code
  patterns that only steer the compiler. If a workaround is required to reproduce the original output, explain the
  compiler behavior it addresses, open a GitHub issue to replace it, and mark the workaround with `TODO(#<issue>)`.
- After a header edit, build: units whose matched code it changed say so (rerun `tools/auto-match.py` on them).
- Metrowerks compiles a function only when the next top-level function starts, so `#pragma inline_depth(...)` is
  read at that point: a `#pragma pop` placed right after a function applies before that function is compiled, and
  its `inline_depth` silently does nothing — put the pop after the *following* function (carctrl.cpp's
  GenerateOneRandomCar). `auto_inline` is different: what counts is its state when the *called* function is parsed,
  so an `auto_inline` region may end right after a function. A function is only inlined into callers defined after
  it, so definition order matters too.
- For VU0 calls, use the compiler intrinsic `__I_c2(VCALLMS(addr))` as in Collision.cpp. Existing VU0
  assembly can affect scheduling on either side of the block. When replacing it, verify the surrounding
  instructions as well as the VU0 operation itself.
- Read disassembly with `objdump -dz`: without `-z`, runs of zero words (the nops Metrowerks pads after
  `div.s`/`sqrt.s`, which it schedules across blocks) print as `...` and look missing.
- A gcc-style `asm volatile(...)` and Metrowerks' own `asm(...)`/`asm {}` emit the same instruction but don't
  compile the same: `asm volatile` changes delay-slot filling and CSE across the whole function, depending on
  where the statement sits. A branch target's first instruction copied into the delay slot with the original
  left behind (the branch goes to target+4) is common Metrowerks output, but when it differs from ours near an
  asm statement, try both forms of that statement (RpAnimBlendClumpUpdateAnimations' `sync`).
  `CMaths::Sqrt`/`RecipSqrt` are `asm volatile`, and need to be.
- Metrowerks has a whole-function mode in which the delay-slot filler moves nothing between blocks: a slot is filled
  only by copying a branch target's first instruction (the branch goes to target+4), the original stays behind dead
  after a `b`, and fall-through slots stay empty (the frame size can change too). Known triggers, anywhere in the
  function and through inlining: a `switch` whose cases only jump away (`case -1: break;`) and whose `default` has
  code (pickups.cpp's WeaponForModel); and a gcc-style `asm volatile` near the end of the control flow
  (`CMaths::Abs/Min/Max/Sqrt` included), in the last straight-line code before the return or ending an if-arm that
  jumps over an `else` (PlayerPed.cpp's SetRealMoveAnim). When the game shows dead target copies and empty
  fall-through slots where ours fills them, look for one of these rather than adding nops.

## Metrowerks register allocation

When ours differs from the game only in which registers hold which values, the cause is almost always the order in
which the colourer reached them. Metrowerks' colourer (Coloring.c in mwccps2.exe, checked against small test
functions) works like this, separately for the integer and the float registers:

1. **Virtual registers are numbered in creation order.** Parameters first (in order), then each local variable kept
   in a register when its *declaration* is reached, then every temporary as code generation reaches it: an
   expression's operands are generated before the operation, the operand needing more registers first (otherwise
   left to right), and a constant is materialised where it appears. Later passes add new numbers above all of these.
2. **They're coloured from the highest number down, each taking the lowest-numbered free register**: `$v0`, `$v1`,
   `$a0`-`$a3`, `$t0`-`$t9` for integers, `$f0`-`$f19` for floats (`$f12`-`$f19` included), skipping any register an
   already-coloured value that interferes with it holds. Only when none is free does a value get a saved register,
   handed out in order (`$s0`, `$s1`, ... and `$f20`, `$f21`, ...): a value live across a call can't take a volatile
   one, so the highest-numbered such value gets `$s0`. (A value with as many neighbours as there are registers, about 25
   integer or 32 float, is set aside by the simplifier and coloured before the others: only in very large functions.)
3. **Copies are coalesced first**: a copy whose two sides don't interfere is deleted and the two values merged under
   the lower number, so a value copied into `$a0`/`$f12` for a call or into `$v0`/`$f0` to be returned simply becomes
   that register; a parameter that isn't live across a call stays in its `$a`/`$f` register.
4. **Interference is that of the code after the first scheduling pass**, which moves loads up; a second pass after
   colouring moves things again, so the final order is only a guide. `#pragma schedule off` at the top of a test file
   shows the unscheduled order the numbers come from.

So, in ours versus the game's, **whichever of two clashing values got the lower register was numbered later**. What
moves a number:

- **Declaration order** of register locals: `int a, b;` versus `int b, a;` swaps them even when they're assigned in
  the same order (`b = p[1]; a = p[0]; *q = 0; return a - b;` gives b `$v0`, a `$v1`; declared `b, a` it's the other
  way round). A local declared in an inner block is numbered there, after the outer ones (Collision.cpp's
  IsStoredPolyStillValidVerticalLine: pStart declared ahead of pNormal).
- **A variable with several live ranges** (a loop counter reused by two loops, a flag set again later) keeps its
  declaration number for the first one; the others get new numbers above everything, variable by variable *in the
  order of the variables' first assignments*, even a dead one (`uint8 i = 0;` then `for (i = 0; ...)` numbers i's
  second loop before a flag assigned between the two: Wanted.cpp's CWanted::Update).
- **A load is re-read where it's used**: `float v = *p; return (int)(v * 256.0f);` loads `*p` after the constant
  (the constant is coloured last: `$f1`, `*p` `$f0`); with a store between the two (`float v = *p; *q = 0; ...`) v
  keeps its early number and the registers swap. The value an inline function returns (`inline float Get(const
  float *p) { return *p; }`) is likewise numbered inside the inline, before the caller's constant.
- **A float constant operand of `*` or `+` is put first** when the source is parsed (`x * 256.0f` is `mul.s fd, const,
  x`), but not when it only becomes a constant through an inline's parameter (`Mul(x, 256.0f)` keeps x first).
- **The operand needing more registers is generated first**, so moving part of an expression into a local reorders
  it: in `g = (g & ~0xFFFF) | ((a | b | c) & 0xFFFF);` the right side is worked out first and g's load and the mask
  come after it; with `t = a | b | c;` ahead and `(t & 0xFFFF)` on the right, the left side is (PC_GrassRenderer.cpp's
  func_0048BD10, as PS2WaterSetup.cpp's alphaTest).
- **A named local's load stays where it's used, inlines included**: for a local `x` (address taken, say by sscanf),
  `Get(&x) * 256.0f`, `Id(x) * 256.0f` and an inline taking `const float &` all load x after the constant. Only a load
  the compiler doesn't tie to the variable (a member function through a cast pointer, `((Box *)&x)->Get()`) is
  numbered inside the inline, and a register copy (`float v = x;`) is folded back into the load unless a store comes
  between the two.
- **`v = v * c` and `v *= c` keep v first** (no constant-first reordering), and assigning to an inline's parameter
  makes it a variable numbered at the call: `inline int F(float f) { f *= 256.0f; return (int)f; }` numbers f before
  the constant and gives `mul.s $f1, $f1, $f0`.
- **In a function returning `void`, `$v0` counts as live from its last call (or its entry) to the return**, so no
  value there gets it: a void leaf function's temporaries start at `$v1`. A function returning a float or a value
  doesn't have this.

A harness for trying these: compile a test file with the unit's flags (`wibo tools/compilers/mwcps2-3.0b52-030722/
mwccps2.exe -c -O4,p -pragma 'cpp_extensions on' -lang c++ -nostdinc -gccinc -Iinclude -Isrc -prefix ps2_prefix.h
-o t.o t.cpp` with `MWCIncludes=.`) and read it with `objdump -dz -M no-aliases,gpr-names=o32`.

## Metrowerks instruction scheduling

When ours has the game's instructions in another order (two `mul.s` swapped, stores in another order), the cause is
the scheduler's tie-break, and the fix is in the order code generation produces. mwccps2's list scheduler
(Scheduler.c, with the R5900 model in MIPSSimulation.c) runs twice on every basic block of more than one instruction:
once before register allocation (virtual registers; `li.s`/`li` still single macros, expanded into `lui`+`mtc1`/`ori`
later) and once after it (physical registers, so reusing a register adds an ordering edge).

1. **Dependences**, built from the block's last instruction up: a value's producer before its readers and the next
   write; a register's readers before its next write; loads and stores in order unless they can't alias (two accesses
   through the same pointer count as aliasing whatever their offsets: `o[1] = ...; o[0] = ...;` keeps that store
   order); everything before a call and a call before everything after it. An edge's latency is the *earlier*
   instruction's latency (for the anti and output edges too), 0 into a call or the block's final branch.
2. **Latencies** (FUN_004c1ff0): `mul.s` 5, `add.s`/`sub.s` 4, `div.s`/`sqrt.s` 31, `rsqrt.s` 61, `cvt.*` 6, `c.*.s`
   and `mtc1`/`mfc1` 2, `mult`/`mul` 4, `mfhi`/`mflo` 3, the R5900's `mula.s`/`madd.s`/`adda.s`/`msub.s` 1, `abs.s`,
   `neg.s`, `mov.s`, integer ALU and `li.s` 1. An instruction's **height** is the longest latency path from it to the
   end of the block (its own latency included).
3. **Issue**: cycle by cycle, at most two instructions a cycle, each needing its unit free: the two integer pipes, the
   load/store pipe, branch, and the FPU, which is modelled as unpipelined (an FPU instruction keeps it for its whole
   latency, so FPU instructions go one at a time and their order is purely the tie-break below). `lwc1`, `swc1`,
   `mtc1`, `mfc1` and `mov.s` count as FPU instructions too (the unit table maps COP1 loads/moves to the FPU class).
4. **Choice** among the instructions ready this cycle (all predecessors issued, their latency elapsed, unit free): the
   first one in the block's current order is the candidate, and a later one replaces it when, in turn,
   - it is critical (cycle ≥ the block's longest height − its height) and the candidate isn't;
   - it is the last unissued predecessor of more instructions;
   - it has a greater height;
   - (first pass only) it is of an earlier kind: instructions with no register result (stores, branches) before
     ordinary ones, those with no register operand (constants) last.
   Otherwise **the earlier instruction in code-generation order wins**: `o[0] = a * b; o[1] = c * d + e;` issues
   `c * d` first (greater height), then `a * b` before the add (greater height again); written in the other order,
   the add goes before `a * b` (its store is now the first store, so the add readies it).

So two equal chains (a vector's x and y) come out in the order they were generated. The generation order:

- **An operation's operands**: the one needing more registers first, otherwise left to right (as for colouring);
  arguments of an out-of-line call left to right.
- **An inline function's arguments**: those with side effects (a call, an assignment, an `asm volatile` such as
  `CMaths::Abs`/`Sqrt`) are evaluated at the call, in order, before the body; the others are substituted into the
  body and generated where it uses them. `CMaths::ATan2(y, 2.0f * CMaths::Abs(v))` generates the x argument (the Abs
  and its product) before any of y; `inline float F(float a, float b) { return b - a; }` called as `F(x * y, z * w)`
  generates `z * w` first.
- **A common subexpression** (the same pure expression used twice, `vCar * alpha` in `B = F - vCar * alpha;
  C = B - vCar * alpha;`) is computed once, early, and the copies are created in *reverse* order of their second
  occurrences: `a = g[0] - v[0] * f; b = g[1] - v[1] * f; use(a - v[0] * f, b - v[1] * f);` computes `v[1] * f`
  first, and `use(b - v[1] * f, a - v[0] * f)` computes `v[0] * f` first; the first occurrences' order doesn't count.
- **A structure copied from an inline's temporary into memory** (`*o = CVector(...)`) computes its members last to
  first (z, y, x) before storing them in order; constructing a local in registers (`CVector r(...)`, `CVector r =
  CVector(...)`) computes them first to last.

`#pragma schedule off` at the top of a test file shows the generation order (registers then differ, since
allocation sees the unscheduled code). The latency and unit tables were read from mwccps2.exe (MIPSSimulation.c's
functions at 0x4c1ff0-0x4c2f20, the selection at 0x4c4140); small leaf functions' schedules follow the rules above,
but load latencies and the second pass's anti-dependences are only partly checked, so treat a prediction involving
loads as a guide.

## VU microcode

The VU microcode in main's data (77 DMA chains, `vu_XXXXXXXX` in `config/symbol_addrs.vu.txt`) is built from source
like the C and C++, with the original tool: Sony's VU assembler from the SDK, `ee-dvp-as` (GNU as 2.12 for the `dvp`
target). The sources are `.dsm` files next to the code that uploads them (`src/Game/Pipes/VehiclePipelinePS2.dsm`,
`src/RenderWare/driver/sky2/skyinst.dsm`), and each has a unit (`config/units/main/<path>.dsm.yaml`,
`compiler: ee-dvp-as`, `matched`: its chains).

- A chain is written as ee-dvp-as takes it: a global label, `DMAret *` (`DMAcnt *` ... `DMAend` for VU0's),
  `MPG 0, *`, the instruction pairs (`upper  lower`, `[e]`/`[i]` bits on the upper one), `.EndMPG`, `.EndDmaData`.
  The assembler writes the DMA tag, splits the upload into MPGs of 256 pairs and pads with VIF NOPs, as the game has.
  Branch targets are labels (`L5DD5B0_001E`: the chain's address and the instruction's index).
- `tools/build.py` runs `ee-dvp-as` through the 32-bit glibc's loader (`$EE_GCC_GLIBC/ld-linux.so.2`; it needs no
  execute bit), takes the code out of the `.vudata` section it writes, and puts each chain (a global label in it, up
  to the next one) in a section of its own (`.rodata.<name>`), placed at its address like any matched variable.
- The sources were written by `tools/vu-disasm.py` from the game's bytes, with objdump built for ps2dev's `dvp` target
  (ps2dev/ps2toolchain-dvp; `--objdump`), not needed by the build. `--check` assembles every source and compares each
  chain with the game's. It overwrites the sources: don't rerun it once one is edited by hand.
- ee-dvp-as warns about some of the original code (`cannot be placed in E bit delay slot`); the build ignores warnings.
  `.word` is only used for pairs that aren't instructions (the zero pair some programs end with).

## Hand-written config

- `config/symbol_addrs.txt` (and `symbol_addrs.<overlay>.txt`): hand-given names, mangled
  (`NormaliseGameClock__6CClockFv = 0x...; // type:func`). Then `tools/build.py --split` so the asm uses them;
  overlays take main's names from its last build, so split every target after renaming in main.
- Splitting a variable or function the analysis merged needs both the symbol (in a `symbol_addrs` file) and a
  segment entry in the per-symbol config `config/<target>.yaml` (`- [0x..., data, ...]`): the split only makes asm
  files for the config's entries.
- The `*.auto.txt` name files, `config/units/`, `asm/` and `linker/` are generated: don't edit them by hand (a unit's
  `matched` may list variables by hand; auto-match keeps those, and warns about one the file doesn't define or whose
  bytes, size or section don't fit the asm file at its address: the build would fail on it).
- A variable is listed in `matched` by the name the source defines it under, once it's defined in the file that has
  it in the game (its neighbours' units say which: a file's data is in one piece). Uninitialised globals of the
  RenderWare (gcc) units need `-fno-common` in the unit's `flags` (without it they're common symbols, which can't be
  placed); each of a gcc unit's `.bss`/`.sbss` variables gets a section of its own, so each is listed.
- An overlay's file can have data in main: the overlays share main's `$gp`, and the game's link put their files'
  small data (short strings, floats, small variables: OctTree.cpp's `ms_level`, the credits' names) in main's
  `.sdata`/`.sbss`. Main's unit of the same source file (`config/units/main/<path>.yaml`, compiled for main too; its
  code is weak there and never placed) places it: `tools/auto-match.py --target <overlay> <file>` writes that unit's
  `constants` (the literals and statics the overlay's unit takes from main, its `shared`) and adds the file's
  variables there to its `matched`, each once it fits main's asm file at its address. Main's own run of the file keeps
  them. Its data's pointers to what the overlay's unit places go to the overlay's copy, in main's link too
  (`tools/build.py` `overlay_places`): CCutsceneObject's vtable slot to the cutscene overlay's own
  `CEntity::FlagToDestroyWhenNextProcessed`, ClothesBuilder.cpp's `torsoTxdName` to its string in CLOTHES.PM.

## Conflicts

Unit configs are one file per source file, with sorted contents; the name files merge line by line (`merge=union`
in `.gitattributes`). So two people working on different files don't conflict. When something generated does
conflict (the linker scripts, the same unit), don't resolve it by hand: resolve the source conflicts, then

    python tools/resync.py

It takes either side of each generated file, reruns auto-match on the files whose source or unit changed since
the merge base, dedupes and sorts the name files, re-splits, builds every target, and compares the matched
symbols with both sides'. It reports any match lost and any name contradiction (one address with two names, one
name at two addresses), which need a look, and stages the regenerated files. Then review and commit. It also works
right after a merge commit (it compares with the merge's two parents) and after a rebase (`ORIG_HEAD`, or
`--base <upstream>`). A lost match means a source change on one side broke the other side's match: fix the source,
don't drop the match. A contradiction (two people naming one function differently) is fixed in the hand-written
`config/symbol_addrs*.txt`, then `tools/resync.py` again.

In practice most merges have no conflicts at all: different units are different files, the name files merge line
by line, and asm files only conflict when both sides change the same lines (two names for the same function).

## What CI checks

`.github/workflows/build.yml` builds every target from the committed `asm/`, `linker/` and unit configs with the
build tools' zip, without the game, and checks each executable's sha1 against its config. A push to `main` also
posts progress (`tools/progress.py`) to decompilati.onl.

## Rules

- Never commit `iso/` or any game file, `deps/`, `tools/compilers/` or `build/`.
- Every commit builds: all 9 targets `OK`.
- Commit the regenerated `asm/` and `linker/` with the config change that made them.
