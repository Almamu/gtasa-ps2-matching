"""A replay of mwccps2's list scheduler (Scheduler.c, 0x4c3220-0x4c4440, with the R5900 model of MIPSSimulation.c at
0x4c1ff0-0x4c2f20) on one basic block, read out of a real compile by gdb_dump.py, to say why each instruction was
issued where it was.

The scheduler runs twice on every block of more than one instruction: before register allocation (virtual registers,
`when` "before" in the dump) and after it and the prologue (physical registers, "before2"). Both passes use the same
code; the first sets the flag at 0x5b4e0c, which switches on the register-pressure choice and the kind tie-break.

1. **The graph** (0x4c3e20, the block's instructions from the last one up; an edge's latency is the *earlier*
   instruction's latency, or 0, and only the first edge between two instructions counts, 0x4c3b50):
   - each register operand: a definition (operands with flag 2, all of them first) gets an edge to every later
     reader up to the next definition and to that next definition; a use (flag 1) an edge to the next
     definition (the latency too: the machine's "anti edges cost nothing" word at +4 is 0 for both passes);
     special registers (operand kind 1: HI/LO, the FP condition, ...) the same, whatever the operand's flags;
   - a load (flag 0x20002) an edge to every later store it may alias, a store (0x40004) to every later load and
     store it may alias (FUN_004bab70 on the alias objects the IR left at instruction +0x18: the same object, the
     same location with overlapping ranges, or sets with a common member);
   - flag 0x80 instructions keep their order, a 0x200 one goes before the later 0x800 ones, a 0x400 one before the
     later 0x200 ones and a 0x800 one before the later 0x400 ones, latency 0;
   - an instruction with flag 0x100108 (a call, a volatile access) gets a 0-latency edge to everything after it,
     and everything before it one to it;
   - an instruction with no successor gets a 0-latency edge to the block's final branch (flag 1).
   Its height (+0x18) is its latency, or the longest edge latency + height through a successor; its slack
   (+0x16) is the block's longest height minus its own.
2. **Issue** (0x4c42f0): cycle by cycle, up to two instructions a cycle. An instruction is ready when all its
   predecessors have issued, the cycle has reached each one's issue cycle + the edge's latency, and the machine
   model (0x4c2f20) has its unit free. Units: I0, I1, LS, BR, COP1, COP2 (the opcode table's unit word, 0x4c3220);
   an ALU op takes whichever integer pipe is free, an FPU op I0 for a cycle and COP1 for its occupancy (0x4c20d0),
   so FPU instructions with an occupancy above 1 go one at a time; MAC-unit multiplies (`mult`, `madd`) pipeline
   two at a time. Each unit is busy for the occupancy, not the latency.
3. **The choice** (0x4c4140) among the ready instructions, the list being the block's order (each issued one taken
   out):
   - first pass, when some register class's live count has reached its number of registers (0x4c3600: always,
     since the reserved classes 2 and 6 have 0 registers and 0 live): the one with the lowest pressure score
     (0x4c3630: 16, minus 1 + max(1, live - registers) for each operand whose value dies there, plus
     max(1, live - registers) for each value it defines that is used later), the earliest in the list on a tie;
   - otherwise the first ready one is the candidate and a later ready one replaces it when (each test only if the
     ones before are equal): it is critical (its slack <= the cycle) and the candidate isn't (a non-critical one
     never replaces a critical one); it is the last unissued predecessor of more instructions; it has a greater
     height; (first pass only) it is of a lower kind (0x4c37d0: 0 flag 0x10, 1 no register result, 2 ordinary,
     3 a load, 4 no register operand).
"""
from dataclasses import dataclass, field

UNITS = ['I0', 'I1', 'LS', 'BR', 'COP1', 'COP2']
LOAD, STORE = 0x20002, 0x40004


def latency(op, flags):
    """FUN_004c1ff0: an instruction's latency (an edge from it costs this)"""
    if flags & 2:
        return 6
    if op in (0x7f, 0xa5, 0xad, 0xb1) or 0x14b <= op < 0x150 or 0x41d <= op < 0x421:
        return 2
    if op in (0xa8, 0xa9, 0xb2, 0xb3):
        return 3
    return occupancy(op)


def occupancy(op):
    """FUN_004c20d0 (with 0x4c21a0 and 0x4c2060): how long an instruction keeps its unit"""
    o = op
    if 0x10 <= o < 0x14:
        return 2
    if o in (0x7c, 0x7d, 0x1aa, 0x1ab) or 499 <= o < 502 or 0x3f2 <= o <= 0x3f6 or o in (0x427, 0x428):
        return 0x25
    if o in (0xb6, 0xb7) or 0x1ac <= o < 0x1b0 or o in (0x1b2, 0x1b3) or o in (0x203, 0x204) \
            or 0x208 <= o < 0x20b or o in (0x216, 0x217) or 0x21b <= o < 0x21e or o == 0x41c or 0x421 <= o < 0x426:
        return 4
    if 0x1f6 <= o <= 0x2be:     # 0x4c2060
        if o == 0x253:
            return 7
        if 600 <= o <= 602 or o in (0x25f, 0x264, 0x2a9, 0x2ac):
            return 1
        if o == 0x2ab:
            return 13
        if o == 0x2af:
            return 7
        if o == 0x2be:
            return 3
        return 4
    # 0x4c21a0
    table = [((0x44, 0x64), 2), ((0x6c, 0x6d), 6), ((0x6d, 0x6e), 2), ((0x6e, 0x71), 6), ((0x71, 0x72), 3),
             ((0x72, 0x76), 6), ((0x7a, 0x7c), 0x44), ((0x7c, 0x7e), 0x24), ((0x80, 0x82), 6), ((0xb4, 0xb5), 6),
             ((0xb5, 0xb6), 5), ((0xb6, 0xb8), 3), ((0xeb, 0xed), 4), ((0xed, 0xf1), 6), ((0xf1, 0xf2), 0x3b),
             ((0xf2, 0xf3), 0x1f), ((0xf3, 0xf7), 6), ((0xfb, 0xff), 6), ((0xff, 0x100), 0x3b),
             ((0x100, 0x101), 0x1f), ((0x101, 0x103), 4), ((0x103, 0x107), 6), ((0x10d, 0x10e), 10),
             ((0x10e, 0x10f), 9), ((0x111, 0x11b), 2), ((0x11b, 0x11c), 10), ((0x11c, 0x11d), 9),
             ((0x11d, 0x11e), 10), ((0x11e, 0x11f), 9), ((0x11f, 0x120), 10), ((0x120, 0x121), 9),
             ((0x121, 0x122), 0x3b), ((0x122, 0x123), 0x1f), ((0x123, 0x124), 0x79), ((0x124, 0x125), 0x3d),
             ((0x14b, 0x14e), 3), ((0x153, 0x159), 3), ((0x159, 0x15b), 0x44), ((0x15b, 0x15d), 0x22),
             ((0x3ee, 0x3f2), 0x44), ((0x3f2, 0x3f3), 0x24), ((0x3f4, 0x3f7), 0x24), ((0x3f7, 0x3fd), 6),
             ((0x3fd, 0x3ff), 0x44), ((0x41c, 0x41d), 3), ((0x41d, 0x41f), 3), ((0x421, 0x426), 3),
             ((0x427, 0x429), 0x24)]
    for (lo, hi), v in table:
        if lo <= o < hi:
            return v
    return 1


def unit_class(word, flags):
    """FUN_004c3220: the unit class of an instruction from its opcode's unit word"""
    hi = word & 0xfff0000
    if hi in (0x10000, 0x20000, 0x30000, 0x40000, 0x80000, 0x100000, 0x200000, 0x800000, 0x1000000):
        return hi
    if hi == 0x400000:
        return 0x100000
    lo = word & 0xfff
    if lo == 1:
        return 0x40000
    if lo == 3:
        return 0x100000
    if lo == 4:
        return 0x200000
    if lo:
        return 0x30000
    if flags & 6:
        return 0x40000
    return 0x80000 if flags & 1 else 0x30000


@dataclass(eq=False)
class Node:
    ins: dict             # the instruction as dumped (a, op, o, f, ln, ops)
    index: int            # its position in the block's input order
    lat: int
    kind: int
    alias: list | None
    succ: list = field(default_factory=list)      # [(node, latency)] in creation order (newest first, as 0x4c3b50)
    npred: int = 0
    height: int = 0
    slack: int = 0
    earliest: int = 0
    why: list = field(default_factory=list)       # what made each edge: [(succ index, latency, reason)]

    @property
    def flags(self):
        return self.ins['f']


def kind_of(ins):
    """FUN_004c37d0: 0 flag 0x10, 3 a load, 1 no register result, 4 no register operand, otherwise 2"""
    f = ins['f']
    if f & 0x10:
        return 0
    if f & 2:
        return 3
    defs = sum(1 for k, c, fl, v in ins['ops'] if k == 0 and fl & 2)
    uses = sum(1 for k, c, fl, v in ins['ops'] if k == 0 and fl & 1)
    if not defs:
        return 1
    if not uses:
        return 4
    return 2


def may_alias(a, b):
    """FUN_004bab70 on two alias objects as gdb_dump's alias_info gives them"""
    if a is None or b is None:
        return True
    ka, kb = a[0], b[0]

    def same_location():
        return a[1] == b[1]

    case = ka * 3 + kb
    if case == 0:
        return a[6] == b[6]
    if case in (1, 3):
        return same_location()
    if case in (2, 5):
        return a[4] in b[5]
    if case == 4:
        if not same_location():
            return False
        oa, ob = a[2], b[2]
        return oa == ob or ob < oa < ob + b[3] or oa < ob < oa + a[3]
    if case in (6, 7):
        return b[4] in a[5]
    if case == 8:
        return a[6] == b[6] or bool(set(a[5]) & set(b[5]))
    return bool(kb)


def build_graph(block, alias):
    """0x4c42f0's graph: the nodes in the block's order, with their edges, heights and slacks"""
    nodes = []
    for k, ins in enumerate(block):
        nodes.append(Node(ins, k, latency(ins['o'], ins['f']), kind_of(ins), alias.get(ins['a'])))
    p3, p4 = {}, {}                 # register -> the next definition / the later readers (up to it)
    loads, stores = [], []
    lists = {0x80: [], 0x200: [], 0x400: [], 0x800: []}
    barriers, later = [], []
    branch = None

    def edge(a, b, uselat, why):
        if a is b or any(s is b for s, _ in a.succ):
            return
        lat = a.lat if uselat else 0
        a.succ.insert(0, (b, lat))
        a.why.append((b.index, lat, why))
        b.npred += 1
        a.height = max(a.height, lat + b.height)

    def reg(n, key, is_def, what):
        if not is_def:
            for x in p3.get(key, []):
                edge(n, x, True, f'{what} read before its next write')
            p4.setdefault(key, []).insert(0, n)
        else:
            for x in p4.get(key, []):
                edge(n, x, True, f'{what} written, then read')
            for x in p3.get(key, []):
                edge(n, x, True, f'{what} written again')
            p3[key] = [n]
            p4[key] = []

    for n in reversed(nodes):
        n.height = n.lat
        ops = n.ins['ops']
        for loop in (2, 1):
            for kind, cls, fl, val in ops:
                if kind == 0 and fl & loop:
                    reg(n, (cls, val), bool(fl & 2), f'r{cls}:{val}')
                elif kind == 1:
                    reg(n, ('k1', val), bool(fl & 2), f'special {val}')
        f = n.flags
        if f & LOAD:
            for x in stores:
                if may_alias(n.alias, x.alias):
                    edge(n, x, True, 'load before a store it may alias')
            loads.insert(0, n)
        elif f & STORE:
            for x in loads:
                if may_alias(n.alias, x.alias):
                    edge(n, x, True, 'store before a load it may alias')
            for x in stores:
                if may_alias(n.alias, x.alias):
                    edge(n, x, True, 'store before a store it may alias')
            stores.insert(0, n)
            if f & 0x40000:
                loads.insert(0, n)
        for bit, after in ((0x80, 0x80), (0x200, 0x800), (0x400, 0x200), (0x800, 0x400)):
            if f & bit:
                for x in lists[after]:
                    edge(n, x, False, f'flag {bit:#x} order')
                lists[bit].insert(0, n)
        if f & 0x100108:
            for x in later:
                edge(n, x, False, 'a call or barrier comes before everything after it')
            barriers.insert(0, n)
        for x in barriers:
            edge(n, x, False, 'everything before a call or barrier comes before it')
        if not n.succ and branch is not None:
            edge(n, branch, False, 'the final branch')
        if f & 1:
            branch = n
        later.insert(0, n)
    maxh = max((n.height for n in nodes), default=0)
    for n in nodes:
        n.slack = maxh - n.height
    return nodes


def graph_from_dump(block, dag):
    """the compiler's own graph (gdb_dump's dag) as Nodes, in the block's order"""
    by_addr = {ins['a']: ins for ins in block}
    nodes = {}
    order = []
    for k, d in enumerate(dag['nodes']):
        n = Node(by_addr[d['a']], k, d['lat'], d['kind'], d.get('m'))
        n.height, n.slack, n.npred = d['h'], d['latest'], d['np']
        nodes[d['a']] = n
        order.append(n)
    for d in dag['nodes']:
        nodes[d['a']].succ = [(nodes[a], lat) for a, lat in d['s']]
    return order


class Machine:
    """the R5900 model (0x4c2a30 reset, 0x4c2f20 can issue, 0x4c2ba0 issue, 0x4c2960 next cycle)"""

    def __init__(self, units):
        self.units = units
        self.busy = [None] * 6
        self.cnt = [0] * 6
        self.mac = [[None, None], [None, None]]     # each integer pipe's two multiply slots (0x59d0cc...)
        self.maccnt = [[0, 0], [0, 0]]

    def cls(self, n):
        return unit_class(self.units[n.ins['o']] if self.units else 0, n.flags)

    def word(self, n):
        return self.units[n.ins['o']] if self.units else 0

    def can(self, n):
        c, w, b = self.cls(n), self.word(n), self.busy
        if c == 0x30000:
            return not (b[0] and b[1])
        if c in (0x10000, 0x20000):
            p = 0 if c == 0x10000 else 1
            if w & c and w & 0x10000000:
                s, k = self.mac[p], self.maccnt[p]
                if s[0] and s[1]:
                    return False
                if s[0] and not s[1] and k[0] > 2:
                    return False
                if not s[0] and s[1] and k[1] > 2:
                    return False
            return not b[p]
        return {0x40000: lambda: not b[2], 0x80000: lambda: not b[3],
                0x100000: lambda: not (b[0] or b[4]), 0x200000: lambda: not (b[0] or b[5]),
                0x800000: lambda: not (b[2] or b[5]),
                0x1000000: lambda: not (b[0] or b[1])}.get(c, lambda: True)()

    def issue(self, n):
        c, w = self.cls(n), self.word(n)
        occ = occupancy(n.ins['o'])

        def take(u, k):
            self.busy[u] = n
            self.cnt[u] = k
        if c == 0x30000:
            take(0 if not self.busy[0] else 1, occ)
        elif c in (0x10000, 0x20000):
            p = 0 if c == 0x10000 else 1
            if w & c and w & 0x10000000:
                take(p, 1)
                s = 0 if not self.mac[p][0] else 1
                self.mac[p][s] = n
                self.maccnt[p][s] = occ
            elif w & c and w & 0x20000000:
                take(p, 1)
            else:
                take(p, occ)
        elif c == 0x40000:
            take(2, occ)
        elif c == 0x80000:
            take(3, occ)
        elif c == 0x100000:
            take(0, 1)
            take(4, occ)
        elif c == 0x200000:
            take(0, 1)
            take(5, occ)
        elif c == 0x800000:
            take(2, occ)
            take(5, occ)
        elif c == 0x1000000:
            take(0, occ)
            take(1, occ)

    def advance(self):
        for u in range(6):
            if self.cnt[u]:
                self.cnt[u] -= 1
            if not self.cnt[u]:
                self.busy[u] = None
        for p in range(2):
            for s in range(2):
                if self.maccnt[p][s] > 0:
                    self.maccnt[p][s] -= 1
                if not self.maccnt[p][s]:
                    self.mac[p][s] = None


class Pressure:
    """the first pass's register pressure (0x4c3380 start, 0x4c3520 after an issue, 0x4c3630 score)"""

    def __init__(self, dag):
        self.avail = list(dag['avail'])
        self.live = list(dag['live'])
        self.left = {int(c): {int(r): k for r, k in rs.items()} for c, rs in dag['uses'].items()}
        self.res2 = {int(c): set(rs) for c, rs in dag['res2'].items()}

    def counted(self, c, r):
        return r not in self.res2.get(c, ())

    def high(self):
        """0x4c3600: some class's live count has reached its registers"""
        return any(self.avail[c] <= self.live[c] for c in range(7))

    def regs(self, ins, flag):
        return [(c, v, fl) for k, c, fl, v in ins['ops'] if k == 0 and fl & flag]

    def score(self, ins):
        s = 16
        left = self.left
        uses = self.regs(ins, 1)
        for c, r, _ in uses:
            left.setdefault(c, {})[r] = left.get(c, {}).get(r, 0) - 1
        for c, r, _ in uses:
            if self.counted(c, r) and left[c][r] == 0:
                s = s - 1 - max(1, self.live[c] - self.avail[c])
        for c, r, fl in self.regs(ins, 2):
            if self.counted(c, r) and left.get(c, {}).get(r, 0) != 0 and not fl & 1:
                s += max(1, self.live[c] - self.avail[c])
        for c, r, _ in uses:
            left[c][r] += 1
        return s

    def issued(self, ins):
        left = self.left
        for c, r, _ in self.regs(ins, 1):
            if self.counted(c, r):
                left.setdefault(c, {})[r] = left.get(c, {}).get(r, 0) - 1
                if left[c][r] == 0:
                    self.live[c] -= 1
        for c, r, fl in self.regs(ins, 2):
            if self.counted(c, r) and left.get(c, {}).get(r, 0) != 0 and not fl & 1:
                self.live[c] += 1


def rc(n):
    """0x4c4110: how many successors this is the last unissued predecessor of"""
    return sum(1 for s, _ in n.succ if s.npred == 1)


def schedule(nodes, units, first_pass, dag=None):
    """0x4c42f0's issue loop: [(node, cycle, reason)]"""
    m = Machine(units)
    pr = Pressure(dag) if first_pass and dag else None
    lst = list(nodes)
    out = []
    cycle = 0
    while lst:
        k = 0
        while k < 2 and lst:
            def ready(n):
                return n.npred == 0 and n.earliest <= cycle and m.can(n)
            cands = [n for n in lst if ready(n)]
            if not cands:
                break
            best = cands[0]
            reason = 'the only ready one' if len(cands) == 1 else 'first ready, nothing beat it'
            if pr and pr.high():
                scores = {n: pr.score(n.ins) for n in cands}
                for p in cands[1:]:
                    if scores[p] < scores[best]:
                        best = p
                if len(cands) > 1:
                    reason = f'pressure score {scores[best]} (' + ', '.join(
                        f'#{n.index}:{scores[n]}' for n in cands if n is not best) + ')'
            else:
                for p in cands[1:]:
                    bc, pc = best.slack <= cycle, p.slack <= cycle
                    if bc and not pc:
                        continue
                    if pc and not bc:
                        best, reason = p, f'critical (slack {p.slack} <= cycle {cycle})'
                        continue
                    a, b = rc(p), rc(best)
                    if a > b:
                        best, reason = p, f'last predecessor of {a} (vs {b})'
                    elif a == b:
                        if p.height > best.height:
                            best, reason = p, f'height {p.height} (vs {best.height})'
                        elif p.height == best.height and first_pass and p.kind < best.kind:
                            best, reason = p, f'kind {p.kind} (vs {best.kind})'
                if best is cands[0] and len(cands) > 1:
                    reason = 'first ready (ties: ' + ', '.join(f'#{n.index}' for n in cands[1:]) + ')'
            for s, lat in best.succ:
                s.npred -= 1
                s.earliest = max(s.earliest, cycle + lat)
            m.issue(best)
            if pr:
                pr.issued(best.ins)
            lst.remove(best)
            out.append((best, cycle, reason))
            k += 1
        m.advance()
        cycle += 1
    return out


def compare_graphs(mine, theirs):
    """differences between our graph and the compiler's: [text]"""
    out = []
    for a, b in zip(mine, theirs):
        sa = {s.index: lat for s, lat in a.succ}
        sb = {s.index: lat for s, lat in b.succ}
        if sa != sb or a.lat != b.lat or a.kind != b.kind or a.height != b.height:
            extra = {k: v for k, v in sa.items() if sb.get(k) != v}
            missing = {k: v for k, v in sb.items() if sa.get(k) != v}
            out.append(f'#{a.index} {a.ins["op"]}: lat {a.lat}/{b.lat} kind {a.kind}/{b.kind} height '
                       f'{a.height}/{b.height}; edges only ours {extra}, only the compiler\'s {missing}')
    return out


def blocks_with_dags(func, which=1):
    """(block index, the block's input code, its dag) for each block the pass scheduled"""
    when = 'before' if which == 1 else 'before2'
    code = func.sched.get(when) or []
    by = {b['a']: (k, b) for k, b in enumerate(code)}
    for dag in func.dags:
        if dag['when'] != when or dag['block'] not in by:
            continue
        k, b = by[dag['block']]
        yield k, b['ins'], dag


def replay_block(func, block, dag, which=1, own_graph=True):
    """replay one block: (nodes, schedule, the compiler's [(addr, cycle)], graph differences); without the picks in
    the dump (gdb_dump's MWSIM_SCHED=1) the compiler's order comes from the code after the pass, cycles None"""
    first = which == 1
    picks = dag['picks']
    full = bool(picks) or any(d['s'] for d in dag['nodes'])
    if not picks:
        after = {b['a']: b for b in func.sched.get('after' if first else 'after2') or []}
        mine = {d['a'] for d in dag['nodes']}
        picks = [(i['a'], None) for i in after.get(dag['block'], {}).get('ins', []) if i['a'] in mine]
    alias = {d['a']: d.get('m') for d in dag['nodes']}
    order = {d['a']: k for k, d in enumerate(dag['nodes'])}
    block = sorted(block, key=lambda i: order.get(i['a'], 1 << 30))
    block = [i for i in block if i['a'] in order]
    diffs = []
    if own_graph or not full:
        nodes = build_graph(block, alias)
        if full:
            diffs = compare_graphs(nodes, graph_from_dump(block, dag))
    else:
        nodes = graph_from_dump(block, dag)
    sched = schedule(nodes, func.optab, first and bool(dag.get('pre')), dag)
    return nodes, sched, picks, diffs
