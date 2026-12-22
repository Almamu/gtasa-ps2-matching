"""Edits Metrowerks objects (ELF32, little endian) so the linker can place their functions and variables one by one.

Metrowerks emits every function and every variable in a section of its own, but all named alike (`.text`, `.sbss`,
...), which a linker script can't tell apart. `split_sections` renames each after its symbol
(`.text.NormaliseGameClock__6CClockFv`), so a unit's matched symbols can replace their asm counterparts in place
while the rest of the file stays asm.
"""
import struct
from pathlib import Path

SHT_SYMTAB, SHT_PROGBITS, SHT_NOBITS = 2, 1, 8
SHF_WRITE, SHF_ALLOC, SHF_EXECINSTR = 0x1, 0x2, 0x4
STT_OBJECT, STT_FUNC, STT_SECTION = 1, 2, 3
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
        if len(self.sections) != self.shnum:
            self.data += b"\0" * (-len(self.data) % 4)
            self.shoff = len(self.data)
            self.shnum = len(self.sections)
            self.data += b"\0" * (self.shnum * self.shentsize)
            struct.pack_into("<I", self.data, 0x20, self.shoff)
            struct.pack_into("<H", self.data, 0x30, self.shnum)
        for i, sh in enumerate(self.sections):
            SHDR.pack_into(self.data, self.shoff + i * self.shentsize, *sh)
        self.path.write_bytes(self.data)


import re

LINKER_NAME = re.compile(r"[A-Za-z_.$@][A-Za-z0-9_.$@]*$")  # @: the file's own constants, never named outside it
_ESCAPES = {"<": "_LT_", ">": "_GT_", ",": "_CM_", " ": "_", "-": "_MI_", "*": "_ST_", "&": "_AM_"}


def linker_name(sym: str) -> str:
    """a name splat and linker scripts take: Metrowerks mangles template arguments literally
    (__dt__Q23std40vector<P4CPed,Q23std17allocator<P4CPed>>Fv), which neither does"""
    if sym.startswith(("__sinit_", ".p__sinit_")):
        sym = sym.rstrip()  # Metrowerks pads these generated names with spaces.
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


def rodata_section_objects(obj: Object) -> dict[int, str]:
    """Resolve GCC section references when one named object starts at the section base."""
    owners: dict[int, list[str]] = {}
    for _, name, info, shndx, off in obj.symbols():
        if info & 0xF != STT_OBJECT or not 0 < shndx < obj.shnum:
            continue
        if not obj.section_name(shndx).startswith(".rodata."):
            continue
        value, = struct.unpack_from("<I", obj.data, off + 4)
        owners.setdefault(shndx, []).append(name if value == 0 else "")
    return {i: names[0] for i, names in owners.items() if len(names) == 1 and names[0]}


def data_section_objects(obj: Object) -> dict[int, str]:
    """GCC's references to a file's own variables go to their section (gas reduces them to its section symbol, a
    $gp-relative one's too): the variable at the section's start names it (a .bss with several variables, the
    first's: the others are at an offset in it, as in the game's link)"""
    owners: dict[int, list[str]] = {}
    for _, name, info, shndx, off in obj.symbols():
        if info & 0xF != STT_OBJECT or not 0 < shndx < obj.shnum:
            continue
        section = obj.section_name(shndx)
        if not section.startswith((".sdata", ".sbss", ".bss", ".data")) or section.startswith(".sdata.gcc_literal"):
            continue
        value, = struct.unpack_from("<I", obj.data, off + 4)
        if value == 0:
            owners.setdefault(shndx, []).append(name)
    return {i: names[0] for i, names in owners.items() if len(names) == 1}


SHT_REL = 9
R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 2, 4, 5, 6
R_MIPS_GPREL16, R_MIPS_LITERAL = 7, 8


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


def object_gp(obj: Object) -> int:
    for i, section in enumerate(obj.sections):
        if obj.section_name(i) == ".reginfo" and section[5] == 24:
            return struct.unpack_from("<I", obj.data, section[4] + 20)[0]
    return 0


def initial_gp(path: Path) -> int:
    """The object GP used in the addends of its local MIPS GP-relative relocations."""
    return object_gp(Object(path))


def gcc_float_literals(obj: Object, symtab_index: int, section_symbols: dict[int, int],
                       owners: dict[int, list[tuple[int, int]]], gp: int) -> dict[int, tuple[int, int]]:
    """Give independently placed EE GCC float literals their own sections."""
    pool_index = next((index for index in section_symbols if obj.section_name(index) == ".lit4"), None)
    if pool_index is None or pool_index in owners:
        return {}
    pool = obj.sections[pool_index]
    if pool[1] != SHT_PROGBITS or not pool[2] & SHF_ALLOC or not pool[5] or pool[5] % 4:
        return {}
    pool_symbol = section_symbols[pool_index]
    loads = {}
    for rel in obj.sections:
        if rel[1] != SHT_REL or rel[6] != symtab_index or not 0 < rel[7] < obj.shnum:
            continue
        if rel[7] == pool_index:
            return {}
        target = obj.sections[rel[7]]
        for offset in range(rel[4], rel[4] + rel[5], 8):
            place, info = struct.unpack_from("<II", obj.data, offset)
            if info >> 8 != pool_symbol:
                continue
            if (info & 0xFF != R_MIPS_LITERAL or not target[2] & SHF_EXECINSTR or
                    place % 4 or place + 4 > target[5]):
                return {}
            instruction = target[4] + place
            addend, op = struct.unpack_from("<hH", obj.data, instruction)
            if ((op >> 5) & 31) != 28:  # every literal load uses the GP register as its base
                return {}
            entry = (addend + gp) & 0xFFFFFFFF
            if entry % 4 or entry + 4 > pool[5]:
                return {}
            loads[offset] = (entry, instruction)
    if not loads:
        return {}

    shstrtab = obj.sections[obj.shstrndx]
    names = bytearray(obj.data[shstrtab[4]:shstrtab[4] + shstrtab[5]])
    name_offset = len(names)
    names += b".sdata.gcc_literal\0"
    shstrtab[4], shstrtab[5] = len(obj.data), len(names)
    obj.data += names
    sections = {}
    for entry in sorted({entry for entry, _ in loads.values()}):
        sections[entry] = len(obj.sections)
        obj.sections.append([name_offset, SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0,
                             pool[4] + entry, 4, 0, 0, 4, 0])
    # The new sections describe the used bytes of the old pool.
    pool[2], pool[5] = 0, 0
    return {offset: (sections[entry], instruction) for offset, (entry, instruction) in loads.items()}


def gcc_jump_table_sections(obj: Object, symtab_index: int, section_symbols: dict[int, int],
                            owners: dict[int, list[tuple[int, int]]]) -> list[int]:
    """Find read-only sections wholly occupied by one function's jump targets."""
    sections_by_symbol = {symbol: section for section, symbol in section_symbols.items()}
    tables = []
    for rel in obj.sections:
        if rel[1] != SHT_REL or rel[6] != symtab_index or not 0 < rel[7] < obj.shnum:
            continue
        section = rel[7]
        table = obj.sections[section]
        if (table[1] != SHT_PROGBITS or table[2] != SHF_ALLOC or
                not obj.section_name(section).startswith(".rodata") or
                section not in section_symbols or section in owners or
                not table[5] or rel[5] != 2 * table[5]):
            continue
        entries = list(struct.iter_unpack("<II", obj.data[rel[4]:rel[4] + rel[5]]))
        target = entries[0][1]
        code_section = sections_by_symbol.get(target >> 8)
        if code_section is None or not obj.sections[code_section][2] & SHF_EXECINSTR:
            continue
        code_owners = owners.get(code_section, [])
        if len(code_owners) != 1 or code_owners[0][1] != 0:
            continue
        code_size = obj.sections[code_section][5]
        if (target & 0xFF) != R_MIPS_32:
            continue
        if any(r_offset != index * 4 or r_info != target for index, (r_offset, r_info) in enumerate(entries)):
            continue
        table_bytes = obj.data[table[4]:table[4] + table[5]]
        if all(addend % 4 == 0 and addend < code_size for (addend,) in struct.iter_unpack("<I", table_bytes)):
            tables.append(section)
    return tables


def gcc_jump_table_references(obj: Object, rel: list[int], symbol: int) -> dict[int, tuple[int, int]] | None:
    """Map the addends in a code section's paired relocations to their file offsets. One %hi can serve several %lo
    of the same address (a string literal's `lui` shared by its `addiu` and a load)."""
    section = obj.sections[rel[7]]
    references = {}
    high = None
    for offset in range(rel[4], rel[4] + rel[5], 8):
        place, info = struct.unpack_from("<II", obj.data, offset)
        if info >> 8 != symbol:
            continue
        if not section[2] & SHF_EXECINSTR or place % 4 or place + 4 > section[5]:
            return None
        kind = info & 0xFF
        if kind == R_MIPS_HI16 and (high is None or high[1]):
            high = (offset, False)
        elif kind == R_MIPS_LO16 and high is not None:
            high_place, = struct.unpack_from("<I", obj.data, high[0])
            hi, = struct.unpack_from("<H", obj.data, section[4] + high_place)
            lo, = struct.unpack_from("<h", obj.data, section[4] + place)
            addend = (hi << 16) + lo
            if references.setdefault(high[0], (addend, section[4] + high_place))[0] != addend:
                return None
            references[offset] = (addend, section[4] + place)
            high = (high[0], True)
        else:
            return None
    return references if high is None or high[1] else None


def gcc_data_references(obj: Object, rel: list[int], symbol: int) -> dict[int, tuple[int, int]] | None:
    """Map the addends of a data section's words that point into a pool to their file offsets (a cluster
    definition's pointer to the "PS2" its file's code compares with: the literal is the same one)."""
    section = obj.sections[rel[7]]
    references = {}
    for offset in range(rel[4], rel[4] + rel[5], 8):
        place, info = struct.unpack_from("<II", obj.data, offset)
        if info >> 8 != symbol:
            continue
        if info & 0xFF != R_MIPS_32 or place % 4 or place + 4 > section[5]:
            return None
        addend, = struct.unpack_from("<I", obj.data, section[4] + place)
        if addend > 0xFFFF:
            return None
        references[offset] = (addend, section[4] + place)  # (the word's high half is zero: the low one is cleared)
    return references


def gcc_data_end(obj: Object, pool: list[int], start: int, limit: int) -> int:
    """Where the data a reference starts ends: its bytes up to the next reference, less the zeros after its
    terminating one (the next literal's alignment, which the game's link may give something else)."""
    data = obj.data[pool[4] + start:pool[4] + limit]
    used = len(data.rstrip(b"\0"))
    return start + min(len(data), used + 1)


def gcc_split_pool(obj: Object, rel: list[int] | None, pool_index: int,
                   groups: list[tuple[int, int, int | None]]) -> list[int]:
    """Give each group of a pool (start, end, the relocation its words take, or None for plain data) a section of
    its own over the same bytes; the pool itself is left empty."""
    pool = obj.sections[pool_index]
    obj.data += b"\0" * (-len(obj.data) % 4)
    indices = []
    for start, end, target in groups:
        index = len(obj.sections)
        data = pool.copy()
        data[4], data[5] = pool[4] + start, end - start
        data[8] = 4 if target is not None else min(max(pool[8], 1), start & -start or max(pool[8], 1))
        obj.sections.append(data)
        if target is not None:
            records = b"".join(struct.pack("<II", offset, target) for offset in range(0, end - start, 4))
            rel_section = rel.copy()
            rel_section[4], rel_section[5], rel_section[7] = len(obj.data), len(records), index
            obj.data += records
            obj.sections.append(rel_section)
        indices.append(index)
    pool[2], pool[5] = 0, 0
    if rel is not None:
        rel[5] = 0
    return indices


def gcc_split_jump_tables(obj: Object, symtab_index: int, section_symbols: dict[int, int],
                          owners: dict[int, list[tuple[int, int]]]) -> tuple[list[int], dict[int, tuple[int, int]]]:
    """Split a read-only pool of jump tables at the code references that name each table. The pool can also hold
    the string literals of the functions before each table (relocation-free data, which gets a section per
    reference too, like Metrowerks' @N literals)."""
    named_data = {section for _, name, info, section, _ in obj.symbols()
                  if name and info & 0xF != STT_SECTION}
    reloc_sections = [rel for rel in obj.sections if rel[1] == SHT_REL and rel[6] == symtab_index
                      and 0 < rel[7] < obj.shnum]
    tables = []
    loads = {}
    for rel in reloc_sections:
        section = rel[7]
        pool = obj.sections[section]
        symbol = section_symbols.get(section)
        if (symbol is None or section in named_data or pool[1] != SHT_PROGBITS or pool[2] != SHF_ALLOC
                or not obj.section_name(section).startswith(".rodata")):
            continue
        refs_by_code = [(code_rel[7], gcc_jump_table_references(obj, code_rel, symbol))
                        for code_rel in reloc_sections]
        if any(refs is None for _, refs in refs_by_code):
            continue
        refs_by_start = {}
        for code, refs in refs_by_code:
            for offset, (start, instruction) in (refs or {}).items():
                refs_by_start.setdefault(start, []).append((code, offset, instruction))
        starts = sorted(refs_by_start)
        if len(starts) < 2 or starts[0] != 0:
            continue
        entries = list(struct.iter_unpack("<II", obj.data[rel[4]:rel[4] + rel[5]]))
        words = dict(entries)
        if len(words) != len(entries) or any(address % 4 or address + 4 > pool[5] for address in words):
            continue
        groups = []
        for start, limit in zip(starts, starts[1:] + [pool[5]]):
            if not 0 <= start < limit <= pool[5]:
                break
            addresses = sorted(address for address in words if start <= address < limit)
            if not addresses:
                groups.append((start, gcc_data_end(obj, pool, start, limit), None))
                continue
            if start % 4:
                break
            code, _, _ = refs_by_start[start][0]
            if (code not in section_symbols or len(owners.get(code, [])) != 1
                    or owners[code][0][1] != 0 or any(owner != code for owner, _, _ in refs_by_start[start])):
                break
            target = section_symbols[code] << 8 | R_MIPS_32
            if addresses != list(range(start, addresses[-1] + 4, 4)):
                break
            end = addresses[-1] + 4
            if any(obj.data[pool[4] + end:pool[4] + limit]):
                break
            addends = struct.iter_unpack("<I", obj.data[pool[4] + start:pool[4] + end])
            if any(words[address] != target or addend % 4 or addend >= obj.sections[code][5]
                   for address, (addend,) in zip(addresses, addends)):
                break
            groups.append((start, end, target))
        if len(groups) != len(starts):
            continue

        for (start, _, _), index in zip(groups, gcc_split_pool(obj, rel, section, groups)):
            tables.append(index)
            for _, offset, instruction in refs_by_start[start]:
                loads[offset] = (index, instruction)
    return tables, loads


def gcc_split_small_data(obj: Object, symtab_index: int, section_symbols: dict[int, int],
                         owners: dict[int, list[tuple[int, int]]]) -> tuple[list[int], dict[int, tuple[int, int]]]:
    """Split EE GCC's plain .sdata (its literals of up to 8 bytes, short strings) at the code's references, a
    section for each: unlike .rodata's string pool, the game's link can leave gaps between them."""
    reloc_sections = [rel for rel in obj.sections if rel[1] == SHT_REL and rel[6] == symtab_index
                      and 0 < rel[7] < obj.shnum]
    relocated = {rel[7] for rel in reloc_sections if rel[5]}
    pieces = []
    loads = {}
    for section, symbol in section_symbols.items():
        pool = obj.sections[section]
        if (section in owners or section in relocated or obj.section_name(section) != ".sdata"
                or pool[1] != SHT_PROGBITS or not pool[2] & SHF_ALLOC or pool[5] in (0, 4)):
            continue
        refs_by_code = [gcc_jump_table_references(obj, code_rel, symbol)
                        if obj.sections[code_rel[7]][2] & SHF_EXECINSTR else gcc_data_references(obj, code_rel, symbol)
                        for code_rel in reloc_sections]
        if any(refs is None for refs in refs_by_code):
            continue
        refs_by_start = {}
        for refs in refs_by_code:
            for offset, (start, instruction) in refs.items():
                refs_by_start.setdefault(start, []).append((offset, instruction))
        starts = sorted(refs_by_start)
        if not starts or starts[0] != 0 or starts[-1] >= pool[5]:
            continue
        groups = [(start, gcc_data_end(obj, pool, start, limit), None)
                  for start, limit in zip(starts, starts[1:] + [pool[5]])]
        for (start, _, _), index in zip(groups, gcc_split_pool(obj, None, section, groups)):
            pieces.append(index)
            for offset, instruction in refs_by_start[start]:
                loads[offset] = (index, instruction)
    return pieces, loads


# (a const one's section is read-only, "a": the game's const small data is in .sdata too, rwstring.c's nullString)
GCC_NAMED_SDATA = re.compile(r'^\t\.section\s+\.sdata\.([A-Za-z0-9_.$]+),"aw?",@progbits$')
GCC_SECTION_CHANGE = re.compile(r"^\s*\.(section|text|data|rdata|sdata|bss|sbss|previous|subsection)\b")
GCC_ALIGN = re.compile(r"^\s*\.align\s+(\d+)\s*$")
GCC_LABEL = re.compile(r"^([A-Za-z0-9_.$]+):$")
GCC_POOL_START = 16  # the small-data pool's start after the variables: past any alignment it has inside


def gcc_small_data_asm(text: str) -> tuple[str, dict | None]:
    """EE GCC's -fdata-sections gives every initialised small variable a `.sdata.<name>` section, which the EE
    assembler (2.9-ee-991111) doesn't take for small data: only `.sdata` and `.sbss` are, so the code reaches the
    variable with lui and a %lo instead of the $gp-relative access the game's code has (its RenderWare was built
    without -fdata-sections, a file's small data in one `.sdata`). Put them in `.sdata` for the assembler, the
    variables in subsection 0 and the anonymous pool (short strings and literals, plain `.sdata`) in subsection 1,
    so that `gcc_split_named_small_data` can give each variable its section back. A function's static is named
    apart from its section (`testFrame.87` in `.sdata.testFrame`): the variables go by the label each section
    defines. Returns the new text, each variable's and the pool's alignment and each variable's section name (None:
    nothing to do)."""
    lines = text.split("\n")
    if not any(GCC_NAMED_SDATA.match(line) for line in lines):
        return text, None
    variables: dict[str, int] = {}
    sections: dict[str, str] = {}  # a variable's section name, where it isn't the variable's
    labelled = set()  # the variables whose label has been seen
    pool = 0
    current = None  # a variable's name, "" for the pool, None elsewhere
    out = []
    for line in lines:
        named = GCC_NAMED_SDATA.match(line)
        if named:
            current = named.group(1)
            variables.setdefault(current, 1)
            out += ["\t.section\t.sdata", "\t.subsection\t0"]
            continue
        label = GCC_LABEL.match(line)
        if label and current and current not in labelled:
            if label.group(1) != current:
                # the section's variable is a function's static: it goes by its own name
                variables[label.group(1)] = variables.pop(current)
                sections[label.group(1)] = current
                current = label.group(1)
            labelled.add(current)
        if line.strip() == ".sdata":
            out += ["\t.section\t.sdata", "\t.subsection\t1"]
            if current != "" and not pool:
                out.append(f"\t.align\t{GCC_POOL_START.bit_length() - 1}")
            current = ""
            pool = max(pool, 1)
            continue
        if GCC_SECTION_CHANGE.match(line):
            current = None
        align = GCC_ALIGN.match(line)
        if align and current is not None:
            if current:
                variables[current] = max(variables[current], 1 << int(align.group(1)))
            else:
                pool = max(pool, 1 << int(align.group(1)))
        out.append(line)
    return "\n".join(out), {"variables": variables, "pool": pool, "sections": sections}


def gcc_split_named_small_data(path: Path, layout: dict) -> None:
    """Give each variable `gcc_small_data_asm` put in `.sdata` its own `.sdata.<name>` section again, and the
    anonymous pool after them its own bytes at the start of `.sdata`, as EE GCC's -fdata-sections object has them;
    the references into `.sdata` (its section symbol) follow. Leaves the object as it is (with a warning) for any
    reference it can't follow."""
    obj = Object(path)
    symtab_index = next(i for i, sh in enumerate(obj.sections) if sh[1] == SHT_SYMTAB)
    pool_index = next((i for i in range(1, obj.shnum) if obj.section_name(i) == ".sdata"), None)
    if pool_index is None:
        return

    def fail(reason: str) -> None:
        print(f"warning: {path}: small data left in one .sdata: {reason}")

    pool = obj.sections[pool_index]
    pool_symbol = None
    pieces = []  # (value, size, symbol index, name, global, symbol entry's file offset)
    for index, name, info, section, offset in obj.symbols():
        if section != pool_index:
            continue
        if info & 0xF == STT_SECTION:
            pool_symbol = index
        elif info & 0xF == STT_OBJECT and name in layout["variables"]:
            _, value, size, _, _, _ = SYM.unpack_from(obj.data, offset)
            pieces.append((value, size, index, name, info >> 4 != 0, offset))
    pieces.sort()
    if sorted(name for *_, name, _, _ in pieces) != sorted(layout["variables"]):
        return fail("a variable's symbol is missing")
    end = 0
    for value, size, *_ in pieces:
        if value < end or not size:
            return fail("variables overlap")
        end = value + size
    start = pool[5]
    if layout["pool"] and pool[5] > end:
        start = -(-end // GCC_POOL_START) * GCC_POOL_START
    if start > pool[5] or any(obj.data[pool[4] + end:pool[4] + start]):
        return fail("unexpected bytes between the variables and the pool")
    gp = object_gp(obj)

    def place(offset: int) -> tuple[int | None, int, bool]:
        """(the variable's piece, or None for the pool; the offset in it; whether its symbol is global)"""
        for n, (value, size, _, _, is_global, _) in enumerate(pieces):
            if value <= offset < value + size:
                return n, offset - value, is_global
        if start <= offset <= pool[5]:
            return None, offset - start, False
        raise ValueError(offset)

    pool_rel = [rel for rel in obj.sections if rel[1] == SHT_REL and rel[7] == pool_index]
    edits = []  # (file offset, struct format, value)
    retargets = {}  # relocation entry's file offset -> new symbol index
    moved = {}  # relocation entry's file offset -> (piece, new r_offset)
    try:
        for rel in obj.sections:
            if rel[1] != SHT_REL or rel[6] != symtab_index or not 0 < rel[7] < obj.shnum:
                continue
            target = obj.sections[rel[7]]
            high = None  # the last %hi: (entry offset, instruction offset, whether a %lo used it)
            for entry in range(rel[4], rel[4] + rel[5], 8):
                r_offset, info = struct.unpack_from("<II", obj.data, entry)
                if rel in pool_rel:
                    n, new_offset, _ = place(r_offset)
                    moved[entry] = (n, new_offset)
                if info >> 8 != pool_symbol:
                    continue
                kind = info & 0xFF
                at = target[4] + r_offset
                if kind == R_MIPS_GPREL16:
                    immediate, = struct.unpack_from("<h", obj.data, at)
                    n, new, is_global = place(immediate + gp)
                    if n is not None:
                        retargets[entry] = pieces[n][2]
                    edits.append((at, "<H", (new - (0 if is_global else gp)) & 0xFFFF))
                elif kind == R_MIPS_32:
                    word, = struct.unpack_from("<I", obj.data, at)
                    n, new, _ = place(word)
                    if n is not None:
                        retargets[entry] = pieces[n][2]
                    edits.append((at, "<I", new))
                elif kind == R_MIPS_HI16:
                    if high is not None and not high[2]:
                        raise ValueError("a %hi without a %lo")
                    high = (entry, at, False)
                elif kind == R_MIPS_LO16 and high is not None:
                    hi, = struct.unpack_from("<H", obj.data, high[1])
                    lo, = struct.unpack_from("<h", obj.data, at)
                    n, new, _ = place((hi << 16) + lo)
                    for reference in (high[0], entry):
                        if n is not None:
                            retargets[reference] = pieces[n][2]
                    edits.append((high[1], "<H", ((new + 0x8000) >> 16) & 0xFFFF))
                    edits.append((at, "<H", new & 0xFFFF))
                    high = (high[0], high[1], True)
                else:
                    raise ValueError(f"relocation type {kind}")
            if high is not None and not high[2]:
                raise ValueError("a %hi without a %lo")
    except ValueError as e:
        return fail(f"a reference it can't follow ({e})")
    # several %lo of one %hi must agree on it
    if len({(at, value) for at, _, value in edits}) != len({at for at, _, _ in edits}):
        return fail("a %hi shared by references that now differ")

    for at, fmt, value in edits:
        struct.pack_into(fmt, obj.data, at, value)
    for entry, symbol in retargets.items():
        info, = struct.unpack_from("<I", obj.data, entry + 4)
        struct.pack_into("<I", obj.data, entry + 4, (symbol << 8) | (info & 0xFF))

    shstrtab = obj.sections[obj.shstrndx]
    names = bytearray(obj.data[shstrtab[4]:shstrtab[4] + shstrtab[5]])
    piece_sections = []
    for value, size, _, name, _, offset in pieces:
        section = pool.copy()
        section[0] = len(names)
        names += f".sdata.{layout.get('sections', {}).get(name, name)}".encode() + b"\0"
        section[4], section[5], section[8] = pool[4] + value, size, layout["variables"][name]
        piece_sections.append(len(obj.sections))
        obj.sections.append(section)
        struct.pack_into("<I", obj.data, offset + 4, 0)  # its value
        struct.pack_into("<H", obj.data, offset + 14, len(obj.sections) - 1)  # its section
    shstrtab[4], shstrtab[5] = len(obj.data), len(names)
    obj.data += names
    obj.data += b"\0" * (-len(obj.data) % 4)
    for rel in pool_rel:
        kept = b""
        by_piece: dict[int, bytes] = {}
        for entry in range(rel[4], rel[4] + rel[5], 8):
            n, new_offset = moved[entry]
            record = struct.pack("<I", new_offset) + obj.data[entry + 4:entry + 8]
            if n is None:
                kept += record
            else:
                by_piece[n] = by_piece.get(n, b"") + record
        for n, records in sorted(by_piece.items()):
            section = rel.copy()
            section[4], section[5], section[7] = len(obj.data), len(records), piece_sections[n]
            obj.data += records
            obj.sections.append(section)
        rel[4], rel[5] = len(obj.data), len(kept)
        obj.data += kept
    pool[4], pool[5] = pool[4] + start, pool[5] - start
    pool[8] = layout["pool"] or pool[8]
    obj.save()


def gcc_split_bss(path: Path) -> None:
    """Give each of the variables in EE GCC's .bss and .sbss a section of its own. GCC lays a file's uninitialised
    variables out in one section, the statics after the globals (babinworapi.c's binWorldModule), where the game's
    has them in another order: each is placed at its own address then. The references to the section (its symbol,
    as gas writes a file's own variables' $gp-relative and %hi/%lo ones) go to the variable's symbol instead, the
    addend made an offset into it. Leaves a section as it is (with a warning) for any reference it can't follow."""
    obj = Object(path)
    symtab_index = next(i for i, sh in enumerate(obj.sections) if sh[1] == SHT_SYMTAB)
    gp = object_gp(obj)
    symbols = list(obj.symbols())
    changed = False
    for index in range(1, obj.shnum):
        sh = obj.sections[index]
        name = obj.section_name(index)
        if sh[1] != SHT_NOBITS or not sh[2] & SHF_ALLOC or name not in (".bss", ".sbss"):
            continue
        section_symbol = None
        pieces = []  # (value, size, symbol index, name, global, entry's file offset)
        for n, sym, info, shndx, off in symbols:
            if shndx != index:
                continue
            _, value, size, _, _, _ = SYM.unpack_from(obj.data, off)
            if info & 0xF == STT_SECTION:
                section_symbol = n
            elif sym and size and info & 0xF in (STT_OBJECT, 0):  # (old gas: a static's NOTYPE)
                pieces.append((value, size, n, sym, info >> 4 != 0, off))
        pieces.sort()
        if len(pieces) < 2 or any(a[0] + a[1] > b[0] for a, b in zip(pieces, pieces[1:])):
            continue

        def place(offset: int) -> tuple[int, int]:
            for k, (value, size, *_) in enumerate(pieces):
                if value <= offset < value + size:
                    return k, offset - value
            for k, (value, size, *_) in enumerate(pieces):
                if offset == value + size:  # (a pointer past its end)
                    return k, offset - value
            raise ValueError(offset)

        edits, retargets = [], {}
        try:
            for rel in obj.sections:
                if rel[1] != SHT_REL or rel[6] != symtab_index or not 0 < rel[7] < len(obj.sections):
                    continue
                target = obj.sections[rel[7]]
                high = None
                for entry in range(rel[4], rel[4] + rel[5], 8):
                    info, = struct.unpack_from("<I", obj.data, entry + 4)
                    if info >> 8 != section_symbol:
                        continue
                    kind, at = info & 0xFF, target[4] + struct.unpack_from("<I", obj.data, entry)[0]
                    if kind == R_MIPS_GPREL16:
                        immediate, = struct.unpack_from("<h", obj.data, at)
                        k, new = place(immediate + gp)
                        retargets[entry] = pieces[k][2]
                        edits.append((at, "<H", (new - (0 if pieces[k][4] else gp)) & 0xFFFF))
                    elif kind == R_MIPS_32:
                        k, new = place(struct.unpack_from("<I", obj.data, at)[0])
                        retargets[entry] = pieces[k][2]
                        edits.append((at, "<I", new))
                    elif kind == R_MIPS_HI16:
                        high = (entry, at)
                    elif kind == R_MIPS_LO16 and high is not None:
                        hi, = struct.unpack_from("<H", obj.data, high[1])
                        lo, = struct.unpack_from("<h", obj.data, at)
                        k, new = place((hi << 16) + lo)
                        retargets[high[0]] = retargets[entry] = pieces[k][2]
                        edits.append((high[1], "<H", ((new + 0x8000) >> 16) & 0xFFFF))
                        edits.append((at, "<H", new & 0xFFFF))
                    else:
                        raise ValueError(f"relocation type {kind}")
        except ValueError as e:
            print(f"warning: {path}: {name} left in one section: a reference it can't follow ({e})")
            continue
        if len({(at, value) for at, _, value in edits}) != len({at for at, _, _ in edits}):
            print(f"warning: {path}: {name} left in one section: a %hi shared by references that now differ")
            continue
        for at, fmt, value in edits:
            struct.pack_into(fmt, obj.data, at, value)
        for entry, symbol in retargets.items():
            info, = struct.unpack_from("<I", obj.data, entry + 4)
            struct.pack_into("<I", obj.data, entry + 4, (symbol << 8) | (info & 0xFF))
        shstrtab = obj.sections[obj.shstrndx]
        names = bytearray(obj.data[shstrtab[4]:shstrtab[4] + shstrtab[5]])
        for value, size, n, sym, _, off in pieces:
            section = sh.copy()
            section[0] = len(names)
            names += f"{name}.{section_suffix(sym)}".encode() + b"\0"
            section[5] = size
            obj.sections.append(section)
            struct.pack_into("<I", obj.data, off + 4, 0)  # its value
            obj.data[off + 12] = (obj.data[off + 12] & 0xF0) | STT_OBJECT
            struct.pack_into("<H", obj.data, off + 14, len(obj.sections) - 1)  # its section
        sh[5] = 0
        obj.data += b"\0" * (-len(obj.data) % 4)
        shstrtab[4], shstrtab[5] = len(obj.data), len(names)
        obj.data += names
        changed = True
    if changed:
        obj.save()


def prepare_gcc_object(path: Path, small_data: dict | None = None) -> None:
    """Normalize EE GCC's ELF section references and local-symbol boundary (`small_data`: what
    `gcc_small_data_asm` gave the object's assembly)."""
    if small_data is not None:
        gcc_split_named_small_data(path, small_data)
    gcc_split_bss(path)
    obj = Object(path)
    symtab_index = next(i for i, sh in enumerate(obj.sections) if sh[1] == SHT_SYMTAB)
    symbols = list(obj.symbols())
    symtab = obj.sections[symtab_index]

    section_symbols = {}
    owners = {}
    small_bss_candidates = {}
    for index, name, info, section, offset in symbols:
        kind = info & 0xF
        if not 0 < section < obj.shnum:
            continue
        if kind == STT_SECTION:
            section_symbols[section] = index
        elif kind in (STT_FUNC, STT_OBJECT):
            _, value, _, _, _, _ = SYM.unpack_from(obj.data, offset)
            owners.setdefault(section, []).append((index, value))
        elif info == 0 and name and obj.sections[section][1] == SHT_NOBITS and obj.section_name(section) == ".sbss":
            _, value, size, _, _, _ = SYM.unpack_from(obj.data, offset)
            if size:
                small_bss_candidates.setdefault(section, []).append((index, offset, value, size))

    # Old GAS marks a static small-BSS object as NOTYPE even when its size
    # covers the complete section. Give it its object type so it can be placed.
    small_bss_redirects = {}
    for section, candidates in small_bss_candidates.items():
        if section not in section_symbols or section in owners or len(candidates) != 1:
            continue
        index, offset, value, size = candidates[0]
        if value == 0 and size == obj.sections[section][5]:
            obj.data[offset + 12] = STT_OBJECT
            owners[section] = [(index, 0)]
            small_bss_redirects[section_symbols[section]] = index

    jump_tables = gcc_jump_table_sections(obj, symtab_index, section_symbols, owners)
    shared_tables, table_loads = gcc_split_jump_tables(obj, symtab_index, section_symbols, owners)
    jump_tables += shared_tables
    small_pieces, small_loads = gcc_split_small_data(obj, symtab_index, section_symbols, owners)
    jump_tables += small_pieces
    table_loads.update(small_loads)
    gp = object_gp(obj)
    literal_loads = gcc_float_literals(obj, symtab_index, section_symbols, owners, gp)
    # Some EE GCC constants are a single word in .sdata with only a section symbol.
    # An object at offset zero gives absolute relocations a placeable target.
    # So is a short string only data points to (a dictionary schema's name, uvanimattach.cpp's "UVAnim"): the
    # code's references would have split the section above.
    def data_referenced_only(section: int) -> bool:
        symbol = section_symbols[section]
        found = False
        for rel in obj.sections:
            if rel[1] != SHT_REL or rel[6] != symtab_index or not 0 < rel[7] < obj.shnum:
                continue
            for offset in range(rel[4], rel[4] + rel[5], 8):
                _, info = struct.unpack_from("<II", obj.data, offset)
                if info >> 8 != symbol:
                    continue
                if obj.sections[rel[7]][2] & SHF_EXECINSTR or info & 0xFF != R_MIPS_32:
                    return False
                found = True
        return found

    small_data_words = [
        section for section in section_symbols
        if section not in owners
        and obj.section_name(section) == ".sdata"
        and obj.sections[section][1] == SHT_PROGBITS
        and obj.sections[section][2] & SHF_ALLOC
        and (obj.sections[section][5] == 4 or 0 < obj.sections[section][5] <= 8 and data_referenced_only(section))
    ]
    # EE GCC puts a file's string literals together in its plain .rodata, which only its section symbol names
    # (Metrowerks gives each one a @N of its own). The game's link keeps that section as it is, so an object over
    # all of it lets the unit place the strings at their address like any constant: code refers to it by the
    # string's offset, the addend. (Not one with relocations of its own, a jump table's: those are above.)
    relocated = {rel[7] for rel in obj.sections if rel[1] == SHT_REL and rel[5]}
    string_pools = [
        section for section in section_symbols
        if section not in owners and section not in relocated
        and obj.section_name(section) == ".rodata"
        and obj.sections[section][1] == SHT_PROGBITS
        and obj.sections[section][2] == SHF_ALLOC
        and obj.sections[section][5]
    ]
    named_sections = jump_tables + small_data_words + sorted({section for section, _ in literal_loads.values()}) + \
        string_pools
    named_indices = {}
    if named_sections:
        strtab = obj.sections[symtab[6]]
        names = bytearray(obj.data[strtab[4]:strtab[4] + strtab[5]])
        for section in named_sections:
            name = f"@{section}"
            offset = len(obj.data)
            obj.data += SYM.pack(len(names), 0, obj.sections[section][5], STT_OBJECT, 0, section)
            names += name.encode() + b"\0"
            index = len(symbols)
            symbols.append((index, name, STT_OBJECT, section, offset))
            owners[section] = [(index, 0)]
            named_indices[section] = index
        strtab[4], strtab[5] = len(obj.data), len(names)
        obj.data += names

    redirects = {
        index: owners[section][0][0]
        for section, index in section_symbols.items()
        if len(owners.get(section, [])) == 1 and owners[section][0][1] == 0
    }

    # Old EE binutils can interleave local and global entries. Modern ld
    # requires the locals first, with sh_info pointing to the first global.
    ordered = sorted(symbols, key=lambda symbol: (symbol[2] >> 4) != 0)
    indices = {symbol[0]: index for index, symbol in enumerate(ordered)}
    symtab[7] = sum((info >> 4) == 0 for _, _, info, _, _ in symbols)
    entries = b"".join(obj.data[offset:offset + SYM.size] for _, _, _, _, offset in ordered)
    if named_sections:
        obj.data += b"\0" * (-len(obj.data) % 4)
        symtab[4], symtab[5] = len(obj.data), len(entries)
        obj.data += entries
    else:
        obj.data[symtab[4]:symtab[4] + symtab[5]] = entries

    # The section symbol and its owner have the same address. GP-relative references
    # additionally need the same symbol binding, or an adjusted addend.
    absolute_relocations = {R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16}
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[6] != symtab_index:
            continue
        for offset in range(sh[4], sh[4] + sh[5], 8):
            info, = struct.unpack_from("<I", obj.data, offset + 4)
            symbol, kind = info >> 8, info & 0xFF
            if offset in literal_loads:
                section, instruction = literal_loads[offset]
                symbol, kind = named_indices[section], R_MIPS_GPREL16
                word, = struct.unpack_from("<I", obj.data, instruction)
                struct.pack_into("<I", obj.data, instruction, (word & 0xFFFF0000) | (-gp & 0xFFFF))
            elif offset in table_loads:
                section, instruction = table_loads[offset]
                symbol = named_indices[section]
                struct.pack_into("<H", obj.data, instruction, 0)
            elif kind in absolute_relocations:
                symbol = redirects.get(symbol, symbol)
            elif kind == R_MIPS_GPREL16:  # this owner and the section symbol are both local
                symbol = small_bss_redirects.get(symbol, symbol)
            struct.pack_into("<I", obj.data, offset + 4, (indices[symbol] << 8) | kind)
    obj.save()


def split_sections(path: Path) -> dict[str, str]:
    """Rename every function's and variable's section after it; returns symbol -> section name. Idempotent."""
    obj = Object(path)
    owner: dict[int, str] = {}
    at_start: set[int] = set()  # (a section whose owner starts it: gcc's .bss of several variables, in any order)
    for _, name, info, shndx, off in obj.symbols():
        if info & 0xF in (STT_FUNC, STT_OBJECT) and 0 < shndx < obj.shnum and shndx not in at_start:
            value, = struct.unpack_from("<I", obj.data, off + 4)
            if shndx not in owner or value == 0:
                owner[shndx] = name
            if value == 0:
                at_start.add(shndx)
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


def add_initial_gp(obj: Object, section: int, offset: int, gp: int) -> None:
    """Preserve a GP-relative addend when its relocation becomes global."""
    instruction = obj.sections[section][4] + offset
    word, = struct.unpack_from("<I", obj.data, instruction)
    struct.pack_into("<I", obj.data, instruction, (word & 0xFFFF0000) | ((word + gp) & 0xFFFF))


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
    local_symbols = {n for n, _, info, _, _ in obj.symbols() if not info >> 4}
    gp = object_gp(obj)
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
                symbol, kind = r_info >> 8, r_info & 0xFF
                if gp and kind == R_MIPS_GPREL16 and symbol in local_symbols:
                    add_initial_gp(obj, sh[7], r_off, gp)
                struct.pack_into("<I", obj.data, off + 4, (redirect[symbol] << 8) | kind)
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
    index = {name: (n, info >> 4) for n, name, info, _, _ in obj.symbols()}
    old_index, old_binding = index[old]
    new_index, new_binding = index[new]
    gp = object_gp(obj)
    target = next(i for i in range(obj.shnum) if obj.section_name(i) == section)
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[7] != target:
            continue
        for k in range(sh[5] // 8):
            off = sh[4] + 8 * k
            r_off, r_info = struct.unpack_from("<II", obj.data, off)
            if (r_info >> 8) == old_index and (offset is None or r_off == offset):
                kind = r_info & 0xFF
                if gp and kind == R_MIPS_GPREL16 and not old_binding and new_binding:
                    add_initial_gp(obj, target, r_off, gp)
                struct.pack_into("<I", obj.data, off + 4, (new_index << 8) | kind)
    obj.save()


# Stable keys for a file's numbered symbols (config/units/: `constants`, `shared`, `copies`, `borrows`).
# Metrowerks numbers a file's anonymous constants (`@12286`) and function-local statics (`speed$22320`,
# `@GUARD@speed$22320`) through everything the file includes, so a header edit renumbers them. The configs name each
# by a relocation that refers to it instead: `<referrer>+0x<offset>`, the symbol the relocation at that offset in the
# referrer (a function or variable with a name of its own, normally a matched one: its bytes, and so its relocations'
# offsets, are the original's) points to. A referrer can be numbered in turn (a table of anonymous strings that is
# anonymous itself): `<its key>+0x<offset>`. `<function key>:0x<offset>` is one load (`copies`, `borrows`).
NUMBERED = re.compile(r"^@\d+$|\$\d+$")
KEY = re.compile(r"(.+)([+:])0x([0-9A-Fa-f]+)$")


def is_numbered(sym: str) -> bool:
    return bool(NUMBERED.search(sym))


def relocation_map(path: Path) -> dict[str, dict[int, str]]:
    """every function's and variable's relocations: name -> {offset in it: the symbol the relocation names}. Names
    defined twice (two local statics alike) aren't referrers: which one is meant would be ambiguous."""
    obj = Object(path)
    section_objects = rodata_section_objects(obj)
    names: dict[int, str] = {}
    by_section: dict[int, list[tuple[int, int, str]]] = {}
    seen: dict[str, int] = {}
    symtab_i = None
    for i, sh in enumerate(obj.sections):
        if sh[1] == SHT_SYMTAB:
            symtab_i = i
    for n, name, info, shndx, off in obj.symbols():
        names[n] = section_objects.get(shndx, name) if info & 0xF == STT_SECTION else name
        if info & 0xF in (STT_FUNC, STT_OBJECT) and 0 < shndx < obj.shnum and name:
            value, size = struct.unpack_from("<II", obj.data, off + 4)
            by_section.setdefault(shndx, []).append((value, size, name))
            seen[name] = seen.get(name, 0) + 1
    out: dict[str, dict[int, str]] = {}
    for sh in obj.sections:
        if sh[1] != SHT_REL or sh[6] != symtab_i or sh[7] not in by_section:
            continue
        owners = by_section[sh[7]]
        for k in range(sh[5] // 8):
            r_off, r_info = struct.unpack_from("<II", obj.data, sh[4] + 8 * k)
            owner = next(((v, nm) for v, sz, nm in owners if v <= r_off < v + max(sz, 1)), None)
            if owner is None:
                owner = max(((v, nm) for v, sz, nm in owners if v <= r_off), default=None)
            target = names.get(r_info >> 8, "")
            if owner is None or not target or seen[owner[1]] > 1:
                continue
            out.setdefault(owner[1], {})[r_off - owner[0]] = target
    return out


def resolve_key(key: str, refs: dict[str, dict[int, str]]) -> str:
    """the object's name for a constant's key (a plain name is itself); KeyError if the object has no such
    relocation"""
    m = KEY.match(key)
    if not m:
        return key
    if m.group(2) != "+":
        raise KeyError(key)
    referrer = resolve_key(m.group(1), refs)
    try:
        return refs[referrer][int(m.group(3), 16)]
    except KeyError:
        raise KeyError(key) from None


def resolve_load(key: str, refs: dict[str, dict[int, str]]) -> tuple[str, str, int] | None:
    """(constant, function, offset) for one load's key `<function key>:0x<offset>`, None for a constant's key"""
    m = KEY.match(key)
    if not m or m.group(2) != ":":
        return None
    fn = resolve_key(m.group(1), refs)
    off = int(m.group(3), 16)
    try:
        return refs[fn][off], fn, off
    except KeyError:
        raise KeyError(key) from None


def constant_key(sym: str, refs: dict[str, dict[int, str]], prefer: set[str] = frozenset(),
                 _seen: frozenset = frozenset()) -> str | None:
    """the key a config gives a symbol: its name, unless Metrowerks numbered it; then the first relocation to it,
    from the symbols in `prefer` (the unit's matched functions and placed constants: their code is the original's,
    so it doesn't change) over the others, and from named ones over numbered ones. None if nothing refers to it."""
    if not is_numbered(sym):
        return sym
    found = sorted((referrer not in prefer, is_numbered(referrer), referrer, off)
                   for referrer, relocs in refs.items() if referrer != sym and referrer not in _seen
                   for off, target in relocs.items() if target == sym)
    for _, numbered, referrer, off in found:
        base = constant_key(referrer, refs, prefer, _seen | {sym}) if numbered else referrer
        if base is not None:
            return f"{base}+0x{off:x}"
    return None


def key_order(key: str) -> str:
    """sorts keys by referrer, then by offset as a number"""
    return re.sub(r"0x([0-9A-Fa-f]+)", lambda m: f"0x{int(m.group(1), 16):08x}", key)
