"""The game's register for each of our values, and what holds it in ours.

Our object's code and the game's (read from the original executable at the function's address, up to the next asm
file) are disassembled and aligned with their registers masked. Each aligned pair of instructions of the same shape
votes, register by register: the value our instruction has in that place gets the game's register. A value's game
register is its most voted one.

Our instructions are tied to values through the code after allocation (gdb_dump's "after"): the second scheduling
pass reorders it, so each final instruction is matched to an "after" instruction with the same register operands,
the nearest one to the last match first, and the values are those that instruction's operands had in the class's
last round (operands are rewritten in place, so the same instruction carries both).
"""
import os
import re
import struct
import subprocess
import tempfile
from collections import Counter, defaultdict
from difflib import SequenceMatcher

from . import colour
from .dump import build

OBJDUMP = build.PREFIX + 'objdump'
REG = re.compile(r'\b(zero|at|v[01]|a[0-3]|t[0-9]|s[0-7]|k[01]|gp|sp|fp|ra|\$?f[0-9]+)\b')
INSN = re.compile(r'\s*([0-9a-f]+):\s+([0-9a-f]{8})\s+(.*)')
MATERIALISE = ('lui', 'addiu', 'ori', 'mtc1')


def disassemble_words(words, base):
    with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as f:
        f.write(struct.pack(f'<{len(words)}I', *words))
        path = f.name
    try:
        out = subprocess.run([OBJDUMP, '-D', '-z', '-b', 'binary', '-m', 'mips:5900', '-EL', '-M',
                              'no-aliases,gpr-names=o32', f'--adjust-vma={base}', path],
                             capture_output=True, text=True, check=True).stdout
    finally:
        os.unlink(path)
    return [m.group(3).replace('\t', ' ') for m in map(INSN.match, out.splitlines()) if m]


def object_function(obj, name):
    """our function's instructions, from the compiled object, and the indices of those with a relocation (their
    addresses and offsets are the linker's to fill in)"""
    out = subprocess.run([OBJDUMP, '-dr', '-z', '-M', 'no-aliases,gpr-names=o32', str(obj)],
                         capture_output=True, text=True, check=True).stdout
    ins, relocated, cur = [], set(), False
    for line in out.splitlines():
        m = re.match(r'^[0-9a-f]+ <(.+)>:$', line)
        if m:
            cur = m.group(1) == name
            continue
        if not cur:
            continue
        if re.match(r'\s+[0-9a-f]+: R_MIPS_', line):
            relocated.add(len(ins) - 1)
        elif m := INSN.match(line):
            ins.append(re.sub(r'\s+<.*>$', '', m.group(3).replace('\t', ' ')))
    while ins and ins[-1] == 'sll zero,zero,0x0':
        ins.pop()
    return ins, relocated


def game_function(target, name, addr=None):
    """(address, instructions) of the game's function: its symbol's address (or `addr`), to the next asm file. The
    unit's target first; an overlay's source can be a unit of main too, its code in the overlay."""
    from elfinfo import load_image
    for t in [build.TARGETS[target], *(v for k, v in build.TARGETS.items() if k != target)]:
        a = addr if addr is not None else build.symbol_addresses(t).get(name)
        if a is None:
            continue
        img = load_image(str(t['original']))
        if not img.vram <= a < img.vram + len(img.data):
            continue
        starts = sorted(x for x, (_, sec) in build.asm_objects(t).items() if sec == '.text')
        end = min(next((x for x in starts if x > a), a + 0x4000), img.vram + len(img.data))
        words = [struct.unpack_from('<I', img.data, a - img.vram + 4 * i)[0] for i in range((end - a) // 4)]
        while words and words[-1] == 0:
            words.pop()
        return a, disassemble_words(words, a)
    raise SystemExit(f'{name}: no address for it in the targets\' symbols (give --addr)')


def operands(ins):
    op, _, rest = ins.partition(' ')
    return op, [r.lstrip('$') for r in REG.findall(rest)]


def shape(ins):
    """the instruction with its registers and branch targets masked"""
    x = re.sub(r'^(jal|j) .*', r'\1', ins)
    x = re.sub(r'^(b\w*|bc1\w) (.*?)(0x)?[0-9a-f]+$', r'\1 \2', x)
    return REG.sub('R', x)


def loose(ins):
    """the shape with every immediate masked too: what aligns our unrelocated code with the game's"""
    return re.sub(r'-?\b(0x[0-9a-f]+|\d+)\b', 'N', shape(ins))


def values_of_final(func, replays, ours):
    """for each of our final instructions, {register: (class, value)}"""
    value_of = {}
    for c, rp in replays.items():
        for b in rp.pcode or []:
            for i in b['ins']:
                for k, (kind, oc, of, val) in enumerate(i['ops']):
                    if kind == 0 and oc == c and val in rp.nodes:
                        value_of[(i['a'], k)] = (c, val)
    after = [i for b in func.after for i in b['ins']]

    def registers(i):
        return [(colour.rname(oc, val), value_of.get((i['a'], k)))
                for k, (kind, oc, of, val) in enumerate(i['ops'])
                if kind == 0 and oc in (0, 1) and colour.rname(oc, val) != 'zero']

    regs = [registers(i) for i in after]
    by_sig = defaultdict(list)
    for j, pr in enumerate(regs):
        by_sig[tuple(r for r, _ in pr)].append(j)
    used = [0] * len(after)
    cursor = 0
    res = []
    for ins in ours:
        op, rs = operands(ins)
        rs = [r for r in rs if r != 'zero']
        best = None
        if rs:
            cands = by_sig.get(tuple(rs), [])
            if cands:
                # unused first, then forward of and near the last match (the scheduler moves code locally)
                best = min(cands, key=lambda j: (used[j] > 0, j < cursor - 12, abs(j - cursor - 0.5)))
            elif op in MATERIALISE:
                # an address or constant the assembler expanded: the "after" instruction is the macro
                near = [j for j in range(max(0, cursor - 60), min(len(after), cursor + 80))
                        if after[j]['op'] in ('la', 'li', 'li.s', 'lis', *MATERIALISE)
                        and set(rs) <= {r for r, _ in regs[j]}]
                if near:
                    best = min(near, key=lambda j: (used[j] > 1, abs(j - cursor - 0.5)))
        m = {}
        if best is not None:
            used[best] += 1
            cursor = best
            for r, v in regs[best]:
                if v:
                    m.setdefault(r, v)
        res.append(m)
    return res


def compare(func, replays, obj, target, addr=None):
    """align ours with the game. Returns (summary line, diff lines, votes {(class, value): Counter(game reg)})"""
    if not func.after:
        raise SystemExit('the dump has no code (compile it with the code)')
    ours, relocated = object_function(obj, func.name)
    addr, theirs = game_function(target, func.name, addr)
    final = values_of_final(func, replays, ours)
    sm = SequenceMatcher(None, [loose(x) for x in theirs], [loose(x) for x in ours], autojunk=False)
    votes = defaultdict(Counter)
    lines = []
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal' or (tag == 'replace' and i2 - i1 == j2 - j1):
            for gi, oj in zip(range(i1, i2), range(j1, j2)):
                g, o = theirs[gi], ours[oj]
                _, grs = operands(g)
                _, ors = operands(o)
                notes = []
                if loose(g) == loose(o) and len(grs) == len(ors):
                    for gr, orr in zip(grs, ors):
                        v = final[oj].get(orr)
                        if v:
                            votes[v][gr] += 1
                        if gr != orr:
                            notes.append(f"{orr}->{gr}" + (f"(v{v[1]})" if v else ''))
                if notes or (shape(g) != shape(o) and not (oj in relocated and loose(g) == loose(o))):
                    lines.append(f"{addr + 4 * gi:08x} * {o:<40} {g:<40} {' '.join(notes)}")
        else:
            for k in range(max(i2 - i1, j2 - j1)):
                g = theirs[i1 + k] if i1 + k < i2 else ''
                o = ours[j1 + k] if j1 + k < j2 else ''
                lines.append(f"{'':8} {tag[0]} {o:<40} {g}")
    same = sum(b.size for b in sm.get_matching_blocks())
    # an operand order or a register differing where every value's register agrees still counts here
    summary = (f'{func.name} @ {addr:#x}: ours {len(ours)} instructions, the game {len(theirs)}, {same} align, '
               f'{len(lines)} differ')
    return summary, lines, votes


def report(replays, votes):
    """per value whose register isn't the game's: ours, the game's, and what holds the game's in ours"""
    differ = []
    for (c, v), cnt in sorted(votes.items()):
        rp = replays[c]
        g = cnt.most_common(1)[0][0]
        if g != colour.rname(c, rp.colour[v]):
            differ.append((c, v, g, cnt))
    lines = [f'{len(votes)} values in aligned instructions, {len(differ)} with another register in the game']
    for c, v, g, cnt in differ:
        rp = replays[c]
        w = rp.why.get(v, ('precoloured',))
        lines.append(f"v{v} {rp.describe(v)}: ours {colour.rname(c, rp.colour[v])}, game "
                     + ' '.join(f'{r}x{n}' for r, n in cnt.most_common())
                     + f"; popped #{rp.pop_index.get(v)} ({w[0]}"
                     + (f' sweep {w[1]}' if w[0] == 'simplify' else '') + f", degree {rp.nodes[v]['deg']})")
        try:
            want = colour.parse_reg(c, g)
        except ValueError:
            continue
        holders = [m for m in rp.nodes[v]['adj']
                   if (m < rp.info['nphys'] and m == want) or rp.colour.get(m) == want]
        for m in holders:
            if m < rp.info['nphys']:
                lines.append(f"    ${g} itself interferes (precoloured)")
            else:
                lines.append(f"    v{m} {rp.describe(m)} holds {g} in ours, popped #{rp.pop_index[m]}")
        if not holders:
            lines.append(f"    {g} was free for it in ours (it took the lower {colour.rname(c, rp.colour[v])})")
    return lines

