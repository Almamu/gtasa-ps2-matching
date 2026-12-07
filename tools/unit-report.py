#!/usr/bin/env python3
"""Compares every function of every decompiled unit (config/units.yaml) with the original, like objdiff.

    python tools/unit-report.py [main] [--diff NAME]

Compiles each unit as the matching build does, and scores each function that has an address in
config/symbol_addrs.txt against the original bytes, relocated fields masked. Functions already listed as matched
are marked so; MATCH on one that isn't means it can be added to the unit's `matched` list.
"""
import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import importlib.util  # noqa: E402

from elfinfo import load_image  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("build", ROOT / "tools/build.py")
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)
_spec = importlib.util.spec_from_file_location("try_compilers", ROOT / "tools/try-compilers.py")
tc = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(tc)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("target", nargs="?", default="main")
    ap.add_argument("--diff", help="print this function next to the original")
    args = ap.parse_args()

    t = build.TARGETS[args.target]
    image = load_image(str(t["original"]))
    addrs = build.symbol_addresses(t)
    total = matching = 0
    if True:
        for unit in build.units(args.target):
            obj = ROOT / "build/report" / (unit["src"] + ".o")
            build.compile_unit(unit, obj, nonmatching=False)
            funcs = tc.functions(obj)
            matched = set(unit.get("matched") or [])
            print(unit["src"])
            for name, words in funcs.items():
                if name not in addrs:
                    print(f"  {'':10} {name}: no address")
                    continue
                same, n = tc.score(words, image, addrs[name])
                total += 1
                matching += same == n
                state = "matched" if name in matched else ("MATCH" if same == n else f"{same}/{n}")
                print(f"  {state:>10} {name} @ 0x{addrs[name]:08X}")
                if args.diff == name:
                    tc.print_diff(name, words, image, addrs[name])
    print(f"{matching}/{total} functions byte-identical")


if __name__ == "__main__":
    main()
