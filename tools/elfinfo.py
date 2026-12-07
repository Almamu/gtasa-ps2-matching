"""Loads the EE executables of the disc as flat vram images: the main ELF's first LOAD segment, or an MWo3 overlay (.PM)."""
import struct
from dataclasses import dataclass

# Metrowerks overlay header, 0x40 bytes; the whole file (header included) is loaded at `load_addr`
MWO3_MAGIC = b"MWo3"
MWO3_HEADER = struct.Struct("<4sIIIIIII32s")


@dataclass
class Image:
    path: str
    vram: int  # address of data[0]
    data: bytes
    # MWo3 only
    overlay_id: int | None = None
    text_size: int = 0
    data_size: int = 0
    bss_size: int = 0
    ctors: tuple[int, int] | None = None
    name: str = ""


def load_image(path: str) -> Image:
    raw = open(path, "rb").read()
    if raw[:4] == b"\x7fELF":
        phoff, = struct.unpack_from("<I", raw, 0x1C)
        # first LOAD segment holds all the code and initialised data; the rest are the overlay slots
        _, off, vaddr, _, filesz, *_ = struct.unpack_from("<IIIIIIII", raw, phoff)
        return Image(path, vaddr, raw[off:off + filesz])
    if raw[:4] == MWO3_MAGIC:
        _, oid, load, text, data, bss, c0, c1, name = MWO3_HEADER.unpack_from(raw)
        return Image(path, load, raw, oid, text, data, bss, (c0, c1), name.split(b"\0")[0].decode())
    raise ValueError(f"{path}: not an ELF nor an MWo3 overlay")
