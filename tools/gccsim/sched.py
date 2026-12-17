"""Replaying haifa-sched's ready list ranking (rank_for_schedule) on ee-gcc 2.95's scheduling dumps.

Each cycle haifa-sched.c's schedule_block sorts the ready list once (best last), then issues from the end while the
units and the issue rate allow; an insn made ready by one issued this cycle waits for the next. rank_for_schedule
orders two insns by, in turn:

1. priority: the longest latency path to the end of the block (the dump's `prio`);
2. (sched1 only) INSN_REG_WEIGHT, lower first: +1 for a SET or CLOBBER pattern (a store too) or each SET/CLOBBER of a
   PARALLEL, -1 for each REG_DEAD or REG_UNUSED note, counted on the pass's input RTL (find_insn_reg_weight);
3. the class against the last insn scheduled (in an earlier cycle: the list isn't resorted within one): 1 for a data
   dependence on it costing more than 1 (a load's result), else 3 (no dependence, an ALU result, an anti or output
   dependence: mips.h's ADJUST_COST makes those 0, insn_cost raises them to 1); the higher class first;
4. the number of insns depending on it (INSN_DEPEND, the dump's forward list), more first;
5. the insn's luid, the order of the pass's input (the source's for sched1, sched1's output for sched2), earlier first.

Everything is read from the dumps of a compile with `-dN -dS -dR -fsched-verbose-9` (`.regmove`, the input of sched1,
`.sched`, `.sched2`, `.greg`, the input of sched2): the dependence tables (prio, cost, units, forward dependences), the
ready lists and the insns picked, and the RTL's LOG_LINKS (each dependence's kind) and notes. The replay re-sorts each
dumped ready list with the rules above, checks it against the dump's order, and says which rule put each insn issued
ahead of the next one in the list: what a source change has to move to change the order (a statement's place for the
luid, a death for the weight, a load's result for the class).

Known gaps: ee-gcc's scheduler isn't quite FSF's. Over badma.c, basky.c, bamatrixapi.c and skyblit.c 99.6% of the
dumped ready lists (29300 cycles) sort as above; in the rest a multiply (the r5900imuldiv unit) is ahead of
higher-priority ALU insns, and some register copies are ahead of or after where the rules put them (an incoming
argument's copy, a loop's copies), which looks like a target reorder hook (MD_SCHED_REORDER) or a priority adjustment
the dumps don't show. Insns created after the `.regmove` dump (block moves split by sched) have no weight here, and
the rule is skipped for them. sched2's dump keeps no LOG_LINKS: a dependence is taken as a data one when the producer
sets a register the consumer reads.
"""
import re
import subprocess
import sys
from dataclasses import dataclass, field
from functools import cmp_to_key
from pathlib import Path

if __package__:
    from . import rtl, dumps
else:  # run as a script: python tools/gccsim/sched.py FUNCTION
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
    from gccsim import rtl, dumps  # noqa: E402

SCHED_FLAGS = ['-dN', '-dS', '-dR', '-dg', '-fsched-verbose-9']
RULES = ('priority', 'register weight', 'dependence class', 'dependents', 'luid')


@dataclass
class Insn:
    uid: int
    luid: int
    prio: int
    cost: int
    unit: str
    fwd: list               # INSN_DEPEND: the insns depending on it
    text: str = ''          # the visualization's short form
    weight: int = None      # INSN_REG_WEIGHT (sched1)
    back: dict = field(default_factory=dict)  # LOG_LINKS: producer uid -> kind ('' data, 'ANTI', 'OUTPUT')
    code: int = 0


@dataclass
class Cycle:
    t: int
    ready: list             # sorted, best last, as dumped
    picked: list            # in issue order


@dataclass
class SchedBlock:
    n: int
    after_reload: bool
    insns: dict             # uid -> Insn
    cycles: list


def compile_sched_dumps(unit, out_dir, source=None, compiler=None, extra=()):
    """compile the unit with the scheduling dumps in out_dir; {suffix: text} for regmove, sched, sched2 and greg"""
    out_dir = Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    for old in out_dir.iterdir():
        if old.is_file():
            old.unlink()
    src = (dumps.ROOT / (source or unit.src)).resolve()
    command = dumps.build.ee_gcc_command(compiler or unit.compiler, dumps.ROOT)
    flags = dumps.absolute_includes([*unit.flags, *dumps.build.EE_GCC_FLAGS, *extra])
    flags.append(f"-I{(dumps.ROOT / unit.src).parent}")
    proc = subprocess.run([*command, "-S", *flags, *SCHED_FLAGS, str(src), "-o", str(out_dir / (src.name + ".s"))],
                          cwd=out_dir, capture_output=True, text=True)
    if proc.returncode:
        raise RuntimeError(f"{unit.src}: compile failed\n{proc.stderr}")
    res = {}
    for suffix in ('regmove', 'sched', 'sched2', 'greg'):
        found = sorted(out_dir.glob('*.' + suffix))
        res[suffix] = found[0].read_text(errors='replace') if found else ''
    return res


def function_text(text, name):
    for hdr, body in rtl.split_functions(text).items():
        if rtl.function_name(hdr) == name:
            return body
    return None


def rtl_insns(text):
    """uid -> the insn's parsed RTL, for every insn of a function's dump text"""
    res = {}
    for chunk in re.split(r'\n\n+', text):
        chunk = chunk.strip()
        if re.match(r'\((insn|jump_insn|call_insn)(:\w+)? \d+ ', chunk):
            tree, _ = rtl.parse(rtl.tokenize(chunk))
            if tree and isinstance(tree[0], list):
                res[int(tree[0][1])] = tree[0]
    return res


def log_links(insn):
    """an insn's LOG_LINKS as {producer uid: kind}"""
    k = 5
    while k < len(insn) and not isinstance(insn[k], list):
        k += 1
    links = insn[k] if k < len(insn) else ['nil']
    res = {}
    while isinstance(links, list) and links and links[0] != 'nil':
        kind = links[0].split(':')[1].replace('REG_DEP_', '') if ':' in links[0] else ''
        res[int(links[1])] = kind
        links = links[2] if len(links) > 2 else ['nil']
    return res


def reg_weight(insn):
    """find_insn_reg_weight's count for an insn of the pass's input"""
    pat = insn[4] if len(insn) > 4 else None
    w = 0
    if rtl.head(pat) in ('set', 'clobber'):
        w += 1
    elif rtl.head(pat) == 'parallel':
        w += sum(1 for y in pat[1][1:] if rtl.head(y) in ('set', 'clobber'))
    w -= sum(1 for k, x in rtl.notes_of(insn) if k in ('REG_DEAD', 'REG_UNUSED') and rtl.head(x) == 'reg')
    return w


def reads_set(producer, consumer):
    """whether consumer reads a register producer sets"""
    sets = {rtl.regno(d) for _, d, _ in rtl.sets_of(producer[4]) if rtl.dest_reg(d) is not None
            for d in [rtl.dest_reg(d)]}
    used = []
    for kind, d, src in rtl.sets_of(consumer[4]) or [('use', None, consumer[4])]:
        if src is not None:
            rtl.reg_mentions(src, used)
        if d is not None and rtl.dest_reg(d) is None:
            rtl.reg_mentions(d, used)      # a store's address
    return bool(sets & set(used))


TABLE_RE = re.compile(r'^;;\s+(\d+)\s+(-?\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+\d+ -\s+\d+\s+(\S+)\s*: ?(.*)$')


def parse_blocks(text):
    """a function's scheduling dump: its blocks' dependence tables and cycles"""
    blocks = []
    parts = re.split(r'^;;   -- basic block (\d+) from \d+ to \d+ -- (before|after) reload\n', text, flags=re.M)
    for i in range(1, len(parts) - 2, 3):
        n, when, body = int(parts[i]), parts[i + 1], parts[i + 2]
        insns = {}
        for line in body.splitlines():
            m = TABLE_RE.match(line)
            if m:
                uid = int(m.group(1))
                insns[uid] = Insn(uid=uid, luid=len(insns), code=int(m.group(2)), prio=int(m.group(5)),
                                  cost=int(m.group(6)), unit=m.group(7), fwd=[int(x) for x in m.group(8).split()])
            elif line.startswith(';;   ====') and 'visualization' in line:
                break
        cycles = []
        for m in re.finditer(r'^;;\tReady list \(t =\s*(\d+)\):\s*(.*)\n((?:;;\t\t.*\n)*)', body, re.M):
            picked = [int(x) for x in re.findall(r'--> scheduling insn <<<(\d+)>>>', m.group(3))]
            cycles.append(Cycle(t=int(m.group(1)), ready=[int(x) for x in m.group(2).split()], picked=picked))
        viz = body[body.find('scheduling visualization'):] if 'scheduling visualization' in body else ''
        for line in viz.splitlines():
            if not re.match(r';;\s+\d+\s', line):
                continue
            for k in range(15, len(line), 35):     # the units' columns, 30 wide
                um = re.match(r'(\d+)\s+(\S.*)', line[k:k + 30])
                if um and int(um.group(1)) in insns and not insns[int(um.group(1))].text:
                    insns[int(um.group(1))].text = um.group(2).strip()
        blocks.append(SchedBlock(n=n, after_reload=(when == 'after'), insns=insns, cycles=cycles))
    return blocks


def load(func_texts):
    """the blocks of both passes, LOG_LINKS and weights filled in. func_texts: {suffix: one function's text}"""
    res = {}
    for pas, out, inp in (('sched1', 'sched', 'regmove'), ('sched2', 'sched2', 'greg')):
        if not func_texts.get(out):
            continue
        blocks = parse_blocks(func_texts[out])
        after = rtl_insns(func_texts[out])
        before = rtl_insns(func_texts.get(inp) or '')
        for b in blocks:
            for ins in b.insns.values():
                if ins.uid in after:
                    ins.back = log_links(after[ins.uid])
                if ins.uid in before:
                    ins.weight = reg_weight(before[ins.uid])
            # sched2's output keeps no LOG_LINKS: a dependence is a data one when the producer sets a register the
            # consumer reads (memory dependences go through stores, which cost 1 and so are class 3 anyway)
            for ins in b.insns.values():
                for f in ins.fwd:
                    if f in b.insns and ins.uid not in b.insns[f].back and ins.uid in after and f in after:
                        b.insns[f].back[ins.uid] = '' if reads_set(after[ins.uid], after[f]) else 'ANTI'
        res[pas] = blocks
    return res


def dep_class(block, last, uid):
    """rank_for_schedule's class of uid against the last insn scheduled: 1 data dependent at a cost above 1, 3 else"""
    if last is None or last not in block.insns or uid not in block.insns[last].fwd:
        return 3
    kind = block.insns[uid].back.get(last, '')
    if kind:                # anti or output: ADJUST_COST 0, insn_cost 1
        return 3
    if block.insns[uid].code < 0:   # a USE or the like: LINK_COST_FREE
        return 3
    return 3 if block.insns[last].cost == 1 else 1


def keys(block, uid, last):
    ins = block.insns[uid]
    w = None if block.after_reload else ins.weight
    return (ins.prio, None if w is None else -w, dep_class(block, last, uid), len(ins.fwd), -ins.luid)


def compare(block, last, x, y):
    """>0 when x ranks above y (sorted after it, issued first); and the rule that decided"""
    kx, ky = keys(block, x, last), keys(block, y, last)
    for i, (a, b) in enumerate(zip(kx, ky)):
        if a is None or b is None:
            continue
        if a != b:
            return (1 if a > b else -1), RULES[i]
    return 0, 'equal'


def replay_block(block):
    """[(cycle, our sorted list, the rule between each issued insn and the next in the list)] and whether every
    cycle's order is the dump's"""
    out = []
    ok = True
    last = None
    for c in block.cycles:
        known = [u for u in c.ready if u in block.insns]
        ours = sorted(known, key=cmp_to_key(lambda x, y: compare(block, last, x, y)[0]))
        same = ours == known
        ok &= same
        why = []
        for u in c.picked:
            if u not in ours:
                continue
            i = ours.index(u)
            nxt = [v for v in ours[:i] if v not in c.picked[:c.picked.index(u) + 1]]
            if nxt:
                v = nxt[-1]
                why.append((u, v, compare(block, last, u, v)[1]))
            else:
                why.append((u, None, 'alone'))
        out.append((c, ours, same, why, last))
        if c.picked:
            last = c.picked[-1]
    return out, ok


def describe(block, uid, last):
    ins = block.insns[uid]
    k = keys(block, uid, last)
    w = '-' if k[1] is None else -k[1]
    return f'{uid} [prio {ins.prio} w {w} class {k[2]} deps {k[3]} luid {ins.luid} {ins.unit}] {ins.text}'


def explain(block, verbose=False):
    lines = []
    rep, ok = replay_block(block)
    lines.append(f'block {block.n} ({"sched2" if block.after_reload else "sched1"}): {len(block.insns)} insns, '
                 f'ranking {"as the dump" if ok else "DIFFERS from the dump"}')
    for c, ours, same, why, last in rep:
        if not same:
            lines.append(f'  t={c.t}: dump {c.ready}, replay {ours}')
        for u, v, rule in why:
            if v is None:
                if verbose:
                    lines.append(f'  t={c.t}: {describe(block, u, last)}  (no other candidate)')
                continue
            lines.append(f'  t={c.t}: {describe(block, u, last)}')
            lines.append(f'        before {describe(block, v, last)}  by {rule}')
    return lines


def main(argv=None):
    import argparse
    ap = argparse.ArgumentParser(description='Explain ee-gcc 2.95 sched1/sched2 decisions (rank_for_schedule) for '
                                 'one function from its -fsched-verbose dumps.')
    ap.add_argument('function')
    ap.add_argument('--src', help="the unit's source (default: search the ee-gcc units for the function)")
    ap.add_argument('--file', help='compile this file (a variant) with the unit\'s flags')
    ap.add_argument('--pass', dest='pas', choices=('1', '2', 'both'), default='both')
    ap.add_argument('--block', type=int, action='append', help='only these blocks')
    ap.add_argument('--uid', type=int, action='append', help='only blocks containing these insns')
    ap.add_argument('--check', action='store_true', help='only say whether the replay sorts every ready list as the dump')
    ap.add_argument('-v', action='store_true')
    a = ap.parse_args(argv)
    units = [dumps.find_unit(a.src)] if a.src else dumps.units_defining(a.function)
    for unit in units:
        out_dir = dumps.DEFAULT_DUMP_DIR / 'sched' / unit.target / unit.src
        texts = compile_sched_dumps(unit, out_dir, source=a.file)
        ft = {k: function_text(v, a.function) for k, v in texts.items()}
        if not ft.get('sched'):
            continue
        passes = load(ft)
        total = bad = 0
        for pas, blocks in passes.items():
            if a.pas != 'both' and pas[-1] != a.pas:
                continue
            for b in blocks:
                if a.block and b.n not in a.block:
                    continue
                if a.uid and not set(a.uid) & set(b.insns):
                    continue
                total += 1
                if a.check:
                    bad += not replay_block(b)[1]
                    continue
                if len(b.insns) < 2 and not a.v:
                    continue
                print('\n'.join(explain(b, a.v)))
        if a.check:
            print(f'{a.function}: {total - bad}/{total} blocks ranked as the dump')
        return
    raise SystemExit(f'{a.function}: not found')


if __name__ == '__main__':
    main()
