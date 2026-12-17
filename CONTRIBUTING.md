# Contributing

Several people can work on the decompilation at once. Everything that is generated is stored so that independent
work merges cleanly, and `tools/resync.py` regenerates whatever doesn't.

## Requirements

- **Your own copy of the game**: the PAL disc of GTA San Andreas, `SLES-52541` (`SYSTEM.CNF` version 1.03). Its image
  and the files extracted from it are never committed (`*.iso` and `iso/` are ignored): put the image at
  `SLES-52541.iso` and extract it with `7zz x -oiso SLES-52541.iso`. The build checks every executable against it.
- **The build tools**: the compilers (Metrowerks CodeWarrior for PS2 3.0b52, ee-gcc 2.95.3), the PS2 SDK parts and
  Metrowerks' Standard Library, packed in `gtasa-ps2-buildtools.zip`. Download the copy the pipeline uses and check
  it against `tools/deps-zip.sha256`:

      mkdir -p build
      curl -fLo build/gtasa-ps2-buildtools.zip "https://gtasa.alma.mu/gtasa-ps2-buildtools.zip?v=$(cut -c1-16 tools/deps-zip.sha256)"
      echo "$(cat tools/deps-zip.sha256)  build/gtasa-ps2-buildtools.zip" | sha256sum --check && unzip -o build/gtasa-ps2-buildtools.zip

  (`python tools/package-deps.py` makes the zip from a local `deps/` and `tools/compilers/`; it's reproducible.)
- **Nix with [devenv](https://devenv.sh)**: `devenv shell` (or `direnv allow`) gives Python with splat and spimdisasm,
  GNU binutils for MIPS and `wibo`, which runs the Windows compilers. Run every tool inside it:
  `devenv shell -- python tools/build.py`.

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
