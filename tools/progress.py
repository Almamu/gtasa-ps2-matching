#!/usr/bin/env python3
"""Decompilation progress, from the make build: how much of each executable's code and data the game's sources
build.

    make elf && python tools/progress.py      # summary
    python tools/progress.py --json out.json  # also write the numbers as JSON
    python tools/progress.py --decompilationl report.json   # decompilati.onl's format (POST /api/v1/progress)

It reads `make elf`'s link map (build/elf/SLES_525.41.elf.xMAP) and the link's object lists (link/objects.mk). Each
byte of an executable belongs to the map entry at or before it (a function, a variable, the literal pool; the
alignment padding after one is its own), and so to that entry's object:

- a game source (obj/src/...): counted. .text and .init (the static initializers) are code, everything else data,
  .bss included; the VU microcode (.vutext, from the .dsm sources) is data, as it was before the make build.
- a library (an SDK archive's member, crt0, the Metrowerks runtime's sources under deps/): not counted, as before:
  the libraries linked as shipped aren't decompilation work.
- the linker's own (the MWo3 header, the exception index and overlay address table): not counted.

`make check` reproduces every shipped file byte for byte from the sources and the SDK archives, so all the counted
code is matching and linked. Data is done but for what the sources only reach through link/absolute.s: a name the
link sets to an address inside another variable instead of a source defining it (gPDSPipelineRegistry, inside
PS2PDSRegistry.cpp's gPDSPluginGlobals) is the bytes up to the next entry, counted as not done. Its names at 0
(references from the PC code the link strips) are no bytes of the game, and only listed.
"""
import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import linkmap  # noqa: E402

KEYS = ("code", "code_matched", "functions", "functions_matched", "data", "data_done",
        "library_code", "library_data", "linker")


def reports(xmap: Path = linkmap.XMAP) -> tuple[dict[str, dict], dict]:
    lm = linkmap.read_xmap(xmap)
    entries, extents = lm.entries, lm.extents
    cats = linkmap.categories()
    absolute = linkmap.absolute_names()
    out, extra = {}, {"absolute_data": [], "absolute_zero": sorted(n for n, a in absolute.items() if a == 0)}
    for g in linkmap.TARGETS:
        r = dict.fromkeys(KEYS, 0)
        start, end = extents[g]
        owned = linkmap.spans(entries[g], end)
        for e, n in owned:
            cat = cats.get(e.obj)
            if cat is None:
                raise SystemExit(f"{e.obj} ({e.name} at {e.address:#x}) is in the link map but not in link/objects.mk")
            code = e.section in linkmap.CODE_SECTIONS
            if cat == "game":
                r["code" if code else "data"] += n
            elif cat == "library":
                r["library_code" if code else "library_data"] += n
        # functions: the game's named code, one per address
        funcs = {e.address for e in entries[g] if e.section in linkmap.CODE_SECTIONS and e.size
                 and not linkmap.is_label(e) and cats.get(e.obj) == "game"}
        r["functions"] = r["functions_matched"] = len(funcs)
        r["code_matched"] = r["code"]
        r["data_done"] = r["data"]
        # data the sources only reach by an absolute name: the bytes from its address to the next entry's
        for name, a in absolute.items():
            if a == 0 or not start <= a < end:
                continue
            owner = max((s for s in owned if s[0].address <= a), key=lambda s: s[0].address, default=None)
            if owner is None or cats.get(owner[0].obj) != "game" or owner[0].section in linkmap.CODE_SECTIONS:
                continue
            nxt = min((e.address for e in entries[g] if e.address > a), default=end)
            r["data_done"] -= nxt - a
            extra["absolute_data"].append({"target": g, "name": name, "address": a, "size": nxt - a,
                                           "in": f"{owner[0].name} ({owner[0].obj})"})
        # the rest is the linker's: an overlay's MWo3 header, the LCF's alignment between sections
        r["linker"] = end - start - sum(r[k] for k in ("code", "data", "library_code", "library_data"))
        assert r["linker"] >= 0, g
        out[g] = r
    return out, extra


def pct(a: int, b: int) -> str:
    return f"{100 * a / b:7.3f}%" if b else "      -"


def decompilationl(reps: dict, total: dict, commit: str | None = None, message: str | None = None) -> dict:
    """https://decompilati.onl/docs/report-format: bytes of code and data, functions, an area per executable"""
    def numbers(r: dict) -> dict:
        return {
            "code": {"total": r["code"], "matching": r["code_matched"], "non_matching": 0,
                     "linked": r["code_matched"]},
            "data": {"total": r["data"], "done": r["data_done"]},
        }
    return {
        **({"commit": commit} if commit else {}),
        **({"message": message.splitlines()[0]} if message else {}),
        "unit": "bytes",
        **numbers(total),
        "functions": {"total": total["functions"], "matching": total["functions_matched"]},
        "areas": [{"name": linkmap.TARGETS[g], **numbers(r)} for g, r in reps.items()],
    }


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--xmap", type=Path, default=linkmap.XMAP, help="the link map (default: make elf's)")
    ap.add_argument("--json", type=Path, help="write the numbers as JSON")
    ap.add_argument("--decompilationl", type=Path, help="write the report in decompilati.onl's format")
    ap.add_argument("--commit", help="the commit the report is for (decompilati.onl shows it as the last change)")
    ap.add_argument("--message", help="its subject line")
    args = ap.parse_args()
    reps, extra = reports(args.xmap)
    total = {k: sum(r[k] for r in reps.values()) for k in KEYS}
    print(f"{'target':12} {'code':>24} {'functions':>22} {'data':>24} {'library code':>13} {'library data':>13}")
    for g, r in [*reps.items(), ("total", total)]:
        print(f"{linkmap.TARGETS.get(g, g):12} {r['code_matched']:>8}/{r['code']:<8} {pct(r['code_matched'], r['code'])}"
              f" {r['functions_matched']:>6}/{r['functions']:<6} {pct(r['functions_matched'], r['functions'])}"
              f" {r['data_done']:>8}/{r['data']:<8} {pct(r['data_done'], r['data'])}"
              f" {r['library_code']:>13} {r['library_data']:>13}")
    for a in extra["absolute_data"]:
        print(f"not done: {a['size']} bytes at {a['address']:#x} in {a['target']}, named {a['name']} only by"
              f" link/absolute.s (inside {a['in']})")
    print(f"link/absolute.s also sets {len(extra['absolute_zero'])} names to 0 (only code the link strips refers"
          " to them; no bytes)")
    if args.json:
        args.json.write_text(json.dumps({"version": 2, "total": total, "targets": reps, **extra}, indent=2) + "\n")
    if args.decompilationl:
        args.decompilationl.write_text(
            json.dumps(decompilationl(reps, total, args.commit, args.message), indent=2) + "\n")


if __name__ == "__main__":
    main()
