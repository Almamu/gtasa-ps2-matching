"""Edits Metrowerks objects (ELF32, little endian) so the linker can place their functions and variables one by one.

Metrowerks emits every function and every variable in a section of its own, but all named alike (`.text`, `.sbss`,
...), which a linker script can't tell apart. `split_sections` renames each after its symbol
(`.text.NormaliseGameClock__6CClockFv`), so a unit's matched symbols can replace their asm counterparts in place
while the rest of the file stays asm.
"""
import struct
from pathlib import Path

SHT_SYMTAB, SHT_PROGBITS, SHT_NOBITS = 2, 1, 8
SHF_ALLOC, SHF_EXECINSTR = 0x2, 0x4
STT_OBJECT, STT_FUNC = 1, 2
STB_GLOBAL, STB_WEAK = 1, 2
SHDR = struct.Struct("<IIIIIIIIII")  # name type flags addr offset size link info addralign entsize
SYM = struct.Struct("<IIIBBH")  # name value size info other shndx


class Object:
    def __init__(self, path: Path):
        self.path = path
        self.data = bytearray(path.read_bytes())
        self.shoff, = struct.unpack_from("<I", self.data, 0x20)
        self.shentsize, self.shnum, self.shstrndx = struct.unpack_from("<HHH", self.data, 0x2E)
        self.sections = [list(SHDR.unpack_from(self.data, self.shoff + i * self.shentsize)) for i in range(self.shnum)]

    def _str(self, table: int, off: int) -> str:
        base = self.sections[table][4]
        end = self.data.index(b"\0", base + off)
        return self.data[base + off:end].decode()

    def section_name(self, i: int) -> str:
        return self._str(self.shstrndx, self.sections[i][0])

    def symbols(self):
        """(index into the symbol table, name, info, shndx, file offset of the entry)"""
        for i, sh in enumerate(self.sections):
            if sh[1] != SHT_SYMTAB:
                continue
            for n in range(sh[5] // SYM.size):
                off = sh[4] + n * SYM.size
                name, value, size, info, other, shndx = SYM.unpack_from(self.data, off)
                yield n, self._str(sh[6], name), info, shndx, off

    def save(self) -> None:
        for i, sh in enumerate(self.sections):
            SHDR.pack_into(self.data, self.shoff + i * self.shentsize, *sh)
        self.path.write_bytes(self.data)


import re

LINKER_NAME = re.compile(r"[A-Za-z_.$@][A-Za-z0-9_.$@]*$")  # @: the file's own constants, never named outside it
_ESCAPES = {"<": "_LT_", ">": "_GT_", ",": "_CM_", " ": "_", "-": "_MI_", "*": "_ST_", "&": "_AM_"}


def linker_name(sym: str) -> str:
    """a name splat and linker scripts take: Metrowerks mangles template arguments literally
    (__dt__Q23std40vector<P4CPed,Q23std17allocator<P4CPed>>Fv), which neither does"""
    if LINKER_NAME.match(sym):
        return sym
    return re.sub(r"[^A-Za-z0-9_.$@]", lambda m: _ESCAPES.get(m.group(), f"_x{ord(m.group()):02X}_"), sym)


def rename_symbols(path: Path, mapping: dict[str, str] | None = None) -> None:
    """Give every symbol its linker_name (or the name `mapping` gives it), in place (objcopy --redefine-sym would turn
    Metrowerks' binding 13 into local): the new names go at the end of a copy of the string table, moved to the end
    of the file. Idempotent."""
    obj = Object(path)
    for i, sh in enumerate(obj.sections):
        if sh[1] != SHT_SYMTAB:
            continue
        strtab = obj.sections[sh[6]]
        names = bytearray(obj.data[strtab[4]:strtab[4] + strtab[5]])
        changed = False
        for n in range(sh[5] // SYM.size):
            off = sh[4] + n * SYM.size
            name_off, = struct.unpack_from("<I", obj.data, off)
            end = names.index(b"\0", name_off)
            name = names[name_off:end].decode()
            new = mapping.get(name, name) if mapping is not None else linker_name(name)
            if new != name:
                struct.pack_into("<I", obj.data, off, len(names))
                names += new.encode() + b"\0"
                changed = True
        if changed:
            while len(obj.data) % 4:
                obj.data.append(0)
            strtab[4], strtab[5] = len(obj.data), len(names)
            obj.data += names
    obj.save()


def section_suffix(sym: str) -> str:
    """a symbol as part of a section name: anonymous constants' @NNNN aren't valid in a linker script"""
    return sym.replace("@", "anon_")


def data_symbols(path: Path) -> dict[str, tuple[int, str, bytes, int]]:
    """local and global variables and constants: name -> (binding, section name, bytes (empty for .bss), size)"""
    obj = Object(path)
    out = {}
    for _, name, info, shndx, off in obj.symbols():
        if info & 0xF != STT_OBJECT or not 0 < shndx < obj.shnum:
            continue
        sh = obj.sections[shndx]
        if not sh[2] & SHF_ALLOC or sh[2] & SHF_EXECINSTR:
            continue
        value, size = struct.unpack_from("<II", obj.data, off + 4)
        body = b"" if sh[1] == SHT_NOBITS else bytes(obj.data[sh[4] + value:sh[4] + value + size])
        out[name] = (info >> 4, obj.section_name(shndx), body, size)
    return out


SHT_REL = 9
R_MIPS_32 = 2


def data_relocations(path: Path) -> dict[str, list[tuple[int, int, str]]]:
    """the relocations inside each variable or constant (jump tables' entries, pointers):
    name -> [(offset in it, type, symbol)]"""
    obj = Object(path)
    names: dict[int, str] = {}
    by_section: dict[int, list[tuple[int, int, str]]] = {}  # section -> [(value, size, name)]
    symtab = None
    for i, sh in enumerate(obj.sections):
        if sh[1] == SHT_SYMTAB:
            symtab = sh
    for n, name, info, shndx, off in obj.symbols():
        names[n] = name
        if info & 0xF == STT_OBJECT and 0 < shndx < obj.shnum:
            value, size = struct.unpack_from("<II", obj.data, off + 4)
            by_section.setdefault(shndx, []).append((value, size, name))
    out: dict[str, list[tuple[int, int, str]]] = {}
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[7] not in by_section:
            continue
        for k in range(sh[5] // 8):
            r_off, r_info = struct.unpack_from("<II", obj.data, sh[4] + 8 * k)
            for value, size, owner in by_section[sh[7]]:
                if value <= r_off < value + size:
                    out.setdefault(owner, []).append((r_off - value, r_info & 0xFF, names.get(r_info >> 8, "")))
    return out


def split_sections(path: Path) -> dict[str, str]:
    """Rename every function's and variable's section after it; returns symbol -> section name. Idempotent."""
    obj = Object(path)
    owner: dict[int, str] = {}
    for _, name, info, shndx, _ in obj.symbols():
        if info & 0xF in (STT_FUNC, STT_OBJECT) and 0 < shndx < obj.shnum and shndx not in owner:
            owner[shndx] = name
    names = bytearray(obj.data[obj.sections[obj.shstrndx][4]:][:obj.sections[obj.shstrndx][5]])
    result = {}
    for shndx, sym in owner.items():
        sh = obj.sections[shndx]
        base = obj.section_name(shndx)
        if not sh[2] & SHF_ALLOC:
            continue
        if base.endswith("." + section_suffix(sym)):
            result[sym] = base
            continue
        new = f"{base}.{section_suffix(sym)}"
        sh[0] = len(names)
        names += new.encode() + b"\0"
        result[sym] = new
    # the grown section name table goes at the end of the file
    strtab = obj.sections[obj.shstrndx]
    while len(obj.data) % 4:
        obj.data.append(0)
    strtab[4], strtab[5] = len(obj.data), len(names)
    obj.data += names
    obj.save()
    return result


def set_alignment(path: Path, sections: dict[str, int]) -> None:
    """Set the alignment of the named sections."""
    obj = Object(path)
    for i, sh in enumerate(obj.sections):
        name = obj.section_name(i)
        if name in sections:
            sh[8] = sections[name]
    obj.save()


def raise_data_alignment(path: Path, minimum: int = 4) -> None:
    """Metrowerks' linker lays a unit's variables out at least 4 bytes apart (the game's 1-byte .sbss variables
    are 4 bytes apart); GNU ld would pack them."""
    obj = Object(path)
    for sh in obj.sections:
        if sh[1] in (SHT_PROGBITS, SHT_NOBITS) and sh[2] & SHF_ALLOC and not sh[2] & SHF_EXECINSTR:
            sh[8] = max(sh[8], minimum)
    obj.save()


STB_LOPROC = 13


def weaken_inline_copies(path: Path) -> None:
    """Metrowerks gives the out-of-line copies of inline functions a processor-specific binding (13): one per file
    that uses them, any of which will do (like COMDAT). GNU ld takes it for global and refuses the duplicates;
    weak is what it means."""
    obj = Object(path)
    for _, name, info, shndx, off in obj.symbols():
        if info >> 4 == STB_LOPROC:
            obj.data[off + 12] = (STB_WEAK << 4) | (info & 0xF)
    obj.path.write_bytes(obj.data)


def weaken(path: Path, symbols: set[str]) -> None:
    """Make these global symbols weak, so the asm's definitions take precedence over them."""
    obj = Object(path)
    for _, name, info, shndx, off in obj.symbols():
        if name in symbols and info >> 4 == STB_GLOBAL and shndx != 0:
            obj.data[off + 12] = (STB_WEAK << 4) | (info & 0xF)
    obj.path.write_bytes(obj.data)


def strengthen(path: Path, symbols: set[str]) -> None:
    """Make these weak definitions global."""
    obj = Object(path)
    for _, name, info, shndx, off in obj.symbols():
        if name in symbols and info >> 4 == STB_WEAK and shndx != 0:
            obj.data[off + 12] = (STB_GLOBAL << 4) | (info & 0xF)
    obj.path.write_bytes(obj.data)


def section_sizes(path: Path) -> dict[str, int]:
    """every section's size, by name (after split_sections, one per symbol)"""
    obj = Object(path)
    return {obj.section_name(i): sh[5] for i, sh in enumerate(obj.sections) if i}


def externalize(path: Path, symbols: dict[str, str], section: str | None = None, offset: int | None = None) -> None:
    """Point every relocation against these (local) symbols at an undefined global of the given name instead: a
    literal the Metrowerks linker merged with another file's, which that file places under that name (only those in
    `section`, a function's, when given: the function's copy of a constant the file has elsewhere). The new
    symbols go at the end of a copy of the symbol table (globals follow locals), moved to the end of the file with
    a grown string table."""
    obj = Object(path)
    symtab_i = next(i for i, sh in enumerate(obj.sections) if sh[1] == SHT_SYMTAB)
    symtab = obj.sections[symtab_i]
    strtab = obj.sections[symtab[6]]
    names = bytearray(obj.data[strtab[4]:strtab[4] + strtab[5]])
    entries = bytearray(obj.data[symtab[4]:symtab[4] + symtab[5]])
    index = {name: n for n, name, *_ in obj.symbols() if name in symbols}
    if not index:
        return
    redirect = {}
    for sym, n in index.items():
        redirect[n] = len(entries) // SYM.size
        entries += SYM.pack(len(names), 0, 0, STB_GLOBAL << 4, 0, 0)
        names += symbols[sym].encode() + b"\0"
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[6] != symtab_i or (section is not None and obj.section_name(sh[7]) != section):
            continue
        for k in range(sh[5] // 8):
            off = sh[4] + 8 * k
            r_off, r_info = struct.unpack_from("<II", obj.data, off)
            if (r_info >> 8) in redirect and (offset is None or r_off == offset):
                struct.pack_into("<I", obj.data, off + 4, (redirect[r_info >> 8] << 8) | (r_info & 0xFF))
    for table, blob in ((symtab, entries), (strtab, names)):
        while len(obj.data) % 4:
            obj.data.append(0)
        table[4], table[5] = len(obj.data), len(blob)
        obj.data += blob
    obj.save()


def retarget(path: Path, old: str, new: str, section: str, offset: int | None = None) -> None:
    """Point the relocations against `old` in `section` (a function's) at the symbol `new` instead: the game's
    second copy of a constant, used by that function (tools/build.py's constant copies)."""
    obj = Object(path)
    index = {name: n for n, name, *_ in obj.symbols()}
    target = next(i for i in range(obj.shnum) if obj.section_name(i) == section)
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[7] != target:
            continue
        for k in range(sh[5] // 8):
            off = sh[4] + 8 * k
            r_off, r_info = struct.unpack_from("<II", obj.data, off)
            if (r_info >> 8) == index[old] and (offset is None or r_off == offset):
                struct.pack_into("<I", obj.data, off + 4, (index[new] << 8) | (r_info & 0xFF))
    obj.save()
