#!/usr/bin/env python3
"""Finds the library objects the game links as they shipped and writes where each of their sections is
(config/libraries/<target>/<archive>.yaml), so the build links them from their archives instead of from asm, and
the names they give (config/symbol_addrs.libraries.txt).

The game links Sony's libraries, newlib's libc and libm and libgcc from their .a files: each object the link took
is in the executable whole, its .text in one piece and its data in the game's data blocks. An object is taken when

- its whole .text is found at exactly one address where an asm file starts, relocated fields masked; or, once
  those are taken, at one address between them whose calls and references go where the names known say (alike
  wrappers: libm's acos and acosf, libc's _close_r);
- each of its other sections (.data, .rodata, .bss) has the one address its relocations into it give (the game's
  bytes there, read back as the relocated fields' values), or, unreferenced, the one place its bytes are found
  between its neighbours', and its bytes match the game's there, relocated fields masked;
- its sections and its neighbours' back to back take the place of whole asm files (build.library_runs).

An object of data alone (no code: libc's environ.o, impure.o and ctype_.o, libm's s_infconst.o, libgcc's
_thenan_df.o) is taken once the others are, where their references to its globals put it (its other sections by its
own relocations), if its bytes match the game's there.

The build is the real test: tools/build.py links the
objects in place and compares the executable. Run tools/match-sdk.py first (this leaves out the names it gives).

    python tools/match-libraries.py          # write config/libraries/ (-v: why each object isn't taken)
"""
import argparse
import collections
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build  # noqa: E402
import mwobj  # noqa: E402
from elfinfo import load_image  # noqa: E402

ROOT = build.ROOT
SDK = "deps/sdk-3.0/ee"
GCC_LIB = f"{SDK}/gcc/lib/gcc-lib/ee/2.96-ee-001003-1"
# the archives each target links, in the SDK the game's libraries' version strings are (Release 3.0: PsIIlibpad 3000)
ARCHIVES = {
    "main": [f"{SDK}/lib/{n}.a" for n in ("libcdvd", "libpad", "libmc", "libscf", "libkernl", "libgraph", "libdma")]
    + [f"{SDK}/gcc/ee/lib/libc.a", f"{SDK}/gcc/ee/lib/libm.a", f"{GCC_LIB}/libgcc.a", f"{GCC_LIB}/soft-float/libgcc.a"],
    "mpeg": [f"{SDK}/lib/{n}.a" for n in ("libipu", "libsdr", "libmpeg")],
}
MIN_TEXT = 16  # bytes: shorter code (stubs) coincides with unrelated code...
MIN_SMALL_TEXT = 8  # ...but not in what is left of the libraries' once the rest is found
ALLOC = (".text", ".data", ".rodata", ".bss")
R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 2, 4, 5, 6
SHT_RELA, SHT_REL = 4, 9
SHN_COMMON = 0xFFF2
MASK = {R_MIPS_26: 0xFC000000, R_MIPS_HI16: 0xFFFF0000, R_MIPS_LO16: 0xFFFF0000, R_MIPS_32: 0}


def sext16(v: int) -> int:
    return (v & 0xFFFF) - ((v & 0x8000) << 1)


class Member:
    """an archive member's sections, symbols and relocations"""
    def __init__(self, archive: str, name: str, data: bytes, path: Path):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        self.archive, self.name = archive, name
        obj = mwobj.Object(path)
        self.sections = {}  # name -> (index, size, bytes or None for .bss, alignment)
        for i, sh in enumerate(obj.sections):
            n = obj.section_name(i) if i else ""
            if n in ALLOC and sh[5]:
                body = None if sh[1] == mwobj.SHT_NOBITS else bytes(obj.data[sh[4]:sh[4] + sh[5]])
                self.sections[n] = (i, sh[5], body, sh[8])
        index = {i: n for n, (i, *_) in self.sections.items()}
        self.symbols = []  # (name, section name or None if undefined, value, binding, type, shndx)
        for _, name, info, shndx, off in obj.symbols():
            value, = struct.unpack_from("<I", obj.data, off + 4)
            # (a common symbol is the variable the link puts where its name is defined, as an undefined one's)
            undefined = shndx in (0, SHN_COMMON)
            self.symbols.append((name, None if undefined else index.get(shndx, ""), value, info >> 4, info & 0xF,
                                 shndx))
        self.relocs = collections.defaultdict(list)  # section -> [(offset, type, symbol index, addend or None)]
        for sh in obj.sections:
            if sh[1] not in (SHT_REL, SHT_RELA) or sh[7] not in index:
                continue
            size = 12 if sh[1] == SHT_RELA else 8
            for k in range(sh[5] // size):
                r_off, r_info = struct.unpack_from("<II", obj.data, sh[4] + size * k)
                addend = struct.unpack_from("<i", obj.data, sh[4] + size * k + 8)[0] if size == 12 else None
                self.relocs[index[sh[7]]].append((r_off, r_info & 0xFF, r_info >> 8, addend))

    def word(self, section: str, off: int) -> int:
        return struct.unpack_from("<I", self.sections[section][2], off)[0]

    def masked(self, section: str) -> list[tuple[int, int]]:
        """(word, mask) of a section's words, relocated fields masked"""
        body = self.sections[section][2]
        words = [[w, 0xFFFFFFFF] for w in struct.unpack_from(f"<{len(body) // 4}I", body)]
        for off, kind, _, _ in self.relocs.get(section, []):
            if off // 4 < len(words):
                words[off // 4][1] &= MASK.get(kind, 0)
        return [tuple(w) for w in words]


class Game:
    """a target's image, asm files and names"""
    def __init__(self, target: str):
        self.target, self.t = target, build.TARGETS[target]
        self.image = load_image(str(self.t["original"]))
        self.objects = build.asm_objects(self.t)
        self.names = {a: n for n, a in build.symbol_addresses(self.t).items()}
        n = len(self.image.data) // 4
        self.words = struct.unpack_from(f"<{n}I", self.image.data)
        self.index = collections.defaultdict(list)
        for i, w in enumerate(self.words):
            self.index[w].append(i)

    def word(self, addr: int) -> int | None:
        i = addr - self.image.vram
        return struct.unpack_from("<I", self.image.data, i)[0] if 0 <= i <= len(self.image.data) - 4 else None

    def find(self, seq: list[tuple[int, int]]) -> list[int]:
        """addresses (word-aligned) where the masked words are"""
        anchor = next((i for i, (w, m) in enumerate(seq) if m == 0xFFFFFFFF and w), None)
        if anchor is None:
            return []
        hits = []
        for p in self.index.get(seq[anchor][0], []):
            s = p - anchor
            if s >= 0 and s + len(seq) <= len(self.words) and \
                    all((self.words[s + i] ^ w) & m == 0 for i, (w, m) in enumerate(seq)):
                hits.append(self.image.vram + 4 * s)
        return hits



def resolve(member: Member, game: Game, bases: dict[str, int]) -> tuple[dict, dict, list[str]]:
    """What the game's bytes at the placed sections say each relocation's symbol is: section -> {address seen},
    external name -> {address seen}, problems"""
    sections, externals, problems = collections.defaultdict(set), collections.defaultdict(set), []

    def seen(sym: int, addend: int, target: int) -> None:
        name, sec, value, *_ = member.symbols[sym]
        if sec:
            sections[sec].add((target - addend - value) & 0xFFFFFFFF)
        elif sec is None:
            externals[name].add((target - addend) & 0xFFFFFFFF)

    for section, relocs in member.relocs.items():
        if section not in bases or member.sections[section][2] is None:
            continue
        base = bases[section]
        for i, (off, kind, sym, addend) in enumerate(relocs):
            mine, theirs = member.word(section, off), game.word(base + off)
            if theirs is None:
                problems.append(f"{section}+0x{off:X} outside the image")
                continue
            if kind == R_MIPS_32:
                seen(sym, mine if addend is None else addend, theirs)
            elif kind == R_MIPS_26:
                target = ((base + off + 4) & 0xF0000000) | ((theirs & 0x3FFFFFF) << 2)
                a = (mine & 0x3FFFFFF) << 2 if addend is None else addend
                seen(sym, a, target)
            elif kind == R_MIPS_HI16:
                lo = next((r for r in relocs[i + 1:] if r[1] == R_MIPS_LO16 and r[2] == sym and
                           (addend is None or r[3] == addend)), None)
                if lo is None:
                    problems.append(f"{section}+0x{off:X}: HI16 without its LO16")
                    continue
                theirs_lo = game.word(base + lo[0])
                target = ((theirs & 0xFFFF) << 16) + sext16(theirs_lo)
                a = ((mine & 0xFFFF) << 16) + sext16(member.word(section, lo[0])) if addend is None else addend
                seen(sym, a, target)
    return sections, externals, problems


def relocated(member: Member, game: Game, text: int) -> tuple[dict[str, int] | None, list[str]]:
    """the addresses of a member's sections that its relocations give, with its .text at `text`; or None and why"""
    bases = {".text": text}
    for _ in range(3):  # what one section's relocations say about another's
        sections, externals, problems = resolve(member, game, bases)
        why = list(problems)
        for sec, seen in sections.items():
            if len(seen) != 1:
                why.append(f"{sec}: relocations disagree ({', '.join(f'0x{a:08X}' for a in sorted(seen)[:3])})")
            elif sec in bases and bases[sec] != next(iter(seen)):
                why.append(f"{sec}: relocations say 0x{next(iter(seen)):08X}, not 0x{bases[sec]:08X}")
            else:
                bases[sec] = next(iter(seen))
        if why:
            return None, why
    return bases, []


def unreferenced(member: Member, game: Game, bases: dict[str, int], window: tuple[int, int] | None,
                 sec: str, known: dict[str, int]) -> tuple[int | None, str | None]:
    """where a section nothing refers to is: the one place its bytes are between its neighbours' (the link keeps
    each section's objects in order); None when the game doesn't have it (the link drops a section nothing refers
    to: libm's literal pools gcc left unused), or why it can't be told"""
    _, size, body, _ = member.sections[sec]
    if body is None:
        return None, f"{sec}: nothing refers to it"
    hits = game.find(member.masked(sec)) if size % 4 == 0 else []
    if window:
        hits = [h for h in hits if window[0] <= h and h + size <= window[1]]
    exported = [n for n, s, _, b, *_ in member.symbols if s == sec and b in (mwobj.STB_GLOBAL, mwobj.STB_WEAK)]
    # (or what the other objects' references to its variables say: vfprintf.o's to locale.o's __mb_cur_max)
    at = {known[n] - v for n, s, v, b, *_ in member.symbols if s == sec and n in known and n in exported}
    if len(at) == 1:
        return next(iter(at)), None
    if not hits and not exported:
        return None, None
    if len(hits) != 1:
        return None, f"{sec}: unreferenced, its bytes found {len(hits)} times"
    return hits[0], None


def data_bases(member: Member, game: Game, known: dict[str, int]) -> dict[str, int] | None:
    """where an object of data alone is: each section where the names known (the objects taken's references) put
    its globals, then where its relocations into its other sections say; None unless that places every one"""
    bases = {}
    for sec in member.sections:
        at = {known[n] - v for n, s, v, b, *_ in member.symbols
              if s == sec and b in (mwobj.STB_GLOBAL, mwobj.STB_WEAK) and n in known}
        if len(at) == 1:
            bases[sec] = next(iter(at))
    if not bases:
        return None
    for _ in range(3):
        sections, _, problems = resolve(member, game, bases)
        if problems:
            return None
        for sec, seen in sections.items():
            if len(seen) != 1 or bases.setdefault(sec, next(iter(seen))) != next(iter(seen)):
                return None
    return bases if set(bases) == set(member.sections) else None


def check(member: Member, game: Game, bases: dict[str, int]) -> list[str]:
    """why the member can't be placed there"""
    why = []
    for sec, base in bases.items():
        _, size, body, _ = member.sections[sec]
        if body is not None and sec != ".text":
            seq = member.masked(sec)
            if not all(game.word(base + 4 * i) is not None and (game.word(base + 4 * i) ^ w) & m == 0
                       for i, (w, m) in enumerate(seq)):
                why.append(f"{sec} at 0x{base:08X}: its bytes differ from the game's")
    return why


def archive_names(member: Member, game: Game, bases: dict[str, int]) -> dict[str, int]:
    """the names the member gives addresses: its globals, and what its relocations to others' resolve to"""
    out = {name: bases[sec] + value for name, sec, value, binding, kind, _ in member.symbols
           if sec in bases and binding in (mwobj.STB_GLOBAL, mwobj.STB_WEAK) and name}
    _, externals, _ = resolve(member, game, bases)
    for name, seen in externals.items():
        if len(seen) == 1:
            out[name] = next(iter(seen))
    return out


def known_names(chosen: dict, game: Game) -> dict[str, int]:
    """the names the objects taken give"""
    out = {}
    for m, bases in chosen.values():
        out.update(archive_names(m, game, bases))
    return out


def agrees(member: Member, bases: dict[str, int], known: dict[str, int], game: Game) -> bool:
    """whether what the member's names are and refer to at these addresses contradicts no name known: the objects
    taken's, and the symbol files' (but placeholders)"""
    at = collections.defaultdict(set)
    for n, a in known.items():
        at[a].add(n)
    for a, n in game.names.items():
        if not re.match(r"(func|D|jtbl)_[0-9A-F]{8}$", n):
            at[a].add(n)
    return all(known.get(n, a) == a and (n in at[a] or not at[a])
               for n, a in archive_names(member, game, bases).items())


def pick(addr: int, results: list, chosen: dict, known: dict[str, int], game: Game) -> tuple | None:
    """the one of the objects that fit at an address the link took, or None.

    One object in several archives (libc's and libm's s_isnan.o, libgcc's and its soft-float one's): the hard-float
    one, then the archive of the nearest object taken. Different objects alike (atof.o and atoff.o, toupper.o and
    _toupper.o): the one whose calls go where the objects taken say those functions are, then the one the symbol
    files' name for the address is."""
    hard = [r for r in results if "soft-float" not in r[0].archive]
    results = hard or results
    if len({m.name for m, _ in results}) > 1:
        results = [r for r in results if agrees(r[0], r[1], known, game)]
        if len({m.name for m, _ in results}) > 1:
            named = [r for r in results if any(n == game.names.get(addr) and sec == ".text" and v == 0
                                               for n, sec, v, *_ in r[0].symbols)]
            results = named
        if len({m.name for m, _ in results}) != 1:
            return None
    if len(results) > 1:
        near = sorted((abs(a - addr), m.archive) for a, (m, _) in chosen.items())
        pick_ = next((arc for _, arc in near if arc in {m.archive for m, _ in results}), None)
        results = [r for r in results if r[0].archive == pick_] or results[:1]
    return results[0]


def select(target: str, game: Game, verbose: bool) -> dict:
    """.text address -> (member, section -> address) of every object found"""
    members, data_only = [], []
    for archive in ARCHIVES[target]:
        for name, data in build.archive_members(ROOT / archive):
            m = Member(archive, name, data, ROOT / "build/libraries/match" / Path(archive).name / name)
            if ".text" not in m.sections:
                if m.sections:
                    data_only.append(m)
                continue
            seq = m.masked(".text")
            while seq and seq[-1][0] == 0:
                seq.pop()
            if len(seq) * 4 >= MIN_SMALL_TEXT:
                hits = [a for a in game.find(seq) if a in game.objects and game.objects[a][1] == ".text"]
                members.append((m, hits))

    def fitting(found: dict) -> dict:
        out = {}
        for addr in sorted(found):
            results = []
            for m in found[addr]:
                bases, why = relocated(m, game, addr)
                if bases is None:
                    if verbose:
                        print(f"[{target}] {Path(m.archive).name}:{m.name} at 0x{addr:08X}: {'; '.join(why)}")
                else:
                    results.append((m, bases))
            if results:
                out[addr] = results
        return out

    def take(candidates: dict, chosen: dict) -> None:
        known = known_names(chosen, game)
        for addr, results in candidates.items():
            r = pick(addr, results, chosen, known, game)
            if r is None:
                print(f"[{target}] 0x{addr:08X}: ambiguous ({', '.join(sorted({m.name for m, _ in results}))})")
            else:
                chosen[addr] = r

    # first the objects found at one address only (and not too short to tell)
    found = collections.defaultdict(list)
    for m, hits in members:
        if len(hits) == 1 and m.sections[".text"][1] >= MIN_TEXT:
            found[hits[0]].append(m)
    chosen = {}
    take(fitting(found), chosen)
    # then what's left between them: the objects found once there (wrappers, stubs)
    spans = sorted((a, a + m.sections[".text"][1]) for a, (m, _) in chosen.items())
    def free(a: int, size: int) -> bool:
        return any(e1 <= a and a + size <= s2 for (_, e1), (s2, _) in zip(spans, spans[1:]))
    taken = {(m.archive, m.name) for m, _ in chosen.values()}
    known = known_names(chosen, game)
    found = collections.defaultdict(list)
    for m, hits in members:
        if (m.archive, m.name) in taken:
            continue
        # (alike wrappers, libc's _close_r and _sbrk_r: where its calls go where their names are)
        rest = [a for a in hits if free(a, m.sections[".text"][1])]
        if len(rest) > 1:
            rest = [a for a in rest if (b := relocated(m, game, a)[0]) is not None and agrees(m, b, known, game)]
        if len(rest) == 1:
            found[rest[0]].append(m)
    take(fitting(found), chosen)

    # what nothing refers to is found between its neighbours
    known = known_names(chosen, game)
    order = sorted(chosen)
    for i, addr in enumerate(order):
        m, bases = chosen[addr]
        for sec in m.sections:
            if sec in bases or "?" in bases:
                continue
            before = [chosen[a][1][sec] + chosen[a][0].sections[sec][1] for a in order[:i] if sec in chosen[a][1]]
            after = [chosen[a][1][sec] for a in order[i + 1:] if sec in chosen[a][1]]
            window = (max(before, default=0), min(after, default=1 << 32))
            base, why = unreferenced(m, game, bases, window, sec, known)
            if why:
                bases["?"] = why
            elif base is not None:
                bases[sec] = base
    # the objects of data alone (libc's environ.o, impure.o, ctype_.o): where the others' references to their names
    # say, keyed by their first section's address
    known = known_names(chosen, game)
    found = collections.defaultdict(list)
    for m in data_only:
        bases = data_bases(m, game, known)
        if bases:
            found[min(bases.values())].append((m, bases))
    # (one in two archives, libc's and libm's s_infconst.o: the archive of the nearest data taken)
    near = {b: (m, bases) for m, bases in chosen.values() for sec, b in bases.items() if sec != ".text"}
    for addr, results in found.items():
        r = pick(addr, results, near, known, game)
        if r is None:
            print(f"[{target}] 0x{addr:08X}: ambiguous ({', '.join(sorted({m.name for m, _ in results}))})")
        else:
            chosen[addr] = r
    for addr in sorted(chosen):
        m, bases = chosen[addr]
        why = [bases.pop("?")] if "?" in bases else check(m, game, bases)
        if why:
            del chosen[addr]
            if verbose:
                print(f"[{target}] {Path(m.archive).name}:{m.name} at 0x{addr:08X}: {'; '.join(why)}")
    # each run of sections back to back takes the place of the asm files it covers (build.library_runs)
    while True:
        placed = [(base, m.sections[s][1], build.library_alignment(base, s, m.sections[s][3]), s, (addr, s))
                  for addr, (m, bases) in chosen.items() for s, base in bases.items()]
        _, problems = build.library_runs(game.t, placed)
        if not problems:
            return chosen
        for (addr, s), why in problems:
            if addr in chosen:
                m, _ = chosen.pop(addr)
                if verbose:
                    print(f"[{target}] {Path(m.archive).name}:{m.name} at 0x{addr:08X}: {s} {why}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-v", "--verbose", action="store_true", help="why each object found isn't taken")
    ap.add_argument("targets", nargs="*", default=list(ARCHIVES))
    args = ap.parse_args()
    for target in args.targets:
        game = Game(target)
        chosen = select(target, game, args.verbose)
        write(target, chosen)
        write_names(target, game, chosen)
        for archive in ARCHIVES[target]:
            objs = [m for m, _ in chosen.values() if m.archive == archive]
            if objs:
                size = sum(m.sections[".text"][1] for m in objs if ".text" in m.sections)
                print(f"[{target}] {archive}: {len(objs)} objects, 0x{size:X} bytes of code")


# (an overlay's objects need none: nothing of the overlay's left in asm refers to them, its units by their names)
NAMES = {"main": ROOT / "config/symbol_addrs.libraries.txt"}


def write_names(target: str, game: Game, chosen: dict) -> None:
    """The archives' names for the addresses where asm files start, which the asm left then uses: the objects'
    globals and what they refer to (libc's errno, __mb_cur_max), but those the other symbol files give. A symbol
    file naming one of those addresses otherwise is reported: the archive's name is the one to keep."""
    if target not in NAMES:
        return
    names = collections.defaultdict(set)
    for m, bases in chosen.values():
        for n, a in archive_names(m, game, bases).items():
            names[n].add(a)
    # the names the other symbol files give already (splat takes a name given twice for an undefined one)
    given = set()
    for path in build.load_yaml(game.t["yaml"])["options"]["symbol_addrs_path"]:
        if ROOT / path != NAMES[target] and (ROOT / path).exists():
            given |= {(n, int(a, 16)) for n, a in build.AUTO.findall((ROOT / path).read_text())}
    lines = ["// Generated by tools/match-libraries.py: the names the library objects linked from their archives",
             "// (config/libraries/) give the addresses where asm files start, that the other symbol files don't."]
    for n, seen in sorted(names.items(), key=lambda kv: (min(kv[1]), kv[0])):
        if len(seen) != 1:
            print(f"[{target}] {n}: at {', '.join(f'0x{a:08X}' for a in sorted(seen))}")
            continue
        a = next(iter(seen))
        others = {m for m, b in given if b == a and m != n} | {f"0x{b:08X}" for m, b in given if m == n and b != a}
        if others:
            print(f"[{target}] {n} = 0x{a:08X}: the symbol files say {', '.join(sorted(others))}")
        if a in game.objects and (n, a) not in given:
            kind = "func" if game.objects[a][1] == ".text" else "data"
            lines.append(f"{n} = 0x{a:08X};" + (" // type:func" if kind == "func" else ""))
    NAMES[target].write_text("\n".join(lines) + "\n")


def write(target: str, chosen: dict) -> None:
    folder = ROOT / "config/libraries" / target
    by_archive = collections.defaultdict(dict)
    for m, bases in chosen.values():
        by_archive[m.archive][m.name] = {s: bases[s] for s in ALLOC if s in bases}
    for old in folder.glob("*.yaml") if folder.exists() else []:
        old.unlink()
    for archive, members in by_archive.items():
        lines = ["# Generated by tools/match-libraries.py: the objects of this archive the game links, and where each of",
                 "# their sections is (tools/build.py links them in place of the asm files there).",
                 f"archive: {archive}", "members:"]
        for name, secs in sorted(members.items(), key=lambda kv: kv[1].get(".text", min(kv[1].values()))):
            lines.append(f"  {name}:")
            lines += [f"    {s}: 0x{a:08X}" for s, a in secs.items()]
        path = folder / (Path(archive).stem + ("-soft-float" if "soft-float" in archive else "") + ".yaml")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
