#!/usr/bin/env python3
"""Writes the VU microcode sources (src/**/*.dsm) from the game's bytes, for Sony's assembler (ee-dvp-as) to build.

The VU microcode in main's data is 77 DMA chains (config/symbol_addrs.vu.txt): a DMA tag (CNT, RET; VU0's ends with
an empty END) whose VIF codes upload the code with MPG, 256 instruction pairs at most per MPG. That is exactly what
ee-dvp-as makes of `DMAret *` / `MPG 0, *` / code / `.EndMPG` / `.EndDmaData`, so a source holds only the
instructions; the assembler writes the tags, splits the MPGs and pads.

The instructions are disassembled by GNU objdump built for ps2dev's `dvp` target (ps2dev/ps2toolchain-dvp, GPL;
`objdump -b binary -m dvp:vu`), whose syntax ee-dvp-as reads. This script decodes the DMA and VIF tags itself and
rewrites objdump's text: labels for branch targets, a space after commas, LOI's value exact (objdump prints it
rounded). It's a one-time generator: the build (tools/build.py) only needs ee-dvp-as, and CI never runs this.

    python tools/vu-disasm.py --objdump build/vu/ps2dev/objdump.sh --overwrite  # write every source and unit config
    python tools/vu-disasm.py --objdump ... --overwrite --check                # also assemble each and compare bytes
    python tools/vu-disasm.py --objdump ... --overwrite --only src/Game/Pipes/CarFXRenderer.dsm

The sources have since been edited by hand (names, comments): writing them again would lose that, so it takes
--overwrite as well. --verify only assembles the sources as they are and compares each chain with the game's bytes
(no objdump needed):

    python tools/vu-disasm.py --verify [--only src/Game/Pipes/CarFXRenderer.dsm ...]
"""
import argparse
import re
import struct
import subprocess
import sys
import tempfile
from decimal import Decimal
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from elfinfo import load_image  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"

DMA_NAMES = {1: "DMAcnt", 6: "DMAret", 7: "DMAend"}
VIF_MPG = 0x4A
VU1_PAIRS = 0x800  # VU1's 16 KiB of micro memory, in instruction pairs (VU0's code has no branch that wraps)

# where each chain's source goes: next to what uploads it (the chain's start is all anything refers to)
LAYOUT = [
    ("src/Game/Core/InitVU0.dsm",
     "VU0 microcode, uploaded through VIF0 at start-up (Init_overlay.cpp). File name invented.",
     [0x005A2280]),
    ("src/RenderWare/driver/sky2/skyinst.dsm",
     "RenderWare's 2D immediate mode VU1 code: dispatchModel2DFog's and dispatchModel2DNoFog's (skyinst.c).",
     [0x005A2A50, 0x005A2C50, 0x005A2EC0, 0x005A3020]),
    ("src/RenderWare/driver/sky2/ps2allmaterial.dsm",
     "RenderWare's empty VU1 program, in every slot of ps2allmaterial.c's default VIF programs (skyDefaultVifPrograms).",
     [0x005A31B0]),
    ("src/RenderWare/driver/sky2/vu1code.dsm",
     "VU1 code nothing in the game refers to, between RenderWare's and the game's: presumably RenderWare's own\n"
     "(default, skin and material effects transforms). File name invented.",
     [0x005A31E0, 0x005A35E0, 0x005A3AA0, 0x005A3F40, 0x005A4480, 0x005A49D0, 0x005A5040, 0x005A5B00, 0x005A62F0,
      0x005A6870, 0x005A6EE0, 0x005A7620, 0x005A7FA0, 0x005A88A0, 0x005A9240, 0x005A9F70, 0x005AABD0, 0x005AD780,
      0x005B0710, 0x005B32F0, 0x005B5FD0, 0x005B8370, 0x005BA790, 0x005BD600, 0x005C0610, 0x005C34B0, 0x005C6450,
      0x005C8BB0]),
    ("src/Game/RwStuff/AtomicMaterialPipelines.dsm",
     "VU1 code of the atomic and material pipelines (AtomicMaterialPipelines_overlay.cpp).",
     [0x005CB390, 0x005CB3C0, 0x005CB970]),
    ("src/Game/RwStuff/AtomicMaterialQuadsPipelines.dsm",
     "VU1 code of the atomic material pipelines' quads and textured triangles (AtomicMaterialPipelines_overlay.cpp).",
     [0x005D31E0, 0x005D3990, 0x005D4360, 0x005D4C00, 0x005D5290]),
    ("src/Game/RwStuff/AtomicMaterialClippedPipelines.dsm",
     "VU1 code of the atomic material pipelines' clipping programs (AtomicMaterialPipelines_overlay.cpp).",
     [0x005EB040, 0x005EBEF0, 0x005ECF20, 0x005EDDD0]),
    ("src/Game/RwStuff/ImmediateModePipelines.dsm",
     "VU1 code of the immediate mode pipelines (ImmediateModePipelines_overlay.cpp).",
     [0x005CBD60, 0x005CBD90, 0x005CCC40]),
    ("src/Game/RwStuff/ImmediateModeWaterRectangles.dsm",
     "VU1 code of the immediate mode pipelines' water rectangles (ImmediateModePipelines_overlay.cpp).",
     [0x005E3910, 0x005E5390]),
    ("src/Game/Pipes/VehiclePipelinePS2.dsm",
     "VU1 code of the vehicle pipelines (VehiclePipelinePS2.cpp).",
     [0x005DA950, 0x005DA980]),
    ("src/Game/Pipes/VehicleEnvMapPipelinePS2.dsm",
     "VU1 code of the vehicle environment map pipelines (VehiclePipelinePS2.cpp).",
     [0x005CE630]),
    ("src/Game/Pipes/PC_PlantsMgr.dsm",
     "VU1 code of the plants' pipeline (PC_PlantsMgr_overlay.cpp).",
     [0x005D1F50, 0x005D1F80]),
    ("src/Game/Pipes/BuildingPipelines.dsm",
     "VU1 code of the building pipelines (BuildingPipelines_overlay.cpp).",
     [0x005D5AA0, 0x005D8120, 0x005D8150]),
    ("src/Game/Pipes/BuildingEnvMapPipelinePS2.dsm",
     "VU1 code of the environment-mapped building pipelines (BuildingEnvMapPipelinePS2.cpp).",
     [0x005E0710, 0x005E1FD0]),
    ("src/Game/Pipes/BuildingUVAPipelinePS2.dsm",
     "VU1 code of the UV-animated building pipelines (BuildingUVAPipelinePS2.cpp).",
     [0x005E62D0, 0x005E89D0]),
    ("src/Game/Pipes/CarFXRenderer.dsm",
     "VU1 code of the vehicles' environment map pipeline (CarFXRenderer.cpp).",
     [0x005DD580, 0x005DD5B0]),
    ("src/Game/RwStuff/PS2PDSRegistry.dsm",
     "VU1 code of the PDS pipelines (PS2PDSRegistry.cpp).",
     [0x00604D70, 0x00607C20, 0x0060B5E0, 0x0060D070, 0x0060EDC0, 0x00611820, 0x00614310, 0x006174A0, 0x0061B130,
      0x0061CE90, 0x0061EEB0, 0x00621BE0]),
]


class Image:
    def __init__(self, path: Path):
        self.img = load_image(str(path))

    def word(self, a: int) -> int:
        return struct.unpack_from("<I", self.img.data, a - self.img.vram)[0]

    def bytes(self, a: int, n: int) -> bytes:
        o = a - self.img.vram
        return bytes(self.img.data[o:o + n])


def chain_sizes() -> dict[int, int]:
    out = {}
    for line in (ROOT / "config/symbol_addrs.vu.txt").read_text().splitlines():
        if m := re.match(r"vu_[0-9A-F]{8} = 0x([0-9A-F]{8}); // size:0x([0-9A-F]+)", line):
            out[int(m[1], 16)] = int(m[2], 16)
    return out


def parse_chain(img: Image, start: int, size: int) -> tuple[list[tuple[str, bytes]], int]:
    """the chain's packets as (DMA tag name, microcode uploaded), and where it ends (an empty DMAend after a DMAcnt
    included). Fails unless the layout is exactly what ee-dvp-as makes of DMA*/MPG 0,*: a VIF NOP before each MPG,
    the MPGs contiguous from address 0, VIF NOPs padding the end to a quadword."""
    packets, a, end = [], start, start + size
    while a < end:
        tag = img.word(a)
        tid, qwc = tag >> 28 & 7, tag & 0xFFFF
        if tid not in DMA_NAMES or img.word(a + 4) != 0 or tag & 0x0FFF0000:
            raise SystemExit(f"0x{a:08X}: unexpected DMA tag {tag:08X}")
        p, data_end, code, at = a + 8, a + 16 + qwc * 16, b"", 0
        while p < data_end:
            v = img.word(p)
            cmd = v >> 24 & 0x7F
            if v == 0:
                p += 4
                continue
            if cmd != VIF_MPG or v >> 31 or (v & 0xFFFF) != at:
                raise SystemExit(f"0x{p:08X}: unexpected VIF code {v:08X}")
            n = (v >> 16 & 0xFF) or 256
            code += img.bytes(p + 4, n * 8)
            p, at = p + 4 + n * 8, at + n
        packets.append((DMA_NAMES[tid], code))
        a = data_end
        if tid == 1 and a == end and img.word(a) == 0x70000000 and not any(img.word(a + i) for i in (4, 8, 12)):
            packets.append(("DMAend", b""))  # (VU0's chain: the CNT's code, then an empty END)
            a += 16
    return packets, a


def disassemble(objdump: str, code: bytes) -> list[tuple[str, str]]:
    """(upper, lower) of each instruction pair, as objdump prints them"""
    with tempfile.NamedTemporaryFile(suffix=".bin") as f:
        f.write(code)
        f.flush()
        out = subprocess.run([objdump, "-D", "-z", "-b", "binary", "-m", "dvp:vu", f.name], capture_output=True,
                             text=True, check=True).stdout
    pairs = []
    for line in out.splitlines():
        fields = line.split("\t")
        if len(fields) >= 4 and re.fullmatch(r"\s*[0-9a-f]+:", fields[0]):
            pairs.append((fields[2].strip(), fields[3].strip()))
    if len(pairs) * 8 != len(code):
        raise SystemExit(f"objdump gave {len(pairs)} pairs for {len(code) // 8}")
    return pairs


def float_operand(bits: int) -> str:
    """LOI's value: a decimal only when it's exact (ee-dvp-as rounds some decimals differently), hex otherwise"""
    exp = bits >> 23 & 0xFF
    if 0 < exp < 0xFF:
        d = Decimal(struct.unpack("<f", struct.pack("<I", bits))[0])
        text = format(d.normalize(), "f")
        if len(text.replace("-", "").replace(".", "").strip("0")) <= 9:
            return text if "." in text else text + ".0"
    return f"0x{bits:08x}"


def operands(text: str) -> str:
    return re.sub(r",(?=\S)", ", ", text)


def chain_source(name: str, packets: list[tuple[str, bytes]], objdump: str) -> list[str]:
    prefix = name[len("vu_00"):] if name.startswith("vu_00") else name
    out = [f"\t.global {name}", f"{name}:"]
    for tag, code in packets:
        out.append(f"\t{tag} *" if code or tag != "DMAend" else f"\t{tag}")
        if not code:
            continue
        pairs = disassemble(objdump, code)
        words = struct.unpack(f"<{len(code) // 4}I", code)
        targets, comments = set(), {}
        lines = []
        for i, (upper, lower) in enumerate(pairs):
            if re.search(r"^\S+\. ", upper) or re.search(r"^\S+\. ", lower):
                # an empty destination mask: no instruction ee-dvp-as writes (the zero pair some programs end with)
                lines.append((None, ".word " + ", ".join(f"0x{w:X}" if w else "0" for w in words[i * 2:i * 2 + 2])))
                comments[i] = "not an instruction (zero padding)" if not words[i * 2] | words[i * 2 + 1] else \
                    "not an instruction ee-dvp-as writes (empty destination mask)"
                continue
            m = re.match(r"^(\S+)\s+(.*)$", lower)
            op, rest = (m[1], m[2]) if m else (lower, "")
            if op in ("b", "bal", "ibeq", "ibne", "ibltz", "ibgtz", "iblez", "ibgez"):
                args = rest.split(",")
                target = int(args[-1], 16 if args[-1].startswith("0x") else 10) // 8
                # a branch can go past the end of micro memory and wrap around to its start (objdump doesn't wrap)
                wrapped = target % VU1_PAIRS
                if not 0 <= wrapped < len(pairs):
                    raise SystemExit(f"{name}+{i * 8:#x}: branch outside the code ({lower})")
                targets.add(wrapped)
                label = f"L{prefix}_{wrapped:04X}"
                if wrapped != target:
                    label += f" + 0x{(target - wrapped) * 8:X}"
                    comments[i] = "wraps around the end of micro memory"
                lower = f"{op} " + ", ".join([*args[:-1], label])
            elif op == "loi":
                lower = f"loi {float_operand(words[i * 2])}"
            lower = operands(lower)
            lines.append((upper and operands(upper), lower))
        out.append("\tMPG 0, *")
        for i, (upper, lower) in enumerate(lines):
            if i in targets:
                out.append(f"L{prefix}_{i:04X}:")
            line = f"\t{lower}" if upper is None else f"\t{upper:<40}\t{lower}"
            out.append(f"{line:<80}\t; {comments[i]}" if i in comments else line)
        out.append("\t.EndMPG")
        out.append("\t.EndDmaData")
    return out


def source(path: str, about: str, chains: list[int], img: Image, sizes: dict[int, int], objdump: str) -> tuple[str, dict]:
    lines = [f"; {line}" for line in about.splitlines()]
    lines += [
        ";",
        "; Disassembled by tools/vu-disasm.py; tools/build.py assembles it with Sony's ee-dvp-as. Each chain is a DMA",
        "; packet whose VIF codes upload the code that follows (DMA/MPG, .EndMPG, .EndDmaData).",
        "",
        "\t.data",
    ]
    ends = {}
    for a in chains:
        packets, end = parse_chain(img, a, sizes[a])
        ends[a] = end
        name = f"vu_{a:08X}"
        n = sum(len(c) for _, c in packets) // 8
        lines += ["", f"; {name}: {n} instruction pairs"]
        lines += chain_source(name, packets, objdump)
    return "\n".join(lines) + "\n", ends


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--objdump", help="GNU objdump with ps2dev's dvp target (to write the sources)")
    ap.add_argument("--image", default=str(ROOT / "iso/SLES_525.41"))
    ap.add_argument("--check", action="store_true", help="assemble each source with ee-dvp-as and compare bytes")
    ap.add_argument("--only", nargs="*", help="only these sources")
    ap.add_argument("--no-units", action="store_true", help="don't write the unit configs")
    ap.add_argument("--verify", action="store_true",
                    help="don't write anything: assemble the sources as they are and compare each chain's bytes")
    ap.add_argument("--overwrite", action="store_true",
                    help="write the sources even so: they're hand-maintained, their names and comments are lost")
    args = ap.parse_args()
    if not args.verify and not (args.objdump and args.overwrite):
        ap.error("writing the sources needs --objdump and --overwrite (it loses their names and comments); "
                 "--verify only checks them")
    img, sizes = Image(Path(args.image)), chain_sizes()
    listed = [a for _, _, chains in LAYOUT for a in chains]
    if sorted(listed) != sorted(sizes) or len(set(listed)) != len(listed):
        raise SystemExit("LAYOUT doesn't list every chain of config/symbol_addrs.vu.txt once")
    sys.path.insert(0, str(TOOLS))
    import importlib.util
    spec = importlib.util.spec_from_file_location("build", TOOLS / "build.py")
    build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(build)
    bad = 0
    for path, about, chains in LAYOUT:
        if args.only and path not in args.only:
            continue
        if args.verify:
            ends = {a: parse_chain(img, a, sizes[a])[1] for a in chains}
        else:
            text, ends = source(path, about, chains, img, sizes, args.objdump)
            (ROOT / path).write_text(text)
        if not args.verify and not args.no_units:
            build.write_unit("main", {"src": path, "compiler": build.VU_ASSEMBLER,
                                      "matched": [f"vu_{a:08X}" for a in chains]})
        if args.check or args.verify:
            out = ROOT / "build/vu/check" / (path + ".o")
            out.parent.mkdir(parents=True, exist_ok=True)
            blobs = build.assemble_vu(ROOT / path, out)
            extra = sorted(set(blobs) - {f"vu_{a:08X}" for a in chains})
            if extra:  # a global symbol in .vudata would cut a chain short
                print(f"{path}: global symbols that aren't chains: {', '.join(extra)}")
                bad += len(extra)
            for a in chains:
                name = f"vu_{a:08X}"
                want = img.bytes(a, ends[a] - a)
                got = blobs.get(name)
                if got != want:
                    first = next((i for i, (x, y) in enumerate(zip(got or b"", want)) if x != y), None)
                    print(f"{path}: {name} differs (size {len(got or b''):#x} vs {len(want):#x}, first at {first})")
                    bad += 1
        print(f"{path}: {len(chains)} chain(s)")
    if args.check or args.verify:
        print("all chains byte-exact" if not bad else f"{bad} chain(s) differ")
        sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
