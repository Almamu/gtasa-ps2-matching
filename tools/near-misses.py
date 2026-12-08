#!/usr/bin/env python3
"""Functions whose address is known (config/symbol_addrs*.txt names it: matched code calls it, say) but whose
compiled code doesn't match yet, closest first: the candidates for a small change to the PC source.

    python tools/near-misses.py [--limit N] [files]

Reads the objects tools/auto-match.py compiled (build/automatch/), so run that first. For each function it
prints how many of the original's instructions match (relocated fields masked, aligned from the start) and the
size difference.
"""
import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import importlib.util  # noqa: E402

spec = importlib.util.spec_from_file_location("auto_match", ROOT / "tools/auto-match.py")
am = importlib.util.module_from_spec(spec)
spec.loader.exec_module(am)
build = am.build


def original_size(game, addr: int) -> int:
    nxt = game.next_start.get(addr)
    words = (nxt - addr) // 4 if nxt else 0
    while words and game.word(addr + 4 * (words - 1)) == 0:
        words -= 1
    return words


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*")
    ap.add_argument("--limit", type=int, default=50)
    args = ap.parse_args()
    game = am.Game()
    matched = {s for u in build.units("main") for s in u.get("matched") or []}
    wanted = {str(Path(f).resolve().relative_to(ROOT)) for f in args.files}
    rows = []
    seen = set()
    for obj in sorted((ROOT / "build/automatch").rglob("*.o")):
        src = str(obj.relative_to(ROOT / "build/automatch")).rsplit(".cpp.", 1)[0] + ".cpp"
        if wanted and src not in wanted:
            continue
        funcs, _ = am.functions(obj)
        for name, (words, _) in funcs.items():
            if name in matched or name in seen or name not in game.known:
                continue
            addr = game.known[name]
            if addr not in game.starts:
                continue
            words = am.trim(words)
            size = original_size(game, addr)
            if not words or not size:
                continue
            same = sum(1 for i, (w, m) in enumerate(words[:size]) if (game.word(addr + 4 * i) ^ w) & m == 0)
            seen.add(name)
            rows.append((same / max(size, len(words)), same, size, len(words), name, addr, src))
    rows.sort(key=lambda r: (-r[0], -r[2]))
    for score, same, size, ours, name, addr, src in rows[:args.limit]:
        print(f"{score:6.1%}  {same:4}/{size:<4} ours {ours:<4} 0x{addr:08X} {name}  ({src})")
    print(f"{len(rows)} named functions not matching")


if __name__ == "__main__":
    main()
