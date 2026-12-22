"""The game's register for each pseudo, and the refs that would give them.

game_registers() compiles the unit once more with `-dp` (each assembler line annotated with its RTL insn's uid) and
assembles it with a listing, so each word of our code is tied to the insn of the `.lreg` it comes from. Our words
and the game's (read from the original executable at the function's address) are aligned by mnemonic, and for each
pair of aligned instructions each register operand votes: the pseudo the `.lreg` insn mentions that the dump put in
our register (when only one does, and no hard register of the RTL is that register too) gets the game's register
in that place. A pseudo's game register is its most voted one.

search_refs() then looks for --refs changes that make the global replay give those registers: one pseudo's refs at a
time (only the values that move it to another place in allocno_compare's order, up to six places away), greedily, as
long as more pseudos come out as the game has them. local_suggestions() tries each local pseudo's refs in its block
and reports the best single change per block.
"""
import re
import struct
import subprocess
from collections import Counter, defaultdict
from difflib import SequenceMatcher
from pathlib import Path

from . import dumps, rtl, global_alloc, local_alloc
from .rtl import head, reg_name

REGISTER_NUMBERS = {rtl.reg_name(i): i for i in range(rtl.LAST_FPR + 1)}
REGISTER_NUMBERS['s8'] = 30


def listing(unit, source=None, compiler=None, extra=()):
    """compile with -dp and the dump flags, assemble with a listing; returns (funcs from the dumps,
    {function: [(word, uid or None)]})"""
    out_dir = dumps.DEFAULT_DUMP_DIR / unit.target / unit.src
    lreg, greg = dumps.compile_dumps(unit, out_dir=out_dir, source=source, compiler=compiler,
                                     extra=[*extra, '-dp'])
    src = (dumps.ROOT / (source or unit.src)).resolve()
    asm = out_dir / (src.name + '.s')
    import mwobj  # tools/ is on the path (dumps imports build from there)
    text, small = mwobj.gcc_small_data_asm(asm.read_text(encoding='latin-1'))
    if small is not None:
        asm.write_text(text, encoding='latin-1')
    command = dumps.build.ee_gcc_command(compiler or unit.compiler, dumps.ROOT)
    lst = out_dir / (src.name + '.lst')
    # Six-word 64-bit constants exceed GNU as's default four continuation rows.
    listing_flags = f'-Wa,-al={lst},--listing-cont-lines=100'
    proc = subprocess.run([*command, '-c', *unit.flags, str(asm), listing_flags, '-o', str(out_dir / 'l.o')],
                          cwd=out_dir, capture_output=True, text=True)
    if proc.returncode:
        raise RuntimeError(f'{unit.src}: assembling the listing failed\n{proc.stderr}')
    return rtl.load_unit_dumps(lreg, greg, compiler or unit.compiler), parse_listing(lst.read_text(errors='replace'))


LINE = re.compile(r'^\s*\d+\s+([0-9a-f]{4}) ([0-9A-F]{8,})\s+(.*)$')
# GNU as normally omits the address on continuation rows; accept either format.
CONT = re.compile(r'^\s*\d*\s+(?:[0-9a-f]{4} )?([0-9A-F]{8,})\s*$')
LABEL = re.compile(r'^\s*\d+\s+([A-Za-z_][\w.$]*):\s*$')
END = re.compile(r'^\s*\d+\s+\.end\s+(\S+)')
SECTION = re.compile(r'^\s*\d+\s+\.(?:section\s+([^,\s]+)|(text|rdata|rodata|data|sdata|bss|sbss))\b')


def parse_listing(text):
    funcs, cur, words, uid = {}, None, None, None
    in_text = True
    for line in text.splitlines():
        m = SECTION.match(line)
        if m:
            section = m.group(1) or '.' + m.group(2)
            in_text = section == '.text' or section.startswith('.text.')
            continue
        m = END.match(line)
        if m and cur:
            funcs[cur] = words
            cur = None
            continue
        # Switch tables are emitted between a function's label and .end, with
        # a temporary move to .rdata. Keep the function, but not those words.
        if not in_text:
            continue
        m = LABEL.match(line)
        if m and not m.group(1).startswith('$'):
            cur, words, uid = m.group(1), [], None
            continue
        if cur is None:
            continue
        m = LINE.match(line)
        if m:
            u = re.search(r'#\s+(\d+)\s+\S', m.group(3))
            uid = int(u.group(1)) if u else None
            data = m.group(2)
        else:
            m = CONT.match(line)
            if not m:
                continue
            data = m.group(1)
        for k in range(0, len(data) - 7, 8):
            words.append((struct.unpack('<I', bytes.fromhex(data[k:k + 8]))[0], uid))
    return funcs


def game_words(unit, name, n):
    t = dumps.build.TARGETS[unit.target]
    syms = dumps.build.symbol_addresses(t)
    addr = syms.get(name)
    if addr is None:  # a C++ function: its mangled name
        addr = next((a for k, a in syms.items() if k.startswith(name + '__')), None)
    if addr is None and re.fullmatch(r'func_[0-9A-Fa-f]{8}', name):
        addr = int(name[5:], 16)
    if addr is None:
        asm = Path(t['asm']) / 'text' / (name + '.s')
        m = re.search(r'/\* [0-9A-F]+ ([0-9A-F]{8}) ', asm.read_text()) if asm.exists() else None
        if not m:
            return None
        addr = int(m.group(1), 16)
    from elfinfo import load_image
    img = load_image(str(t['original']))
    off = addr - img.vram
    return [struct.unpack_from('<I', img.data, off + 4 * i)[0] for i in range(n)]


def disasm(w):
    import rabbitizer
    s = rabbitizer.Instruction(w, 0, rabbitizer.InstrCategory.R5900).disassemble()
    return s.split()[0] if s.split() else '', [REGISTER_NUMBERS.get(r) for r in re.findall(r'\$(\w+)', s)]


def game_registers(func, ours, game):
    """{pseudo: Counter(game register)} from aligned words, and the number of aligned pairs"""
    uses = {}
    for b in func.blocks:
        for ins in b.insns:
            if head(ins) in rtl.INSN_CODES:
                uses[int(ins[1])] = rtl.reg_mentions(ins[4], [])
    disp = dict(func.local_disp)
    if func.greg:
        disp.update(global_alloc.parse_greg(func.greg)[3])
    od = [disasm(w) for w, _ in ours]
    gd = [disasm(w) for w in game]
    votes = defaultdict(Counter)
    sm = SequenceMatcher(None, [x[0] for x in od], [x[0] for x in gd], autojunk=False)
    pairs = 0
    for i, j, n in sm.get_matching_blocks():
        for k in range(n):
            uid = ours[i + k][1]
            (_, ro), (_, rg) = od[i + k], gd[j + k]
            if uid not in uses or len(ro) != len(rg):
                continue
            pairs += 1
            mention = uses[uid]
            for a, g in zip(ro, rg):
                if a is None or g is None or a in (0, 28, 29, 31) or a in mention:
                    continue
                cands = {p for p in mention if p >= func.first_pseudo and disp.get(p) == a}
                if len(cands) == 1:
                    votes[cands.pop()][g] += 1
    return votes, pairs


def priority_steps(func, p, refs, others, reach=6):
    """the refs values for p that put it at each other place in the priority order up to `reach` places away,
    nearest its refs first"""
    ps = func.pseudos[p]
    keys = sorted((-global_alloc.allocno_priority(func.pseudos[q], refs[q]), q) for q in others if q != p)
    here = sum(1 for x in keys if x < (-global_alloc.allocno_priority(ps, refs[p]), p))
    seen = {}
    for n in range(max(1, ps.refs // 2), 2 * ps.refs + 16):
        k = (-global_alloc.allocno_priority(ps, n), p)
        pos = sum(1 for x in keys if x < k)
        if abs(pos - here) > reach:
            continue
        if pos not in seen or abs(n - ps.refs) < abs(seen[pos] - ps.refs):
            seen[pos] = n
    return sorted(seen.values(), key=lambda n: abs(n - ps.refs))


def search_refs(func, target, max_steps=4, fixed=None):
    """greedy --refs search: [(refs dict, score, result)] one entry per step"""
    base = {r: p.refs for r, p in func.pseudos.items()}
    refs = dict(fixed or {})
    g = global_alloc.Replay(func, refs or None)
    pseudos = [p for p in g.order if p in target]

    def score(rr):
        try:
            r = global_alloc.Replay(func, rr).result
        except Exception:  # noqa: BLE001
            return -1, None
        return sum(1 for p in pseudos if r.get(p) == target[p]), r

    cur, res = score(refs or {})
    steps = [(dict(refs), cur, res)]
    allp = [p for p in g.full or g.order if p in func.pseudos]
    cands = [p for p in g.order if p in func.pseudos]
    for _ in range(max_steps):
        best = None
        for p in cands:
            if p in refs:
                continue
            rr = {**base, **refs}
            for n in priority_steps(func, p, rr, allp):
                if n == base[p]:
                    continue
                s, r = score({**refs, p: n})
                if s > cur and (best is None or s > best[0] or s == best[0] and abs(n - base[p]) < best[3]):
                    best = (s, p, n, abs(n - base[p]), r)
        if not best:
            break
        cur = best[0]
        refs[best[1]] = best[2]
        steps.append((dict(refs), cur, best[4]))
    return pseudos, steps


def local_suggestions(func, target):
    """per block whose local allocation differs from the game's: (block, pseudos as the game, pseudos with a game
    register, best single --refs change or None as (score, pseudo, refs))"""
    res, _ = local_alloc.replay(func)
    local = {p for p, v in func.pseudos.items() if v.block is not None and p in res}
    bad = [p for p in target if p in local and res[p] != target[p]]
    out = []
    for b in sorted({func.pseudos[p].block for p in bad}):
        ps = [p for p in local if func.pseudos[p].block == b and p in target]
        base = sum(res[p] == target[p] for p in ps)
        best = None
        for p in ps:
            r0 = func.pseudos[p].refs
            for n in range(1, 2 * r0 + 9):
                if n == r0:
                    continue
                rr, _ = local_alloc.replay(func, {p: n}, b)
                sc = sum(rr.get(q) == target[q] for q in ps)
                if sc > base and (best is None or sc > best[0] or sc == best[0] and abs(n - r0) < abs(best[2] - r0)):
                    best = (sc, p, n)
        out.append((b, base, len(ps), best))
    return out


def report(func, votes, pairs, ours_n, game_n, steps_out=None):
    disp = dict(func.local_disp)
    if func.greg:
        disp.update(global_alloc.parse_greg(func.greg)[3])
    print(f'{func.name}: {pairs} aligned instructions (ours {ours_n} words, game {game_n})')
    target = {}
    for p in sorted(votes):
        c = votes[p]
        g, n = c.most_common(1)[0]
        target[p] = g
        other = ' '.join(f'{reg_name(r)}x{k}' for r, k in c.most_common()[1:])
        mark = '' if disp.get(p) == g else '   <- ours ' + reg_name(disp.get(p))
        print(f'  {p:5d} game {reg_name(g):4s} x{n}' + (f' (also {other})' if other else '') + mark)
    return target
