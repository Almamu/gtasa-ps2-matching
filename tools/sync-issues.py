#!/usr/bin/env python3
"""Keeps one GitHub issue per piece of work, so contributors can claim work by assigning themselves.

    python tools/sync-issues.py            # dry run: prints what it would create, update and close
    python tools/sync-issues.py --apply    # does it (needs `gh` logged in with write access to issues)

Work items:
  - every decompiled unit (config/units/<target>/...) with functions left to match: the functions its source
    defines (strong symbols, so not header inlines) that have an address in the game, plus its matched ones. It
    compiles every unit for that (build/sync-issues/), like tools/unit-report.py. Unnamed functions between two of
    a unit's own functions, with no other unit's function between them, are the unit's too;
  - the clusters listed in config/work-items.yaml: PS2-only code with no source file yet;
  - everything else no source file defines, in fixed windows of WINDOW bytes ("Unassigned code"): finding which
    file a function belongs to is work too.

Each issue carries a hidden marker (`<!-- work-item: <key> -->`) and the `work-item` label; the script finds its own
issues by them, updates their bodies when the numbers change and closes them when nothing is left (or the item is gone, e.g. a cluster removed from config/work-items.yaml). It never touches
assignees, comments or issues without the marker. Needs the repository and the build tools (no game): CI can run it
on pushes to main.
"""
import argparse
import importlib.util
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("progress", ROOT / "tools/unit-progress.py")
progress = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(progress)
build = progress.build

LABEL = "work-item"
MARKER = re.compile(r"<!-- work-item: (.+?) -->")
COLOURS = {LABEL: "0e8a16", "area": "c5def5", "target": "fbca04", "ps2-only": "d93f0b", "unassigned": "bfd4f2", "renderware": "5319e7", "toolchain": "5319e7", "sinit": "bfd4f2"}
MAX_LISTED = 40
WINDOW = 0x8000
NM = "mips64el-unknown-linux-gnuabi64-nm"


def gh(*args: str, input: str | None = None) -> str:
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True, input=input).stdout


def require_current_main() -> None:
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    main = subprocess.check_output(
        ["git", "ls-remote", "--exit-code", "origin", "refs/heads/main"], cwd=ROOT, text=True,
    ).split()[0]
    if head != main:
        print(f"Skipping work-item updates for {head}; main is now {main}.")
        sys.exit(0)


def area(src: str) -> str:
    """the label of a source file's area: src/Game/<Area>/..., lowercased"""
    parts = Path(src).parts
    return "area:" + (parts[2] if len(parts) > 3 and parts[1] == "Game" else parts[-2]).lower()


def target_functions(target: str) -> tuple[list[tuple[int, int]], dict[int, str], set[int]]:
    """the target's functions as (address, size), their best names, and the matched addresses"""
    t = build.TARGETS[target]
    addrs = build.symbol_addresses(t)
    names: dict[int, str] = {}
    for name, a in addrs.items():
        if a not in names or (names[a].startswith(("func_", "D_")) and not name.startswith(("func_", "D_"))):
            names[a] = name
    funcs = [(v, s) for v, s, k in progress.symbol_sizes(t) if k in progress.CODE and not progress.is_library(target, v)]
    return sorted(funcs), names, progress.matched_addresses(target, addrs)


def defined_functions(unit: dict) -> set[str]:
    """the functions a unit's source defines (strong symbols: header inlines are weak, and belong to every file that
    includes them)"""
    obj = ROOT / "build/sync-issues" / (unit["src"] + ".o")
    try:
        build.compile_unit(unit, obj, nonmatching=False)
    except Exception as e:  # a unit that doesn't compile: counted from its matched list only
        print(f"  {unit['src']}: doesn't compile ({e})", file=sys.stderr)
        return set()
    out = subprocess.run([NM, "--defined-only", str(obj)], capture_output=True, text=True, check=True).stdout
    return {f[2] for line in out.splitlines() if len(f := line.split()) == 3 and f[1] in "Tt"}


def describe(key: str, title: str, target: str, inside: list[tuple[int, int]], names, matched,
             extra: str = "") -> dict:
    lo, hi = min(a for a, _ in inside), max(a + s for a, s in inside)
    left = [(a, s) for a, s in inside if a not in matched]
    done = len(inside) - len(left)
    size = sum(s for _, s in inside)
    size_left = sum(s for _, s in left)
    lines = [f"<!-- work-item: {key} -->",
             f"**Target:** `{target}` · **Range:** `0x{lo:08X}`–`0x{hi:08X}`",
             f"**Matched:** {done}/{len(inside)} functions, {size - size_left}/{size} bytes",
             ""]
    if extra:
        lines += [extra, ""]
    if left:
        lines.append(f"**Left** (largest first{', the first ' + str(MAX_LISTED) if len(left) > MAX_LISTED else ''}):")
        lines.append("")
        for a, s in sorted(left, key=lambda x: -x[1])[:MAX_LISTED]:
            lines.append(f"- `{names.get(a, f'func_{a:08X}')}` @ `0x{a:08X}` ({s} bytes)")
        lines.append("")
    lines.append("Assign yourself before starting work. Claims lapse after 14 days without activity. "
                 "Commit and push your first code changes before opening a draft PR. See CONTRIBUTING.md.")
    return {"key": key, "title": title, "body": "\n".join(lines), "open": bool(left), "left": len(left),
            "labels": [LABEL]}


def work_items() -> list[dict]:
    import yaml
    from concurrent.futures import ThreadPoolExecutor
    items = []
    clusters_file = ROOT / "config/work-items.yaml"
    clusters = (yaml.safe_load(clusters_file.read_text()) or []) if clusters_file.exists() else []
    for target in build.TARGETS:
        units = build.units(target)
        if not units:
            continue
        funcs, names, matched = target_functions(target)
        addrs = build.symbol_addresses(build.TARGETS[target])
        sizes = dict(funcs)
        with ThreadPoolExecutor() as pool:
            defined = list(pool.map(defined_functions, units))
        # owners by name: the functions each unit's source defines; then the unnamed ones between two functions of the
        # same unit with nothing of another unit's between them (Metrowerks keeps a file's functions together)
        owner: dict[int, int] = {}
        for i, (unit, names_defined) in enumerate(zip(units, defined)):
            for s in names_defined:
                if addrs.get(s) in sizes:
                    owner.setdefault(addrs[s], i)
        prev_i, prev_k, gap = None, None, []
        for k, (a, _) in enumerate(funcs):
            if a in owner:
                if prev_i == owner[a]:
                    for b, _ in gap:
                        owner[b] = prev_i
                prev_i, gap = owner[a], []
            elif a in matched:  # another unit's placed copy: ends the run
                prev_i, gap = None, []
            else:
                gap.append(funcs[k])
        owned: set[int] = set(owner)
        for i, unit in enumerate(units):
            mine = {a for a, o in owner.items() if o == i}
            mine |= {addrs[s] for s in unit.get("matched") or [] if addrs.get(s) in sizes and addrs[s] not in owner}
            if not mine:
                continue
            owned |= mine
            rel = unit["src"].removeprefix("src/")
            item = describe(f"{target}:{rel}", rel + ("" if target == "main" else f" ({target})"), target,
                            sorted((a, sizes[a]) for a in mine), names, matched)
            item["labels"] += [area(unit["src"])] + ([] if target == "main" else [f"target:{target}"])
            items.append(item)
        for c in clusters:
            if c.get("target", "main") != target:
                continue
            inside = [(a, s) for a, s in funcs if int(c["start"]) <= a < int(c["end"])]
            owned |= {a for a, _ in inside}
            item = describe(f"{target}:cluster:{c['key']}", c["title"], target, inside, names, matched,
                            c.get("notes", "").strip())
            item["labels"] += (c.get("labels") or ["ps2-only"]) + ([] if target == "main" else [f"target:{target}"])
            items.append(item)
        # what no source file defines: one item per fixed WINDOW of addresses, so its key never changes
        windows: dict[int, list[tuple[int, int]]] = {}
        for a, size in funcs:
            if a not in owned:
                windows.setdefault(a // WINDOW * WINDOW, []).append((a, size))
        for lo, inside in sorted(windows.items()):
            item = describe(f"{target}:unowned:{lo:08X}",
                            f"Unassigned code ({target}) 0x{lo:08X}–0x{lo + WINDOW:08X}", target, inside, names,
                            matched, "No source file defines these yet: find which file they belong to (names, "
                            "callers, the files around them), or write them as new PS2 code.")
            item["labels"] += ["unassigned"] + ([] if target == "main" else [f"target:{target}"])
            items.append(item)
    return items


def existing() -> dict[str, dict]:
    out = {}
    raw = gh("issue", "list", "--label", LABEL, "--state", "all", "--limit", "2000", "--json", "number,title,body,state")
    for issue in json.loads(raw):
        if m := MARKER.search(issue["body"] or ""):
            out[m.group(1)] = issue
    return out


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--apply", action="store_true", help="create, update and close issues (default: dry run)")
    ap.add_argument("--offline", action="store_true", help="dry run without asking GitHub what exists")
    ap.add_argument("--delay", type=float, default=2.0, help="seconds between issue creations (GitHub's limits)")
    ap.add_argument("--only-current-main", action="store_true", help="skip writes if main no longer points at HEAD")
    args = ap.parse_args()
    if args.only_current_main:
        require_current_main()

    def write(*command: str, input: str | None = None) -> None:
        if args.only_current_main:
            require_current_main()
        gh(*command, input=input)

    items = work_items()
    have = {} if args.offline else existing()
    create = [i for i in items if i["open"] and i["key"] not in have]
    update = [i for i in items if i["key"] in have and have[i["key"]]["body"] != i["body"]]
    close = [i for i in items if not i["open"] and i["key"] in have and have[i["key"]]["state"] == "OPEN"]
    keys = {i["key"] for i in items}
    close += [{"key": k, "title": v["title"]} for k, v in have.items() if k not in keys and v["state"] == "OPEN"]
    reopen = [i for i in items if i["open"] and i["key"] in have and have[i["key"]]["state"] == "CLOSED"]
    print(f"{len(items)} work items ({sum(i['open'] for i in items)} open); "
          f"create {len(create)}, update {len(update)}, close {len(close)}, reopen {len(reopen)}")
    for i in create:
        print(f"  + {i['title']}  [{', '.join(i['labels'])}]  {i['left']} left")
    for i in close:
        print(f"  - #{have[i['key']]['number']} {i['title']}: nothing left")
    if not args.apply:
        return

    labels = {lb for i in items for lb in i["labels"]}
    present = {lb["name"] for lb in json.loads(gh("label", "list", "--limit", "500", "--json", "name"))}
    for lb in sorted(labels - present):
        colour = COLOURS.get(lb.split(":")[0], COLOURS["area"])
        write("label", "create", lb, "--color", colour)
    for i in create:
        issue_labels = sum((["--label", label] for label in i["labels"]), [])
        write("issue", "create", "--title", i["title"], "--body-file", "-", *issue_labels, input=i["body"])
        time.sleep(args.delay)
    for i in update:
        write("issue", "edit", str(have[i["key"]]["number"]), "--body-file", "-", input=i["body"])
    for i in reopen:
        write("issue", "reopen", str(have[i["key"]]["number"]))
    for i in close:
        write("issue", "close", str(have[i["key"]]["number"]), "--comment", "Everything in this range matches now.")


if __name__ == "__main__":
    sys.exit(main())
