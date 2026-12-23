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

See [docs/layout.md](docs/layout.md) for what's in the executables and how it was worked out, and
[CONTRIBUTING.md](CONTRIBUTING.md) for the day-to-day loop and how several people work on it at once.

## Setup

Needs Nix with [devenv](https://devenv.sh) (`direnv allow` with direnv). The shell provides Python with splat and
spimdisasm (`requirements.txt`) and GNU binutils for MIPS (`mips64el-unknown-linux-gnuabi64-*`).

Put the disc image at `SLES-52541.iso` and extract it into `iso/` (neither is ever committed):

    7zz x -oiso SLES-52541.iso

### Build tools

The compilers (Metrowerks for the game, ee-gcc 2.95.3 for RenderWare), the parts of the PS2 SDK the build uses and
Metrowerks' Standard Library are packed in `gtasa-ps2-buildtools.zip` (`python tools/package-deps.py`, reproducible; its sha256 is in
`tools/deps-zip.sha256`). Unzip it in the repository's root:

    curl -fLo build/gtasa-ps2-buildtools.zip "https://gtasa.alma.mu/gtasa-ps2-buildtools.zip?v=$(cut -c1-16 tools/deps-zip.sha256)"
    echo "$(cat tools/deps-zip.sha256)  build/gtasa-ps2-buildtools.zip" | sha256sum --check && unzip -o build/gtasa-ps2-buildtools.zip

When a new zip is uploaded, commit its `tools/deps-zip.sha256` with it. The pipeline (`.github/workflows/build.yml`)
builds everything from that zip: without the game it checks each executable against the sha1 in its config. The
linker scripts are committed (`linker/`) for that, so only splitting (`--split`, `--analyze`) needs the game.

## Building

    python tools/build.py --analyze   # first time: full pipeline (~4 min)
    python tools/build.py --split     # after editing config/*.yaml: rerun splat
    python tools/build.py             # assemble, link, compare (incremental)
    python tools/build.py main mc     # only some targets

Each target ends `OK ... matches (<sha1>)` or `MISMATCH` with the first differing offset. Outputs are in
`build/<target>/` (`.elf`, raw output, `.map`). `asm/` is committed, since it is the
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

The executables' headers (the ELF's headers and section table, each overlay's MWo3 header) are assembly too
(`asm/<target>/headers/`, written once by `tools/gen-headers.py`): their sizes, offsets and addresses are linker
symbols, so they describe whatever was linked. The main executable's `_gp` is derived from `.sdata` and the overlay slot (`_overlay_load`) from the end of `.bss`,
so they follow when things move. Overlays are linked against the main executable's symbols (`--just-symbols`) and
placed at `_overlay_load + 0x40`.

### Source tree

`src/Game` and `src/RenderWare` are the PC version's matching decompilation (gtasa-pc-matching, commit
`aa073d60a`), the same codebase the PS2 game was built from: `CClock`'s functions compile to the PS2 bytes
unchanged. Game code is compiled with Metrowerks CodeWarrior for PS2 3.0 build 52, `-O4,p` (docs/compiler.md;
`python tools/fetch-compilers.py mwcps2-3.0b52-030722`, run under `wibo`), with:

- `include/ps2_prefix.h` prefixed onto every file: defines `GTA_PS2` and maps the MSVC extensions the PC
  sources use (`__int64`, `__forceinline`, calling conventions), with plain `char` unsigned and C++ exceptions
  off as the game was built (a `new` keeps the constructor's return value). The sources are the PS2's: PS2
  differences are made in place, not behind `#ifdef GTA_PS2`, and PC-only code (Direct3D, DirectInput, Win32) is
  removed.
- `include/` for system headers until the PS2 SDK's are set up (`stdint.h` for now).

### Units (`config/units/`)

A decompiled source file is a *unit*, with one file per target it has code in:
`config/units/<target>/<its path under src/>.yaml` (`config/units/main/Game/Core/Clock.cpp.yaml`; a file with code
in an overlay too, `GenericGameStorage_overlap.cpp`, has one under that overlay's folder as well):

    src: src/Game/Core/Clock.cpp
    flags: -O4,p -pragma 'cpp_extensions on'   # Metrowerks flags, when not the default -O4,p
    matched:                                   # functions and variables (mangled, as in config/symbol_addrs*.txt)
    - Update__6CClockFv                        #   whose code/data is byte-identical: the matching build links them
    constants:                                 #   from the unit's object in place of their asm
      Update__6CClockFv+0x34: 0x00663764       # what auto-match placed by address (below): constants, shared,
                                               #   copies, borrows, own

`tools/auto-match.py` writes them (only the files it processed); `matched` may also list variables by hand, which
it keeps. Fields come in a fixed order, lists and maps sorted, addresses in hex, so changes to different units (or
different entries of one) merge cleanly. Nothing depends on the units' order: each matched symbol takes the place
of its asm in the linker script, which is in address order.

### Matching the PC sources automatically

`python tools/auto-match.py [files]` compiles the PC sources (all of them by default) and looks for each global
function in the game, byte for byte with relocated fields masked. A function found at exactly one function start
is a match. The original's relocated fields then name everything it references: calls, `%hi`/`%lo` and `$gp`
variables (`config/symbol_addrs.auto.txt`). Matches go into the file's unit (`config/units/`, below), and
`tools/build.py --split` rebuilds the executable to confirm them. Each file is tried at `-O4,p` and `-O4`; files that only compile with
Metrowerks' C++ extensions (the PC headers' anonymous structs) get `-pragma "cpp_extensions on"`, which changes
some code (`CBox::Recalc` only matches without it), so it's only used where needed.

The file's anonymous constants (floats, string literals: Metrowerks' `@NNNN`) and static variables that matched
functions use are placed by address too, in the unit's `constants`: only when their bytes are the original's and
they fill the asm file they replace exactly (up to the next file's alignment). Metrowerks numbers a file's anonymous
constants and function-local statics (`@12286`, `speed$22320`, `@GUARD@speed$22320`) through everything the file
includes, so any header edit renumbers them: the config names each by a relocation that refers to it instead,
`<referrer>+0x<offset>` (`Update__6CClockFv+0x34: 0x00663764`, the symbol the relocation at offset 0x34 of
`CClock::Update` names). The referrer is one of the unit's matched functions or placed constants where there is one
(their bytes, so their relocations' offsets, are the original's), else another symbol with a name of its own, or a
numbered one's key in turn (`<key>+0x<offset>`, for a table of anonymous strings that is anonymous itself).
`mwobj.constant_key` chooses the key and `tools/build.py` resolves it in the freshly compiled object
(`mwobj.relocation_map`) before anything else edits it; named symbols (`gbTryDoubleSidedCollision`,
`@STRING@...`) keep their names. So a header edit doesn't break the build: only a unit whose matched code it really
changes needs auto-match again. The unit's object also gets the asm's name for each (`D_XXXXXXXX`), which
code still in asm refers to. Inline copies and template instances (Metrowerks' binding 13: one per file that uses
them) are matched too, by the first file found with them: the game has one copy of each, and the build makes that
unit's the global definition over the others' weak ones. Template instances' names have their arguments in them
(`vector<P4CPed,...>`), which neither splat nor a linker script takes: the build and auto-match rename them in each
object (`mwobj.linker_name`: `vector_LT_P4CPed_CM_..._GT_`).

More of what a match needs is placed by address the same way: static functions (once their own code is the
original's at the `jal`'s target), jump tables (compared with their entries relocated: the function's address plus
each case's offset) and the literal pool's floats (`R_MIPS_LITERAL`, `$gp`-relative like small data). A file's
constants are its own symbols, so an address the Metrowerks linker shares between files (merged literals) is
placed by the first; the others list it under `shared:` and `tools/build.py` points their relocations at that
file's name for it (`mwobj.externalize`). The game also has second copies of a file's float for some of its functions
(`copies:`, a copy of the constant placed there, which `mwobj.retarget` points that function at), or a function
using another file's copy where the file has its own (`borrows:`); a key `function:0x<offset>` is one
load's copy (the load at that offset of the function), where a function loads the same literal from two addresses. Every `%hi`/`%lo` has to agree with the address it names (a member at another offset in the
PS2's class shows there), and a match has to fill its asm file. Functions under 4 instructions are only matched
where their name is known already (code calls them): short code is in too many places to find. A vtable whose
address is known names every function in its slots (the game's entry is the function's address), so virtual
functions too short or too common to find are matched there.

Code that's in several places in the game (or short code, at an unknown address) is placed by what it calls first:
of the places, the one whose calls go where the names known already are (a class's `Load` and `Save` compile alike
but for them). Otherwise by locality: the
linker lays a file's code out in one piece, so the one place among the file's other functions is its. A table of
pointers to the file's anonymous constants (`WeaponFilenames`' strings) places them where the original's pointers
say, once each one's bytes are there too. A variable
splat split at its members (a static `CColLine` is two asm files) covers them all, as long as none has a name of
its own: the build gives each covered file's name to its offset in the variable. The game was compiled with
`-str noreuse` (a string written twice is two objects).

The Metrowerks linker folds identical functions into one copy (every `CPool<...>::Flush` is at 0x301870): the
other names are aliases, in `config/symbol_aliases.auto.txt`, which the linker script assigns (splat takes one
name an address).

A name auto-match derived is kept on later runs, even one read through a layout fixed since: after layout changes,
`python tools/auto-match.py --fresh` derives `symbol_addrs.auto.txt` anew (then run it once more without `--fresh`:
short functions are only matched at names already known).

The overlays are matched the same way, one at a time: `python tools/auto-match.py --target cutscene [files]`
searches that overlay's code (its text, after the MWo3 header), tries every source file by default (which files an
overlay has code of isn't known by name; only what's found in its code is taken, `*_overlay.cpp` included), and
writes its units in `config/units/<overlay>/` and its names in `config/symbol_addrs.<overlay>.auto.txt`
(and `symbol_aliases.<overlay>.auto.txt`). Its references into main go to main's names (`build/main/main_symbols.txt`,
so build main first): a match whose code uses a main address main has no name for yet is skipped. Its constants and
static variables the Metrowerks linker put in main's small data (overlays share main's `$gp`) stay main's, under
main's name for the address (`shared:`). An overlay is small enough for common code (a trivial destructor) of any
file to be in it once, so code main also has at a function start isn't placed in an overlay. An overlay's link has
its own copies of the inline functions and template instances its code uses (`CLink::Insert`, the `CWeapon`
constructor), at addresses of its own while main's name is main's copy: once a match's calls reach one, its unit
places it (`own:`, by address), and `tools/build.py` renames it in every unit of the overlay (`<name>$overlay`), so
their calls go to the overlay's copy. An overlay's code, initialised data and .bss each end padded to a multiple of
0x80 (its read-only data too, before its static initialisers' code), which the build aligns to, so the last
function or variable of each can be a unit's.

`python tools/auto-match.py -v` says why each function found isn't matched, and `python tools/near-misses.py`
lists the functions whose address is known but whose code doesn't match yet, closest first (`--guess` adds
those whose address isn't known, at the closest code among the unmatched functions in their file's range): one or two
instructions off is usually a PS2 difference in the source (a field's signedness, a member's offset, an array's
size). One to know: Metrowerks puts a class's vtable pointer where its first virtual function is declared, after
the data members declared before it (MSVC always puts it first), so the game's offset for it says where the
members were (`CEvent`'s came after its functions). Source changes for the PS2 go straight into `src/`.
A header edit doesn't renumber anything the configs depend on (the constants' keys above); the build says which
units' matched code it changed (rerun `tools/auto-match.py` on those).

The headers the PC sources need that the PS2 SDK doesn't provide, or provides only for gcc, are in `include/`:
RenderWare 3.6's public API (`rwcore.h`, `rwplcore.h`, `rpworld.h`, the animation and skin plugins, written from
its public API: layouts marked UNVERIFIED are guesses about the PS2 driver), and `math.h`, `stdarg.h` and `stddef.h`
for Metrowerks. `include/ps2_prefix.h` maps the MSVC extensions the PC sources use. `windows.h`, `mmsystem.h` and
`prerelease/dinput.h`/`dsound.h` only declare the Win32 and DirectX types the shared headers' PC-only classes keep
as members (DirectSound channels, DirectInput's pad, Win32 threads), so the files including them compile: that
code isn't the PS2's and won't match.

The C++ library is Metrowerks' own, as CodeWarrior for PS2 R3.04 ships it (the game's compiler is a build of R3.04):
MSL C++ 0x8100, whose `std::vector` code is the game's byte for byte, over the SDK's C library (MSL C's PS2
`<cstddef>` and the like include newlib's headers). It's the installer's `PS2_Support` folder (MSL and the C++
runtime's sources), in `deps/codewarrior-ps2-r3.04/` (gitignored), from archive.org's `ps2_sdks` item
(`CodeWarrior_for_PS2_3.04_MPTP1.zip`, an InstallShield installer: `7z x` it, then `unshield x Disk1/data1.cab`).

### Decompiling a function

Metrowerks emits every function and variable in a section of its own; the build names each after its symbol
(`tools/mwobj.py`), so a source file's matched functions and variables replace their asm one by one while the
rest of the file stays asm.

1. Name the function, its variables and whatever they use in `config/symbol_addrs.txt` with their mangled names
   (`NormaliseGameClock__6CClockFv`, `m_aCheatsActive__6CCheat`), then `tools/build.py --split` so the asm uses
   them. Overlays take the main executable's names from its last build, so split every target after renaming
   in main.
2. Give the source file a unit: `config/units/<target>/<path under src/>.yaml` with its `src:` (auto-match makes
   it for any file with a match).
3. `python tools/unit-report.py` compiles every unit and compares each function with the original
   (`--diff NAME` to see one next to it). MATCH means it can go in the unit's `matched` list.
4. Add the matched functions and variables to `matched` and run `tools/build.py --split`: their asm is deleted
   (delete it from git too) and the matching build links them from the unit. The whole executable must still
   match.

`python tools/build.py --nonmatching` compiles every unit with `-DNONMATCHING` and links all of its functions and
variables, matched or not, into `build/<target>/nonmatching/` (not compared): what doesn't match yet still runs,
with everything after it moved. Use `#ifdef NONMATCHING` for code that only belongs in that build.

### Progress

`make elf && python tools/progress.py` shows how much code and data the game's sources build, from the make build's
link map (`build/elf/SLES_525.41.elf.xMAP`) and `link/objects.mk`. `--decompilationl FILE` writes it in
[decompilati.onl](https://decompilati.onl)'s format: CI's build job writes that report from the link it just
checked, and `.github/workflows/progress.yml` posts it there after a successful build of `main`, with the project's
API key in the `DECOMPILATIONL_API_KEY` repository secret.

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
shipped, and so does the build: `config/libraries/` lists the objects it takes from their archives in
`deps/sdk-3.0/` (gitignored; the build tools' zip has them), found by `python tools/match-libraries.py`
(CONTRIBUTING.md's *Libraries linked as shipped*). `python tools/match-sdk.py deps/sdk-3.0 >
config/symbol_addrs.sdk.txt` names the library functions found in the game byte for byte one by one; the
objects' other names are in `config/symbol_addrs.libraries.txt`. The SDK 3.0.3 CD (July 2005), extracted to
`deps/sdk-3.0.3/rtlibs/`, gives the headers and `ee-dvp-as`; its libpad (3020) and libmc (3030) are newer than
the game's.

### Symbol files (`config/`)

| File | |
|---|---|
| `symbol_addrs.txt` | hand-named symbols (`_start`, `main`, `exit`, `two_over_pi`, ...) |
| `symbol_addrs.jtbl.txt` | switch tables with their sizes, from each `sltiu` bound check (`tools/gen-jtbl-sizes.py`) |
| `symbol_addrs.funcs.txt` | functions reached only through pointers that spimdisasm had merged (`tools/gen-missed-funcs.py`) |
| `symbol_addrs.vu.txt` | VU1 microcode chains, whose words must never become symbols (`tools/gen-vu-blobs.py`) |
| `symbol_addrs.overlay-refs.txt` | main's addresses only overlays reference (`tools/gen-overlay-refs.py`) |
| `symbol_addrs.sdk.txt` | Sony SDK and libc functions found in the game (`tools/match-sdk.py`) |
| `symbol_addrs.libraries.txt` | the other names of the library objects linked from their archives (`tools/match-libraries.py`) |
| `symbol_addrs.<overlay>.txt` | per-overlay names |
| `symbol_addrs.auto.txt`, `symbol_addrs.<overlay>.auto.txt` | names `tools/auto-match.py` derived (`symbol_aliases*.auto.txt`: folded functions' other names) |
| `SLES_525.41.syms.ld` | linker symbols derived from the layout (`_overlay_load`, `_end`) |

The generated name files (`*.auto.txt`, `symbol_addrs.overlay-refs.txt`) are one `name = 0xADDRESS;` per line,
sorted by address: `.gitattributes` merges them line by line (`merge=union`), and `tools/resync.py` sorts them
again after a merge and reports a name or address that ended up twice.

### Working together

Everything generated is stored so that independent work merges: a unit per file (`config/units/`), constants keyed
by relocations rather than Metrowerks' numbering, line-merged name files, and `asm/`/`linker/` marked as generated
(`linguist-generated`, collapsed in pull requests). `python tools/auto-match.py <files>` only rewrites those files'
units and adds the names their matches give. After a merge or rebase, `python tools/resync.py` resolves conflicts
in generated files by regenerating them: it reruns auto-match on the files whose source or unit changed since the
merge base, re-splits, builds every target, and reports any match either side had that's lost and any name
contradiction (CONTRIBUTING.md).

### Checks

- `tools/check-placement.py build/<target>/<file>.map` — objects not at their original address.
- `tools/check-raw-pointers.py asm/<target>` — data words that are still raw addresses. They match, but they won't
  follow what they point to when things move. The overlays have none left. The main executable has ~300: mostly
  halfword pairs and ASCII fragments that only look like addresses, but some need a manual look.

## Not done yet

- IOP modules (`CDSTREAM.IRX`, `IOPAUDIO.IRX`) aren't set up.
- The ELF header and overlay headers are copied as binary; for non-matching builds they'd need generating
  (sizes, entry point).
- `--nonmatching` links every function of every unit: those whose references aren't named in the asm yet (575
  symbols with the current units) don't link. It's not run by the pipeline.
- A variable can only move into a unit if the asm has it in a file of its own: variables that start unaligned
  in initialised data share a file with the one before them (`tools/gen-split.py`).
- Floating point constants and string literals a function uses (Metrowerks puts them in .sdata/.rodata pools)
  aren't placed yet: functions that use them can't be matched until they are.
- `CClock::SetGameClock` doesn't match: the original ends in a tail call (`j`), which Metrowerks b52 doesn't
  produce from the PC source at any flags tried.
- Data boundaries come from spimdisasm's heuristics. Some "variables" are fragments of one, and false
  references inside data may remain.
