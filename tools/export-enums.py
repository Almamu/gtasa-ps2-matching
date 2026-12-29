#!/usr/bin/env python3
"""Writes every enum and integer #define in src/'s headers, with its value, for other tools (gtasamf's game values).

usage: export-enums.py [-o <file>]

One line per enumerator, tab-separated, after a header line that says where it came from:

    # enums gtasa-ps2-matching, ps2, revision <git rev-parse HEAD>[-dirty]
    <enum>	<enumerator>	<value>	<header>	<origin>

<enum> is the enum's name, scoped by its classes and namespaces (CPed::ePedState is `CPed::ePedState`); an anonymous
enum is `@` and its first enumerator (`@RADAR_SPRITE_NONE`), wherever it is; a #define is `#` and its name, with the
name again as the enumerator. <value> is decimal: implicit increments and expressions are worked out (other
enumerators and #defines by name, casts dropped). <header> is the path under src/. <origin> is `invented` where the
line says "name invented" (or PC's `// real name unknown`, kept from PC's sources), else `original`. Enums are in header path order, enumerators in source order.

Only what can be worked out is written: a #define whose value isn't an integer constant (a float, a string, a macro
with arguments) is left out, and an enumerator whose value can't be worked out is reported on stderr with its enum
(the enum's later implicit values are then unknown too and left out). Headers only: an enum in a .cpp is the unit's own.
The same format comes out of gtasa-windows-matching's and gtasa-android-matching's tools/export-enums.py, so the
builds can be compared name by name.
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
PROJECT, BUILD = "gtasa-ps2-matching", "ps2"
MARKERS = ("name invented", "real name unknown")  # its own, and the one it kept from PC's sources

IDENT = re.compile(r"[A-Za-z_]\w*")
ENUM_RE = re.compile(r"\benum\s+(?:class\s+|struct\s+)?(\w+)?\s*(?::\s*[\w\s:]+?)?\s*\{")
DEFINE_RE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)[ \t]+(.+?)[ \t]*$", re.M)
SCOPE_RE = re.compile(r"\b(class|struct|union|namespace)\s+(?:__declspec\([^)]*\)\s+)?(\w+)[^;{}()]*$")
NUMBER_RE = re.compile(r"\b(0[xX][0-9A-Fa-f]+|\d+)[uUlL]*\b")
CAST_RE = re.compile(r"\(\s*(?:unsigned\s+|signed\s+)?(?:int|char|short|long|int8|int16|int32|uint8|uint16|uint32|"
                     r"int8_t|int16_t|int32_t|uint8_t|uint16_t|uint32_t|bool)\s*\)")


def revision():
    def git(*args):
        return subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True, check=True).stdout.strip()
    rev = git("rev-parse", "HEAD")
    return rev + ("-dirty" if git("status", "--porcelain", "--untracked-files=no") else "")


def strip_comments(text):
    """The text with comments and string/char literals blanked (same length, newlines kept), and the set of line
    numbers (1-based) whose comment carries the marker."""
    out, marked, i, n, line = [], set(), 0, len(text), 1
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            if any(mk in text[i:j] for mk in MARKERS):
                marked.add(line)
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            chunk = text[i:j]
            if any(mk in chunk for mk in MARKERS):
                marked.add(line)
            out.append("".join(ch if ch == "\n" else " " for ch in chunk))
            line += chunk.count("\n")
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            lit = text[i:j + 1]
            if c == "'" and len(lit) >= 3:  # keep char constants: 'A' is a value
                out.append(lit)
            else:
                out.append(c + " " * (len(lit) - 2) + (c if len(lit) > 1 else ""))
            i = j + 1
        else:
            if c == "\n":
                line += 1
            out.append(c)
            i += 1
    return "".join(out), marked


def scopes_at(text, positions):
    """The class/namespace scope (a list of names) at each position, by following braces."""
    stack, result, wanted, k, start = [], {}, sorted(positions), 0, 0
    for i, c in enumerate(text):
        while k < len(wanted) and wanted[k] <= i:
            result[wanted[k]] = [s for s in stack if s]
            k += 1
        if c == "{":
            m = SCOPE_RE.search(text[start:i])
            stack.append(m.group(2) if m else None)
            start = i + 1
        elif c == "}":
            if stack:
                stack.pop()
            start = i + 1
        elif c == ";":
            start = i + 1
    while k < len(wanted):
        result[wanted[k]] = [s for s in stack if s]
        k += 1
    return result


def split_items(body):
    items, depth, cur = [], 0, []
    for c in body:
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        if c == "," and depth == 0:
            items.append("".join(cur))
            cur = []
        else:
            cur.append(c)
    items.append("".join(cur))
    return items


def c_int(literal):
    """A C integer literal's value: hex, octal (a leading 0 and only octal digits), or decimal."""
    if literal[:2] in ("0x", "0X"):
        return int(literal, 16)
    if len(literal) > 1 and literal[0] == "0" and re.fullmatch(r"[0-7]+", literal):
        return int(literal, 8)
    return int(literal)


def evaluate(expr, env):
    """The integer value of a C constant expression, or None."""
    e = CAST_RE.sub(" ", expr.strip())
    e = re.sub(r"'(\\?.)'", lambda m: str(ord(m.group(1)[-1]) if m.group(1)[0] != "\\" else
                                         {"n": 10, "t": 9, "0": 0, "\\": 92, "'": 39}.get(m.group(1)[1], None)), e)
    e = NUMBER_RE.sub(lambda m: str(c_int(m.group(1))), e)
    if re.search(r"[^\w\s()+\-*/%<>&|^~]", e) or "sizeof" in e:
        return None
    names = {}
    for name in set(IDENT.findall(e)):
        if name not in env or env[name] is None:
            return None
        names[name] = env[name]
    e = e.replace("/", "//")
    try:
        v = eval(e, {"__builtins__": {}}, names)  # only digits, operators and resolved names are left
    except Exception:
        return None
    if not isinstance(v, int):
        return None
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


def collect():
    """(defines, enums): defines {name: (expr, header, invented)}; enums [(key, header, [(name, expr|None,
    invented)])] in header order."""
    defines, enums = {}, []
    headers = []
    for dp, dn, fn in os.walk(SRC):
        dn.sort()
        for f in sorted(fn):
            if f.endswith((".h", ".hpp")):
                headers.append(os.path.join(dp, f))
    headers.sort(key=lambda p: os.path.relpath(p, SRC).replace(os.sep, "/"))
    for path in headers:
        rel = os.path.relpath(path, SRC).replace(os.sep, "/")
        with open(path, encoding="utf-8", errors="replace") as fh:
            raw = fh.read()
        text, marked = strip_comments(raw)
        for m in DEFINE_RE.finditer(text):
            name, value = m.group(1), m.group(2)
            if text[m.end(1):m.end(1) + 1] == "(":  # a macro with arguments
                continue
            line = text.count("\n", 0, m.start(1)) + 1
            defines.setdefault(name, (value, rel, line in marked))
        found = list(ENUM_RE.finditer(text))
        scopes = scopes_at(text, [m.start() for m in found])
        for m in found:
            close = text.find("}", m.end())
            if close < 0:
                continue
            body_start = m.end()
            body = text[body_start:close]
            # preprocessor lines inside an enum (#if 0 blocks are rare; they're kept as written)
            body = re.sub(r"^[ \t]*#.*$", lambda x: " " * len(x.group(0)), body, flags=re.M)
            items, offset = [], body_start
            for item in split_items(body):
                stripped = item.strip()
                if stripped:
                    nm = IDENT.match(stripped)
                    if nm:
                        name = nm.group(0)
                        rest = stripped[nm.end():].strip()
                        expr = rest[1:].strip() if rest.startswith("=") else None
                        line = text.count("\n", 0, offset + item.index(stripped)) + 1
                        items.append((name, expr, line in marked))
                offset += len(item) + 1
            if not items:
                continue
            if m.group(1):
                key = "::".join(scopes[m.start()] + [m.group(1)])
            else:
                key = "@" + items[0][0]
            enums.append((key, rel, items))
    return defines, enums


def resolve(defines, enums):
    """Work out every value; returns ({define: value}, [(key, header, [(name, value, invented)])], problems)."""
    env = {}
    pending = dict(defines)
    values = [[None] * len(items) for _, _, items in enums]
    changed = True
    while changed:
        changed = False
        for name, (expr, _, _) in list(pending.items()):
            v = evaluate(expr, env)
            if v is not None:
                env[name] = v
                del pending[name]
                changed = True
        for ei, (_, _, items) in enumerate(enums):
            prev = -1
            for ii, (name, expr, _) in enumerate(items):
                if values[ei][ii] is None:
                    v = evaluate(expr, env) if expr is not None else (prev + 1 if prev is not None else None)
                    if v is not None:
                        values[ei][ii] = v
                        env.setdefault(name, v)
                        changed = True
                prev = values[ei][ii]
    problems = []
    out = []
    for ei, (key, rel, items) in enumerate(enums):
        rows = []
        for ii, (name, expr, inv) in enumerate(items):
            if values[ei][ii] is None:
                problems.append(f"{rel}: {key}: {name} = {expr if expr is not None else '(implicit)'}")
            else:
                rows.append((name, values[ei][ii], inv))
        out.append((key, rel, rows))
    return {n: env[n] for n in defines if n in env}, out, problems


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("-o", "--output", help="file to write (default: stdout)")
    args = ap.parse_args()
    defines, enums = collect()
    define_values, enum_rows, problems = resolve(defines, enums)
    lines = [f"# enums {PROJECT}, {BUILD}, revision {revision()}"]
    # enums and defines together, by header
    by_header = {}
    for key, rel, rows in enum_rows:
        by_header.setdefault(rel, []).extend(f"{key}\t{n}\t{v}\t{rel}\t{'invented' if inv else 'original'}"
                                             for n, v, inv in rows)
    for name, v in define_values.items():
        _, rel, inv = defines[name]
        by_header.setdefault(rel, []).append(f"#{name}\t{name}\t{v}\t{rel}\t{'invented' if inv else 'original'}")
    for rel in sorted(by_header):
        lines.extend(by_header[rel])
    text = "\n".join(lines) + "\n"
    if args.output:
        with open(args.output, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(text)
    else:
        sys.stdout.write(text)
    for p in problems:
        print(f"export-enums.py: can't work out {p}", file=sys.stderr)
    print(f"export-enums.py: {sum(len(r) for _, _, r in enum_rows)} enumerators in {len(enum_rows)} enums, "
          f"{len(define_values)} defines; {len(problems)} left out", file=sys.stderr)


if __name__ == "__main__":
    main()
