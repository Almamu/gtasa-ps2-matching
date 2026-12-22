#!/usr/bin/env python3
"""Names the game's library functions by finding the SDK's compiled functions in it.

The game links Sony's libraries (and newlib's libc/libm, libgcc) as they shipped, so their functions appear in the
executable byte for byte. Each function of each object in the given archives is compared with the game's code,
relocated fields masked; one found at exactly one address gives that address its name. The SDK is Release 3.0,
whose libraries' version strings are the game's (PsIIlibpad 3000; 3.0.3's libpad is 3020, its libmc 3030); what it
links whole is tools/match-libraries.py's, which names the rest of those objects' symbols after this (run it again).

    python tools/match-sdk.py deps/sdk-3.0 > config/symbol_addrs.sdk.txt
"""
import collections
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from elfinfo import load_image  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
OBJDUMP = "mips64el-unknown-linux-gnuabi64-objdump"
TEXT = (0x00100000, 0x005A2280)
MIN_WORDS = 8  # shorter ones (wrappers, stubs) coincide with unrelated code
MEMBER = re.compile(r"^(\S+):\s+file format")
SYMBOL = re.compile(r"^[0-9a-f]+ <(\S+)>:$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f]{8})\s")
RELOC = re.compile(r"^\s*([0-9a-f]+): (R_MIPS_\w+)\s")
RELOC_MASK = {"R_MIPS_26": 0xFC000000, "R_MIPS_HI16": 0xFFFF0000, "R_MIPS_LO16": 0xFFFF0000,
              "R_MIPS_GPREL16": 0xFFFF0000}


def archive_functions(lib: Path):
    """(member, function, [(word, mask)]) for every function of every object in an archive"""
    out = subprocess.run([OBJDUMP, "-d", "-r", "-z", str(lib)], capture_output=True, text=True).stdout
    member = func = None
    words: list[list[int]] = []
    for line in out.splitlines():
        if m := MEMBER.match(line):
            if func:
                yield member, func, words
            member, func, words = m.group(1), None, []
        elif m := SYMBOL.match(line):
            if func:
                yield member, func, words
            func, words = m.group(1), []
        elif func and (m := INSN.match(line)):
            words.append([int(m.group(2), 16), 0xFFFFFFFF])
        elif func and (m := RELOC.match(line)):
            words[-1][1] = RELOC_MASK.get(m.group(2), 0)
    if func:
        yield member, func, words


def main() -> None:
    sdk = Path(sys.argv[1])
    libs = sorted(sdk.glob("ee/lib/*.a")) + [sdk / f"ee/gcc/ee/lib/{n}" for n in ("libc.a", "libm.a")] + \
        sorted(sdk.glob("ee/gcc/lib/gcc-lib/ee/*/libgcc.a"))
    img = load_image(str(ROOT / "iso/SLES_525.41"))
    # only libraries the game links: Sony's carry a "PsIIlib<name>" version string, which the game has for each one
    # it uses (overlays included); and the C runtime
    linked = set()
    for exe in [ROOT / "iso/SLES_525.41", *sorted((ROOT / "iso").glob("*.PM"))]:
        linked |= {m.decode() for m in re.findall(rb"PsIIlib([a-z]+)", exe.read_bytes())}
    libs = [lib for lib in libs if lib.stem in {f"lib{n}" for n in linked} | {"libc", "libm", "libgcc"}]
    print(f"libraries: {', '.join(sorted(lib.stem for lib in libs))}", file=sys.stderr)
    base = (TEXT[0] - img.vram) // 4
    game = struct.unpack_from(f"<{(TEXT[1] - TEXT[0]) // 4}I", img.data, TEXT[0] - img.vram)
    index = collections.defaultdict(list)
    for i, w in enumerate(game):
        index[w].append(i)

    # only addresses where the disassembly starts a function: a match inside one is a coincidence
    import importlib.util
    spec = importlib.util.spec_from_file_location("build", ROOT / "tools/build.py")
    build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(build)
    starts = {a for a, (asm, sec) in build.asm_objects(build.TARGETS["main"]).items() if sec == ".text"}
    starts |= set(build.symbol_addresses(build.TARGETS["main"]).values())

    found = collections.defaultdict(set)  # address -> {(lib, member, func)}
    names = collections.defaultdict(set)  # func -> {address}
    for lib in libs:
        if not lib.exists():
            continue
        for member, func, words in archive_functions(lib):
            # drop trailing padding nops: they belong to alignment, not the function
            while words and words[-1][0] == 0:
                words.pop()
            if len(words) < MIN_WORDS:
                continue
            anchor = next((i for i, (w, m) in enumerate(words) if m == 0xFFFFFFFF and w != 0), None)
            if anchor is None:
                continue
            for pos in index.get(words[anchor][0], []):
                start = pos - anchor
                if start < 0 or start + len(words) > len(game):
                    continue
                addr = TEXT[0] + start * 4
                if addr in starts and all((game[start + i] ^ w) & m == 0 for i, (w, m) in enumerate(words)):
                    found[addr].add((lib.name, member, func))
                    names[func].add(addr)

    print(f"// Generated by tools/match-sdk.py from {sdk}'s libraries: functions found byte for byte")
    print("// (relocations masked) at exactly one address of the game, and only one function there.")
    picked = collections.defaultdict(list)  # (lib, member) -> [(addr, func)]
    for addr in sorted(found):
        cands = found[addr]
        funcs = {f for _, _, f in cands}
        if len(funcs) != 1:
            continue
        func = next(iter(funcs))
        if len(names[func]) != 1:
            continue  # the same code at several addresses: can't tell which is which
        lib, member, _ = sorted(cands)[0]
        picked[(lib, member)].append((addr, func))
    # not the names the other symbol files give already (splat takes a name given twice for an undefined one), but
    # tools/match-libraries.py's, which leaves out these
    given = set()
    for path in build.load_yaml(build.TARGETS["main"]["yaml"])["options"]["symbol_addrs_path"]:
        if Path(path).name not in ("symbol_addrs.sdk.txt", "symbol_addrs.libraries.txt") and (ROOT / path).exists():
            given |= {(f, int(a, 16)) for f, a in build.AUTO.findall((ROOT / path).read_text())}
    picked = {k: [(a, f) for a, f in v if (f, a) not in given] for k, v in picked.items()}
    picked = {k: v for k, v in picked.items() if v}
    n = 0
    # grouped by object, in the order they're linked (splat reads everything after // as attributes)
    for (lib, member), funcs in sorted(picked.items(), key=lambda kv: kv[1][0][0]):
        print(f"\n// {lib}: {member}")
        for addr, func in funcs:
            print(f"{func} = 0x{addr:08X}; // type:func")
            n += 1
    print(f"{n} functions named", file=sys.stderr)


if __name__ == "__main__":
    main()
