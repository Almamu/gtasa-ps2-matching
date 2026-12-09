#!/usr/bin/env python3
"""Writes the analysis splat config of every .PM overlay from its MWo3 header.

An MWo3 file is a 0x40 byte header followed by .text and .data, and the whole file is loaded at the start of
the overlay slot (_overlay_load, 0x88D980 in the original) with .bss after it; the static initialisers' table
sits at the end of .data. Overlays call into the main executable and use its $gp, so they're disassembled with
the main executable's symbols (build/main/main_symbols.txt, from tools/build.py).

    python tools/gen-overlay-configs.py iso/*.PM
"""
import hashlib
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from elfinfo import load_image  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
HEADER = 0x40

TEMPLATE = """\
# Analysis config of {file} (MWo3 overlay {oid}, "{hname}"), written by tools/gen-overlay-configs.py from its header.
# Its output is only used by tools/gen-split.py to write config/{name}.yaml, one file per function and variable.
name: {file}
sha1: {sha1}
options:
  basename: {name}
  target_path: iso/{file}
  base_path: ../..
  platform: ps2
  compiler: MWCCPS2

  asm_path: build/analysis/asm/{name}
  src_path: src/{name}
  build_path: build
  ld_script_path: build/analysis/{name}/{name}.ld
  symbol_addrs_path:
    - build/main/main_symbols.txt
    - config/symbol_addrs.{name}.txt
    - config/symbol_addrs.{name}.auto.txt
  undefined_funcs_auto_path: build/analysis/{name}/undefined_funcs_auto.txt
  undefined_syms_auto_path: build/analysis/{name}/undefined_syms_auto.txt

  # the main executable's
  gp_value: 0x0066B1F0
  string_encoding: ASCII
  data_string_encoding: ASCII

  find_file_boundaries: False
  create_c_files: False
  disasm_unknown: True
  asm_inc_header: |
    .set noat
    .set noreorder

  ld_align_segment_vram_end: False
  ld_align_section_vram_end: False
  subalign: null

  # .data is split around the static initialiser table: the part before is typed rodata (see below), the part
  # after plain data, and this order keeps the three in place
  section_order: [".text", ".rodata", ".ctor", ".data", ".sdata", ".sbss", ".bss"]

segments:
  # MWo3 header: id, load address, section sizes, static initialiser table
  - [0x0, databin, {name}_header] # build.py links asm/{name}/headers/{name}_header.s (tools/gen-headers.py) in its place

  - name: {name}
    type: code
    start: 0x{text_off:X}
    vram: 0x{text_vram:08X}
    align: 4{bss_size}
    subsegments:
      - [0x{text_off:X}, asm, text]
{data}
  - [0x{end:X}]
"""


def main() -> None:
    for path in map(Path, sys.argv[1:]):
        img = load_image(str(path))
        name = path.stem.lower()
        base = img.vram
        text_off, data_off = HEADER, HEADER + img.text_size
        end = data_off + img.data_size
        assert end == len(img.data), f"{path}: sizes don't add up"
        c0, c1 = (a - base for a in img.ctors)

        # .data is typed rodata so spimdisasm resolves switch tables (MW puts them in .data); later cuts at the
        # same offset replace earlier ones
        cuts = {data_off: ("rodata", "data")}
        if c1 > c0:
            cuts[c0] = ("ctor", "ctors")
            cuts.setdefault(c1, ("data", "data2"))
        data = [f"      - [0x{off:X}, {kind}, {sub}]" for off, (kind, sub) in sorted(cuts.items()) if off < end]
        if img.bss_size:
            data.append(f"      - {{ start: 0x{end:X}, type: bss, vram: 0x{base + end:08X}, name: bss }}")

        out = ROOT / "config/analysis" / f"{name}.yaml"
        out.write_text(TEMPLATE.format(
            file=path.name, oid=img.overlay_id, hname=img.name, name=name, base=base,
            sha1=hashlib.sha1(img.data).hexdigest(),
            text_off=text_off, text_vram=base + text_off, end=end,
            bss_size=f"\n    bss_size: 0x{img.bss_size:X}" if img.bss_size else "",
            data="\n".join(data),
        ))
        syms = ROOT / "config" / f"symbol_addrs.{name}.txt"
        if not syms.exists():
            syms.write_text(f"// Known symbols of {path.name}\n")
        print(f"{out.relative_to(ROOT)}: text 0x{img.text_size:X}, data 0x{img.data_size:X}, bss 0x{img.bss_size:X}, "
              f"ctors 0x{c0 + base:X}..0x{c1 + base:X}")


if __name__ == "__main__":
    main()
