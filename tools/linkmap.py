"""Reading the make build's outputs: mwldps2's link map (`make elf`'s build/elf/SLES_525.41.elf.xMAP), the link's
object lists (link/objects.mk), its absolute names (link/absolute.s), the executables' bytes, and the committed
symbol map of the original (link/symbols.txt). Shared by tools/progress.py and tools/elfdiff.py."""
import re
import struct
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
XMAP = ROOT / "build/elf/SLES_525.41.elf.xMAP"
ELF = ROOT / "build/elf/SLES_525.41.elf"
SYMBOLS = ROOT / "link/symbols.txt"

# the link's groups as the map names them (`# .main`, ...), with their file: main, then the MWo3 overlays
TARGETS = {"main": "SLES_525.41", "mpeg": "MPEG.PM", "credits": "CREDITS.PM", "init": "INIT.PM",
           "clothes": "CLOTHES.PM", "jpeg": "JPEG.PM", "fileload": "FILELOAD.PM", "mc": "MC.PM",
           "cutscene": "CUTSCENE.PM"}
CODE_SECTIONS = {".text", ".init"}  # .init: the static initializers (__sinit_*)

# `  00100250 000000D0 .text   CMemoryMgr::Init()\t(MemoryMgr.cpp.o)`; the pool is `Literal\t(all files)`
_ENTRY = re.compile(r"^  ([0-9A-F]{8}) ([0-9A-F]{8}) (\.\w+)?\s*(.*?)\s*\t\((.*)\)$")
_SEGMENT = re.compile(r"^  ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8}) (\S+)$")


@dataclass
class Entry:
    group: str
    address: int
    size: int
    section: str  # "" for the literal pool and the exception index
    name: str
    obj: str  # the object's file name; "all files" for the literal pool, "" for what the linker made


@dataclass
class LinkMap:
    entries: dict[str, list[Entry]]  # per group, in the map's order
    extents: dict[str, tuple[int, int]]  # per group, (start, end) from the memory map


def read_xmap(path: Path = XMAP) -> LinkMap:
    """mwldps2's link map (-map)"""
    if not path.exists():
        raise SystemExit(f"{path.relative_to(ROOT)} is missing: run `make elf` first")
    entries: dict[str, list[Entry]] = {}
    extents: dict[str, tuple[int, int]] = {}
    group = None
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("# ."):
            group = line[3:].strip()
            entries.setdefault(group, [])
        elif m := _ENTRY.match(line):
            if group in TARGETS:
                entries[group].append(Entry(group, int(m[1], 16), int(m[2], 16), m[3] or "", m[4], m[5]))
        elif m := _SEGMENT.match(line):
            name = m[4].removesuffix(".pm")
            if name in TARGETS:
                extents[name] = (int(m[1], 16), int(m[1], 16) + int(m[3], 16))
    return LinkMap({g: entries.get(g, []) for g in TARGETS}, extents)


def is_label(e: Entry) -> bool:
    """a name the compilers make up (`@123`, a section's own symbol, `.p__sinit_*`): not one of the program's"""
    return e.name.startswith(("@", ".")) or e.name == "" or e.obj in ("", "linker command file")


def object_lists(path: Path = ROOT / "link/objects.mk") -> dict[str, list[str]]:
    """per group, its objects in link order (`MAIN_OBJECTS := \\ obj/... \\`)"""
    out, current = {}, None
    for line in path.read_text().splitlines():
        if m := re.match(r"^(\w+)_OBJECTS :=", line):
            current = out.setdefault(m[1].lower(), [])
        elif current is not None and (m := re.match(r"^\t(\S+)", line)):
            current.append(m[1])
        elif not line.strip():
            current = None
    return out


def category(obj: str) -> str:
    """what an object of link/objects.mk is: `game` (a source of src/), `library` (an SDK archive's member, crt0, the
    Metrowerks runtime's sources under deps/), `link` (link/*.s)"""
    if obj.startswith("obj/src/"):
        return "game"
    if obj.startswith(("lib/", "obj/crt0", "obj/deps/")):
        return "library"
    if obj.startswith("link/"):
        return "link"
    raise ValueError(f"link/objects.mk: {obj} is no source, archive member or link/ file")


def categories() -> dict[str, str]:
    """an object's file name as the map gives it -> its category (names two objects share have the same one)"""
    out = {"all files": "game", "": "linker", "linker command file": "linker"}
    for objs in object_lists().values():
        for o in objs:
            name, cat = Path(o).name, category(o)
            if out.setdefault(name, cat) != cat:
                raise ValueError(f"link/objects.mk: two objects named {name} of different kinds")
    return out


def absolute_names(path: Path = ROOT / "link/absolute.s") -> dict[str, int]:
    """link/absolute.s: name -> the address the link gives it"""
    return {m[1]: int(m[2], 16) for m in re.finditer(r'^\.set "([^"]+)", (0x[0-9A-Fa-f]+)', path.read_text(), re.M)}


def spans(entries: list[Entry], end: int) -> list[tuple[Entry, int]]:
    """each address's entry with the bytes it owns, up to the next entry's address (an entry inside another, a
    function in its GCC object's section symbol, ends the one before it): its own, and the padding up to the next
    entry when that one is in the same section (an object's alignment); the padding after a section's last entry is
    the LCF's (its ALIGN and WRITEW between sections), no entry's. At an address with several entries, the largest
    (a section's own symbol over the labels in it)."""
    best: dict[int, Entry] = {}
    for e in entries:
        if e.address not in best or e.size > best[e.address].size:
            best[e.address] = e
    addrs = sorted(best)
    out = []
    for i, a in enumerate(addrs):
        e = best[a]
        nxt = best[addrs[i + 1]] if i + 1 < len(addrs) else None
        limit = nxt.address if nxt is not None else max(end, a + e.size)
        out.append((e, (limit if nxt is not None and nxt.section == e.section else min(a + e.size, limit)) - a))
    return out


# ---------------------------------------------------------------- bytes

def load_segments(path: Path) -> list[tuple[int, bytes, int]]:
    """an ELF's PT_LOAD segments: (address, file bytes, memory size)"""
    d = path.read_bytes()
    phoff, = struct.unpack_from("<I", d, 0x1C)
    phnum, = struct.unpack_from("<H", d, 0x2C)
    out = []
    for i in range(phnum):
        typ, off, va, _, fsz, msz, _, _ = struct.unpack_from("<8I", d, phoff + i * 32)
        if typ == 1:
            out.append((va, d[off:off + fsz], msz))
    return out


class Image:
    """a target's loaded bytes by address: main's from its ELF segment, an overlay's from its .PM (the MWo3 header's
    load address at 8; the file is the overlay from that address on, its header first)"""

    def __init__(self, group: str, path: Path):
        if group == "main":
            self.base, self.data, _ = load_segments(path)[0]
        else:
            self.data = path.read_bytes()
            self.base, = struct.unpack_from("<I", self.data, 8)

    def read(self, address: int, size: int) -> bytes | None:
        o = address - self.base
        return self.data[o:o + size] if 0 <= o and o + size <= len(self.data) else None


def same_code(a: bytes, b: bytes) -> bool:
    """the same instructions but for the fields relocations fill in (a jump's target, a 16-bit immediate)"""
    if len(a) != len(b):
        return False
    for k in range(0, len(a) - 3, 4):
        x, y = struct.unpack_from("<I", a, k)[0], struct.unpack_from("<I", b, k)[0]
        if x != y and not (x >> 26 == y >> 26 in (2, 3) or x & 0xFFFF0000 == y & 0xFFFF0000):
            return False
    return True


def is_address(w: int) -> bool:
    """a word that can be a pointer into the game (main, the overlays, the heap after them)"""
    return 0x100000 <= w < 0x2000000


def same_data(a: bytes, b: bytes) -> bool:
    """the same words but for those that are both addresses (pointers to what moved)"""
    if len(a) != len(b):
        return False
    for k in range(0, len(a) - 3, 4):
        x, y = struct.unpack_from("<I", a, k)[0], struct.unpack_from("<I", b, k)[0]
        if x != y and not (is_address(x) and is_address(y)):
            return False
    return a[len(a) & ~3:] == b[len(b) & ~3:]


# ---------------------------------------------------------------- the symbol map

SYMBOLS_HEADER = """\
# The original's symbols: every name the matching link gives it (mwldps2's map of `make elf`, by tools/elfdiff.py
# --write-map), so that tools/elfdiff.py can say which of them a change moves or changes. The compilers' own labels
# (@123, section symbols) aren't here: they're numbered per build.
# group  address  size  section  object  name (demangled, as the link map gives it), tab-separated; a group's
# `segment` line is where it is in memory (the link map's memory map)
"""


def read_symbols(path: Path = SYMBOLS) -> tuple[dict[str, list[Entry]], dict[str, tuple[int, int]]]:
    """link/symbols.txt: per group, its symbols, and its (start, end) in memory (the `segment` lines)"""
    symbols: dict[str, list[Entry]] = {g: [] for g in TARGETS}
    extents = {}
    for line in path.read_text().splitlines():
        if line.startswith("#") or not line:
            continue
        g, a, n, sec, obj, name = line.split("\t")
        if sec == "segment":
            extents[g] = (int(a, 16), int(a, 16) + int(n, 16))
        else:
            symbols[g].append(Entry(g, int(a, 16), int(n, 16), sec, name, obj))
    return symbols, extents


def write_symbols(lm: LinkMap, path: Path = SYMBOLS) -> int:
    lines = []
    for g in TARGETS:
        start, end = lm.extents[g]
        lines.append(f"{g}\t{start:08X}\t{end - start:X}\tsegment\t\t{g}")
        lines += [f"{g}\t{e.address:08X}\t{e.size:X}\t{e.section}\t{e.obj}\t{e.name}"
                  for e in lm.entries[g] if not is_label(e)]
    path.write_text(SYMBOLS_HEADER + "\n".join(lines) + "\n")
    return len(lines) - len(TARGETS)
