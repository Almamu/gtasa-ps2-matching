#!/usr/bin/env python3
"""The per-symbol build's progress (config/units/), which tools/unit-progress.py had before it moved to the make build: kept for the
per-symbol tools that import it (plain-link, gen-library-data, sync-issues, semantic-audit, near-misses) until they go.


    python tools/unit-progress.py                 # summary
    python tools/unit-progress.py --json out.json # also write a report for a progress tracker
    python tools/unit-progress.py --decompilationl report.json   # decompilati.onl's format (POST /api/v1/progress)

Sizes come from the per-symbol configs: each function or variable spans up to the next one. A symbol counts as
decompiled when the unit config places compiled code or data at its address in the matching build, or when a placed
variable covers it (its asm file follows the placed one's and is gone: tools/build.py deletes the files it covers).
"""
import argparse
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("build", ROOT / "tools/build.py")
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)

CODE = {"asm"}
DATA = {"data", "rodata", "sdata"}
BSS = {"sbss", "bss"}


def symbol_sizes(t: dict) -> list[tuple[int, int, str]]:
    """(address, size, kind) of every function and variable of a target's per-symbol config: each spans up to
    the next one, or the end of its segment (in the file, or of its bss_size for .bss)"""
    import yaml
    segs = yaml.safe_load(t["yaml"].read_text())["segments"]
    starts = [s["start"] if isinstance(s, dict) else s[0] for s in segs]
    out = []
    for i, seg in enumerate(segs):
        if not isinstance(seg, dict):
            continue
        rom_end = starts[i + 1]
        init = [
            (seg["vram"] + s[0] - seg["start"], s[1], s[2] if len(s) > 2 else "")
            for s in seg["subsegments"] if isinstance(s, list)
        ]
        bss = [(s["vram"], s["type"], "") for s in seg["subsegments"] if isinstance(s, dict)]
        init_end = seg["vram"] + rom_end - seg["start"]
        for group, end in ((init, init_end), (bss, init_end + seg.get("bss_size", 0))):
            group.sort()
            for j, (vram, kind, name) in enumerate(group):
                nxt = group[j + 1][0] if j + 1 < len(group) else end
                size = nxt - vram
                kind = kind.lstrip(".")
                # The eight MWo3 overlays pad from the end of the header at 0x40 to the first instruction at 0x80.
                if t["out"].endswith(".PM") and kind in CODE and vram == build.OVERLAY_SLOT[0] + 0x40 and size == 0x40:
                    continue
                # These splits keep alignment bytes to preserve the retail overlay layout.
                if name in ("text/init_text_padding", "data2/overlay_data_padding", "data/readonly_alignment_padding"):
                    continue
                # MWo3 links generated initializer code after read-only data, outside the header's text span.
                if kind == "rodata" and name.startswith("data/__sinit_"):
                    kind = "asm"
                out.append((vram, size, kind))
    return out


# The libraries linked as shipped (their .a and .o files) aren't decompilation work: their code is left out of the
# counts, and their data too (config/library_data.txt, from tools/gen-library-data.py). The build links their objects
# from their archives (config/libraries/, tools/match-libraries.py); what it can't, and the code that isn't any
# archive's, stays asm here.
LIBRARIES = {
    "main": [
        (0x00100000, 0x00100230),  # crt0 (_start, _exit, _root), two syscall stubs
        (0x0039BCD0, 0x0039BD78),  # Metrowerks' runtime: PS2_Support/gcc_wrapper.c's _f_ulltof and _d_utod
        (0x00556350, 0x005567C0),  # Metrowerks' runtime: array construction/destruction, static initializers
    ],
}
_LIBRARY_CODE: dict[str, list[tuple[int, int]]] = {}


def library_code(target: str) -> list[tuple[int, int]]:
    """LIBRARIES and the code of the objects linked from archives: from each one's .text address over the functions
    after it whose asm the build deleted for it (tools/build.py prune_libraries; nor a unit places them)"""
    if target not in _LIBRARY_CODE:
        t = build.TARGETS[target]
        starts = {sections[".text"] for *_, sections in build.library_objects(target) if ".text" in sections}
        matched = matched_addresses(target, build.symbol_addresses(t))
        objects = build.asm_objects(t)
        code = [(v, size) for v, size, kind in symbol_sizes(t) if kind in CODE]
        ranges = list(LIBRARIES.get(target, []))
        for i, (v, size) in enumerate(code):
            if v not in starts:
                continue
            end = v + size
            for w, n in code[i + 1:]:
                if w in starts or w in matched or w not in objects or (ROOT / objects[w][0]).exists():
                    break
                end = w + n
            ranges.append((v, end))
        _LIBRARY_CODE[target] = ranges
    return _LIBRARY_CODE[target]


def is_library(target: str, vram: int) -> bool:
    return any(lo <= vram < hi for lo, hi in library_code(target))


def library_data() -> dict[str, set[int]]:
    import yaml
    path = Path(__file__).resolve().parent.parent / "config/library_data.txt"
    if not path.exists():
        return {}
    return {k: set(v or []) for k, v in (yaml.safe_load(path.read_text()) or {}).items()}


def matched_addresses(target: str, addrs: dict[str, int]) -> set[int]:
    """The addresses that the matching build places from compiled units."""
    matched = set()
    for unit in build.units(target):
        matched.update(addrs[s] for s in unit.get("matched") or [] if s in addrs)
        matched.update(build.unit_constants(unit).values())
    return matched


def linked_units() -> dict[str, set[str]] | None:
    """config/linked.yaml (tools/plain-link.py): the units the plain whole-object link reproduces, per target; None
    without the file"""
    import yaml
    path = ROOT / "config/linked.yaml"
    if not path.exists():
        return None
    return {k: set(v or []) for k, v in (yaml.safe_load(path.read_text()) or {}).items()}


def linked_addresses(target: str, addrs: dict[str, int]) -> set[int]:
    """the addresses the linked units place (their code is what code_linked counts)"""
    srcs = (linked_units() or {}).get(target, set())
    out = set()
    for unit in build.units(target):
        if unit["src"] in srcs:
            out.update(addrs[s] for s in unit.get("matched") or [] if s in addrs)
            out.update(build.unit_constants(unit).values())
    return out


def report(target: str) -> dict:
    t = build.TARGETS[target]
    addrs = build.symbol_addresses(t)
    matched = matched_addresses(target, addrs)
    linked = linked_addresses(target, addrs)
    lib_data = library_data().get(target, set())
    r = {k: 0 for k in ("code", "code_matched", "code_linked", "functions", "functions_matched", "data",
                        "data_matched")}
    # a placed variable can cover the asm files after its own (the analysis split it at members code reaches):
    # tools/build.py deletes those with the placed one's, so a missing asm file right after a placed one is part of it
    objects = build.asm_objects(t)
    previous = False
    for vram, size, kind in symbol_sizes(t):
        if vram not in matched and previous and kind in DATA | BSS and vram in objects and \
                not (ROOT / objects[vram][0]).exists():
            matched.add(vram)
        previous = vram in matched
        if kind in CODE:
            if is_library(target, vram):
                continue
            r["code"] += size
            r["functions"] += 1
            if vram in matched:
                r["code_matched"] += size
                r["functions_matched"] += 1
            if vram in linked:
                r["code_linked"] += size
        elif kind in DATA | BSS:
            if vram in lib_data:
                continue
            r["data"] += size
            if vram in matched:
                r["data_matched"] += size
    return r


def pct(a: int, b: int) -> str:
    return f"{100 * a / b:7.3f}%" if b else "      -"


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--json", type=Path, help="write the report as JSON")
    ap.add_argument("--decompilationl", type=Path, help="write the report in decompilati.onl's format")
    ap.add_argument("--commit", help="the commit the report is for (decompilati.onl shows it as the last change)")
    ap.add_argument("--message", help="its subject line")
    args = ap.parse_args()
    reports = {name: report(name) for name in build.TARGETS}
    total = {k: sum(r[k] for r in reports.values()) for k in next(iter(reports.values()))}
    print(f"{'target':10} {'code':>22} {'functions':>22} {'data':>22}")
    for name, r in [*reports.items(), ("total", total)]:
        print(f"{name:10} {r['code_matched']:>8}/{r['code']:<8} {pct(r['code_matched'], r['code'])}"
              f" {r['functions_matched']:>6}/{r['functions']:<6} {pct(r['functions_matched'], r['functions'])}"
              f" {r['data_matched']:>7}/{r['data']:<8} {pct(r['data_matched'], r['data'])}")
    if args.json:
        args.json.write_text(json.dumps({"version": 1, "total": total, "targets": reports}, indent=2) + "\n")
    if args.decompilationl:
        args.decompilationl.write_text(json.dumps(decompilationl(reports, total, args.commit, args.message), indent=2) + "\n")


def decompilationl(reports: dict, total: dict, commit: str | None = None, message: str | None = None) -> dict:
    """https://decompilati.onl/docs/report-format: bytes of code and data, functions, an area per executable"""
    # code.linked: the code of the units the plain whole-object link reproduces (config/linked.yaml)
    with_linked = linked_units() is not None

    def numbers(r: dict) -> dict:
        return {
            "code": {"total": r["code"], "matching": r["code_matched"], "non_matching": 0,
                     **({"linked": r["code_linked"]} if with_linked else {})},
            "data": {"total": r["data"], "done": r["data_matched"]},
        }
    names = {name: build.TARGETS[name]["out"] for name in reports}
    return {
        **({"commit": commit} if commit else {}),
        **({"message": message.splitlines()[0]} if message else {}),
        "unit": "bytes",
        **numbers(total),
        "functions": {"total": total["functions"], "matching": total["functions_matched"]},
        "areas": [{"name": names[name], **numbers(r)} for name, r in reports.items()],
    }


if __name__ == "__main__":
    main()
