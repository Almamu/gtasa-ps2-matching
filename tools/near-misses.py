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
_ps = importlib.util.spec_from_file_location("progress", ROOT / "tools/unit-progress.py")
_pm = importlib.util.module_from_spec(_ps)
_ps.loader.exec_module(_pm)
matched_addresses = _pm.matched_addresses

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
    ap.add_argument("--guess", action="store_true",
                    help="also place functions whose address isn't known: the closest code among the unmatched functions "
                         "in their file's range (the linker lays a file out in one piece), when clearly the closest")
    args = ap.parse_args()
    game = am.Game()
    matched = {s for u in build.units("main") for s in u.get("matched") or []}
    placed = matched_addresses("main", game.known)
    wanted = {str(Path(f).resolve().relative_to(ROOT)) for f in args.files}
    rows = []
    seen = set()
    by_addr = {a: n for n, a in game.known.items()}
    starts = sorted(game.starts)
    previous = {u["src"]: u.get("matched") or [] for u in build.units("main")}
    for obj in sorted((ROOT / "build/automatch").rglob("*.o")):
        # auto-match caches <source>.<sanitized flags>.o; the flags tag contains no dots.
        src = str(obj.relative_to(ROOT / "build/automatch")).rsplit(".", 2)[0]
        if wanted and src not in wanted:
            continue
        funcs, binding = am.functions(obj)
        free = []
        if args.guess:
            own = [game.known[n] for n in previous.get(src, ()) if n in game.known and binding.get(n) == "g"]
            if own:
                import bisect
                lo, hi = min(own) - am.LOCALITY, max(own) + am.LOCALITY
                free = [a for a in starts[bisect.bisect_left(starts, lo):bisect.bisect_right(starts, hi)]
                        if a not in placed and (a not in by_addr or am.AUTO_NAME.match(by_addr[a]))]
        for name, (words, _) in funcs.items():
            if name in matched or name in seen:
                continue
            if name not in game.known:
                if not free or binding.get(name) != "g":
                    continue
                words = am.trim(words)
                if len(words) < am.MIN_WORDS:
                    continue
                scored = []
                for a in free:
                    size = original_size(game, a)
                    if not size or abs(size - len(words)) > max(4, len(words) // 4):
                        continue
                    same = sum(1 for i, (w, m) in enumerate(words[:size]) if (game.word(a + 4 * i) ^ w) & m == 0)
                    scored.append((same / max(size, len(words)), same, size, a))
                scored.sort(reverse=True)
                if not scored or scored[0][0] < 0.5 or (len(scored) > 1 and scored[0][0] - scored[1][0] < 0.15):
                    continue
                score, same, size, addr = scored[0]
                seen.add(name)
                rows.append((score, same, size, len(words), name + "  [guess]", addr, src))
                continue
            addr = game.known[name]
            if addr in placed or addr not in game.starts:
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
