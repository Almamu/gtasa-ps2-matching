"""Replaying mwccps2's simplify (0x4c4480) and select (0x4c47f0) on a dumped round, and naming its values.

simplify: sweep the virtual registers from the lowest number up, pushing each one with fewer than K neighbours left
    (K: the class's unreserved physical registers, saved ones included) and taking it out of its neighbours' degrees
    (a register pair, flag 0x200, counts two); sweep again until a sweep pushes nothing. If values are left, push the
    one with the lowest spill cost per neighbour (flag 0x80: cost FLT_MAX, 0x400: FLT_MAX/2; on a tie the highest
    number, the candidates being listed highest first) and start sweeping again.
select: pop the stack (the last pushed first). A value may take the volatile registers plus the saved ones handed out
    so far, less every register a coloured neighbour (or a physical register it interferes with) holds, and takes
    the lowest-numbered one left. If none is left the next saved register is handed out (for every later value too)
    and it tries again; with none to hand out it spills.
costs (0x516d50, computed once, when simplify first has to choose): per definition the block's weight, per use twice
    that; a rematerialisable value's uses count once and its definitions negatively (and so does a definition by an
    instruction with flag 0x8000). Optimising for size every weight is 1.
"""
import copy

GPR = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
       's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']
FLT_MAX = 3.4028234663852886e+38
CLASS_NAMES = {0: 'integer', 1: 'float'}


def rname(c, r):
    """a register's name in class c"""
    if r is None or r < 0:
        return '-'
    if c == 0:
        return GPR[r] if r < 32 else f'r{r}'
    if c == 1:
        return f'f{r}'
    return f'c{c}:{r}'


def parse_reg(c, text):
    text = text.lstrip('$')
    if c == 0:
        return GPR.index(text)
    return int(text.lstrip('f'))


class Replay:
    """one round of one class: Replay(round).run() replays it; check() compares it with the compiler's"""

    def __init__(self, rnd):
        g = rnd.graph
        self.round = rnd
        self.c = g['cls']
        self.info = g['info']
        self.K = self.info['K']
        self.nodes = {n['n']: n for n in g['nodes']}
        self.pcode = g.get('pcode')
        self.sel = rnd.select
        self.res = rnd.result

    def run(self):
        self.simplify()
        self.select()
        return self

    def pcode_costs(self, optsize=False):
        """the spill costs counted from the code, as 0x516d50 does (the dump's are select's)"""
        cost = {n: 0 for n in self.nodes}
        flags = {n: 0 for n in self.nodes}
        for b in self.pcode or []:
            w = 1 if optsize else b['w']
            for i in b['ins']:
                for kind, oc, of, val in i['ops']:
                    if kind == 0 and oc == self.c and val in cost and of & 3:
                        if of & 0x10:
                            flags[val] |= 0x400
                        if of & 0x40:
                            flags[val] |= 0x80
                        remat = self.nodes[val]['remat'] or optsize
                        if of & 1:
                            cost[val] += w if remat else 2 * w
                        if of & 2:
                            cost[val] += -w if (self.nodes[val]['remat'] or i['f'] & 0x8000) else w
        return cost, flags

    def costs(self):
        if self.sel:
            return ({int(k): v[0] for k, v in self.sel['costs'].items()},
                    {int(k): v[1] for k, v in self.sel['costs'].items()})
        return self.pcode_costs()

    @staticmethod
    def metric(n, deg, cost, flags):
        if flags[n] & 0x80:
            return FLT_MAX
        if flags[n] & 0x400:
            return FLT_MAX / 2
        return float(cost[n]) / float(deg[n])

    def simplify(self):
        """the push order; self.why[n] says how n was pushed: ('simplify', sweep, degree) or
        ('optimistic', cost/degree, cost, degree, candidates)"""
        nodes = self.nodes
        deg = {n: d['deg'] for n, d in nodes.items()}
        flags = {n: d['flags'] for n, d in nodes.items()}
        cost, cost_flags = self.costs()
        order = sorted(nodes)
        stack, why, pushed = [], {}, set()
        sweep = 0

        def remove(n):
            pair = flags[n] & 0x200
            for m in nodes[n]['adj']:
                if m in deg:
                    deg[m] -= 2 if (pair or flags[m] & 0x200) else 1
            pushed.add(n)
            stack.append(n)

        while True:
            while True:
                sweep += 1
                progress = False
                rest = []
                for n in order:
                    if n in pushed or flags[n] & 4:
                        continue
                    if deg[n] < self.K:
                        why[n] = ('simplify', sweep, deg[n])
                        remove(n)
                        progress = True
                    else:
                        rest.append(n)
                if not progress:
                    break
            if not rest:
                break
            all_flags = {n: flags[n] | (cost_flags.get(n, 0) & 0x480) for n in nodes}
            candidates = list(reversed(rest))
            best = min(candidates, key=lambda n: self.metric(n, deg, cost, all_flags))
            why[best] = ('optimistic', self.metric(best, deg, cost, all_flags), cost[best], deg[best], len(rest))
            remove(best)
        self.stack, self.why, self.cost = stack, why, cost
        self.pop_index = {n: k for k, n in enumerate(reversed(stack))}
        return stack

    def select(self):
        """the colours; self.blockers[n] maps each register n couldn't take to the neighbours holding it"""
        info, c = self.info, self.c
        avail = 0
        for r in info['volatile']:
            if info['reserved'][r] == 0:
                avail |= 1 << r
        saved = list(info['saved'])
        next_saved = info['saved_base']
        colour = {n: (d['reg'] if d['flags'] & 4 else -1) for n, d in self.nodes.items()}
        blockers, spilled, handed_out = {}, [], []
        for n in reversed(self.stack):
            pair = self.nodes[n]['flags'] & 0x200
            while True:
                mask = avail
                held = {}
                for m in self.nodes[n]['adj']:
                    r = m if m < info['nphys'] else colour.get(m, -1)
                    if r is None or r < 0:
                        continue
                    bits = (3 << r) if (m in self.nodes and self.nodes[m]['flags'] & 0x200) else (1 << r)
                    for b in range(32):
                        if bits >> b & 1 and avail >> b & 1:
                            held.setdefault(b, []).append(m)
                    mask &= ~bits & 0xffffffff
                got = -1
                if pair:
                    got = next((r for r in range(0, info['nphys'], 2) if (mask >> r & 3) == 3), -1)
                else:
                    got = next((r for r in range(info['nphys']) if mask >> r & 1), -1)
                if got == -1 and next_saved < len(saved):
                    avail |= 1 << saved[next_saved]
                    handed_out.append((saved[next_saved], n))
                    next_saved += 1
                    continue
                break
            colour[n] = got
            if got == -1:
                spilled.append(n)
            blockers[n] = held
        self.colour, self.blockers, self.spilled, self.handed_out = colour, blockers, spilled, handed_out
        return colour

    def check(self):
        """how the replay differs from the compiler's push order and colours ([] if it doesn't)"""
        msgs = []
        if self.sel and self.sel['order'] is not None:
            want = list(reversed(self.sel['order']))
            if want != self.stack:
                k = next((i for i, (a, b) in enumerate(zip(want, self.stack)) if a != b),
                         min(len(want), len(self.stack)))
                msgs.append(f'push order differs at #{k}: compiler {want[k:k + 5]} replay {self.stack[k:k + 5]}')
        if self.res:
            got = {int(k): v[0] for k, v in self.res['regs'].items()}
            bad = [n for n in got if got[n] != self.colour.get(n)]
            if bad:
                msgs.append(f'{len(bad)} colours differ, e.g. ' + ', '.join(
                    f'v{n}: {rname(self.c, got[n])} vs {rname(self.c, self.colour.get(n))}' for n in bad[:6]))
        return msgs

    # ---- naming

    def occurrences(self):
        """value -> [(block, index, opcode, 'd'/'u'/'du')] in the round's code"""
        if not hasattr(self, '_occ'):
            out = {}
            for bi, b in enumerate(self.pcode or []):
                for ii, i in enumerate(b['ins']):
                    for kind, oc, of, val in i['ops']:
                        if kind == 0 and oc == self.c and val in self.nodes:
                            out.setdefault(val, []).append(
                                (bi, ii, i['op'], ('d' if of & 2 else '') + ('u' if of & 1 else ''), i.get('ln')))
            self._occ = out
        return self._occ

    def describe(self, n):
        """`pPed [12 refs, first B3.4 lw L576]`: the local's name if it is one, and where the value is defined first
        (and the line of the statement that instruction came from: an inline's code has its caller's)"""
        d = self.nodes[n]
        s = d['name'] or ''
        occ = self.occurrences().get(n)
        if occ:
            first = next((o for o in occ if 'd' in o[3]), occ[0])
            line = f" L{first[4]}" if first[4] and first[4] < 0x10000000 else ''
            s += f" [{len(occ)} refs, first B{first[0]}.{first[1]} {first[2]}{line}]"
        return s.strip()

    def neighbour_text(self, m):
        if m < self.info['nphys']:
            return '$' + rname(self.c, m)
        return f'v{m}#{self.pop_index[m]}' if m in self.pop_index else f'v{m}'

    @staticmethod
    def run_text(regs):
        return f"{regs[0]}{'-' + regs[-1] if len(regs) > 1 else ''}<-precoloured"

    def explain(self, n):
        """two lines: n's register and how it was pushed, then who held each lower register"""
        r = self.colour[n]
        w = self.why.get(n)
        if w is None:
            how = 'precoloured'
        elif w[0] == 'simplify':
            how = f'simplified in sweep {w[1]} (degree {w[2]})'
        else:
            how = f'pushed optimistically (cost {w[2]} / degree {w[3]} = {w[1]:.3g}, {w[4]} left)'
        lines = [f"#{self.pop_index.get(n, '-'):<4} v{n:<5} -> {rname(self.c, r):<5} {self.describe(n)}; {how}"]
        lower, fixed = [], []
        for b, ms in sorted(self.blockers.get(n, {}).items()):
            if r != -1 and b >= r:
                break
            if all(m == b for m in ms):
                fixed.append(rname(self.c, b))     # only the register itself: precoloured
                continue
            if fixed:
                lower.append(self.run_text(fixed))
                fixed = []
            lower.append(f"{rname(self.c, b)}<-" + '/'.join(self.neighbour_text(m) for m in ms[:3]))
        if fixed:
            lower.append(self.run_text(fixed))
        if lower:
            lines.append('       lower taken: ' + ' '.join(lower))
        return lines

    def why_not(self, n, reg):
        """why n didn't get `reg`: who holds it among its neighbours, and when they were popped"""
        want = parse_reg(self.c, reg)
        lines = [f"v{n} ({self.describe(n)}) got {rname(self.c, self.colour[n])}, popped #{self.pop_index.get(n)} "
                 f"({self.why.get(n, ('precoloured',))[0]}, degree {self.nodes[n]['deg']})"]
        holders = [m for m in self.nodes[n]['adj']
                   if (m < self.info['nphys'] and m == want) or self.colour.get(m) == want]
        if not holders:
            lines.append(f"    nothing interfering holds {reg}" +
                         (': it has it' if self.colour[n] == want else
                          ' (it was free, the lower register went first)'))
        for m in holders:
            if m < self.info['nphys']:
                lines.append(f"    ${reg} itself interferes (precoloured: a call, an argument, a return or an asm)")
            else:
                when = 'before' if self.pop_index[m] < self.pop_index[n] else 'after'
                lines.append(f"    v{m} ({self.describe(m)}) holds {reg}, popped #{self.pop_index[m]} ({when})")
        return lines

    def listing(self):
        """the round's code, each value with its replayed register"""
        lines = []
        for bi, b in enumerate(self.pcode or []):
            lines.append(f'  B{bi} (weight {b["w"]})')
            for ii, i in enumerate(b['ins']):
                parts = []
                for kind, oc, of, val in i['ops']:
                    if kind == 0:
                        parts.append(f'v{val}={rname(oc, self.colour.get(val, -1))}'
                                     if oc == self.c and val in self.nodes else f'${rname(oc, val)}')
                    elif kind == 2:
                        parts.append(str(of - 0x10000 if of & 0x8000 else of))
                    else:
                        parts.append(f'k{kind}')
                lines.append(f"    {ii:3} {i['op']:<8} " + ', '.join(parts))
        return lines


def what_if(rnd, edges=(), drop=(), costs=()):
    """a copy of the round with interference edges added (a, b), removed, or spill costs changed (n, cost), its
    compiler colours dropped, ready to replay"""
    rnd = copy.deepcopy(rnd)
    nodes = {n['n']: n for n in rnd.graph['nodes']}
    for a, b in edges:
        for x, y in ((a, b), (b, a)):
            if x in nodes and y not in nodes[x]['adj']:
                nodes[x]['adj'].append(y)
                nodes[x]['deg'] += 1
    for a, b in drop:
        for x, y in ((a, b), (b, a)):
            if x in nodes and y in nodes[x]['adj']:
                nodes[x]['adj'].remove(y)
                nodes[x]['deg'] -= 1
    for n, c in costs:
        if rnd.select:
            rnd.select['costs'][str(n)][0] = c
    rnd.result = None
    if rnd.select:
        rnd.select['order'] = None
    return rnd
