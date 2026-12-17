"""Replay of global.c's allocation (GCC 2.95: allocno_compare's order, find_reg) from a function's .greg and .lreg.

The model:

1. The allocation order is the .greg's `;; N regs to allocate:` list. allocno_compare's priority is
   `floor_log2(refs) * refs / live_length * 10000 * size` with ties to the lower pseudo number, from the .lreg's
   refs (loop weighted) and lengths (`across N insns`, after sched1 recounted them and update_equiv_regs doubled the
   ones whose first set has a constant equivalence). The same order over every allocno, the locally allocated ones
   too, is recomputed: it decides regs_someone_prefers, and with a --refs what-if it replaces the dump's order.
2. Registers already used: the call-used ones, and those local-alloc gave (used_so_far starts with them).
3. Each pseudo, in order (LO-preferring ones last, HI/LO ones keep the dump's register), excludes its hard
   conflicts, the call-used registers if it crosses a call, the registers of conflicting pseudos already allocated
   (or placed by local-alloc). find_reg's first pass also skips registers nothing has used yet (a call-saved one
   before its first allocation) and those a conflicting lower-priority allocno prefers and it doesn't
   (regs_someone_prefers); a second pass takes any free one. Once one is found, a free preferred register of the
   same file wins instead: the copy preferences first (a pseudo set from or copied to a hard register, merged through
   a dying copy between pseudos), then the others, each in register number order.
4. If nothing is free and the pseudo crosses calls, find_reg retries with the call-used registers when
   CALLER_SAVE_PROFITABLE (refs > 4 * calls crossed); else the pseudo stays in memory.
"""
import math
import re

from . import rtl
from .rtl import head, regno

FIXED = {0, 1, 26, 27, 28, 29, 31}  # $zero, $at, $k0, $k1, $gp, $sp, $ra (find_reg's used1 starts with them)
GLOBAL_GPRS = [r for r in range(2, 32) if r not in (26, 27, 28, 29, 31)]
CALL_USED = rtl.CALL_USED_GPRS | rtl.CALL_USED_FPRS


def allocno_priority(p, refs):
    n, length = refs, p.live_length
    return int((math.floor(math.log2(n)) * n / length if n > 0 and length > 0 else 0) * 10000 * p.size)


def parse_greg(text):
    m = re.search(r';; \d+ regs to allocate:(.*)', text)
    order = [int(x) for x in m.group(1).split() if not x.startswith('(')] if m else []
    conf = {int(a): set(map(int, b.split())) for a, b in re.findall(r';; (\d+) conflicts:(.*)', text)}
    pref = {int(a): set(map(int, b.split())) for a, b in re.findall(r';; (\d+) preferences:(.*)', text)}
    disp = {}
    if ';; Register dispositions' in text:
        for a, b in re.findall(r'(\d+) in (\d+)', text[text.index(';; Register dispositions'):]):
            disp.setdefault(int(a), int(b))
    return order, conf, pref, disp


def copy_preferences(func, order, conf, disp):
    """{pseudo: hard registers} it's copied from or to, merged through a dying pseudo-to-pseudo copy"""
    first = func.first_pseudo
    copies = {}

    def operand(x):
        x = rtl.strip_subreg(x)
        if head(x) != 'reg':
            return None
        r = regno(x)
        if r < first:
            return ('h', r)
        return ('h', disp[r]) if r in disp and r not in order else ('p', r)

    insns = [ins for b in func.blocks for ins in b.insns if head(ins) in rtl.INSN_CODES]
    for ins in insns:
        for kind, d, src in rtl.sets_of(ins[4]):
            if kind != 'set':
                continue
            a, c = operand(d), operand(src)
            if not a or not c:
                continue
            if a[0] == 'p' and c[0] == 'h':
                copies.setdefault(a[1], set()).add(c[1])
            if c[0] == 'p' and a[0] == 'h':
                copies.setdefault(c[1], set()).add(a[1])
    for ins in insns:
        ss = [x for x in rtl.sets_of(ins[4]) if x[0] == 'set']
        if len(ss) != 1:
            continue
        a, c = operand(ss[0][1]), operand(ss[0][2])
        dead = rtl.dead_regs(ins, 'REG_DEAD')
        if a and c and a[0] == 'p' and c[0] == 'p' and c[1] in dead and c[1] not in conf.get(a[1], ()) \
                and a[1] not in conf.get(c[1], ()):
            u = copies.get(a[1], set()) | copies.get(c[1], set())
            copies[a[1]] = set(u)
            copies[c[1]] = set(u)
    return copies


class Replay:
    """one function's global allocation replayed: `result` {pseudo: register or None}, `info` {pseudo: details}"""

    def __init__(self, func, refs=None, order=None, moves=()):
        if not func.greg or 'regs to allocate' not in func.greg:
            raise ValueError('%s: no global allocation in the .greg' % func.name)
        self.func = func
        first = func.first_pseudo
        self.refs = {r: (refs or {}).get(r, p.refs) for r, p in func.pseudos.items()}
        # parsed once per function (read only from here on): what-if searches replay one function many times
        cache = getattr(func, '_greg_parsed', None)
        if cache is None:
            parsed = parse_greg(func.greg)
            cache = func._greg_parsed = (parsed, copy_preferences(func, *parsed[:2], parsed[3]))
        (dump_order, conf, pref, disp), copies = cache
        self.dump_order, self.conf, self.pref, self.disp = dump_order, conf, pref, disp
        self.notes = []
        self.copies = copies
        self.pri = {r: allocno_priority(p, self.refs[r]) for r, p in func.pseudos.items()}
        full = sorted(conf, key=lambda p: (-self.pri.get(p, 0), p))
        base_pri = {r: allocno_priority(p, p.refs) for r, p in func.pseudos.items()}
        base_full = sorted(conf, key=lambda p: (-base_pri.get(p, 0), p))
        in_order = set(dump_order)
        self.full = full if [p for p in base_full if p in in_order] == dump_order else None
        if self.full is None:
            self.notes.append("the recomputed priority order differs from the dump's: regs_someone_prefers uses "
                              "the dump's order only")
        if order is not None:
            self.order = list(order)
        elif refs and self.full is not None:
            self.order = [p for p in full if p in in_order]
        else:
            self.order = list(dump_order)
        for x, where, y in moves:
            self.order.remove(x)
            i = self.order.index(y)
            self.order.insert(i if where == 'before' else i + 1, x)
        self.local = {p: r for p, r in disp.items() if p not in in_order}
        self.calls = {r for r, p in func.pseudos.items() if p.calls}
        self.fpr = {r for r, p in func.pseudos.items() if p.fp}
        self.lo = {r for r, p in func.pseudos.items() if p.lo}
        self.hard_conf = {p: {x for x in c if x < first} for p, c in conf.items()}
        self.result, self.info = self._run()

    def _run(self):
        func, conf, pref, disp = self.func, self.conf, self.pref, self.disp
        first = func.first_pseudo
        order = self.order
        used_so_far = set(CALL_USED) | set(self.local.values())
        hardconf, pconf, local_conf = {}, {}, {}
        for p, c in conf.items():
            hardconf[p] = set(self.hard_conf[p]) | (set(CALL_USED) if p in self.calls else set())
            pconf[p] = set()
            local_conf[p] = {}
            for x in c:
                if x >= first:
                    if x in self.local:
                        hardconf[p].add(self.local[x])
                        local_conf[p].setdefault(self.local[x], []).append(x)
                    else:
                        pconf[p].add(x)
        full = self.full if self.full and [p for p in self.full if p in set(order)] == order else order
        rank = {p: i for i, p in enumerate(full)}
        someone = {}
        for p in order:
            s = {}
            for q in full[rank[p] + 1:]:
                if q in conf[p] or p in conf.get(q, ()):
                    for r in pref.get(q, set()) - pref.get(p, set()):
                        s.setdefault(r, []).append(q)
            someone[p] = s
        res, info = {}, {}
        order = [p for p in order if p not in self.lo] + [p for p in order if p in self.lo]
        for step, p in enumerate(order):
            i = dict(step=step, rank=rank.get(p))
            info[p] = i
            if p in self.lo and (disp.get(p) is None or disp[p] >= 32 or disp[p] < 2):
                res[p] = disp.get(p)
                i['why'] = 'LO class: not modelled, the dump\'s register'
                continue

            def find(accept_call_used):
                used1 = set(hardconf[p]) | FIXED
                if accept_call_used:
                    used1 -= set(CALL_USED) - self.hard_conf[p]
                    used1 |= FIXED - {31}
                allowed = list(range(32, 64)) if p in self.fpr else GLOBAL_GPRS
                if p in func.pseudos and not func.pseudos[p].fits_class:
                    allowed = []
                by = {}
                for q in pconf[p]:
                    if q in res:
                        used1.add(res[q])
                        by.setdefault(res[q], []).append(q)
                for pas in (0, 1):
                    used = set(used1)
                    if pas == 0:
                        used |= {r for r in range(64) if r not in used_so_far}
                        used |= set(someone[p])
                    best = next((r for r in range(64) if r not in used and r in allowed), None)
                    if best is None:
                        continue
                    plain = best
                    cp = [r for r in sorted(self.copies.get(p, set()) & pref.get(p, set()))
                          if r not in used and (r >= 32) == (best >= 32)]
                    pr = [r for r in sorted(pref.get(p, ())) if r not in used and (r >= 32) == (best >= 32)]
                    how = 'pass %d' % (pas + 1)
                    if cp:
                        best, how = cp[0], how + ', copy preference'
                    elif pr:
                        best, how = pr[0], how + ', preference'
                    else:
                        how += ', first free'
                    skipped = []
                    for r in allowed:
                        if r >= plain:
                            break
                        skipped.append((r, self._reason(p, r, pas, hardconf, by, local_conf, someone,
                                                        used_so_far)))
                    return best, how, skipped
                return None, None, []

            best, how, skipped = find(False)
            refs, ncalls = self.refs.get(p, 0), func.pseudos[p].calls if p in func.pseudos else 0
            if best is None and p in self.calls and refs > 4 * ncalls:
                best, how, skipped = find(True)  # CALLER_SAVE_PROFITABLE: a call-used register saved around calls
                if how:
                    how = 'caller-save retry (refs %d > 4 x %d calls), %s' % (refs, ncalls, how)
            res[p] = best
            if p in func.pseudos and not func.pseudos[p].fits_class:
                i['why'] = 'its class (FP_REGS) can\'t hold its mode (%s): memory' % func.pseudos[p].mode
            elif best is not None:
                used_so_far.add(best)
                i['why'] = how + ('; skipped ' + rtl.skip_text(skipped) if skipped else '')
            else:
                i['why'] = 'no register free' + (' (crosses calls, refs %d <= 4 x %d: no caller-save)' % (refs, ncalls)
                                                 if p in self.calls else '')
        return res, info

    def _reason(self, p, r, pas, hardconf, by, local_conf, someone, used_so_far):
        if r in self.hard_conf[p]:
            return 'hard conflict'
        if r in local_conf[p]:
            return 'conflicts with local %s' % ','.join(map(str, local_conf[p][r]))
        if r in by:
            return 'conflicts with %s' % ','.join(map(str, sorted(by[r])))
        if r in hardconf[p]:
            return 'call-used, crosses calls'
        if pas == 0 and r not in used_so_far:
            return 'unused so far (first pass)'
        if pas == 0 and r in someone[p]:
            return 'preferred by lower-priority %s (first pass)' % ','.join(map(str, someone[p][r]))
        return '?'

    def mismatches(self):
        return [p for p in self.order if self.result[p] != self.disp.get(p) and (self.disp.get(p) or 0) < 64]
