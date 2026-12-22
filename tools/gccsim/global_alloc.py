"""Replay of global.c's allocation (GCC 2.95: allocno_compare's order, find_reg) from a function's .greg and .lreg.

The model:

1. The allocation order is the .greg's `;; N regs to allocate:` list. allocno_compare's priority is
   `floor_log2(refs) * refs / live_length * 10000 * size` with ties to the lower pseudo number, from the .lreg's
   refs (loop weighted) and lengths (`across N insns`, after sched1 recounted them and update_equiv_regs doubled the
   ones whose first set has a constant equivalence). The same order over every allocno, the locally allocated ones
   too, is recomputed: it decides regs_someone_prefers, and with a --refs what-if it replaces the dump's order.
2. Registers already used: the call-used ones, and those local-alloc gave (used_so_far starts with them).
3. Each pseudo, in order, searches its preferred class, then (if that found nothing) its alternate class: a
   LO-class variable crossing a call gets a GPR, `$fp` if that's all that's left (bamemory.c's
   RwFreeListPurgeAllFreeLists), and an int punned as a float (`pref FP_REGS, else GR_REGS`) a GPR. It excludes
   its hard conflicts, the call-used registers if it crosses a call, the registers conflicting pseudos were given
   (or placed in by local-alloc). find_reg's first pass also skips registers nothing has used yet (a call-saved one
   before its first allocation) and those a conflicting lower-priority allocno prefers and it doesn't
   (regs_someone_prefers); a second pass takes any free one. Once one is found, a free preferred register wins
   instead if its REGNO_REG_CLASS is the found one's, or a subset or superset of it (mips.c's mips16 classes: a $t8
   preference, T_REG, loses to a first free $v0-$a3/$s0/$s1): the copy preferences first (a pseudo set from or
   copied to a hard register, merged through a dying copy between pseudos), then the others, in number order.
4. If nothing is free and the pseudo crosses calls, find_reg retries with the call-used registers when
   CALLER_SAVE_PROFITABLE (refs > 4 * calls crossed), never $t8 or HI/LO (losing_caller_save_reg_set: one-register
   REGNO_REG_CLASSes; $t8 is mips16's T_REG), so the first caller-saved one is $t9 (badma.c's rwDMAHandler).
5. Else, for a one-word pseudo, the register local-alloc used least (its local pseudos' refs over their live
   lengths, below this pseudo's) is taken from them and those go to memory (palquant.c's
   RwPalQuantResolvePalette: `$s3`); else it stays in memory.
6. Then reload (`_reload`): each round of the .greg's `Spilling for insn N.` lists gives each insn's needs (how many
   registers of each class its reloads took); find_reload_regs meets them in order_regs_for_reload's ranking over
   the replayed allocation (the registers no pseudo live at the insn has, in number order, then the least used;
   `uses` counts the refs of the pseudos in a register times the number of usable registers from it up, a quirk of
   its loop, so a tie goes to the higher register), and every pseudo live before or after the insn in one of them
   is spilled. finish_spills gives each a register again (retry_global_alloc: find_reg in its classes, without the
   kick-out, never its old register or a spill register of an insn where it lives), or the stack: skyinst.c's
   initVu1DispatchStuff loses its `$fp` quadword, ps2allatomic.c's RpAtomicPS2AllInstanceCallBack its LO-class variables. Over the
   dumps this reproduces every spill register reload chose.
"""
import math
import re

from . import rtl
from .rtl import head, regno, reg_name

FIXED = {0, 1, 26, 27, 28, 29, 31}  # $zero, $at, $k0, $k1, $gp, $sp, $ra (find_reg's used1 starts with them)
CALL_FIXED = FIXED                  # call_fixed_reg_set: find_reg's start when it accepts call-clobbered registers
GLOBAL_GPRS = [r for r in range(2, 32) if r not in (26, 27, 28, 29, 31)]
CALL_USED = rtl.CALL_USED_GPRS | rtl.CALL_USED_FPRS | rtl.CALL_USED_MULT
HARD_LIMIT = rtl.HARD_LIMIT  # the GPRs, the FPRs, the multiply units' HI, LO and their pair
# losing_caller_save_reg_set: the registers whose REGNO_REG_CLASS has one register (CLASS_LIKELY_SPILLED_P), which
# caller-save can't use: mips.c's mips_regno_to_class puts $t8 in T_REG (the mips16 T register), and each multiply
# unit register is a class of its own
LOSING_CALLER_SAVE = frozenset({24}) | rtl.CALL_USED_MULT
ELIMINABLE = frozenset({30})  # the frame pointer (the arg and return address pointers aren't GPRs)
SPILL_FIXED = frozenset({0, 1, 26, 27, 28, 29, 31})  # fixed_regs: never spill registers
# the R5900 port's hard registers above the multiply unit's (up to FIRST_PSEUDO_REGISTER, 116) that
# order_regs_for_reload counts as usable: fitted to the dumps' spill registers
EXTRA_SPILLABLE = 0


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


def spill_rounds(greg):
    """the `Spilling for insn N.` / `Spilling reg R.` lists of each round of reload's loop (a round ends where
    finish_spills printed what it moved, ` Register N now ...`): [[(insn uid, {spill registers})]]"""
    rounds, cur, moved = [], [], False
    for line in greg.splitlines():
        m = re.match(r'Spilling for insn (\d+)\.', line)
        if m:
            if moved:
                rounds.append(cur)
                cur, moved = [], False
            cur.append((int(m.group(1)), set()))
            continue
        m = re.match(r'Spilling reg (\d+)\.', line)
        if m and cur:
            cur[-1][1].add(int(m.group(1)))
            continue
        if re.match(r' Register \d+ now ', line):
            moved = True
        if line.startswith(';; Register dispositions'):
            break
    if cur:
        rounds.append(cur)
    return rounds


def insn_chains(func, hard=False):
    """{insn uid: the pseudos live before or after it} as global.c's build_insn_chain records them (a block's
    live-in set, then each insn's deaths, its stores, and the REG_UNUSED outputs after it); with `hard`, also the
    hard registers live there: {uid: (pseudos, hard registers)}"""
    first = func.first_pseudo
    res = {}
    for b in func.blocks:
        live = set(b.live_regs) - ELIMINABLE
        for ins in b.insns:
            if head(ins) not in rtl.INSN_CODES:
                continue
            seen = set(live)
            for r in rtl.dead_regs(ins, 'REG_DEAD'):
                live.discard(r)
            for kind, d, _ in rtl.sets_of(ins[4]):
                r = rtl.dest_reg(d)
                if r is not None and regno(r) not in ELIMINABLE:
                    live.add(regno(r))
            seen |= live
            for r in rtl.dead_regs(ins, 'REG_UNUSED'):
                live.discard(r)
            ps = {r for r in seen if r >= first}
            res[int(ins[1])] = (ps, {r for r in seen if r < first}) if hard else ps
    return res


def spill_class(r):
    """the class a spill register met a need of: 0 the GPRs, 1 the FPRs, then HI, LO and the pair"""
    return 0 if r < 32 else 1 if r < 64 else r


def order_regs_for_reload(pseudos, hard, renumber, refs, extra=None, fixed=SPILL_FIXED):
    """reload1.c's order_regs_for_reload for one insn: the hard registers no pseudo live there is in (in
    allocation order), then those that are, the fewest uses first; never a fixed one or one live as a hard
    register. Its loop over the hard registers zeroes register i's count at step i, after the steps before it
    have each added the refs of the pseudos in it (pseudos_counted is cleared per step), so a register's uses
    are its pseudos' refs times the number of usable registers from it to the last hard register: of two
    registers with equal refs the higher one goes first"""
    extra = EXTRA_SPILLABLE if extra is None else extra
    bad = set(fixed) | hard
    refs_in = {}
    for x in pseudos:
        r = renumber.get(x)
        if r is not None:
            refs_in[r] = refs_in.get(r, 0) + refs.get(x, 0)
    ok_above = {}
    n = extra
    for r in range(HARD_LIMIT - 1, -1, -1):
        if r not in bad:
            n += 1
        ok_above[r] = n
    uses = {r: refs_in[r] * ok_above[r] for r in refs_in}
    free = [r for r in range(HARD_LIMIT) if r not in bad and not uses.get(r)]
    used = sorted((r for r in range(HARD_LIMIT) if r not in bad and uses.get(r)), key=lambda r: (uses[r], r))
    return free + used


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
        # local-alloc's registers (the .lreg's: the .greg's dispositions are after reload, which may move them)
        self.local = {p: func.local_disp.get(p, r) for p, r in disp.items() if p not in in_order}
        self.local.update({p: r for p, r in func.local_disp.items() if p not in in_order and r < HARD_LIMIT})
        self.calls = {r for r, p in func.pseudos.items() if p.calls}
        self.hard_conf = {p: {x for x in c if x < first} for p, c in conf.items()}
        self.unavailable = rtl.unavailable_hard(func)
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
        for p in conf:
            if p not in rank:
                someone[p] = {}
                continue
            s = {}
            for q in full[rank[p] + 1:]:
                if q in conf[p] or p in conf.get(q, ()):
                    for r in pref.get(q, set()) - pref.get(p, set()):
                        s.setdefault(r, []).append(q)
            someone[p] = s
        res, info = {}, {}
        ever = {}
        pseudos = func.pseudos
        # local-alloc's registers as global.c sees them: local_reg_n_refs / local_reg_live_length per hard register,
        # zero for one the RTL uses itself (regs_ever_live) and once global-alloc gives it to an allocno
        renumber = dict(self.local)
        local_refs, local_len = {}, {}
        for x, r in self.local.items():
            if x in pseudos and r is not None:
                local_refs[r] = local_refs.get(r, 0) + self.refs.get(x, 0)
                local_len[r] = local_len.get(r, 0) + pseudos[x].live_length
        for r in rtl.hard_regs_mentioned(func):
            local_refs.pop(r, None)

        def find_reg(p, cls, losers, accept_call_clobbered, retrying, i):
            """global.c's find_reg: (register or None, how, skipped)"""
            ps = pseudos.get(p)
            m = ps.mode if ps else None
            if accept_call_clobbered:
                used1 = set(CALL_FIXED) | self.unavailable | set(self.hard_conf[p])
            elif p in self.calls:
                used1 = set(FIXED) | self.unavailable | set(CALL_USED)
            else:
                used1 = set(FIXED) | self.unavailable
            used1 |= losers
            used1 |= set(range(HARD_LIMIT)) - rtl.class_regs(cls)
            used2 = set(used1)
            used1 |= hardconf[p] - (set(CALL_USED) - self.hard_conf[p] if accept_call_clobbered else set())
            by = {}
            for q in pconf[p]:
                # hard_reg_conflicts only grows: a conflicting pseudo reload spilled still holds its old register
                for r in ever.get(q, ()):
                    used1.add(r)
                    by.setdefault(r, []).append(q)
            best = None
            how = None
            skipped = []
            for pas in (0, 1):
                used = set(used1)
                if pas == 0:
                    used |= {r for r in range(HARD_LIMIT) if r not in used_so_far}
                    used |= set(someone[p])
                best = next((r for r in range(HARD_LIMIT) if r not in used and rtl.hard_regno_mode_ok(r, m)), None)
                if best is None:
                    continue
                plain = best
                compatible = lambda r: (r not in used and rtl.hard_regno_mode_ok(r, m)
                                        and rtl.regno_classes_compatible(r, plain))
                cp = [r for r in sorted(self.copies.get(p, set()) & pref.get(p, set())) if compatible(r)]
                pr = [r for r in sorted(pref.get(p, ())) if compatible(r)]
                how = 'pass %d' % (pas + 1)
                if cp:
                    best, how = cp[0], how + ', copy preference'
                elif pr:
                    best, how = pr[0], how + ', preference'
                else:
                    how += ', first free'
                for r in range(HARD_LIMIT):
                    if r >= plain:
                        break
                    if r in rtl.class_regs(cls) and r not in FIXED and r not in self.unavailable:
                        skipped.append((r, self._reason(p, r, pas, hardconf, by, local_conf, someone,
                                                        used_so_far, losers)))
                break
            if best is None and not accept_call_clobbered and p in self.calls:
                refs, ncalls = self.refs.get(p, 0), ps.calls if ps else 0
                if refs > 4 * ncalls:  # CALLER_SAVE_PROFITABLE: a call-used register saved around calls
                    b2, how2, sk2 = find_reg(p, cls, losers | LOSING_CALLER_SAVE, True, retrying, i)
                    if b2 is not None:
                        return b2, 'caller-save retry (refs %d > 4 x %d calls), %s' % (refs, ncalls, how2), sk2
            if best is None and not retrying and (ps.size if ps else 1) == 1:
                # a register local-alloc used less than this allocno would: kick its local pseudos out
                for r in range(HARD_LIMIT - 1, -1, -1):
                    if local_refs.get(r) and r not in used2 and rtl.hard_regno_mode_ok(r, m) \
                            and local_len.get(r) and self.pri_len(p) \
                            and local_refs[r] / local_len[r] < self.refs.get(p, 0) / self.pri_len(p):
                        kicked = [x for x, y in renumber.items() if y == r]
                        for x in kicked:
                            renumber[x] = None
                            res[x] = None
                        i['kicked'] = kicked
                        return r, 'local-alloc\'s %s used less (%d refs over %d) than this would: kicked out %s' % (
                            reg_name(r), local_refs[r], local_len[r], ','.join(map(str, kicked))), []
            return best, how, skipped

        for step, p in enumerate(order):
            i = dict(step=step, rank=rank.get(p))
            info[p] = i
            ps = pseudos.get(p)
            pcls = ps.pref_class if ps else 'GR_REGS'
            acls = ps.alt_class if ps else 'ALL_REGS'
            best, how, skipped = find_reg(p, pcls, set(), False, False, i)
            if best is None and acls != 'NO_REGS':
                best, how, skipped = find_reg(p, acls, set(), False, False, i)
                if how:
                    how = '%s had nothing free; alternate class %s, %s' % (pcls, acls, how)
            res[p] = best
            if best is not None:
                ever.setdefault(p, set()).add(best)
                renumber[p] = best
                used_so_far.add(best)
                local_refs.pop(best, None)
                i['why'] = how + ('; skipped ' + rtl.skip_text(skipped) if skipped else '')
            elif ps and not any(rtl.hard_regno_mode_ok(r, ps.mode) for r in rtl.class_regs(pcls)
                                | rtl.class_regs(acls if acls != 'NO_REGS' else pcls)):
                i['why'] = 'its class (%s) can\'t hold its mode (%s): memory' % (pcls, ps.mode)
            else:
                refs, ncalls = self.refs.get(p, 0), ps.calls if ps else 0
                i['why'] = 'no register free' + (' (crosses calls, refs %d <= 4 x %d: no caller-save)' % (refs, ncalls)
                                                 if p in self.calls and refs <= 4 * ncalls else '')
        for p, r in renumber.items():
            if r is not None:
                ever.setdefault(p, set()).add(r)
        self._reload(res, info, renumber, find_reg)
        return res, info

    def _reload(self, res, info, renumber, find_reg):
        """reload1.c's spilling, one pass per round of the .greg's `Spilling for insn N.` lists (the hard registers
        each insn's reloads took, `Spilling reg R.`): find_reload_regs marks every pseudo live before or after such an
        insn (build_insn_chain's sets) in one of its spill registers as spilled, and finish_spills gives each a
        register again with retry_global_alloc: find_reg in its classes, never one it had or one that is a spill
        register of an insn needing reloads where it lives (pseudo_forbidden_regs), else the stack"""
        func = self.func
        rounds = spill_rounds(func.greg)
        if not rounds:
            return
        hard_chains = insn_chains(func, True)
        chains = {u: c[0] for u, c in hard_chains.items()}
        previous = {}
        notes = []
        self.spill_differs = []
        for n, dump_spills in enumerate(rounds):
            # find_reload_regs: each insn's needs (how many registers of each class its reloads took in the dump)
            # met from order_regs_for_reload's ranking over the replayed allocation, the classes in order
            spills = []
            for uid, regs in dump_spills:
                if uid not in hard_chains:
                    spills.append((uid, regs))
                    continue
                pot = order_regs_for_reload(*hard_chains[uid], renumber, self.refs,
                                            fixed=SPILL_FIXED | self.unavailable)
                got = set()
                for cls in sorted({spill_class(r) for r in regs}):
                    k = sum(1 for r in regs if spill_class(r) == cls)
                    got |= set([r for r in pot if spill_class(r) == cls][:k])
                if got != regs:
                    self.spill_differs.append((n + 1, uid, sorted(regs), sorted(got)))
                spills.append((uid, got))
            spilled = set()
            for uid, regs in spills:
                for x in chains.get(uid, ()):
                    if renumber.get(x) is not None and renumber[x] in regs:
                        spilled.add(x)
            if not spilled:
                continue
            forbidden = {}
            for uid, regs in spills:
                for x in chains.get(uid, ()):
                    forbidden.setdefault(x, set()).update(regs)
            for x in spilled:
                previous.setdefault(x, set()).add(renumber[x])
                renumber[x] = None
            for x in sorted(spilled):
                old = sorted(previous[x])
                losers = forbidden.get(x, set()) | previous[x]
                best = None
                if x in self.conf:
                    ps = func.pseudos.get(x)
                    i = info.setdefault(x, dict(step=None, rank=None, why=''))
                    pcls = ps.pref_class if ps else 'GR_REGS'
                    acls = ps.alt_class if ps else 'ALL_REGS'
                    best, how, _ = find_reg(x, pcls, losers, False, True, i)
                    if best is None and acls != 'NO_REGS':
                        best, how, _ = find_reg(x, acls, losers, False, True, i)
                renumber[x] = best
                if x in res or best is not None:
                    res[x] = best
                text = 'reload (round %d) spilled it from %s (a spill register of an insn where it lives); ' \
                    'retry_global_alloc: %s' % (n + 1, '/'.join(reg_name(r) for r in old),
                                                reg_name(best) if best is not None else 'the stack')
                notes.append('%d: %s' % (x, text))
                if x in info:
                    info[x]['why'] = (info[x]['why'] + '; ' if info[x].get('why') else '') + text
        self.reload_notes = notes

    def pri_len(self, p):
        ps = self.func.pseudos.get(p)
        return ps.live_length if ps else 0

    def _reason(self, p, r, pas, hardconf, by, local_conf, someone, used_so_far, losers=()):
        if r in losers:
            return 'can\'t be caller-saved (a one-register class)'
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
