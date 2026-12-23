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
2. **Edit the source** for the PS2 (see the conventions below). On a draft that doesn't match, run
   `python tools/semantic-audit.py <file> <function>` first (`--target <overlay>`; `--all` for every unmatched
   function). It compares the draft's operations with the game's with the registers left out (every constant, stack
   and member offset, shift kind, symbol and call target) and lists the ones only one side has. Each is a candidate
   slip in the source: a wrong constant or member, an extra copy, a variable reused or not (GenerateOneRandomCar went
   from 490 differing instructions to 6 on what it listed). Check those before chasing scheduling or register
   numbering, which is all that's left once it says "no differences".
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
- At -O4 Metrowerks folds a `const float` (a class's `static const` too) into its value only where its initializer
  was visible when the expression was *parsed*: a use before the definition reads the variable, and so does an inline
  function or a default argument written before it (in a header), wherever it is expanded. A template's member is
  parsed again where it is instantiated (the end of the file, after everything), so its own uses fold, but not a
  default argument it leaves out. That is how TaskGoTo.cpp defines CTaskSimpleAchieveHeading's constants where the
  original did (its .rodata order) and still reads them in InvestigateDisturbance's and SeekEntity's subtasks: the
  heading arguments are CTaskComplexTurnToFaceEntityOrCoord's constructor defaults.
- Metrowerks' auto-inliner (`#pragma auto_inline on`, for functions not declared `inline`) goes by the callee's
  statement count before any inlining into it: up to 14 statements it's inlined, from 15 it's called. A call of an
  inline function counts as one statement however big that function is, a macro's block as all of its statements (the
  braces add none). With `extern int g[64];`, `void f(int a)` made
  of 14 `g[i] = a;` lines is inlined into `void h(int a) { f(a); }`, with 15 it's called, and so is 14 lines plus a
  call of an `inline` function of ten. Functions declared `inline` are inlined whatever their size. So when the game
  inlines a function that ours calls (or the reverse) and no `inline_depth` explains it, compare their sizes: moving
  statements into an `inline` helper brings one under the limit (Collision.cpp's LoadColTriangleQuads and
  SphereTriangleTest, for TestSphereTriangle). A sweep (2026-12-17) found no unmatched Metrowerks function (main,
  MC.PM, INIT.PM) whose out-of-line calls differ from the game's any more.
- For VU0 calls, write the `vcallms` at the end of the asm that loads the microprogram's inputs, as Collision.cpp's
  StartLineTriangleTest does: its block then gets the vcallms's 0x80 (below) but is still scheduled, which is what the
  game's code shows. `__I_c2` emits the same instruction but sets no flag. Existing VU0 assembly can affect scheduling
  on either side of the block. When replacing it, verify the surrounding instructions as well as the VU0 operation
  itself.
- Read disassembly with `objdump -dz`: without `-z`, runs of zero words (the nops Metrowerks pads after
  `div.s`/`sqrt.s`, which it schedules across blocks) print as `...` and look missing.
- A gcc-style `asm volatile(...)` and Metrowerks' own `asm(...)`/`asm {}` emit the same instruction but don't
  compile the same: `asm volatile` changes delay-slot filling across the whole function, depending on where the
  statement sits, and turns the IR optimiser off wherever it sits (next point). A branch target's first
  instruction copied into the delay slot with the original left behind (the branch goes to target+4) is common
  Metrowerks output, but when it differs from ours near an asm statement, try both forms of that statement
  (RpAnimBlendClumpUpdateAnimations' `sync`).
  `CMaths::Sqrt`/`RecipSqrt` are `asm volatile`, and need to be.
- A gcc-style `asm volatile` anywhere in a function, inlined ones included (`CMaths::Sqrt`, `CVector::MagnitudeSqr`),
  switches Metrowerks' IR optimiser off for the whole function (mwccps2.exe 0x500ba0 sets the flag at 0x5b7f7d, and
  0x4d4870 then skips its pass loop): no loop rotation, copy propagation, common subexpressions, strength reduction or
  invariant motion, wherever the statement sits. `asm(...)` without `volatile` and `asm {}` leave it on. So a game
  function with all its loops in the `b test` shape and its expressions recomputed may have one of these inlined
  (Population.cpp's AddPed: with the optimiser on it's 505 instructions where the game has 521).
  Without it nothing carries a constant across blocks either, so a float constant the game keeps in a saved register
  for later stores (`mtc1` once, then `swc1 $f21` where the source writes `x = 1.0e24f;`) was a variable in the
  original (Collision.cpp's ProcessColModels, 124e5c). The same goes for a 0.0f held in a saved register across a call
  and used as an operand (ProjectileInfo.cpp's AddProjectile: `c.eq.s $f22,$f24`, `mov.s $f21,$f22`, SetTranslate's y
  and z, with `mtc1 zero,$f22` at each case's start): a variable assigned in each case, and since variables keep
  their operand order, `fZero == ThrowForce` where the game's register comes first.
- In a function the IR optimiser skips, an assignment through an inline that returns a reference
  (`mat.GetTranslate() = v`, `GetForward()`, any `T &Get() { return m; }`) goes through an address register, a member at a
  time (`addiu v0,sp,240`, `swc1 $f0,0(v0)`, ...); assigning the object itself (a member, `*(CVector *)&mat.tx = v`)
  stores straight to its offsets (`swc1 $f2,240(sp)`), loads first. So a game copy into a matrix row or a member with
  no address register was not written through the accessor there (AddProjectile, 13073c).
- A `switch` compiled as a chain of compares tests its labels in reverse source order, the last label first (`case 16:
  case 17: case 39:` tests 39, 17, 16), so the game's compare order gives the order of the labels (AddProjectile's second
  switch, 130ab0).
- A sweep (2026-12-17) of every unmatched Metrowerks function (main, MC.PM, INIT.PM) for the three patterns above (a
  constant kept in a saved register across calls, a direct store where ours goes through an address register, a
  compare chain in another order) found none left: what remains is register numbering, stack layout and scheduling.
- In a function the IR optimiser skips, an asm volatile (gcc-style or `asm volatile {}`) can take common
  subexpressions and copy propagation away from the code after it well past its own block, through branches and
  calls: Collision.cpp's SphereCastVersusVsPoly, which inlines TestSphereTriangle, got every 1/4096 and 1/128
  rematerialised and each short copied, sign-extended (`dsll32`/`dsra32`), into DecompressNormalFloat's parameter until
  nothing in the inlined function was volatile; the game loads each scale once and converts the shorts as they are
  (128d60). An asm holding `vcallms` (volatile or not) does the same to the code before it in its block only. So code
  after an inlined VU0 helper that looks unoptimised where the game's isn't points at a volatile asm the game didn't
  have there.
- How the back end does that (mwccps2.exe, checked with scratch copies and small test files, 2026-12-17). Its local
  CSE (LocalCSE.c, 0x4bdab0) works on extended basic blocks (0x4bdcb0: a successor with a single predecessor carries
  on with the table), copy propagation included, and makes no replacements in a block whose flags have 0x80 or 0x100
  (it still records the block's values). A call (`jal`, flag 8) empties the table; an entry also dies when its result
  register is redefined. Code generation keeps a per-function asm state (0x5b7f26, cleared for each function at
  0x437e5b): the first volatile asm instruction starts a new block and sets 0x80 in the state (0x4ccb9e), and every
  asm instruction emitted after that, in code-generation order, ORs the state into its own block (0x4cd834). So after
  the first instruction of an asm volatile, every later block that holds any asm instruction loses CSE, copy
  propagation and zero-extension elimination (`lhu` then `andi 0xffff`), and blocks without asm keep them: a volatile
  `cfc2.i` in a loop's body leaves the triangle loads before it alone (they were generated earlier) but not those of a
  later loop; an `asm volatile("")` with no instruction does nothing. `vcallms`/`vcallmsr` (opcodes 0x24f-0x251) set
  0x80 on their own block whether volatile or not (0x4cd65e), which is the "code before it in its block"; `__I_c2`
  isn't an asm instruction and sets nothing. Of the three CSE runs before register allocation (0x436b50), the one
  after 0x4c1ed0 is the one that merges the triangle loops' addresses. Zero-extension elimination is a separate
  peephole pass (rules registered through 0x4be0a0, the `andi` rule at 0x512680, driver at 0x4be150) with the same
  gate as CSE: it skips blocks with 0x80/0x100 and only folds an `andi` into a load in the same block. Neither pass
  clears its table at a flagged block, so code after one can still reuse values from before it.
- `.set noreorder` and `.set reorder` (pseudo-op 0x461, 0x4cd5c0) each start a new basic block (unless the current one
  is empty) and set its flags to the asm state: noreorder ORs 0x4088 into the state (0x80: no CSE or zero-extension
  elimination; 0x4000: no delay-slot filling for the block's branch, 0x4c769d; 0x8: not scheduled), reorder clears
  0x4088 *including an asm volatile's 0x80*. Only asm-holding blocks and directive-made blocks take the state, so a
  noreorder stretch costs CSE only in blocks with asm in them, and a `.set reorder` gives the code after a volatile
  asm its CSE back. An asm volatile's new block is only started while the state has no 0x80, so inside a noreorder
  stretch it starts none. One placement fits all of the game's VU0 collision code (Collision.cpp, 2026-12-17): each
  asm that moves VU0's data is a `.set noreorder` ... `.set reorder` pair (a triangle's quadword loads,
  LOAD_COL_TRIANGLE_QUADS; each result read, `cfc2.i` and the result moves), and the microprogram's start is plain asm
  ending in its `vcallms`, with no directive. The signs: the plane's `i * 8` worked out again after the triangle's with
  no `andi` (the loads' block), sp+0 worked out again in the start (the vcallms's 0x80) while that block is still
  scheduled (an independent copy issued between a constant's `lui` and `mtc1`, ProcessVerticalLineTriangles 122800: a
  noreorder block would keep them together), a result test's empty delay slot (IsStoredPolyStillValidVerticalLine's
  old `asm("nop")`), and SphereCastVersusVsPoly's CSE back after its inlined test. Bracketing the start too, or
  leaving the loads open until the result read, each breaks some of these functions. Syntax:
  in a gcc-style asm string a directive must come first (`".set noreorder\n\tlh ..."`); after a register operand
  Metrowerks reads `.set` as a VU field suffix and fails with "')' expected", so a closing `.set reorder` is an
  `asm(".set reorder");` of its own (or follows a `)`, with a trailing `\n`).
- Metrowerks has a whole-function mode in which the delay-slot filler moves nothing between blocks: a slot is filled
  only by copying a branch target's first instruction (the branch goes to target+4), the original stays behind dead
  after a `b`, and fall-through slots stay empty (the frame size can change too). Known triggers, anywhere in the
  function and through inlining: a `switch` whose cases only jump away (`case -1: break;`) and whose `default` has
  code (pickups.cpp's WeaponForModel); and a gcc-style `asm volatile` near the end of the control flow
  (`CMaths::Abs/Min/Max/Sqrt` included), in the last straight-line code before the return or ending an if-arm that
  jumps over an `else` (PlayerPed.cpp's SetRealMoveAnim). When the game shows dead target copies and empty
  fall-through slots where ours fills them, look for one of these rather than adding nops. The filler's driver
  (0x4c7a30, called at 0x437225) runs the moving filler (0x4c7690) on every block only when the function was compiled
  at optimisation level 3 or more (the per-function snapshot 0x5a5c85) and isn't a generated thunk; otherwise only the
  copying one (0x4c73d0), and blocks with 0x4000 (a `.set noreorder` stretch) are left alone in either mode. Empty
  slots confined to VU0 code are the stretch, not this mode (ProcessColModels: 253 nops before the stretch was
  modelled, 302 now, the game's 299).
- Outside that mode, a conditional branch's slot (mwccps2.exe 0x4c7690) takes an instruction from the branch's own
  block if one can go; failing that, the branch target's first instruction, moved if the target has no other
  predecessor and otherwise copied (the branch then goes to target+4). The fall-through block's first instruction
  is moved up only if the target's first instruction is ruled out, and only if the fall-through has no other
  predecessor. The target is ruled out when its block is empty, when its first instruction's flags & 0x48000106 are
  set (0x40000000/0x08000000: already in or copied into a slot, which branches carry too; 0x2: a load; 0x100: a
  pseudo-op such as `p2alignl`), or when that instruction's destination is in the branch block's live-in or live-out
  set (0x4c7320; the sets are at block+0x8 and +0xc of the record u32[0x5b67a4 + 12 * class] + 16 * block number).
  A target whose first instruction is a plain address `lui` (operand type 5 at +0x34) passes all of these, but it is
  never copied (0x4c7923), so the slot stays a nop. So a slot the game fills from the fall-through where ours has a
  nop means the game's target began differently at that point. Under `-O4,p` a padded target begins with
  `p2alignl` and is passed over that way. In a size-optimised unit (no padding) such a target is a label whose block
  ended up empty: a label takes the current block when that is empty (0x4ae430) and starts a new one otherwise, so
  two labels in a row only make an empty block if something was emitted between them and deleted later. The IR
  optimiser merges labels with nothing between them (`IRO_RemoveLabels`/`IRO_DoJumpChaining`: an if's join, a
  switch's exit and a `break` become one label whatever the nesting; an emptied `if`, a dead store, an empty loop, a
  bare label, `(void)x;`, a `default: break;` or an empty `else` there leave nothing), but not across a copy it
  keeps, and a copy whose two registers are coalesced is deleted after allocation (0x4bc3cf), before the filler: a
  redundant `p = q;` that the join reads (`p` set from `q` before the branches too, so two definitions reach the use
  and copy propagation leaves it) gives exactly the game's fill. Stats.cpp's BuildStatLine matched that way
  (2026-12-22): `pText = TEXT;` at the end of the switch's default arm sits between the if-chain's end, where the
  NumberPtr test and the jump table's bound go, and the switch's exit, and the join reads `TheText.Get(pText)`; the
  original's statement there is unknown (TODO in the source). The other empty targets found (a sweep of the 14 `-O4`
  units' functions, 2026-12-22) are labels just before the epilogue, a block of its own (an inlined constructor's
  `if` ending `return new T(...)`, a `MIN` before a `return`); `&&` in an `if` is none (the front end makes two
  `IfNot`s to one label). The same deleted copy is why an empty block follows
  a call whose result is unused (the return value's move, B61 after the last case's `jal`), and where the optimiser
  is off (an inlined `asm volatile`) labels aren't merged and every join of two labels is one. Traced with a
  breakpoint at 0x4c7848 (ebp the target block, edi the fall-through, [esp] the target's first instruction) and on
  0x4ae550 (an instruction's removal, with the caller).
- **Which branch targets are padded** (traced under gdb, 2026-12-21): `p2alignl` (opcode 0x460, emitted by 0x4b0510)
  goes in only where code generation meets a label *statement* (statement kind 2, 0x43832f -> 0x436230), and a
  switch's jump table (0x51140c); never in a unit optimised for size (0x5a5d32 set: `-O4` with no `,p`, so none in
  Stats.cpp). Every label left after the IR optimiser gets one, whatever its predecessors or position: an else arm, an
  if's join, a loop's test or body, a `goto` target, an inlined function's return label. Targets the back end makes
  for an expression (`?:`, `&&`/`||`, MIN/MAX) get none. The assembler pads only a label at 4 mod 8, so such a nop comes
  and goes with the length of the code before it: ProcessVerticalLine's nop at 122eb4 is its if's join, which a cut
  three instructions shorter put at 0 mod 8 (and ProcessLineOfSight's, the other way round).
- **The IR optimiser turns `if (c) v = a; else v = b;` into `v = c ? a : b`** (RebuildCondExpressions, 0x5358f0 ->
  0x5348b0, in IRO_RegenerateExpressions; from `-O1` on and with an asm volatile in the function too), and with it its
  else and join labels go, so the else arm loses its padding (RenderFogOverride, 0x0051C040). The same happens to the
  `goto` form and to an inline's `if (c) return a; return b;`, and with braces, an empty statement or a local copy in
  an arm. It's left alone when an arm is anything but one assignment to the same local (another statement, a member
  or global, an address-taken local), when a use of v can also see another definition of it (v carried round a loop,
  or used after it with an earlier value: the arms must be the only definitions reaching each use), or when a use is
  the operand of an op-assignment or `++`/`--` (`x -= v`, `x = x - v`; the table at 0x5b46c8). So a game else arm that
  is padded where ours isn't was statements in the original.
- **Block weights come from the IR optimiser's loops**: the colourer's weight for a block (8 per loop level) is
  8^LoopDepth of the IR node its statement came from (0x501180, at IRO_Delinearize), and LoopDepth is set by
  IRO_FindLoops (0x505220): a node is a loop header when it dominates one of its predecessors. A node with no
  predecessor dominates only itself (IRO_RemoveUnreachable leaves some, such as an empty loop's body, which the loop's
  jump to its test skips), so every node it reaches loses the dominators above it: an empty `for (j = 0; j < n;
  j++) {}` inside a loop's body (deleted later, by IRO_RemoveAllEmptyLoops) makes the enclosing loop no loop to the
  optimiser, unrotated (a jump to its test) and weighted 1, while sibling loops keep their own level (InteriorShop.cpp's
  Shop_FurnishAisles, matched 2026-12-22 with libGTASA's empty loop). A game loop left in the `b test` shape among
  rotated ones, or saved registers that fit only with its blocks unweighted, points at this. The dump below prints each
  node's `LoopDepth` and `Dom`.
- **The IR optimiser's own dump** is built into mwccps2.exe, switched off: `tools/mwcc-irodump.py SRC [FUNC] [--last]`
  switches it on under gdb and prints the flowgraph after each pass (copy propagation, CSE, RebuildCondExpressions,
  ...), `--last` the tree the back end gets (`before IRO_Delinearize`). Use it to see what a source form turns into
  before register allocation and scheduling: whether an if/else survived, which temporaries exist, the order of an
  expression's operands.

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
   one, so the highest-numbered such value gets `$s0`. (A value with as many neighbours as there are registers, 25
   integer or 32 float, is set aside by the simplifier and coloured before the others. Physical registers count as
   neighbours, so a value live across a call starts with about 19 and often gets there in a function of a few hundred
   instructions: see *Replaying the colourer* below.)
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
  Likewise a plain operand (a variable, a parameter or a load) is put ahead of a computed one: `(a * b) * c` and
  `c * (a * b)` are both `mul.s fd, c, ab`, and with `float d = p - q;` written before, `ATan2(K * r * d, ...)` gives
  `d` first whatever the order. Not when the variable is the one being assigned and the constant a literal: `t = p -
  q; t = ATan2(-1.0f * r * t, ...);` keeps `(-1.0f * r)` first, where a separate local `d`, or a `static const float`
  in place of the literal, puts t first (CAutomobile::UpdateWheelMatrix, 0x150838: that form matched it).
- **The operand needing more registers is generated first**, so moving part of an expression into a local reorders
  it: in `g = (g & ~0xFFFF) | ((a | b | c) & 0xFFFF);` the right side is worked out first and g's load and the mask
  come after it; with `t = a | b | c;` ahead and `(t & 0xFFFF)` on the right, the left side is (PC_GrassRenderer.cpp's
  GrassBridgeCallBack, as PS2WaterSetup.cpp's alphaTest).
  The same goes for constants: in `x = (a - b) * 0.5f + 1.0f;` (parsed `1.0f + 0.5f * (a - b)`) the product needs
  more registers than 1.0f, so 0.5f is materialised (numbered) first; with the difference in a variable (`x = a - b;
  x = x * 0.5f + 1.0f;`) the product needs no more than the constant, the sum's operands go left to right and 1.0f
  comes first (CCarCtrl::GenerateOneRandomCar's MinDistAwayFromNode, 1c1868, matched 2026-12-22). So a game that
  materialises an outer constant before an inner one had the inner operand in a variable. libGTASA's DWARF showed
  the form here: the variable's location list starts at the difference's vsub, has a hole over the product and
  resumes after the sum, which a single initialiser can't give, so where a near miss's constants or operands are
  numbered in an unexplained order, read the location lists of the locals involved (Android's
  `tools/locals.py`, `llvm-dwarfdump --name=`) for values a variable held mid-expression. The DWARF's other parts
  help as much (four more matches, 2026-12-22): a scope that starts after a test's branch means the test was outside
  the block (RemoveLocTris, below); the decl lines of a block's locals and of its inlined calls give its statements one
  per line (FixHeading: `CVector APrime;`, `APrime = vCar;`, `APrime *= alpha;` on three lines, where Android's
  initialiser copies vCar through memory here); a block with no locals of its own rules out helper locals
  (CWeaponEffects::Render's inset arrow); and `[no location]` locals are dead code the original had (CClouds::Render,
  next point but one). The line table (`llvm-dwarfdump --debug-line`) maps each ARM instruction to its line.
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
- **A local declared in an inline is numbered at the call**, ahead of the inline's constants: `inline short C(const
  float f) { float t = f; return t * 60.0f + 0.5f; }` numbers the argument's load first (`mul.s` still takes 60.0f
  first), where `return f * 60.0f + 0.5f;` generates the load at its use, after 60.0f, and assigning the parameter
  (`f = f * 60.0f + 0.5f;`) numbers f first but generates 0.5f before 60.0f (AnimBlendSequence.h's
  CompressKeyframeTimeFloat: CAnimManager::LoadAnimFile needs the copy, CompressKeyframes matches either way). The
  same copy in the caller (`float t = x;`) is folded back into the load. So when one user of an inline wants an
  argument numbered early and another doesn't care, try a copy in the inline; when two conversions in one function
  want different orders, they were two forms (fxLoad.cpp's fixed-point loaders: the times written out, the keys
  through FxKeyToFixed). Whether the copy survives depends on the unit (a scalar local's copy was folded under
  `cpp_extensions on` in a test file), so check it in the real unit.
- **An integer sum `a * k + b` (k a constant, b a plain load) loads b first whatever the terms' order**; a cast of
  its own on the product (`(int32)(a * k) + b`) makes it work the product out first, but under `cpp_extensions on` a
  cast to the same type is dropped, and only one that changes it keeps the order (`(int32)(uint32)`, or `(uint16)`,
  which adds an `andi`, or `(int32)(h * 60u)`). Seen in CClock::GetMinutesSinceMidnight's copies (CClouds::Render,
  CTimeCycle::CalcColoursForPoint), where the game has the hours' product before the minutes and no plausible source
  for it yet: reading the hours through `GetGameClockHours()` (or a local in the inline) loads them first but still
  numbers the minutes ahead of the product; a local or an inline for the product splits the sum around the seconds.
  Clock.h has `(int32)(uint32)` there for now, a workaround marked TODO.
- **A dead comparison's loads can survive**: with the IR optimiser off, the back end's dead-code pass removes the
  body of `if (w != h) a = ...;` (a dead), then the branch (now to the next block), but not the loads it read; `<` or
  `>` leave their `slt` too. The join stays a padded branch target, though, so it costs an alignment nop where the
  next instruction is at 4 mod 8 (CClouds::Render's dead raster loads, 0x002EC404, aren't this for that reason).
  Dead locals that take a load and are then halved leave the loads too, with no branch or label: CClouds::Render's are
  libGTASA's location-less `frameBuffer`, `ScreenWidth`, `ScreenHeight`, `HalfScreenWidth = ScreenWidth / 2` and
  `HalfScreenHeight` (matched 2026-12-22); without the halves, or with `>> 1` for them, the loads go as well.
- **A constant passed to an inline is numbered after the other argument's load even as the first argument**:
  `MultNorm(1.0f / 255.0f, p->x)` generates the load, then the constant (`mul.s` still takes the constant first), where
  the product written at the call, `NormalizeMultErr(p->x * (1.0f / 255.0f))`, materialises the constant first. So a
  lowest-bit-cleared product whose constant the game numbers first was written out (CTimeCycle::CalcColoursForPoint's
  ambient scaling, 27a4bc).
- **An asm output is a value of its own only if it has its own destination**: four asms writing one `RwUInt128 q`
  that is then copied into `aQuads[n]` make q one value live across all four, where `"=r"(aQuads[n])` gives each
  quadword a short value (CCollision::ProcessColModels' plane quadword in v0, 1247b4; 505 to 474 differing). A dead
  store isn't removed by the IR optimiser either: `bool b = true;` that nothing reads survives to the back end, where
  the local CSE can turn a later `x = true;` into a copy of it (CCarCtrl::GenerateOneRandomCar, 1c0b50).
- **`if (f)` and `if (f != 0.0f)` differ for a float**: the comparison with the literal puts 0.0f first (`c.eq.s
  zero, f`, 0.0f numbered first), the plain test compares f first (CClouds::Render's rainbow test, 0x002ED334).

A harness for trying these: compile a test file with the unit's flags (`wibo tools/compilers/mwcps2-3.0b52-030722/
mwccps2.exe -c -O4,p -pragma 'cpp_extensions on' -lang c++ -nostdinc -gccinc -Iinclude -Isrc -prefix ps2_prefix.h
-o t.o t.cpp` with `MWCIncludes=.`) and read it with `objdump -dz -M no-aliases,gpr-names=o32`.

**Replaying the colourer.** The colourer's input can be read out of a real compile instead of guessed, and
`tools/mwcc-regalloc.py` does it: it compiles a function's unit with its flags under gdb (wibo runs mwccps2.exe as
native 32-bit code at its own base, so gdb can stop it in the allocator), reads the interference graph, the push
order, the spill costs, the colours and the code at the allocator's entry points (`tools/mwsim/gdb_dump.py` lists the
breakpoints and the compiler's structures; dumps in `build/mwsim/`), replays simplify and select on every round of
every register class and checks them against the compiler's (`tools/mwsim/__init__.py` has the model):

    python tools/mwcc-regalloc.py AddPed                     # finds the unit; --src src/...cpp, --target mc to name it
    python tools/mwcc-regalloc.py CPopulation::AddPed --explain --class 0   # each value: register, push, lower ones
    python tools/mwcc-regalloc.py AddPed --why 32=s0         # who holds $s0 among v32's neighbours, popped when
    python tools/mwcc-regalloc.py AddPed --game              # per value: ours, the game's, what holds the game's
    python tools/mwcc-regalloc.py ProcessColModels --class 0 --round 1 --drop-edge 912,8 --values 242,243,244
                                                             # what if v912 didn't interfere with $t0 (8)
    python tools/mwcc-regalloc.py AddPed --file build/try/Population.cpp     # a variant, the unit's flags
    python tools/mwcc-regalloc.py AddPed --numbering --class 0          # the values in number order, each with its line
    python tools/mwcc-regalloc.py HydraulicControl --schedule --lines 857   # generation order -> first schedule's order
    python tools/mwcc-regalloc.py --all                      # every Metrowerks unit: every round replayed exactly?

Values are named by the local they hold (`pPed`), the IR optimiser's temporary (`@14226`) or where they're first
defined (`B3.4 lw L576`: block 3, instruction 4 of `--listing`, from source line 576; every instruction carries the
line of the statement it came from, an inlined call's code the caller's). `--game` aligns our code with the game's and
gives each value the game's register where ours has it (its summary's `differ` counts the instructions that aren't the
game's, an operand order included, which no value's register shows); `--numbering` lists the values in creation order
(named locals, then `@` temporaries, then the rest as code generation reaches them) with the line each came from, which
is the first thing to read when two values' registers are swapped; `--schedule` prints each block in code generation
order (read just before the first scheduling pass) with where that pass put every instruction, which separates a
generation-order difference from a scheduler choice; `--edge`/`--drop-edge`/`--cost` replay a changed graph and list
the values that move. A variant given with `--file` is compiled as the unit whose source it starts like.

The replay gives the compiler's own pushes and colours for every class and round, spill rounds included, of every
Metrowerks unit (all 416 units of the nine targets: 18215 colourings, 317 of them after a spill, 17133 in main;
2026-12-17; `--all` takes about 30 seconds), and says which neighbour took each lower register. What it showed:

- **"Highest number first" holds within one sweep.** The first sweep pushes every value with fewer than K neighbours,
  lowest number first; a value with K or more waits for a later sweep, after enough of its neighbours have gone, and is
  then popped, so coloured, before every value of the earlier sweeps whatever their numbers. Long-lived values (loop
  counters, hoisted addresses, anything live across a call) are typically second-sweep values and pick first. In
  CCollision::ProcessColModels the three addresses StoreSphereTriangleHit's loop hoists (1247e4) are second-sweep
  values numbered 242-244, and two temporaries of the hit's stores (the `lbu` at 1249a4 with 25 neighbours, the hit
  pointer with 28) go in the same sweep with higher numbers and take `$a0`/`$a1` first; in the game those two get
  `$t2`/`$t1` (first sweep) and the addresses `$a0`-`$a2`, so the game's temporaries have fewer neighbours.
- **A register an asm statement names is a neighbour wherever it is live**, and `ldr`/`ldl` read their destination:
  VuVector.h's `ldr t0, 0(pIn)` makes `$t0` live from every point that can reach it without a call or another write of
  `t0`, which in ProcessColModels is most of the function (about 600 values have `$t0` as a neighbour), the two
  temporaries above included: with a plain load in its place (a test, not a fix) the addresses move one register
  towards the game's.
- **One neighbour can decide a block.** CShadows::RenderStoredShadows' water corners 1 and 2 differ from corners 0
  and 3 only because each has one more interference edge. In corner 1 it's the `addiu` of `nextY = Y + 2`, which the
  first schedule issues at position 33, while the shadow's `&Coors.z` (used by both dot products) is live. That gives
  the address 27 neighbours, where corner 0's has 26. With only two lower-numbered neighbours pushed before it, it
  doesn't get below 25 in sweep 1, so it's coloured early (`$v0`), and the block's other addresses and temporaries each
  move one register. `--drop-edge 674,50` gives corner 1 exactly the game's registers (2026-12-22). Declaring nextY
  elsewhere (with nextX after corner 0, both at the top, or after the second call) is worse: with nextX, corner 0's
  address gets the extra edge instead.
- **Values of equal degree come off in one sweep.** In CPopulation::AddPed the values live across the calls
  (PedType, PedOcc, vecPosition, weaponType, pPed) all reach 25 neighbours; pushing bGiveDefaultTask (lowest cost per
  neighbour) frees them in one sweep, so they're pushed in number order and the highest number gets `$s0`. The game's
  registers didn't fit any declaration order of those five; `--game` showed why: ours had weaponType in `$s1` in both
  the civilians' and the gangs' cases, where the game has the civilians' weapon in `$s2`, the gangs' in `$s1`, and the
  gangs' random number, which crosses no call, in `$s2` too (`mfc1 s2,$f0` at 1ac008). The random number and the
  civilians' weapon were one variable (one value even though they're in different cases of the switch, so in a saved
  register) and the gangs' weapon a local of its own, a sixth value; declared after pPed, that gives every register
  as the game has it (matched 2026-12-17). So a value in a saved register that crosses no call can be part of a
  variable that crosses one elsewhere.
- **When nothing can be pushed**, the value with the lowest cost per neighbour goes (the cost: the block's weight for
  each definition and twice that for each use, a rematerialisable value's uses once and its definitions negative; on a
  tie the highest number).
- **A saved register, once handed out, is the lowest free choice for later values**: select adds `$s0`, `$s1`, ... to
  the volatile set only when nothing is free, but after that `$s0` (16) goes before `$t8`/`$t9` (24, 25).
- **Constants and temporaries the IR optimiser makes** (`@11777`) are numbered after every named local, in the order
  the optimiser creates them: CPlantMgr's RemoveLocTris gives its strength-reduced `i * 4` (`@4168`) a number above
  pLocTri, so the offset gets `$s0` where the game has the pointer, and PostEffects.cpp's UnderWaterRipple numbers its
  two `<< 16` subexpressions the other way round from the game. RemoveLocTris's two are values of the same sweep, so
  the game's pointer was numbered above the optimiser's offset; one pLocTri for both blocks, a reference to the
  array's element or the element written out each time don't do it (2026-12-17). The pass that can give a variable's
  value a number that late is IRO_SplitLifetimes (0x533e30, the optimiser's last pass, after strength reduction and
  the CSE): for each variable the web of its first definition in code order keeps the variable, and every other web
  becomes a new temporary (0x533d10; the trace prints `Splitting range for variable` with the web's def and use
  sets). One pLocTri for both blocks splits off the second block's web, not the first's. What the game has is
  neither (matched 2026-12-22, from libGTASA's DWARF, where each pLocTri scope starts after the null test's branch):
  `if (pEntry->m_LocTriArray[i]) { CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i]; ... }`. The second read is a
  common subexpression of the test's, and the second pass's CSE (after strength reduction) makes it a temporary
  numbered above the offset. So a pointer that the game numbers above an optimiser temporary may be a re-read of
  something the code just tested. The other way to get there: **a loop counter shared with an earlier loop**. In
  RenderFogOverride the drops' loop counter `drop` was numbered with the locals, below its strength-reduced offset,
  until the zeroing loop before it (`for (i = 0; i < numDrops; i++)`) used `drop` too: that loop's web keeps the
  variable, and the drops' loop's web becomes a temporary numbered above the offset, so it pops first (`s0`, offset
  `s1`, as the game has it; matched 2026-12-22). So a counter the game numbers above its loop's optimiser temporaries
  may be a variable that an earlier loop counted with.
- **An op-assignment can change who is pushed optimistically**, because it changes the references and so the cost.
  RenderFogOverride's `RwInt32 grey = fade * 0.1f;` written `RwInt32 grey = fade; grey *= 0.1f;` (the form the
  game's `mul.s fd, shade, 0.1f` operand order wants, see above) gives fadeShade two more references in a block of
  weight 8, so when simplify sticks at the strips loop fadeShade's cost per neighbour is no longer the lowest:
  halfWidth (27 / 54) is pushed instead and gets the game's `$t9`, and fadeShade stays for the last sweep (`$s3`). That
  one change took the function from 314 to 14 differing instructions. When `--explain` shows the game's registers
  need another value pushed at a stuck point, `--cost V=N` shows what follows, and an extra use or a different form
  of the statements that use V is the source change to look for.
- **A value the IR optimiser hoists out of a loop numbers above the loop's named locals and the back end's
  temporaries come above it**, so in a sweep where they all wait it pops before the macros' pointers and after the
  block's loads' temporaries. CCollision::ProcessColModels' triangle loops have the game's registers only with named
  pointers for what the loops' starts use (`const RwUInt128 *pQuads = aQuads;`, the line's end, the bound sphere),
  declared after the first start: a named local is numbered at its declaration, below the loop's, and one long-lived
  enough waits for a later sweep and pops first (the line's end then takes v1 after pQuads' v0, 125e50; 129 to 8
  instructions, 2026-12-22). Which of the hoisted values gets a pointer, and in which order, matters (A's list loop:
  the sphere's pointer before pQuads; either alone is further off), and the original's form isn't known (TODO(#1571)).
- **`@` temporaries are numbered in `@` order, the front end's before the IR optimiser's**: an inline's local (or
  parameter) becomes one of the front end's, so moving a value into an inline can't number it above an optimiser
  temporary (RemoveLocTris with the first block in an inline taking the pointer: the pointer `@4029`, the offset
  still `@4179`), and with the optimiser on a dead first assignment (`pLocTri = NULL;` before the loop) is removed
  rather than giving the variable a first live range of its own. Two common subexpressions can come from different
  optimiser sweeps over the blocks: UnderWaterRipple's last row has `(y * 16 + 8) << 16` as `@10804` and
  `(y * 16) << 16` as `@10840`, with B0-B13's temporaries in between, so brackets and operand order there change
  nothing (the game has them the other way round; 2026-12-17). The flow graph dumps show why: the first pass's CSE
  makes both (`@10804`, then `(y << 4) << 16` as `@10808`), but `SCE_GS_SET_XYZ(0, y * 16, 0)` folds to that
  temporary alone, a plain copy, so copy propagation removes `@10808` and the second pass's CSE makes it again as
  `@10840`; the V's temporary is ORed with the U and stays. (`8 + y * 16` is the same expression to the CSE.)
- **A float constant written at each use is materialised once per block, numbered at its first use**; a non-const
  local holding it is one long-lived value instead (CWeaponEffects::Render's 0.8f as `float fScale`: 32 neighbours,
  a late sweep, `$f0`), and a `const float` local is folded back into the literal. In that function the game's registers need
  0.8f numbered before `triPts[0]`'s `+=` loads that precede its first use, which neither gives (2026-12-17).
- **The first scheduling pass issues an out-of-line call's argument moves as soon as nothing earlier in the list
  ties with them**: they have no predecessors, and in a block whose length is set by the FPU and the loads they are
  often the only ready instructions. HydraulicControl's wheel loops generate `dmove $a3, $zero` (GetWheelPosn's
  `false`) last; `--sched-replay` shows why it issues at cycle 6, ahead of the line pointer's `addu` at 7: the
  `lw` of `pColData->m_pLineArray` issues at cycle 1 (the `zext` of `i`, generated first, wins cycle 0 on the tie,
  both scoring 17), so the `addu` that needs it isn't ready before cycle 7, and at cycle 6 only the `la` and the
  `dmove` are. With the `lw` generated before the `zext` (`--sched-order B92:0,15`) it issues at cycle 0, the `addu`
  wins cycle 6 (score 13: it ends two values) and the `dmove` goes at 7, after it, as in the game. Computing the
  fNewUpper/fNewLength pair after the line pointer moves the pair's `sub.s` but breaks the other loops' operand
  orders (2026-12-17), and putting the whole `aWheelColPts` statement first still generates the `zext` first
  (2026-12-21). The game's second wheel loop (the standard limits, B113, 0x143468) has the `lw` first: it reads the
  old line end into fOldLowerPos ahead of fNewUpper, a dead assignment (the variable is set again after the loop).
  The back end's dead-code pass drops that `lwc1`, but the local CSE has already made aWheelColPts' later load of
  `pColData->m_pLineArray` and the `addu` of the line's address copies of the dead statement's, so they stay where it
  was, numbered there (matched 2026-12-22).
- **A dead statement can leave its address arithmetic behind** (IR optimiser off, which would drop it): the back end's local CSE runs before its dead-code
  pass, so a dead assignment's load goes, but whatever a later statement of the block shares with it (the base load,
  `i * 32`, the `addu`) stays at the dead statement's place, with its numbers. A dead statement that shares nothing
  leaves nothing (the pass removes whole chains). The game's sign is a block whose address work comes earlier than its
  first real use.
- **An indexed address's operand order depends on how it is used**: an element's member read in place (`p[i].z`, a
  non-zero offset) is `addu t, i * size, p` with the offset in the load; an address kept as a value (`&p[i]`, `p + i`,
  `i + p`, `&p[i].z`, a reference or a pointer to it, `GetLine(i)`) or a member at offset 0 is `addu t, p, i * size`,
  whatever the source's operand order.

## Metrowerks instruction scheduling

When ours has the game's instructions in another order (two `mul.s` swapped, stores in another order), the cause is
the scheduler's tie-break, and the fix is in the order code generation produces. mwccps2's list scheduler
(Scheduler.c, with the R5900 model in MIPSSimulation.c) runs twice on every basic block of more than one instruction:
once before register allocation (virtual registers; `li.s`/`li` still single macros, expanded into `lui`+`mtc1`/`ori`
later) and once after it (physical registers, so reusing a register adds an ordering edge).

1. **Dependences**, built from the block's last instruction up (0x4c3e20): a register's definition before its later
   readers (up to its next definition) and before that next definition, a use before the next definition; the
   special registers (HI/LO, the FP condition, the accumulator) likewise. A load before every later store it may
   alias, a store before every later load and store it may alias: the IR's alias objects decide (two accesses through
   the same pointer count as aliasing whatever their offsets, `o[1] = ...; o[0] = ...;` keeps that store order; two
   different stack locals or globals don't, so their stores are free to move). With the IR optimiser on, a global's
   members get exact ranges (alias kind 1: the location, offset and size) however they're reached: a member or a
   bitfield (`disp[0].pmode.ALP` is one byte at +1), a pointer local, an inline returning the address, a `u_char *`
   cast, a loop it unrolls; only a variable index (`disp[gi]`: the element's access a set, kind 2) or a structure copied
   through a cast pointer (`a = *(T *)&g.m;`, a set of every address-taken object, lwc1/swc1 pairs) is wider
   (DisplayGs.cpp's InitialiseDisplayBuffers, 2026-12-22: a harness file read through `tools/mwsim/dump.py`'s compile_dump with
   `sched=1`, which prints each instruction's alias object). A call (or anything else with flag
   0x100108) after everything before it and before everything after it; an instruction with no successor before the
   block's final branch. An edge's latency is the *earlier* instruction's latency, for the anti and output edges too,
   0 for the call and branch edges; only the first edge made between two instructions counts.
2. **Latencies** (FUN_004c1ff0): loads 6, `mul.s` 5, `add.s`/`sub.s` 4, `div.s`/`sqrt.s` 31, `rsqrt.s` 61, `cvt.*`
   6, `c.*.s` and `mtc1`/`mfc1` 2, `mult`/`mul` 4, `mfhi`/`mflo` 3, the R5900's `mula.s`/`madd.s`/`adda.s`/`msub.s`
   1, `abs.s`, `neg.s`, `mov.s`, integer ALU and `li.s` 1. An instruction's **height** is the longest latency path
   from it to the end of the block (its own latency included), its **slack** the block's longest height minus it.
3. **Issue**: cycle by cycle, at most two instructions a cycle. An instruction is *ready* when its predecessors have
   issued, each edge's latency has elapsed, and its unit is free: the two integer pipes, the load/store pipe, branch,
   and the FPU, which keeps the FPU for its occupancy (0x4c20d0, mostly its latency), so FPU instructions go one at a
   time. `lwc1`, `swc1`, `mtc1`, `mfc1` and `mov.s` count as FPU instructions too (the unit table maps COP1
   loads/moves to the FPU class), and an FPU instruction also takes the first integer pipe for its cycle.
4. **Choice among the ready instructions** (0x4c4140), the list being the block's input order:
   - **First pass: register pressure.** The first pass picks the ready instruction with the lowest *pressure score*,
     the earliest in the list on a tie. It is meant to apply only once some register class's live count reaches its
     number of registers, but the two reserved classes have 0 registers and 0 live values, so the test (0x4c3600) is
     always true: heights, criticality and the kind tie-break play no part in the first pass. The score (0x4c3630)
     starts at 16; each register operand whose value dies there (its last use in the block, and not live out)
     subtracts 1 + max(1, live - registers), each value it defines that is used later adds max(1, live - registers).
     So an instruction that ends a value's life (a store, the last product of a sum) goes first, a plain definition
     scores 17 and a definition that also kills an operand 15 or so; since most ready instructions tie at 17, the
     **generation order decides**: two equal chains (a vector's x and y) come out in the order they were generated.
   - **Second pass: the critical path.** The first ready instruction is the candidate, and a later ready one replaces
     it when, in turn, it is critical (slack <= the cycle) and the candidate isn't (a non-critical one never replaces
     a critical one); it is the last unissued predecessor of more instructions; it has a greater height. Otherwise the
     earlier one in the list wins. (A kind tie-break, stores and branches before ordinary instructions, is coded for
     the first pass only, where it is never reached.)

The second pass sees the first pass's order and the registers the colourer gave, so a register reused for another
value adds an anti edge and can change heights: a difference in the second pass's order usually starts as a
different register, i.e. a different first-pass order.

A spilled value's reload is inserted just before its use, and the second pass, seeing it as the head of the critical
path, issues it ahead of the block's other ready instructions. So a game whose reload comes after instructions it
could have passed has a block boundary between them, or the reload's block isn't scheduled: in
CCollision::ProcessColModels each VU0 start's `addiu` of aQuads came before the sphere's or line's reload (`lw
$v0, 0x200($sp)`, 1247bc), which a start written as a `.set noreorder` asm (then `.set reorder`) gives: its operands'
addresses are worked out in the block before it, the reload lands in the unscheduled start block (eight instructions,
2026-12-22).

`tools/mwcc-regalloc.py FUNC --sched-replay` replays both passes on every block from the compiler's own input (read
by gdb at the scheduler's entry, 0x4c42f0, for each block of each pass: the first pass is the call at 0x436e39, the
second the one at 0x4371ea) and prints each instruction in input order with the cycle the compiler issued it at, ours,
its height and slack, and the rule that picked it (`pressure score 15 (#9:15)`: the competitors and their scores;
`critical`, `height 19 (vs 14)`, `first ready (ties: ...)`). `--sched-pass 1`, `--blocks`, `--lines` pick blocks;
`--sched-order B92:0,15` replays block 92 with input instructions 0 and 15 moved to the front (a what-if on the
generation order); `--all --sched-replay` checks every block of every Metrowerks unit. Over all 416 units (2026-12-21)
it gives the compiler's order for 211080/211080 first-pass and 214600/214600 second-pass blocks, and on the functions
checked with the cycles (the dump with each pick's cycle and the compiler's graph is slower, `--sched-replay` on one
function) the same cycles and the same graph. tools/mwsim/sched.py has the model and the compiler's addresses.

The generation order:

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
  That is when both occurrences fold into one expression (single-use locals are substituted). When the first
  occurrence stays a statement of its own (its result stored, or a call between it and the reuse), each value is
  computed there, in the first occurrences' order, and only the numbering follows the copies: `g0 = 1 - vx * a;
  g1 = 2 - vy * a; s = sn(a); use(s - vx * a, s - vy * a);` computes `vx * a` first and gives it `$f20` (numbered
  last), and with the second line `use(s - vy * a, s - vx * a)` `vy * a` gets `$f20`. So "x computed first and
  numbered last" needs first occurrences x, y in separate statements and second occurrences x, y. The copies take
  their operand order from the first occurrence: in CTaskSimpleCarAlign::FixHeading (0x435918) the hoisted products
  are `alpha * vCar.y`, `alpha * vCar.x` (Vector.h's `v * f` is `f * v`); with `v * f` written out as `CVector(v.x * f,
  ...)` they're `vCar.y * alpha`, `vCar.x * alpha`, the game's operand order, but still y first (the game has x
  first). Written `alpha * vCar` at the first occurrence and `vCar * alpha` at the second, they take the first's form.
- **A structure copied from an inline's temporary into memory** (`*o = CVector(...)`) computes its members last to
  first (z, y, x) before storing them in order; constructing a local in registers (`CVector r(...)`, `CVector r =
  CVector(...)`) computes them first to last.

`#pragma schedule off` at the top of a test file shows the generation order (registers then differ, since
allocation sees the unscheduled code); `--schedule` and `--sched-replay` show it for the unit's own code.

**Loop shapes.** The front end lays every `for`/`while` loop out as a jump to its test at the bottom (`b test`, the
body, `test: slt; bne body`). The loop optimiser's IRO_RotateLoop (0x538cd0 in mwccps2.exe, under
IRO_DoCommonLoopTransformations) then copies the test in front of the loop as a guard (`slt at,zero,n; beq at,zero,
exit`) and lets the body fall in, but only when the test is the loop's header and the loop has a single
predecessor outside it that ends in that jump; when optimising for size (`-O4` without `,p`, or `#pragma
optimize_for_size on`) only loops with a constant count are rotated. So a game loop that starts with `b test` in a
`-O4,p` function either sits in a size-optimised stretch (its branch targets then aren't padded either), sits in a
function the IR optimiser skipped (an inlined `asm volatile`, see the PS2 conventions; then no loop in it is rotated),
or failed one of those conditions; `#pragma opt_rotateloops off` reproduces it but is a steering pragma, not an
explanation. (`tools/mwcc-irodump.py` shows IRO_RotateLoop rotating all four of Shop_FurnishAisles' loops, its outer
one included: count the `after IRO_RotateLoop` dumps, one per rotated loop.) The conditions exactly, as the loops are processed (last header
in the layout first, so an outer loop before its inner ones): the test's block must be the header and end in a
conditional branch, with the block after it in the layout outside the loop (0x506bd0); the header must have exactly
one predecessor outside the loop (0x504b90), that predecessor must end in a `goto`, and the block laid out after it
must be the test's one successor inside the loop (0x5077e0), i.e. the body. A second way in fails it: `int i = 0;
if (c) f(); for (; i < n; i++)` leaves the loop unrotated, because jump chaining sends the `if`'s branch straight to
the test (a preheader is then made at the end of the function, 0x504630, and the check fails on it). In
Shop_FurnishAisles that shape gives the game's `b test` before the outer loop with its inner loops still rotated
(three RotateLoop dumps instead of four), but it costs the `if`'s code; the game has nothing between the second
AddGotoPt and the `b`, so whatever made the second way in left no code (2026-12-22). An `if` whose body is a dead
store does that: jump chaining sends its branch to the test before IRO_DeadStore empties the body, and the
emptied `if` then goes without code, but the test keeps its two ways in (InteriorShop.cpp's numAisles, a TODO; only
with `i = 0` ahead of the `if`, since `for (i = 0; ...)` makes the init block the one way in). Its other difference, top and
width in each other's saved registers, isn't the rotation: top is pushed optimistically (cost 23 against width's
37), and an unrotated loop only takes the guard's one use off width.

**Watching the IR optimiser.** mwccps2.exe keeps its optimiser's trace, switched off. In a scratch copy (never the one
in `tools/compilers`), setting the byte at file offset 0xd46a8 to 1 makes each compile write `<source>.log` beside the
source: functions, loops and their headers, induction variables, strength reductions. Also setting the byte at 0xd47db
dumps the flow graph after every pass (`Dumping function X after IRO_RotateLoop` appears only for a loop it rotated,
and a function with no `IRO pass loop` dump was skipped). The dumps run to tens of megabytes for a large unit. The first
dump with `Operand @N <assigned>` in it says which pass (and which `Dumps for pass = k`) made temporary `@N`.

**Checking a function's optimiser state.** Two more scratch copies settle whether the IR optimiser should run on a
function: with the two `mov byte [0x5b7f7d], 1` stores in 0x500ba0 made to store 0 (file offsets 0x10021a and
0x100226, `c6 05 7d 7f 5b 00 01` → `... 00`) an `asm volatile` no longer turns it off, and with the store that clears
the flag at each function's start made to store 1 (file offset 0xfffd4, `c6 05 7d 7f 5b 00 00` → `... 01`) it never
runs. (The offsets are the stored byte's; each instruction starts 6 bytes earlier.) Of the unmatched functions these
have it off (2026-12-17): CWeaponEffects::Render, CAutomobile::UpdateWheelMatrix (matched since) and
HydraulicControl, CCollision's TestLineOfSight, ProcessLineOfSight, ProcessVerticalLine and ProcessColModels,
CShadows::RenderStoredShadows, COccluder::ProcessOneOccluder, CPopulation::AddPed, DisplayGs.cpp's
InitialiseDisplayBuffers, CCarCtrl::GenerateOneRandomCar, CTimeCycle::CalcColoursForPoint and CClouds::Render.
Compile the unit with each (`tools/build.py`'s `MWCC` pointed at the copy) and compare with the game: the right
state is the one far closer (flipping it typically changes a few hundred instructions of a large function). Swept
this way (2026-12-17), every unmatched Metrowerks function with a known address (main, MC.PM, INIT.PM) already has the
game's state, and `tools/auto-match.py` run over every unit and overlay with either copy matches no function that the
normal compiler doesn't; it loses 942 of main's matches with the optimiser forced on (functions with an inlined
`asm volatile`, rightly off) and 3431 with it forced off. So a near miss whose loops or reloads look "unoptimised" is,
for now, the rotation conditions or something local, not a missing or extra `CMaths` helper (Shop_FurnishAisles: the
game's `i % 4` is computed once and its inner loops rotated, so the optimiser ran and only the outer loop failed
rotation).

## Metrowerks spilling and stack layout

When ours and the game's differ in stack offsets, in the frame size, or in which values live in memory, work it out
from the rules below (read from mwccps2.exe and checked against small test files) rather than permuting source.

**The frame**, from the bottom: the saved registers (`$f20` up, then `sq s0` up, then `ra`), the spill slots, then
the locals. FUN_004a0d30 hands out every slot downwards from the top (`counter += size; counter = align(counter);
offset = -counter`), so whatever is allocated earlier sits higher.

**Locals in memory** (arrays, structures, anything whose address is taken; FUN_00435690) are allocated grouped by
alignment, smallest first (1, 2, 4, 8, 16), and within a group in creation order. A local's alignment
(FUN_0045cb20) is its declared one if it has one, otherwise its type's, raised to 4 for a structure, to 8 for
anything larger than 4 bytes and to 16 for anything of 16 bytes or more. So a `char[3]` sits at the top, a 12-byte
`CVector` or a `bool[6]` (8-aligned) below the ints and floats, and a `CVuVector`, a `CMatrix` or a 72-byte array
(16-aligned) at the bottom of the locals. Creation order is declaration order for named locals, inner blocks'
included (`V a; if (c) { V b; } V d;` gives a, b, d from the top), and **every temporary comes after all of them**,
in the order code generation meets it: an out-of-line call's structure return, an inline's return value, then that
inline's own locals (`use(&mk(a)); use(&Mk(a));` puts mk's temporary above Mk's return value, and that above Mk's
local; a local declared after both still sits above all three). So a temporary that the game has *below* the
16-aligned locals is itself 16 bytes or more: COccluder::ProcessOneOccluder's first copy of the centre is at 0x1E0
under the four matrices, a 16-byte `COccVector` temporary (`Pos = COccVector(x, y, z);`); a 12-byte `CVector` one
sits among the 8-aligned locals and moves everything from there down by 0x10.

**Colouring and spilling** (Coloring.c, 0x4c4480-0x4c4b00; Spill.c, 0x516d50-0x517660), per register class:

1. *Simplify* (FUN_004c4480) sweeps the virtual registers from the lowest number up, again and again, pushing each one
   whose degree is under the number of registers and removing it from its neighbours' degrees. When a sweep removes
   nothing, the spill costs are worked out (FUN_00516d50) and the blocked value with the **lowest cost / degree** is
   pushed anyway (optimistically); on a tie the highest-numbered one wins. The cost is, over every instruction, the
   block's weight (a field of the block, 1 throughout when optimising for size) for each definition and twice that
   for each use (once for a value that can be rematerialised); two operand flags make a value cost FLT_MAX or
   FLT_MAX / 2, so it's chosen last or never.
2. *Select* (FUN_004c47f0) pops them (the last pushed first), giving each the lowest-numbered register no neighbour
   holds. Only when none is free does it add a new saved register to the set (FUN_004aed10: `$s0`, `$s1`, ... in
   order) and retry; only when there are none left is the value marked spilled.
3. If anything was spilled, spill code goes in (FUN_00517580) and the whole thing runs again (at most ten rounds):
   **every instruction** that reads a spilled value gets its own reload into a fresh virtual register just before it
   (two uses in two instructions are two loads from the slot, even back to back), every definition a store just after.
   They go back together only in the local CSE that runs after allocation (FUN_004bdd80, after FUN_004c4b00; see
   *Forwarding* below): a reload into a register that still holds the slot's value is deleted. So two uses share one
   reload only where the colourer gave both reloads one register with nothing overwriting it between (ProcessColModels'
   `lw t0,336(sp)` then two `addu ...,t0,...`, 124858), and in a block that pass skips every reload stays.

**Spill slots** (FUN_005173e0) are allocated after all the locals, so below them, in each round in ascending virtual
register number (the lowest-numbered at the top). A spilled integer value gets a **16-byte slot** (its spill type is
a 128-bit integer, 0x560210; even a `bool`), a float one a 4-byte slot, and **each spilled virtual register gets a
slot of its own**: two block-local variables, or the separate live ranges of one variable (which the IR optimiser
makes separate virtual registers, see *Metrowerks register allocation*), are two slots, never shared, even when
they're never live at the same time. With the IR optimiser off for the function (an inlined `asm volatile`) a
variable keeps one virtual register for all its uses, so a function-scope variable reused by several loops spills to
one slot, stored again at each assignment, where a variable declared in each loop takes a slot per loop (checked in a
test file: eleven ints reused by two blocks spill to four slots with the optimiser off, eight with it on or declared
in each block). A parameter that's spilled is stored to a home of its own allocated at the same time (ProcessColModels'
references took 16-byte homes, its `bool` one byte). So:

- **A frame 16 bytes too large, or slots shifted by 16** means one integer value more spilled in ours. Pair the slots
  by their use pattern (store, then loads, at which instructions) to see which. In CCollision::ProcessColModels the
  game's slot 0x200 holds four pointer computations (`&aSpheresA[...]` in two loops, `&aSpheresB[...]` in two more),
  so they're one function-scope variable (the optimiser is off there), where ours had a pointer declared in each loop.
- **The order of the slots is the order of the spilled values' numbers**, so it gives the declaration order of the
  spilled locals: ProcessColModels' slots run pMatAB, bCollided, the sphere pointer, pLine, aSpheresA, ...,
  aVectorsB, aPlanesB, aTrianglesB, nNoOfTriangleIndicesB, which is how they're declared now.
- **Which saved register a value gets** follows the same numbering (rule 2 of *Metrowerks register allocation*): in
  ProcessColModels pSphere is declared after `int32 i, j;` because the game gives it `$s1` above j's `$s2`.

**Forwarding a store to a load** is two passes (traced under gdb, 2026-12-22). The local CSE (LocalCSE.c, FUN_004bdab0
per block, continued into each successor that has a single predecessor; loads in FUN_004bd630) merges loads of the same
location and forwards a store's register to a later load only for doublewords and quadwords (FUN_004b0710: `sd` -> `ld`,
and `sq` -> `lq`), never a `swc1` or a `sw`. Floats go through the **peephole pass** (FUN_004be0d0, run on the code
generation order after the first local CSE, at 0x436d2d, and again after allocation, at 0x436efa, on the first
schedule's order; per-opcode handlers registered by FUN_00515ff0, walked from each block's last instruction up, repeated
while anything changes; blocks flagged 0x80/0x100 are skipped): FUN_005153c0 turns a load into a copy (`fcopy`, later
coalesced or a `mov.s`) only when **the instruction just before it** is a store of the same width (`swc1`/`lwc1`,
`sdc1`/`ldc1`, `sd`/`ld`, `sq`/`lq`, FUN_005152f0) to the same base register and offset. So anything in between, a store
to another member (of a temporary written x, y, z only z's load goes, of an inline's structure copied out z, y, x only
x's) or to another variable, a call, a load or a leftover address computation, keeps the load; and since an inline's
arguments are generated right to left, the operand an operator reads first (the left one, `v1.z` of `CVector(v1.x -
v2.x, ...)`) is usually the temporary built just before, whose last store it then forwards.
CCollision::ProcessLineOfSight/ProcessVerticalLine read every component back because their line is two CVuVectors:
converting an array element to `const CVector &` puts the binding's `la` between the copy and the operator (a CColLine
member cast to `RwV3d &` doesn't, and its z is forwarded). In the second peephole a load the first schedule left right
after its store goes too, as a `mov.s` once the second schedule has moved them apart. Seen before this was traced and
not yet explained: the same statement as the first thing in a function keeps every load, after a call or inside an `if`
it loses one per temporary.

`tools/mwcc-cse.py SRC FUNC --lines A-B` shows these passes on a function's own code: the given source lines'
instructions at code generation (`gen`), after the first local CSE (`cse1`), after the first peephole (`peep1`), at
the first schedule's input and output (`sched`, `sched1`), after allocation (`alloc`) and after the second peephole
(`peep2`), memory operands named by their object (`@11913-72(sp)`, a temporary's slot before the frame is laid out).
`--changes` prints only what each stage removed, added or rewrote, `--events` the local CSE's verdict on each load
(a common load, or a store's value, forwarded only for `sd`/`sq`). In GenerateOneRandomCar's `& 1` switch it shows a
bool `true` as `addiu t, 1; zext b, t` (a `li` after the peephole) and the case's compare constant CSE'd into `t`.

**Blocks the local CSE skips.** FUN_004bdab0 does nothing to a block whose flags have 0x80 or 0x100: no forwarding, no
common loads, no merged reloads, and the zero-extension `andi` after an `lhu` stays. The 0x80 is the asm state's
(see Collision.cpp's notes on its VU0 code): the first instruction of a volatile asm starts a new block and sets 0x80
in the state only when the state hasn't it already (FUN_004ccae0); while it's set (until a `.set reorder`), any asm
lands in the current block, and the state is ORed into that block after each asm instruction (FUN_004cd5a0), so the C
code around the asm loses its CSE too, though it's still scheduled. So code with every reload or load kept but
scheduled sits in a block holding an asm after an earlier volatile one: CCollision::ProcessColModels' LOAD_COL_QUADS
has its first vertex's asm ahead of its `.set noreorder`, and after TransformPoint's asm volatile the indices' block
reloads the spilled aTriangleIndicesB for each index (1246f4) and A's triangles keep their `andi`s (126408), where
after a `.set reorder` the same macro's block keeps its CSE (124800).

So where the game reloads a member ours takes from a register, look at what the game generates just before the load:
another store, a call, an address (an array element or a pointer where ours has a named object), or an asm in its block.

## ee-gcc 2.95 register allocation and scheduling

RenderWare, the SDK-style drivers and the MPEG overlay are ee-gcc 2.95.3 (`compiler: ee-gcc2.95.3-136`). Its passes
are GCC 2.95's (local-alloc.c, global.c, reload1.c, haifa-sched.c, loop.c, jump.c, cse.c), and the compiler's own RTL
dumps show what each did, so work out a difference instead of permuting source. Compile the unit with its flags (through
`wibo tools/compilers/ee-gcc2.95.3-136/bin/ee-gcc.exe -B tools/compilers/ee-gcc2.95.3-136/lib/gcc-lib/ee/2.95.3/`
and `tools/build.py`'s `EE_GCC_FLAGS`) plus `-dc -dS -dl -dg -dR -dj -dL -fsched-verbose-4`: the dumps (`<file>.combine`,
`.sched`, `.lreg`, `.greg`, `.sched2`, `.jump`, `.loop`; `.cc.*` for C++) land in the working directory.

The pass order matters: cse, loop, cse2, flow, combine, **sched1** (before register allocation, on pseudos),
**local-alloc**, **global-alloc + reload**, **sched2**, **jump2** (cross-jumping), then delayed-branch filling (reorg)
and ee-as. So sched2 sees local-alloc's registers, cross-jumping sees sched2's order, and the delay slot gets what the
last pass left before the branch.

**Scheduling** (`.sched`/`.sched2`, `;; Ready list (t = N)`, best candidate printed last):

- An insn's priority is its longest latency path to the end of the block: a load (or a store, to a later load) costs
  2, an ALU op 1, and an **anti or output dependence costs 1** whatever the producer: the target's ADJUST_COST lowers
  it, and haifa-sched.c's insn_cost raises anything below 1 back to 1 (`-fsched-verbose-9`'s prio column: a load
  whose only successor is an anti-dependent store has the store's priority + 1). Stores and the block's last jump are
  leaves, so all the stores of a block usually tie, and so do the constants they store.
- Ties go, in order, to: (sched1 only) the insn that **frees more registers**, counting the registers it sets (a
  store counts one too: its pattern is a SET) minus those that die in it (`p + 8` whose p dies there beats `p + 0x78`
  whose p lives on, and a store whose value dies beats both: badma.c's _rwDMAQueueCtrl, 0x0034E0C8; of three stores
  through one address the last in the source, where the address dies, goes first: matinstance.c's _rpMeshPS2AllInstanceLayout
  writes the reverse after the vertex counts to get the game's reverse, count, morph count, 0x0038F3D0; an add into a
  new variable, `sum = base + term`, frees both its inputs where `sum += term` frees one, which is how
  matinstance.c's _rxPS2AllMatSetupVULayout issues its RGBA term's add ahead of a shift, 0x0038E998); the insn independent of the last one scheduled or dependent on it at a
  cost of 1 (an ALU op's result, any anti or output dependence), before one data dependent on a slower one (a load's
  result); the insn **more later insns depend on**;
  then the **earlier insn in the pass's input order** (its luid; haifa-sched.c's rank_for_schedule). For sched1 that
  is the RTL's order, i.e. the source's; for sched2 it is sched1's output, so two insns that only become ready
  together after reload keep sched1's order (basky.c's SkySystem, 0x00359B50). Two insns issue per cycle (one
  memory, ALU on two units) and they're emitted in the order picked; the list is sorted once per cycle, so an insn
  freed by one picked this cycle waits for the next.
- The dependence classes (rank_for_schedule): class 3 is no dependence on the last insn scheduled or one costing
  exactly 1, so an insn only anti or output dependent on it is class 3 like an independent one (class 2, an anti or
  output dependence costing more, doesn't occur), and only a data dependence on a slower insn (a load) is class 1. A
  set of a pseudo that crosses no call is anti dependent on the block's last call (sched_analyze_1: "don't let it
  cross a call"), so a constant set after a call becomes ready with the call's other successors, in the cycle after
  it, while a store waiting for a block copy only becomes ready after the copy: SkySystem's result constant always
  precedes its store in sched1.
- Memory dependences decide which stores can pass each other: stores through **the same base register at different
  offsets** are independent, stores through **different base registers** (`p[1]` and `(p + 2)[1]` once `p + 2` is a
  register of its own) are kept in source order, and with `-fstrict-aliasing` stores of different types (an `int` and a
  pointer global) are independent. A local's stack slot never conflicts with a global or with memory reached through
  a parameter (alias.c's base_alias_check), so a local struct's initialisation and the globals' setup only follow the
  scheduler's ties (ps2allatomic.c's PS2AllNodeBody sets the globals up first). `_rwDMAPutLastCtrl` in badma.c is a
  worked example: the game's store order there fixes the source order of the stores that go through the moved
  pointer relative to the others.
- Loop notes (a `do { } while (0)`) and `asm volatile` are barriers: the insn they're attached to depends on
  everything before it and everything after depends on it, so nothing is scheduled across them. So a store the game
  keeps after an inlined function's code, though nothing else orders it, is a statement macro's: bacameraapi.c's
  RwCameraCreate sets the view matrix's flags with `rwMatrixInitialize` (0x0033D7C0). The note goes on the macro's
  first insn, and `*p++ = q` expands the store before the increment, so a statement macro's `*p++ = q` always issues
  its store first (ps2allbridge.h's ADD_TO_PKT). A macro that starts with a load puts all that follows behind it:
  skyinst.c's openVU1LightingBatch loads the packet pointer before the DMA tag's constants (0x00363E94) because the load is
  the first insn of the macro that writes the tag (OPEN_LOCAL_PKT_CNT).
- A division's divide-by-zero check (`beql $x,$zero; break 7`) is left out when sched1 made its trap anti-dependent on
  an earlier trap in the block (mips.md's div_trap output looks for that LOG_LINK). A loop note between two divisions
  makes the note's insn the last flush point instead, and the second check gets printed. So where the game checks only
  the first of two divisions in a block, no statement macro sits between them (matinstance.c's _rxPS2AllMatSetupVULayout: a
  `do { } while (0)` around the morph sum's last term gives the game's registers but adds the check at 0x0038E9B4).
- Each division's trap_if survives cse even when cse merges the division itself, and sched1 treats a trap_if as a
  memory barrier: it waits for every earlier store, and every later load or store waits for it. So a division the
  original repeats (a value recomputed rather than reused) leaves a trap that holds the following loads back without
  any trace beyond the single printed check (basky.c's SkyRasterCreate: pagesWide recomputed after the tbw[0]
  store keeps the height load and the page-rows divide after it, 0x00353F40; calcOffsets's swizzle keeps dead divu
  from written-out divisors, 0x00352FB4).
- alias.c sees through a pseudo only by its reg_known_value, the REG_EQUAL or REG_EQUIV note of its one set
  (canon_rtx): `q = p + 2` has none, so stores through `q` and through `p` always conflict, however the offsets
  compare.
- With `-fstrict-aliasing`, float stores to **distinct symbols** don't alias each other (base_alias_check), but a float
  read through a pointer (`camera->farPlane`) may alias any float store, and a `char`/`RwUInt8` store aliases
  everything. So such a load can't rise above the float stores before it, nor a flags byte's store above the loads
  before it: the game's interleaving of loads and stores gives the statement order. skyinst.c's skyVU1CameraSetup sets
  its clip planes a qword at a time (0x00366908) and updates the flags byte last in each projection arm (0x00366978).
- Under `-fstrict-aliasing` the alias sets are c_get_alias_set's: signed and unsigned variants share one (`RwBool`
  and `RwUInt32` conflict), every pointer type has its own, a C++ `bool` (4 bytes in ee-g++, an `lw`) has its own,
  and an access straight through a union member is set 0, conflicting with everything. PS2PDSRegistry.cpp's
  PS2PipelineRegistryAdd needs all three: the realloc hook's load passes the capacity's store (0x003C1AB8), the material ID's
  store passes the `bool` flag's load (0x003C1B04), and the definition's union store makes the entries reload
  (0x003C1B4C).
- cse makes the **first constant address it expands** in a block the base for the block's other `symbol + offset`
  addresses (use_related_value), and an assignment expands its **destination before its source**. A game base that
  isn't the first statement's address names the statement that came first: basky.c's SkyDeviceSystemStart copies XYOFFSET
  first, as a `*(u_long *)` copy (0x00359718; a struct copy takes the symbol's own address).
- After a copy `a = b`, cse rewrites later uses of either register as the class's canonical one, and make_regs_eqv
  makes the new register `a` canonical only if its last use (REGNO_LAST_UID, in insn order over the whole function)
  comes strictly after `b`'s. So reusing a variable for a later value (a set after the loop moves its last use) decides
  how `a + c` is written, and with it what gcse's PRE can merge: p2coreapi.c's PipelineNodeDestroy sets `output` again
  for the sort data's address, so after `output = nextOutput` the new `nextOutput` stays `output + 0x80` and isn't
  merged with the block copy's end pointer `nextOutput + 0x80` (0x0036B244); p2defineapi.c's _NodeCreate reuses
  `outputs` the same way, which gives its loop pointer a register of its own (0x0036CA14).

**Local allocation** (`.lreg`: `Register N used R times across L insns in block B` then `;; Register N in H`):

- A pseudo is allocated locally only if it lives in one basic block and **dies once** (local-alloc.c's
  local_alloc; flow.c counts a REG_UNUSED, an output never read, as a death too). A variable assigned in several
  places (two live ranges, `dies in 2 places`) or live across a block boundary goes to global allocation, after all the
  local ones are fixed.
- In each block the quantities are coloured by priority `floor_log2(refs) * refs * size / (death - birth)`, highest
  first, ties by birth order. **refs are weighted by loop depth** (each set or use counts 1 + the number of enclosing
  loops, do-while(0) included: `used 4 times` for a set and a use inside one statement macro), which is how a statement
  macro raises a temporary's priority. Births and deaths count 2 per insn (an input dies at 2n, an output is born at
  2n, so they can share a register); `size` is in 8-byte words (a TImode quadword counts 2).
- Loop weighting can reverse priorities even when every reference is weighted equally: `floor_log2(refs)` changes
  in steps. RwMatrixInvert's nested statement macros raise the transpose quantities from 2 refs (priority 10000)
  to 6 (60000), and the dot-product chains from 10 refs (12500) to 30 (50000). The transpose then allocates first,
  giving all the game's floating registers (0x00334C54-0x00334CF4); the outer macro also keeps the flags load ahead
  of the optimisation lookup (0x00334BB8).
- Each takes the first free register in `$v0 $v1 $a0-$a3 $t0-$t9 ...` order, but first **avoids any register an
  already-coloured quantity holds in the insn just before its birth or just after its death** (local-alloc's
  scheduling-aware fake lifetime; only if that fails does it take one that's merely free). So a temporary loaded right
  after another one dies doesn't take that one's register unless nothing else is free.
- Before colouring, an output is tied to the first of its insn's inputs that dies there and is itself local (`x = y +
  1` keeps y's register; an `asm`'s `=r` output too, not an `=&r` one): the two become one quantity. A global input
  can't be tied, so the next dying input is tried: bacameraapi.c's CameraUpdateZShiftScale keeps the screen z range in
  a variable assigned twice (so global), and the fudge, `range * 0.0001f`, takes the constant's register as the
  game's does (0x0033DBA8). The other way round, a count set once (`numHeader = numMatrix + 4;`, not `numHeader += 4`)
  is local and its shifts stay in its register (skyinst.c's openVU1LightingBatch, the UNPACK code built in `$s1`).
- block_alloc first gives a register to the quantities with a suggested hard register (qty_phys_sugg: tied by a copy
  to or from a hard register), in qty_sugg_compare's order, and only then colours the rest by priority.
  qty_sugg_compare puts every quantity suggested by a plain copy (`x = $a0`, `$a1 = x`) before those suggested by
  an operation (`$a0 = x + 1`), then the fewer suggestions first: a plugin registration's pluginID, copied from
  `$a0` to `$a1`, keeps `$a0`, and the `lui` of the list address `$a0` is then built from takes `$v0` (babincam.c's
  RwCameraRegisterPluginStream).
- A conditional move (`x = c ? y : 0`, movn/movz) only ties its output to one of the two values, never to the
  condition's register: the `if_then_else` pattern's alternatives each have one value matching the output.
- A multiply's HI/LO-class result isn't tied to a general register's quantity (reg_meets_class_p), and an `int`
  punned as a `float` (`(subreg:SF (reg:SI N) 0)`, class FP_REGS) gets no register at all: it lives in memory
  (bacameraapi.c's RwCameraSetNearClipPlane). With `pref FP_REGS, else GR_REGS` global-alloc then gives it a GPR.
- A quantity whose preferred class is taken (a multiply's HI, LO or HI/LO scratch while another multiply holds
  them) goes to its alternate class (HI01_AND_GR_REGS and the like: the GPRs), and block_alloc searches that one
  twice, over the fake lifetime and then over the real one, without stopping after the first: the register the
  first search took stays marked, so the scratch takes the next free GPR and holds both. Two multiplies close
  together thus take six GPRs from the quantities coloured after them (skyblit.c's _rwSkyRasterRender: the blend
  loops' colour channels end up in `$t5`-`$s1`).
- An `asm`'s operands are numbered as recog does: its outputs in order, then its inputs. Operand 0 is tied to an
  input that must match it (`"0"`) when there is one, else to the first input that dies there (skinsky2.c's
  _rpSkinPS2AllObjectSetupCallBack: the `ppacw` asm's quadword output takes its `"0"` input's `$v1`).
- With exactly two or three quantities in a block, block_alloc doesn't qsort: it swaps slots by hand but compares
  quantities 0, 1 and 2 by number, not the ones in those slots (`qty_compare (0, 1)`, then `(1, 2)`, then `(0, 1)`
  again). So three quantities come out in an order that isn't by priority: badma.c's _rwDMAResumeQueue colours the
  pointer (5000) before the loaded byte (10000) and its constant, as the game does.
- A quantity coloured with its fake lifetime marks that whole extended range as held (post_mark_life gets the range
  find_free_reg searched), so the next one born right after it still avoids it: a block copy's TImode temporaries
  alternate `$v0`/`$v1`. And a block that starts with notes records the hard registers live into it at index 0, so
  a quantity born in its first insn avoids an incoming argument register that dies there (ps2allatomic.c's
  PS2AllPipelineNodeInit keeps the parameter's load out of `$a0`).
- An indirect call's address register is suggested the return register (call_value's operand 1 against operand
  0), so it takes `$v0` in the suggested-register pass even where the call's own `$v0` is live right after
  (badma.c's rwDMAHandler, ps2allatomic.c's RpMeshPS2AllResEntryAllocCallBack: `jalr $v0`).
- Worked out this way, RpMeshPS2AllMeshInstanceTestCallBack (ps2allatomic.c) was matched from its `.lreg` alone: the game has the resource
  entry coloured before the entry reference, so the entry's refs must outweigh the reference's, which they do when the
  reference is read outside the statement macro and dereferenced inside it.

**Global allocation** (`.greg`: `;; N regs to allocate: a b c` is the priority order, then each pseudo's conflicts and
preferences, then the dispositions):

- Priority `floor_log2(refs) * refs / live_length * size`, refs loop-weighted again; ties go to the lower pseudo number
  (the declaration order of user variables). The loop weighting makes a macro's form visible: a do-while(0) macro
  doubles the weight of every reference inside it, plain braces don't. RenderWare's walk macros (ps2allmaterial.c's
  SkyIm3DInstanceCluster and SkySectorInstanceCluster, ps2allatomic.c's) are plain braces setting the caller's
  function-scope `state`, `vertex` and `left`: with block-local walk variables and a do-while, each cluster's
  `left = numVerts` counts twice and numVerts (13 refs) outweighs the sector (8), so the sector is the one spilled
  where the game spills numVerts (RpWorldSectorPS2AllInstanceCallBack, 0x00396064; SkyIm3DPS2AllInstanceCallBack went from 78 differing lines to 2).
- live_length is the `.lreg`'s `across N insns`, not the `.flow`'s: sched1 recounts it (`;; register N life shortened`
  in the `.sched` with `-fsched-verbose`), then local-alloc.c's update_equiv_regs **doubles** it for a register whose
  first set (in insn order) carries a REG_EQUAL/REG_EQUIV note of a constant or symbol address, even when a later set
  then drops the equivalence. So `p = &table.zero; if (...) p = mesh->indices;` halves p's priority, and writing the
  load first (`if (...) p = mesh->indices; else p = &table.zero;`) gives the game's (the walk's indices in `$t8`,
  SkyIm3DPS2AllInstanceCallBack and RpWorldSectorPS2AllInstanceCallBack, which match so).
- find_reg takes the first register (in number order: `$v0`-`$t7`, `$s0`-`$s7`, `$t8`, `$t9`) that is free, but in a
  first pass skips the registers nothing has used yet (a call-saved one before its first allocation) and those a
  conflicting lower-priority pseudo prefers (regs_someone_prefers); only then a second pass takes any free one. So in a
  leaf function the `$t8`/`$t9` come before any `$s` register, and a pseudo whose `$t8` and `$t9` are taken gets `$s0`.
  Replaying a `.greg`'s allocation order with these rules shows which priorities the game's registers need before
  looking for the source.
- The allocation order (allocno_compare) covers every pseudo, the ones local-alloc already placed too: their
  priorities come from the `.lreg`'s refs and lengths like the others', and regs_someone_prefers counts their
  preferences, so a register a local lower-priority neighbour prefers is skipped in the first pass (matinstance.c's
  _rxPS2AllMatSetupVULayout: two of its variables take `$a2`, not the `$a1` the plain search gives, because a local neighbour
  prefers `$a1`).
- One variable reused for two values is one pseudo with both values' refs and both lives: ps2allatomic.c's
  RpAtomicPS2AllInstanceCallBack has the interpolation's end morph target in a variable of its own, as one variable for both targets
  (7 refs over 245 insns) outranks the hoisted batch sizes and swaps their call-saved registers (0x00392F6C).
- One variable for several loops merges the preferences of its copies (expand_preferences) into one pseudo: the
  instance callbacks' batch `count` at function scope keeps `$a1` in the colour cluster, whose own local copy is in
  `$a3` (0x00394D14).
- A pseudo crossing calls gets a call-saved register; only when none is free does find_reg retry with the call-used
  ones, and only if CALLER_SAVE_PROFITABLE (regs.h: refs > 4 × calls crossed, loop-weighted; local-alloc.c's
  find_free_reg has the same test). Then caller-save.c saves it around each call in a stack slot (sq/lq, the GPRs' save
  mode being TImode: 16 bytes more frame). `$t8` is never caller-saved (mips.c puts it in mips16's one-register T_REG
  class, so it's in losing_caller_save_reg_set), so the first such pseudo gets `$t9` and the second memory (badma.c's
  rwDMAHandler, basky.c's calcOffsets). When even that fails, find_reg takes the register local-alloc used least (its
  pseudos' refs per insn of life below this pseudo's) and sends local-alloc's pseudos there to memory (palquant.c's
  RwPalQuantResolvePalette, `$s3`). A variable set twice (`field = i >> 1; field &= 1;`) has the refs for it where one
  statement doesn't (basky.c's SkyBuildDisplayChains, 0x00358358).
- **Preferences**: a set gets its destination a preference for the hard register of its source, or of its source's
  *first operand* (`x = a | b` prefers a's register, `x = b | a` b's); the preferences of a pseudo that dies in an insn
  setting another are merged into that one. The first preferred register that's free wins. In texcache.c's
  skyTexCacheRestoreRaster the shared quadword `ltmp` takes `$v1` because the MIPTBP value it's built from is first set by an `or`
  whose first operand is in `$v1`. Only the source itself or its first operand counts (set_preference looks at
  `XEXP (src, 0)` when the source's format starts with an expression): a constant, an `asm`'s operands or a load from
  `offset(reg)` give none. Each set adds its own, and find_reg tries the plain copies' preferences first, then the
  others, each in hard register number order, so a value set twice prefers the lower of its two sources' registers
  (skyTexCacheRestoreRaster: `$v1` from the first `or` beats `$a1` from the second).

- A quantity coloured later also avoids the registers of those held where it dies, so an `asm`'s unused output
  that dies right before a higher-priority temporary is born can't share its register (ps2allmaterial.c's
  SkyIm3DPS2AllBridgeCallBack: the game has both in `$v1`); and a temporary born right after an `asm` avoids every local register
  the `asm` holds, outputs and dying inputs (bamatrixapi.c's RwMatrixTransform, 0x00335438).

**Replaying the allocators.** `tools/gcc-regalloc.py` compiles a function's unit with its flags and `-dl -dg`
(dumps in `build/gccsim/`), replays local-alloc's block_alloc on the `.lreg` (quantities, ties, suggested registers,
the priority order with the 2-3 quantity quirk, the fake lifetime) and global-alloc's find_reg on the `.greg`
(allocno_compare's order, both passes, regs_someone_prefers, copy preferences first, the caller-save retry), and
prints each quantity's and pseudo's priority inputs (refs with the loop depths of their mentions, live range or
length, size), its register, whether that is the dump's, and why (the registers skipped and what held them):

    python tools/gcc-regalloc.py RpAtomicPS2AllInstanceCallBack             # finds the unit; --src src/...c to name it
    python tools/gcc-regalloc.py RpAtomicPS2AllInstanceCallBack -m          # only the pseudos the replay gets wrong
    python tools/gcc-regalloc.py RpAtomicPS2AllInstanceCallBack --global --refs 138=20 --move 1080:after:1075
    python tools/gcc-regalloc.py RpAtomicPS2AllInstanceCallBack --file build/try/ps2allatomic.c   # a variant, the unit's flags
    python tools/gcc-regalloc.py --all                     # every ee-gcc unit: how often the replay is exact
    python tools/gcc-regalloc.py RpAtomicPS2AllInstanceCallBack --game      # the game's register for each pseudo, and refs for them

The replay also models the register classes (preferred, then alternate) and reload's spilling, described under
**Reload** below. Over all the ee-gcc units' dumps (1656 functions) it gives the dump's register to every local and
every global pseudo; `tools/gccsim/__init__.py` lists what it takes from the dump instead of recomputing (reload's needs
per insn, a priority order that doesn't recompute). So a difference from the game can be replayed with a changed
priority (`--refs`, `--move`, `--order`) to see what order the game's registers need before looking for the source.

`--game` works that out from the game's code: it compiles the unit once more with `-dp` (each assembler line names
the RTL insn it comes from) and a listing, aligns our instructions with the game's by mnemonic, and gives each pseudo
the game's register in the places where ours has the pseudo's (the most voted one). It prints the pseudos whose
register differs, then for each block whose local allocation differs the single `--refs` change that gives the most
local pseudos the game's register, and for global allocation a greedy search of `--refs` changes (one pseudo at a
time, only the values that move it within six places of the priority order) as long as more pseudos come out as the
game has them. A pseudo the search can't fix needs something other than its priority: a conflict, a preference or a
different instruction order. Worked examples: basky.c's SkyRasterLock (the pixels pointer that loop.c keeps in a
register needed 10 refs for its `$a2`: two statements for the mip level's size and header, 0x00356FE8) and
matinstance.c's _rxPS2AllMatSetupVULayout (`--refs 225=6`: the morph tag sum's RGBA term needs 10 refs for its quantity to be
coloured before batchSize * 3's).

**Replaying the scheduler.** `tools/gccsim/sched.py` compiles a function's unit with `-dN -dS -dR -dg
-fsched-verbose-9` (dumps in `build/gccsim/sched/`) and re-sorts every ready list the `.sched` and `.sched2` dumps
print with rank_for_schedule's rules above (priority; sched1's register weight, counted on the pass's input, the
`.regmove`: +1 for a SET or CLOBBER pattern, a store too, or each one in a PARALLEL, -1 for each REG_DEAD and
REG_UNUSED note; the class against the last insn issued in an earlier cycle; the dependents; the luid). For each insn
issued it prints its rank inputs and the rule that put it ahead of the next one in the list, so a tie broken by the
luid says that moving the statement changes the order, one broken by the weight that a death does:

    python tools/gccsim/sched.py skyRasterSetupForUpload              # both passes, every block
    python tools/gccsim/sched.py RpAtomicPS2AllInstanceCallBack --pass 1 --uid 1080    # sched1, the block with insn 1080
    python tools/gccsim/sched.py SkyRasterLock --check                # blocks whose every ready list is the dump's

Over badma.c, basky.c, bamatrixapi.c and skyblit.c it gives the dump's order to 99.6% of the cycles (29300). The
rest show what ee-gcc's own scheduler adds to FSF's: a multiply (the `r5900imuldiv` unit) is moved ahead of
higher-priority ALU insns (skyblit.c's _rwSkyRasterRender), and some register copies are taken ahead of or after where
the rules put them (a copy from an incoming argument register, `r116=$4`, after a shift of the same rank: basky.c's
SkyRasterLock; a loop's copies first in SkyBuildDisplayChains); `--check` and `-v` show those blocks.

**Reload** chooses a register for each reload (a constant that has to be loaded, `por $v0,$zero,$zero` for a zero
quadword store) in two steps (reload1.c). First the set, per insn (`Spilling for insn N` in the `.greg`, printed for
every insn with a reload, optional ones included): `order_regs_for_reload` ranks the hard registers not live (as hard
registers) into or out of the insn, those no pseudo live into or out of it is allocated to first, **in allocation
order** (`$v0` first), then by the refs of the pseudos they would spill; the insn's needs take the first ones. The
refs come out multiplied by the number of usable registers from that one up (its counting loop zeroes each entry
after the earlier steps added to it), so of two registers whose pseudos have equal refs the higher one is spilled
(skyinst.c's initVu1DispatchStuff spills `$fp`). Every pseudo live at the insn in a spill register is put out of
it, and retry_global_alloc looks for another register, never its old one or a spill register of an insn where it
lives: when nothing is left it goes to the stack (initVu1DispatchStuff's tag in `$fp`, ps2allatomic.c's
RpAtomicPS2AllInstanceCallBack's LO-class variables, which a multiply's LO spill displaces). `gcc-regalloc.py --global` prints this as
`reload (round N) spilled it from ...`. Then the
order: once every insn's set is chosen, the spill registers of the whole function are their union (`Spilling reg N`
lines, all rounds' last), and each insn's set is **widened to every one of them that no pseudo live into or out of
the insn holds** ("mark any unallocated hard regs as available for spills", reload1.c after retry_global_alloc).
`allocate_reload_reg` then hands each reload the first free register of the widened set, searching the function's
spill registers (all of them, in register order) **from just after the one the function's previous reload took**
(`last_spill_reg`, reset per function; optional reloads never take one; a register of the wrong class is skipped).
So a block move's four scratch registers (`movstrsi_internal`, an unaligned struct copy's `ldl`/`ldr`), always
`$v0`-`$a1`, rotate: the first chunk gets `$v0` when no reload came before, `$a0` when the last one took `$v1`
(basky.c's SkyCameraBeginUpdate, 0x003514C0). And a zero stored twice in a row takes `$v0` both times only while
`$v0` is the function's one general spill register: with `$v1` in the set anywhere in the function (an insn that
needed a reload while `$v0` was busy), the second takes `$v1` even with nothing live in `$v0` (ps2allatomic.c's
RpMeshPS2AllBridgeCallBack, 0x00392C60; a throwaway zero store with `$v0` held live elsewhere in the function moves the second zero
to that store's spill register).

**Spill slots give pseudo order.** Reload gives each pseudo left in memory its stack slot in pseudo-number order
(alter_reg over the pseudos, lowest first). User variables are numbered at their declaration, and temporaries (loop
hoists, address loads) as the code using them is expanded. So the game's spill layout gives the order of the
declarations and the code: a slot below one we have, or two arms' values in slots of their own where we share one,
names a variable declared later or per arm. skyblit.c's _rwSkyRasterRenderScaled: the game's case 21 slots run locked,
the 8-bit arm's palette, that loop's hoisted skyCurRas, the 4-bit arm's palette, its skyCurRas
(0x0035F3E4-0x0035F878), so each arm declares its own palette (105 lines differing to 66).

**Other rules found so far** (the function comments cite the addresses):

- loop.c rewrites a counted loop's exit test onto one of the counter's givs: the first in the giv list (the loop
  body's last first) whose register is still used after strength reduction. A giv that only feeds one address (the
  `src[i]` of a load) is reduced into the address and skipped, so the test goes to the pointer the body keeps in a
  register (skyconv.c's _rwSkyImageGetRaster ends its palette loops on `&palette[i]`, the game on the source).
  With `-frerun-loop-opt` the second pass's `Cannot eliminate biv N: biv used in insn M` (the `.loop` dump) names
  the reduced giv register that took the test.
- loop.c hoists a loop invariant (a constant, an address) out of the loop when `threshold * savings * lifetime >=`
  the loop's insn count (move_movables; `Insn N: regno R (life L), ... moved to M` in the `.loop` dump): threshold is
  `(1 + n_non_fixed_regs)` in a loop with calls (twice that without) and drops by 3 per move, so in a big loop the
  later movables stay. A hoisted constant that doesn't get a call-saved register is spilled, and reload remakes the
  constant at each use: a reload register (allocate_reload_reg's rotation), and an address as one `la`,
  its `lui` and `addiu` together, where an unhoisted one is two insns sched can separate (ps2allatomic.c's
  PS2AllNodeBody).
- Which sets loop.c can move at all (scan_loop): it scans the loop from its entry, and once it has passed any
  CODE_LABEL or conditional jump (`maybe_never`), a set whose register is used in other blocks is not a movable and
  stays where it is. gcse's PRE copies (`r367 = fp<4` right after the first compare, for the later redundant ones)
  are movables like the rest, and combine_movables merges one with an equal hoisted set (`Insn 970: ... done
  matches 41` in the `.loop` dump): bameshopapi.c's TriStripFollow then has one hoisted `currentAttempt < 4` where
  the game keeps the choice's hoisted (and spilled) and the edge tests' in the loop (`slti $s6`, 0x0038081C).
  The labels can come from dead code: TriStripFollow's loop starts with the original's unused odd/even
  `if (strip->stripLen & 1) { v1 = ...; v2 = ...; } else { ... }` (libGTASA's form). flow deletes the loads
  later, but the if/else labels are there when loop.c scans, so the PRE copy stays in the loop. A function
  whose final code shows no trace of a branch can still owe its hoisting (or reorg's delay slots) to one.
- `-fmove-all-movables` bypasses that profitability threshold, while still requiring an invariant expression.
  The texture dictionary reader retains its 0xFFFF sentinel (babintex.c, 0x0033BEF0), and the toolkit dictionary
  reader retains the globals address, allocation hint and -1 sentinel (rtdictschema.cpp, 0x004FCDC0), with this
  unit option. Verify every existing match when recovering a unit's flags; these cases preserve all other matches.
- Strict aliasing also affects stack-slot reuse, not just memory dependencies. function.c's
  assign_stack_temp_for_type reuses a free slot under `-fstrict-aliasing` only when its alias set is nonzero and
  matches the new object's. Zero-alias-set temporaries therefore stay separate. In babintex.c the two version
  errors occupy sp+0x20 and sp+0x30 (0x0033BF3C, 0x0033C07C); without strict aliasing they share one slot.
- loop.c moves a loop's exit blocks (code ending in a jump out of the loop) back to the nearest earlier barrier (after
  a `return` or an unconditional jump); a `do { ... } while (0)` around a `return` keeps it in place.
- cse follows a conditional jump into its target only when the target's label has one use and follows a barrier
  (cse.c's cse_end_of_basic_block), and stops at any other label: a store reached by
  several jumps (one `else` shared by `a && b && c`) keeps a pointer variable's register (`*pts`), where a copy of
  it inside the tests' path gets the pointer's value folded in (`&mpeg->pts` as `0x10($s4)`; libmpeg's
  _dispRefImage, 0x00894D18). A 64-bit multiply's `__muldi3` is a const libcall: cse keeps memory values across it.
  cse's stores only invalidate what may alias them (cse.c's invalidate, true_dependence: with `-fstrict-aliasing` a
  `long` store keeps a pointer load). gcse has no alias analysis at all: any store or non-const call in a block
  kills every memory load there (gcse.c's compute_transp, oprs_unchanged_p).
- fold moves `a & (b & 1)`'s literal onto the first term (`(a & 1) & b`), and combine then drops it when it knows
  `a` is 0 or 1 (fold-const.c's fold, `associate:`: split_tree looks through conversions that keep the mode only).
  A conversion in between (`a` a `long`, `b` an `int`) keeps both masks, and so does a mask in a variable of its own
  (libmpeg's _dispRefImage, 0x00894CBC: `long` variables give the game's masks and sign extension).
- fold moves a literal onto the following term of a sum; a 32-bit constant in SImode is built with `lui` and `ori`
  (so is an int's negative constant stored in an unsigned variable: ps2allatomic.c's SkyLightsPacketAddMatrix). The other way
  round, a literal on the second term goes onto the first (fold-const.c's `associate:`, split_tree on the second
  operand): `a - 1 + b` is computed as `a + (b - 1)` and `a + (b - 1)` as `(a - 1) + b`, so the round-up division
  `(n - r + (size - r - 1)) / (size - r)` subtracts the one from the vertices (matinstance.c's _rpMeshPS2AllInstanceLayout,
  0x0038EF4C). A multiplication's literal moves the same way (`a * (b * 2)` is `(a * 2) * b`); a shift doesn't
  (`a * (b << 1)`, 0x0038F1D0).
- The same association makes the field order of an OR-built register word visible in the code: the SCE_GS_SET_*
  macros write the lowest field first, and where the game's operand order differs the word was written by hand,
  highest field first (basky.c's SkyBuildDisplayChains: ZBUF, CLAMP, TEX0, ST and XYZ2 that way, 0x00358570). fold also
  pushes a `?:`'s surrounding `+`, `<<` and `|` into its arms, wrapping operands that aren't variables in
  SAVE_EXPRs, and those make the COND go into a temporary; with the operands in variables it goes straight into the
  target (basky.c's _rwSkyRasterBuildCameraMipmaps, 0x0035AA38).
- A function is inlined only below 8 × (8 + its argument count) insns as expanded (`-finline-limit` doesn't move it).
- Line notes are per source line: two statements written on one line share one note.
- Two arms ending in the same statements are cross-jumped by jump2 after sched2, so the shared code was scheduled in
  each arm's block: there a constant for a store is ready before an insn waiting on a call's result, where one shared
  block after the join would put the longer chain first. skyblit.c's skyRasterSetupForUpload writes the 8-bit and
  4-bit palettised sizes as two complete arms, which gives the game's hasPalette `li` ahead of the shift
  (0x0035C868).
- sched2 runs before jump2, so cross-jumped tails are compared in sched2's order; reorg then fills a delay slot with
  the insn before the branch, or with a copy of the target's first insn (the branch going to target+4).
- reorg's delay slots (reorg.c): fill_simple_delay_slots only takes insns before the branch; then
  fill_eager_delay_slots asks mostly_true_jump, which says -1 for a label_ref loop.c marked as leaving a loop (`/s`
  in the `.jump2` dump; rare_destination always says 0 for a label), else 2 for a target after a LOOP_BEG note, then
  NE likely and EQ unlikely. An unlikely branch takes its fallthrough's first insn if it owns that thread (no
  CODE_LABEL before it), else the target's. Taking the only insn of a target whose label has one use retargets the
  branch past it and deletes the emptied block. A statement macro's loop note makes a branch out of it `/s`:
  RtDictRemoveEntry's advance and end test in one MACRO_START/MACRO_STOP keep its `bne` around `v0 = 0; b epilogue`
  unlikely, so it takes `v0 = 0` and relax_delay_slots inverts it around the emptied jump (0x004FDB50: `beq` with
  `v0 = 0` in its slot, no NULL-return block). An insn from the other thread is annulled
  (`beql`/`bnel`) when mark_target_live_regs finds what it sets live there; that starts from the block found by
  scanning back to the last BARRIER, which can be an earlier block than the fallthrough's own (RtDictRemoveEntry's
  entry test came out a `bnel` for the game's `bne`, 0x004FDB60, until the end test took `v0 = 0`).
- Which `return` survives cross-jumping (jump.c's jump_optimize_1, jump2): in a function without a frame each
  `return <value>`'s jump becomes a RETURN as jump2's scan reaches it (pushed on `jump_chain[0]`), then merges into
  the first RETURN on that stack with the same value before it. It can only merge if the insn before its value is a
  label or a conditional jump to just after it (find_cross_jump's `minimum`). In the scan's first pass that finds the
  nearest earlier one still there, but a `return` whose value follows such a jump and whose next insn sets `$v0` too
  is skipped (the `if (...) { x = a; goto l; } x = b;` test before the cross-jumping matches and ends in
  `if (changed) continue;`); in the second pass the first one left merges into the last one left. So the first
  `return FALSE` keeps the code only if every later one can merge and isn't skipped: basky.c's SkyCheckDisplayMode writes
  its raster format and memory checks as one `||` condition each, so their returns follow a label.
- With a frame, each `return <value>` is `$v0 = value; goto epilogue`, and jump2 merges these copies on
  `jump_chain[epilogue label]`. That list starts with the last jump to the label, so the copy being scanned merges into
  the last match still there. A copy can be merged away only when the insn before its value is a label, or a
  conditional jump around it. A copy whose value comes right after a conditional jump can only merge into a copy
  that also has a jump just before it (labels skipped): the insn kinds must match (find_cross_jump's `minimum` of 2).
  A copy after a barrier can't take that jump-around merge. So when every later return comes after a barrier, the
  first jump-around `return FALSE` is the one kept. Write `if (ok) { ...; break; } return FALSE;`, not
  `if (!ok) return FALSE; ...`. basky.c's SetSkyRenderState keeps the device test's return in place that way
  (0x00350D44).
- Before the chain, each copy is tried against the code ahead of the epilogue label (minimum 1): a `return FALSE`
  that falls into the epilogue (a switch's last case, or the statement after it) absorbs every other copy. When the
  game keeps an earlier one, write the switch's `default: return FALSE;` first (skyblit.c's
  _rwSkyRasterRenderFast, 0x0035FBA8).
- The jump-around skip above also holds with a frame: jump.c's `if (...) { x = a; goto l; } x = b;` test ends in
  `if (changed) continue;` (`changed` being the whole pass's flag), so a jump-around `return FALSE` whose following
  code's first insn sets `$v0` isn't cross-jumped in a pass where anything changed before it, and later copies merge
  into it. _rwSkyRasterRenderFast's raster type test keeps its copy that way, its target test a statement of its own.
- loop.c's load_mems hoists a read-only memory reference (a stack struct's field read each row) out of a loop only
  if no store in the loop may alias it (with -fstrict-aliasing, a 16-bit store doesn't alias an int) and the loop has
  a single exit target: a label right after its LOOP_END note. A `break` out of a switch case right after the loop
  threads the loop's entry test to the break's target, the label goes and nothing is hoisted (skyblit.c's
  _rwSkyRasterRenderFast reloads dstRect.w per row in its 32 to 16-bit case, 0x00360A00; _rwSkyRasterRenderScaled's
  16-bit copy, 0x0035F308).
- A statement macro's loop notes also stop stmt.c's expand_end_loop from moving a loop's exit test to the bottom
  (it won't scan into a nested LOOP_BEG). A `do { } while (0)` macro in a `while` test leaves the loop unrotated. The
  game's rotated waits whose test isn't copied ahead of the loop (an entry jump into the test, because
  duplicate_loop_exit_test refuses an asm with operands) need the test written as an expression: an inline function,
  not a statement macro (badma.c's rwDMAHandler, rwDMAGetPathsBusy, 0x0034D2DC).
- The same barriers keep a run of stores in source order: badma.c's _rwDMAHook sets its buffer cursors in a
  statement macro (_rwDMAOpenBuffer); without it gcc moves the cursors' sums and the gate's address up among the
  stores (0x0034F7C8-0x0034F7F0). A sweep inserting one empty `MACRO_START { } MACRO_STOP;` between each pair of
  statements found the macro's boundaries.
- ee-as pads a short loop (the EE's short-loop erratum) with nops, counting words, not instructions.

## VU microcode

The VU microcode in main's data (77 DMA chains, `vu_XXXXXXXX` in `config/symbol_addrs.vu.txt`) is built from source
like the C and C++, with the original tool: Sony's VU assembler from the SDK, `ee-dvp-as` (GNU as 2.12 for the `dvp`
target). The sources are `.dsm` files next to the code that uploads them (`src/Game/Pipes/VehiclePipelinePS2.dsm`,
`src/RenderWare/driver/sky2/skyinst.dsm`), and each has a unit (`config/units/main/<path>.dsm.yaml`,
`compiler: ee-dvp-as`, `matched`: its chains).

- A chain is written as ee-dvp-as takes it: a global label, `DMAret *` (`DMAcnt *` ... `DMAend` for VU0's),
  `MPG 0, *`, the instruction pairs (`upper  lower`, `[e]`/`[i]` bits on the upper one), `.EndMPG`, `.EndDmaData`.
  The assembler writes the DMA tag, splits the upload into MPGs of 256 pairs and pads with VIF NOPs, as the game has.
- The sections are the stock linker command file's: ee-dvp-as puts a source's `.text` in `.vutext`, which the LCF
  places right after the code (the chains at `0x5A2280-0x5EECE0`, so the sources start with `.text`), and its `.data`
  in `.vudata`, which the LCF places after `.data`, 128-aligned (`basky.dsm`'s `skyStartVif1Chain` at `0x64B600`, the
  only one). `.section .data` is plain `.data`, in file order (`PS2PDSRegistry.dsm`'s chains at `0x604D70`).
- `tools/build.py` runs `ee-dvp-as` through the 32-bit glibc's loader (`$EE_GCC_GLIBC/ld-linux.so.2`; it needs no
  execute bit), takes the code out of the section it writes (`.vutext`, `.vudata` or `.data`), and puts each chain (a
  global label in it, up to the next one) in a section of its own (`.rodata.<name>`), placed at its address like any
  matched variable.
- The sources were first written by `tools/vu-disasm.py` from the game's bytes, with objdump built for ps2dev's `dvp`
  target (ps2dev/ps2toolchain-dvp; `--objdump`), not needed by the build. They're hand-maintained since: named and
  commented, the bytes unchanged. Don't rerun it to write them (it would lose the names; it asks for `--overwrite`);
  check them with

      python3 tools/vu-disasm.py --verify [--only src/Game/Pipes/CarFXRenderer.dsm ...]

  which assembles each source as it stands with ee-dvp-as, as the build does, and compares each chain with the game's
  bytes (and fails on a global symbol that isn't a chain: the build would cut the chain there). Run it after every
  edit; `tools/build.py` then places the chains.
- ee-dvp-as warns about some of the original code (`cannot be placed in E bit delay slot`); the build ignores warnings.
  `.word` is only used for pairs that aren't instructions (the zero pair some programs end with), with their comment.
- What ee-dvp-as takes (and what it doesn't), all assembling to the same bytes:
  - `;` comments, whole-line or after a pair (`/* */` too); not `//` or `#`.
  - `.equ NAME, value` (or `.set`) for VU memory addresses and constants, as `lq.xyz vf01xyz, VU1_MATRIX+1(vi00)`,
    `iaddiu vi01, vi00, GIF_EOP/2`; defined before their first use (a later definition is an error), and not
    `.global` (only chains are).
  - Labels anywhere, as plain names, local to the file (one namespace for a file's chains). Numeric labels (`1:`,
    `1b`) and `.L` ones aren't: a branch to them is a relocation ee-dvp-as can't put in MPG-loaded code.
  - No register aliases (no `.equr`; a register is always `vf05`, `vi10`): the roles go in each program's comment.
  - `.include "file"` works (the build passes the source's directory as `-I`), but each source has its own `.equ`s,
    the ones it uses, so that it reads on its own.
- Conventions (names are ours, and each file says so):
  - A file starts with what it holds and who uploads it; then `.data` and the `.equ`s: RenderWare's VU1 memory with
    the same names everywhere (`VU1_MATRIX` 1008-1011, `VU1_FOG` 1014, `VU1_SCREEN_SCALE`/`_SHIFT`/`_OFFSET`
    1015-1017, `VU1_GIF_TAG` 1018, `VU1_COLOUR_SCALE` 1019, `VU1_SURF_PROPS` 1020, `VU1_CLIP_X`/`_Y` 1021-1022,
    `VU1_SWITCH` 1023, the lights' `VU1_LIGHT_MATRIX`/`VU1_LIGHTS` at the atomic pipeline's VIF offset; what fills
    each: skyinst.c, ps2allbridge.h, ps2allatomic.c), then the file's own (a pipeline's data its C code uploads,
    the program's work qwords, constants), UPPER_CASE.
  - Each chain has a header: what the program does, the input buffer's layout (per vertex or primitive), the GIF
    packet it kicks, the C code that uploads it, and the registers' roles. Short `; ...` comments head its blocks.
  - Labels are snake_case and say what's there (`fog_tri_loop`, `grass_flush_plants`), prefixed by a short tag of
    the program where a file has several alike; the chains' own `vu_XXXXXXXX` labels stay (the C code refers to them).
  - Columns: TAB, the upper instruction padded to 40, TAB, the lower one (padded to 40 when a comment follows).

## Libraries linked as shipped

The game links Sony's SDK libraries (Release 3.0, `deps/sdk-3.0/`), newlib's libc and libm and libgcc from their
`.a` files, and MPEG.PM libipu, libmpeg and libsdr, so the build links the same objects from the same archives. `config/libraries/<target>/<archive>.yaml`
says which: each member the game has, and where each of its sections is, in link order:

    archive: deps/sdk-3.0/ee/lib/libcdvd.a
    members:
      cdvd000.o:
        .text: 0x0051C458
        .data: 0x00627780
        .bss: 0x0086A940

- `python tools/match-libraries.py` writes them: an object is taken when its whole `.text` is in the game
  (relocated fields masked), its other sections are where its relocations into them say (unreferenced ones where
  their bytes are, between their neighbours'; the link dropped some, which are then left out) with the same bytes,
  and the sections take the place of whole asm files. `-v` says why each object found isn't taken.
- `tools/build.py` extracts each member to `build/<target>/libraries/` and puts each run of sections back to back
  in the linker script in place of the asm files it covers (a file can straddle two objects: a library's
  `__ps2_libinfo__` after the one before's data); `--split` deletes those asm files. Each section is aligned as its
  address is, and gets a global for each covered file's name that it doesn't define (statics the asm refers to).
- The objects' own names are authoritative: `config/symbol_addrs.libraries.txt` (generated by the same tool) names
  main's objects' globals and what they refer to where the other symbol files don't (an overlay's need none). A section that starts or ends inside an
  asm file needs a split there (a `D_XXXXXXXX` in `config/symbol_addrs.txt` and its entry in the per-symbol config),
  only where the file's other part is library data too (`config/library_data.txt`).
- Run `tools/match-sdk.py`, then `tools/match-libraries.py`, then `tools/gen-library-data.py`, then
  `tools/build.py --split`. What stays asm: crt0, Metrowerks' runtime pieces, and the objects the tool reports.
- `tools/progress.py` leaves the objects' code out of the counts (from each one's `.text` address over the functions
  whose asm the build deleted for it), as it does crt0's and Metrowerks' runtime's (`LIBRARIES`), and their data
  (`config/library_data.txt`).

## The plain link

`tools/build.py` matches by placing every function and variable at its original address with GNU ld. The original
wasn't built that way: it was one Metrowerks link (mwldps2) of whole objects, main and the eight overlays together,
with the stock CodeWarrior PS2 linker command file (one main segment, one overlay group of MWo3 overlays at
`0x88D980`). The end state is that build: a Makefile and a committed LCF, with none of build.py's per-symbol
machinery (the per-symbol linker script, `constants`/`shared`/`copies`/`borrows`, object surgery).

`python tools/plain-link.py` measures how far that is. It compiles every unit as it is (EE GCC units as whole
files, VU sources with ee-dvp-as's own sections), takes the library objects from their archives, links them all with
mwldps2 in the original's file order with dead stripping on, and writes `build/plain-link/report.txt`: per section
and per overlay, where the link puts it against the original, how many symbols are at their original address and
have the original's bytes, and the literal pool (mwld's `LITERAL`) against the original's. crt0 is the SDK's crt0.s
(preprocessed without `__GNUC__`, assembled by Metrowerks' assembler, its `.reginfo` from ee-gcc's). Nothing in it
is the original's bytes. A second link without the
link's local symbols (`-keep off`) writes `build/plain-link/SLES_525.41` and the `.PM` files, which the report
compares with `iso/`: all nine are byte-identical. It doesn't change anything build.py produces.

What the plain link has shown about mwld:

- Its dead-strip walk is depth-first, in each section's relocation order, from the FORCE_ACTIVE symbols (last
  first) and then the entry; the first time it reaches an object it takes the object's `.ctor`/`.init` first.
  Metrowerks writes a vtable's relocations in reverse declaration order, so a class's declaration order of its
  virtuals decides where their callees' literals land (Vehicle.h, Ped.h).
- `LITERAL` is built during that walk: each `R_MIPS_LITERAL` looks its value up in a 256-entry direct-mapped table
  (the value's byte sum), sharing the entry it finds if the value is the same and appending otherwise; the pool's
  first entry is never shared.

It also writes `config/linked.yaml`: per target, the units the plain link reproduces. A unit counts when every
function it places (its `matched` code and the code its constants place) is in the link at its original address (an
overlay's at its offset in the overlay), with the original's instructions but for the fields relocations fill in,
from a compiled unit (for an inline copy, the identical copy of whichever unit the linker kept). It's code only:
`tools/progress.py --decompilationl` reports those units' code as decompilati.onl's `code.linked` (objdiff's
`complete_code`), which the progress workflow can't work out itself (it has no compilers or game files). Rerun
`tools/plain-link.py` and commit the file when a change moves code in the plain link; without the file, the report
has no `linked`.

What it has shown so far:

- mwld builds the literal pool itself, duplicates and sharing included (2π ×48, −π ×46): the plain link has the
  original's pool to within a few entries. Its order is the order the linker's walk from the entry reaches each
  function's literals, so it follows the code, not the link order.
- Nothing folded identical functions: the names in `config/symbol_aliases*.auto.txt` are identical copies the
  original's dead stripping removed, or another name for the same function. A call through such a name is a
  call the plain link can't resolve, so the source has to call the function by the name its definition has
  (C linkage included).
- A source both main and an overlay build from (a unit in each target) was two files: the overlay's part goes in
  an `_overlay` file (`VehiclePipelinePS2_overlay.cpp`). Overlays' small data stays in main, so an overlay file can
  have a main unit for its `.sdata`/`.sbss` constants.

## Building with make

The plain link as a build: `make -j check` (in the devenv shell) compiles every source, extracts the SDK libraries'
objects with `ar x`, builds crt0 and links main and the overlays with one `mwldps2 -keep off` run, writing
`build/SLES_525.41` and `build/*.PM`, then checks them against `link/SLES_525.41.sha1`. `make elf` writes the same
link with its symbols and map (`build/elf/SLES_525.41.elf`). It needs no Python, splat, `asm/` or `linker/`, and
header changes rebuild only what includes them. Its inputs are committed under `link/`:

- `SLES_525.41.lcf`: the linker command file, CodeWarrior's stock PS2 one with the overlay group, and FORCE_ACTIVE:
  the entry points (crt0's `_start`, `main`, each overlay's first function).
- `objects.mk`: each link's objects in link order, the original's file order (`MAIN_OBJECTS`, `MPEG_OBJECTS`, ...).
  `obj/<source>.o` is a source, `lib/<archive>/<member>` an archive member (the Makefile's `ARCHIVE.<archive>`).
- `flags.mk`: `COMPILER.<source>` for an EE GCC source (Metrowerks' is the default, ee-dvp-as a `.dsm`'s) and
  `FLAGS.<source>` where they aren't the compiler's default (`-O4,p`, `-O2`).
- `absolute.s`: the names the link needs that no object defines, as absolute symbols: those only code the link
  strips refers to (PC code in the game's functions, a constructor the PS2 has no copy of) at 0, and
  `gPDSPipelineRegistry`, a name inside PS2PDSRegistry.cpp's `gPDSPluginGlobals` that its code reaches as a symbol of
  its own, at its address.

`make` uses nothing from `iso/`.

For now `config/units/` is the source of truth and `link/` is generated from it: after adding a source, changing a
unit's flags or anything that moves the plain link, run `tools/plain-link.py` then `tools/gen-make-inputs.py`, and
commit `link/` with the change. Once the per-symbol build is retired, `link/` is edited by hand: a new source goes in
its link's object list where its code is in the original, its flags in `flags.mk`.

## Hand-written config

- `config/symbol_addrs.txt` (and `symbol_addrs.<overlay>.txt`): hand-given names, mangled
  (`NormaliseGameClock__6CClockFv = 0x...; // type:func`). Then `tools/build.py --split` so the asm uses them;
  overlays take main's names from its last build, so split every target after renaming in main.
- Splitting a variable or function the analysis merged needs both the symbol (in a `symbol_addrs` file) and a
  segment entry in the per-symbol config `config/<target>.yaml` (`- [0x..., data, ...]`): the split only makes asm
  files for the config's entries.
- The `*.auto.txt` name files, `config/units/`, `config/libraries/`, `symbol_addrs.libraries.txt`,
  `symbol_addrs.sdk.txt`, `config/linked.yaml`, `asm/` and `linker/` are generated: don't edit them by hand (a unit's
  `matched` may list variables by hand; auto-match keeps those, and warns about one the file doesn't define or whose
  bytes, size or section don't fit the asm file at its address: the build would fail on it).
- A variable is listed in `matched` by the name the source defines it under, once it's defined in the file that has
  it in the game (its neighbours' units say which: a file's data is in one piece). Uninitialised globals of the
  RenderWare (gcc) units need `-fno-common` in the unit's `flags` (without it they're common symbols, which can't be
  placed); each of a gcc unit's `.bss`/`.sbss` variables gets a section of its own, so each is listed.
- A file's id string, which no code refers to, is placed by tools/auto-match.py where the game has its bytes (once,
  fitting the asm file there): RenderWare's `static const char rcsid[] = "@@(#)$Id: ...";` and the PS2 SDK
  libraries' `static char __ps2_libinfo__[16] = "PsIIlibsdr  3000";` (no NUL), in a gcc-built C file (g++ drops an
  unused static).
- A header an ee-gcc C file includes needs `#ifndef` guards, not `#pragma once`: cpp hands cc1 CRLF lines, and SN's
  cc1 silently drops everything after a `#pragma once\r`, so the unit compiles to an empty object with no error
  (PS2DefaultPipelines.c's headers, PS2AtomicPipeline.h and the like).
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
