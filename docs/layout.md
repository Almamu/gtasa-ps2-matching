# Executable layout

Everything here was recovered from the binaries themselves: the main ELF has no section names and an empty symbol
table. Compiler (`.comment`): **MW MIPS C Compiler 2.4.1.01** (Metrowerks CodeWarrior for PS2). Linked
libraries identified from strings: RenderWare Graphics 3.6 (`RenderWare/RW36Active/rwsdk/...`), Sony SDK 3.0
(`PsIIlibcdvd/pad/scf/mc/kernl/graph/dma 3000`), fdlibm.

## Disc

| File | What |
|---|---|
| `SLES_525.41` | Main EE executable (ELF, `SYSTEM.CNF` boots it) |
| `*.PM` | 8 EE code overlays, Metrowerks **MWo3** format (below) |
| `SYSTEM/*.IRX` | IOP modules. `CDSTREAM.IRX`, `IOPAUDIO.IRX` are Rockstar's; the rest are Sony's stock modules, plus `IOPRP300.IMG` |

## SLES_525.41

Entry `_start` = `0x100008`. One `PT_LOAD` (file `0x180` → vram `0x100000`, `0x56B280` bytes initialised,
`0x78D980` in memory); the other 8 `PT_LOAD`s are empty placeholders for the overlays.

| vram | file | region | how it was found |
|---|---|---|---|
| `0x100000` | `0x180` | `.text` (crt0, game, RW, Sony libs, libc) | code density; ends with padding at `0x5A2280` |
| `0x5A2280` | `0x4A2400` | VU1 microcode as DMA chains (`.vutext`, `0x5A2280–0x5EECE0`; `0x604D70–0x6249A0` in `.data`), then `.data`, `.vudata` (`0x64B600`), `.rodata` (`0x64B700`) | DMA tags with VIF `MPG` codes (`tools/gen-vu-blobs.py`) |
| `0x657F00` | `0x558080` | C++ static initialisers (`__sinit_*`, 121 functions) | pointed to by the table below |
| `0x65B500` | `0x55B680` | `.ctors`: pointers to the `__sinit_*`, null terminated, ends `0x65B6E8` | |
| `0x65B6E8` | `0x55B868` | more `.data` (vtables) | |
| `0x663200` | `0x563380` | `.sdata` | lowest `$gp`-relative access; `_gp` = `0x66B1F0` = `.sdata` + `0x7FF0` |
| `0x66B280` | — | `.sbss` | crt0 clears `_fbss` (`0x66B280`) .. `_end`; highest `$gp` access `0x66CCD0` |
| `0x66CD80` | — | `.bss` (boundary with `.sbss` approximate) | first non-`$gp` bss address used by `__sinit` |
| `0x88D980` | — | overlay slot, `_overlay_load` | the overlays' load address |
| `0x8A5200` | — | `_end` = slot + `0x17880` (INIT.PM's footprint, the biggest) | crt0 |

Notes:

- Switch jump tables are in `.rodata` (from `0x64B700`), with the read-only data; strings and initialised
  variables are in `.data`. The whole `0x5A2280` region is typed `rodata` for splat only because spimdisasm resolves
  jump tables in rodata sections; the type changes nothing in the bytes.
- crt0 (`0x100008`): clears registers, clears `.sbss`/`.bss`, `SetupThread` (syscall `0x3C`) with `_gp`,
  `SetupHeap` (`0x3D`), then `main(argc, argv)` = `0x245710` (args at `0x66CEC0`), then `exit` = `0x54BAD0`.
- `0x545600` is Sony's handwritten exception handler; `0x245F70` (an endless loop) is the idle thread.

## MWo3 overlays (.PM)

A `0x40` byte header followed by `.text` and `.data`. The **whole file, header included**, is loaded at
`_overlay_load` (`0x88D980`), so code starts at `0x88D9C0`; `.bss` follows the file. Verified by `jal` targets
inside each overlay landing on function starts.

```c
struct MWo3Header {        // little endian
    char magic[4];         // "MWo3"
    u32  id;               // 1..8, the order of the ELF's placeholder PT_LOADs
    u32  load_address;     // 0x0088D980
    u32  text_size;
    u32  data_size;
    u32  bss_size;
    u32  ctors_start;      // static initialiser table, at the end of .data
    u32  ctors_end;
    char name[32];         // "mpeg.pm"
};
```

| id | file | text | data | bss | ctors |
|---|---|---|---|---|---|
| 1 | MPEG.PM | `0xF2C0` | `0xC80` | `0x300` | — |
| 2 | CREDITS.PM | `0x7140` | — | — | — |
| 3 | INIT.PM | `0x14140` | `0x2E80` | `0x880` | — |
| 4 | CLOTHES.PM | `0x6CC0` | `0x200` | `0x4A80` | `0x894840..0x894848` |
| 5 | JPEG.PM | `0x14A40` | `0x780` | `0xF00` | — |
| 6 | FILELOAD.PM | `0x89C0` | `0x1900` | `0xC000` | — |
| 7 | MC.PM | `0xB440` | `0xB00` | — | — |
| 8 | CUTSCENE.PM | `0x5C40` | `0x680` | `0x2380` | `0x893C10..0x893C14` |

Overlays call into the main executable and use its `$gp`; the main executable calls into the slot (those
references are written relative to `_overlay_load`, so they follow it, but which overlay they mean isn't modelled).
