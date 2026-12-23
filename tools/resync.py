#!/usr/bin/env python3
"""Brings the generated state back in line with the sources after a merge or a rebase.

    python tools/resync.py               # during a merge/rebase with conflicts, or right after one
    python tools/resync.py --base REV    # what to compare with: sources changed since REV are matched again
    python tools/resync.py --no-build    # stop after auto-match (no split, no build)

What's generated (asm/, linker/, config/units/, the auto-match name files) is never resolved by hand:

1. Conflicts in generated files are resolved: asm/ and linker/ take either side (the split rewrites them), a unit's
   config takes both sides' matched symbols and constants (auto-match then recomputes it), the name files take
   both sides' lines. Conflicts anywhere else (sources, hand-written configs) are left to you: resolve those first.
2. The name files (config/symbol_addrs*.auto.txt, symbol_aliases*.auto.txt, symbol_addrs.overlay-refs.txt) are
   deduplicated and sorted, and contradictions are reported: one address with two names, one name at two addresses.
3. tools/auto-match.py runs again on the files whose source or unit config changed since the merge base (every
   unit's when a header changed), for main and for each overlay with such units.
4. `tools/build.py --split` regenerates asm/ and linker/ and builds every target (`--prune-stale` also deletes asm
   files no linker script lists any more).
5. The matched symbols are compared with both sides': any symbol either side matched that isn't matched now is
   reported as lost.

The regenerated files are staged (`--no-stage` leaves them), for you to review and commit.
"""
import argparse
import collections
import importlib.util
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location("build", ROOT / "tools/build.py")
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)

NAME_FILES = re.compile(r"config/(symbol_addrs(\.\w+)?\.auto\.txt|symbol_aliases(\.\w+)?\.auto\.txt|"
                        r"symbol_addrs\.overlay-refs\.txt)$")
ENTRY = re.compile(r"(\S+) = (0x[0-9A-Fa-f]+);")
AUTO_NAME = re.compile(r"(func|D|jtbl|vu)_[0-9A-F]+$")


def git(*args: str, check: bool = True) -> str:
    res = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    if check and res.returncode != 0:
        raise SystemExit(f"git {' '.join(args)}: {res.stderr.strip()}")
    return res.stdout


def rev(name: str) -> str | None:
    out = git("rev-parse", "--verify", "-q", name, check=False).strip()
    return out or None


def is_generated(path: str) -> bool:
    return path.startswith(("asm/", "linker/", "config/units/")) or bool(NAME_FILES.match(path))


def stage_text(stage: int, path: str) -> str | None:
    res = subprocess.run(["git", "show", f":{stage}:{path}"], cwd=ROOT, capture_output=True, text=True)
    return res.stdout if res.returncode == 0 else None


# -- the units at a commit

def units_at(commit: str) -> dict[tuple[str, str], dict]:
    """(target, src) -> unit, from config/units/ at a commit"""
    import yaml
    files = [p for p in git("ls-tree", "-r", "--name-only", commit, "config/units").splitlines() if p.endswith(".yaml")]
    if not files:
        return {}
    batch = subprocess.run(["git", "cat-file", "--batch"], cwd=ROOT, capture_output=True,
                           input="".join(f"{commit}:{p}\n" for p in files).encode(), check=True).stdout
    out, pos = {}, 0
    for p in files:
        header_end = batch.index(b"\n", pos)
        size = int(batch[pos:header_end].split()[2])
        body = batch[header_end + 1:header_end + 1 + size].decode()
        pos = header_end + 1 + size + 1
        unit = yaml.safe_load(body) or {}
        out[(p.split("/")[2], unit["src"])] = unit
    return out


def matched_set(units: dict) -> set[tuple[str, str]]:
    return {(t, s) for (t, _), u in units.items() for s in u.get("matched") or []}


def current_units() -> dict[tuple[str, str], dict]:
    return {(t, u["src"]): u for t in build.TARGETS for u in build.units(t)}


# -- conflicts

def merge_units(ours: dict, theirs: dict) -> dict:
    """both sides of a unit: auto-match recomputes it from the source, this only keeps what either side listed
    (variables listed by hand, which auto-match keeps)"""
    out = dict(ours)
    out["matched"] = sorted(set(ours.get("matched") or []) | set(theirs.get("matched") or []))
    for field in ("constants", "shared", "own"):
        merged = {**(theirs.get(field) or {}), **(ours.get(field) or {})}
        if merged:
            out[field] = merged
    for field in ("copies", "borrows"):
        merged = {}
        for side in (theirs, ours):
            for f, m in (side.get(field) or {}).items():
                merged.setdefault(f, {}).update(m)
        if merged:
            out[field] = merged
    return out


def resolve_conflicts() -> list[str]:
    """resolve the conflicts in generated files; the paths resolved"""
    import yaml
    conflicted = git("diff", "--name-only", "--diff-filter=U").splitlines()
    if not conflicted:
        return []
    others = [p for p in conflicted if not is_generated(p)]
    if others:
        raise SystemExit("resolve these conflicts first (they aren't generated):\n  " + "\n  ".join(others))
    done = []
    for path in conflicted:
        ours, theirs = stage_text(2, path), stage_text(3, path)
        target = ROOT / path
        if path.startswith(("asm/", "linker/")):
            # regenerated by the split: either side will do
            side = ours if ours is not None else theirs
        elif path.startswith("config/units/"):
            if ours is None or theirs is None:
                side = ours if ours is not None else theirs  # a unit one side deleted: auto-match decides
            else:
                side = build.dump_unit(merge_units(yaml.safe_load(ours) or {}, yaml.safe_load(theirs) or {}))
        else:
            # a name file: both sides' lines (normalized below)
            lines = (ours or "").splitlines() + (theirs or "").splitlines()
            side = "\n".join(dict.fromkeys(lines)) + "\n"
        if side is None:
            git("rm", "-q", "--", path)
        else:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(side)
            git("add", "--", path)
        done.append(path)
    return done


# -- name files

def normalize_names() -> list[str]:
    """deduplicate and sort the generated name files; the contradictions found"""
    problems = []
    for path in sorted((ROOT / "config").glob("*.txt")):
        rel = str(path.relative_to(ROOT))
        if not NAME_FILES.match(rel):
            continue
        lines = path.read_text().splitlines()
        head = [l for l in lines if l.startswith("//")]
        entries = {}
        for l in lines:
            if l.startswith("//") or not l.strip():
                continue
            m = ENTRY.match(l)
            if not m:
                problems.append(f"{rel}: not an entry: {l}")
                continue
            entries[l] = (int(m.group(2), 16), m.group(1))
        by_name, by_addr = collections.defaultdict(set), collections.defaultdict(set)
        for a, n in entries.values():
            by_name[n].add(a)
            by_addr[a].add(n)
        problems += [f"{rel}: {n} at " + ", ".join(f"0x{a:08X}" for a in sorted(addrs))
                     for n, addrs in by_name.items() if len(addrs) > 1]
        if "aliases" not in path.name:  # (folded functions: several names at one address is the point)
            problems += [f"{rel}: 0x{a:08X} named " + ", ".join(sorted(ns)) for a, ns in by_addr.items() if len(ns) > 1]
        body = sorted(entries, key=lambda l: entries[l])
        text = "\n".join(head + body) + "\n"
        if text != path.read_text():
            path.write_text(text)
    # and across each target's symbol files (the hand-written ones too): one name, one address; and one real name an
    # address (a func_/D_ name next to a real one is what auto-match leaves; folded functions' aliases are apart)
    for name, t in build.TARGETS.items():
        paths = build.load_yaml(t["yaml"])["options"]["symbol_addrs_path"]
        files = [ROOT / p for p in ([paths] if isinstance(paths, str) else paths)] + [t["aliases"]]
        seen: dict[str, tuple[int, str]] = {}
        named: dict[int, tuple[str, str]] = {}
        for f in files:
            for l in f.read_text().splitlines() if f.exists() else []:
                if m := re.match(r"\s*(\S+)\s*=\s*(0x[0-9A-Fa-f]+)\s*;", l):
                    n, a = m.group(1), int(m.group(2), 16)
                    if n in seen and seen[n][0] != a:
                        problems.append(f"[{name}] {n}: 0x{seen[n][0]:08X} ({seen[n][1]}) and 0x{a:08X} ({f.name})")
                    seen.setdefault(n, (a, f.name))
                    if f != t["aliases"] and not AUTO_NAME.match(n):
                        if a in named and named[a][0] != n:
                            problems.append(f"[{name}] 0x{a:08X}: {named[a][0]} ({named[a][1]}) and {n} ({f.name})")
                        named.setdefault(a, (n, f.name))
    return problems


# -- regenerating

def run(cmd: list[str]) -> int:
    print("$ " + " ".join(cmd), flush=True)
    return subprocess.run(cmd, cwd=ROOT).returncode


def remove_stale_asm() -> int:
    """asm files the split no longer makes (a symbol renamed or matched on one side): the linker script lists
    every file splat makes"""
    n = 0
    for name, t in build.TARGETS.items():
        script = (t["linker"] / t["ld"]).read_text()
        listed = set(re.findall(r"build/(asm/\S+?\.s)\.o\(", script))
        for f in t["asm"].rglob("*.s"):
            rel = str(f.relative_to(ROOT))
            if rel not in listed and "/headers/" not in rel:
                f.unlink()
                n += 1
    return n


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", help="the commit the sources are compared with (default: the merge base of the two "
                                   "sides of the merge or rebase in progress or just done)")
    ap.add_argument("--no-build", action="store_true", help="stop after auto-match")
    ap.add_argument("--no-stage", action="store_true", help="don't stage the regenerated files")
    ap.add_argument("--prune-stale", action="store_true",
                    help="also delete asm files no linker script lists (left behind by earlier splits: a renamed "
                         "symbol's old file). Off by default: the tree has such files from before")
    args = ap.parse_args()

    # the two sides: a merge or rebase in progress, or the merge (or rebase: ORIG_HEAD) just done
    ours, theirs = rev("HEAD"), None
    for head in ("MERGE_HEAD", "REBASE_HEAD", "CHERRY_PICK_HEAD"):
        if theirs := rev(head):
            break
    if theirs is None and (second := rev("HEAD^2")):
        ours, theirs = rev("HEAD^1"), second
    if theirs is None and not args.base:
        theirs = rev("ORIG_HEAD")
    base = args.base or (git("merge-base", ours, theirs).strip() if theirs else None)
    if not base:
        raise SystemExit("no merge or rebase to resync: pass --base REV")
    sides = {"ours": ours, **({"theirs": theirs} if theirs else {})}
    print(f"base {base[:12]}; " + ", ".join(f"{k} {v[:12]}" for k, v in sides.items()))
    before = {k: matched_set(units_at(v)) for k, v in sides.items()}

    if resolved := resolve_conflicts():
        print(f"resolved {len(resolved)} conflicted generated file(s) (regenerated below)")
    problems = normalize_names()

    # what to match again: the files whose source or unit config changed since the base
    changed = set(git("diff", "--name-only", base, "--", "src", "include", "config/units").splitlines())
    changed |= set(git("ls-files", "--others", "--exclude-standard", "--", "src", "config/units").splitlines())
    # (the VU sources, src/**/*.dsm, aren't auto-matched: their units list their chains, tools/vu-disasm.py)
    headers = any(not p.startswith("config/") and not p.endswith((".cpp", ".c", ".dsm")) for p in changed)
    units_now = current_units()
    todo: dict[str, set[str]] = {t: set() for t in build.TARGETS}
    for (t, src), u in units_now.items():
        if u.get("compiler") == build.VU_ASSEMBLER:
            continue
        if headers or src in changed or str(build.unit_path(t, src).relative_to(ROOT)) in changed:
            todo[t].add(src)
    for p in changed:
        if p.startswith("config/units/"):
            t = p.split("/")[2]
            rest = p.split("/", 3)[3][:-len(".yaml")]
            src = rest if rest.startswith("deps/") else "src/" + rest
            if t in todo and (ROOT / src).exists() and not src.endswith(".dsm"):
                todo[t].add(src)
        elif p.endswith(".cpp") and (ROOT / p).exists() and not p.endswith("_overlay.cpp"):
            todo["main"].add(p)

    failed = False
    py = sys.executable
    if todo["main"]:
        failed |= run([py, "tools/auto-match.py", *sorted(todo["main"])]) != 0
    if any(todo[t] for t in todo if t != "main"):
        # the overlays take main's names from its last build
        if args.no_build or run([py, "tools/build.py", "--split", "main"]) != 0:
            print("main doesn't build: the overlays' auto-match needs its symbols")
            failed = True
        else:
            for t, srcs in todo.items():
                if t != "main" and srcs:
                    failed |= run([py, "tools/auto-match.py", "--target", t, *sorted(srcs)]) != 0
    problems += normalize_names()

    built = None
    if not args.no_build:
        built = run([py, "tools/build.py", "--split"]) == 0
        if built and args.prune_stale and (n := remove_stale_asm()):
            print(f"removed {n} asm file(s) the split no longer makes")
    if not args.no_stage:
        git("add", "-A", "--", "asm", "linker", "config/units", *[str(p.relative_to(ROOT))
            for p in (ROOT / "config").glob("*.txt") if NAME_FILES.match(str(p.relative_to(ROOT)))])

    after = matched_set(current_units())
    print()
    for side, syms in before.items():
        lost = sorted(syms - after)
        print(f"{side}: {len(syms)} matched symbols, {len(lost)} not matched now")
        for t, s in lost[:50]:
            print(f"  LOST [{t}] {s}")
        failed |= bool(lost)
    gained = after - set().union(*before.values())
    print(f"now: {len(after)} matched symbols ({len(gained)} neither side had)")
    for p in sorted(set(problems)):
        print(f"  CONTRADICTION {p}")
    if built is not None:
        print("build: " + ("OK (every target matches)" if built else "FAILED (see above)"))
    sys.exit(1 if failed or problems or built is False else 0)


if __name__ == "__main__":
    main()
