"""Replay of local-alloc.c's block_alloc (GCC 2.95) from a function's .lreg, block by block.

The model, per basic block:

1. Candidates: the pseudos the .lreg places `in block B` that don't `die in 2 places`.
2. Walking the block's insns (each counts 2: an input dies at 2n, an output is born at 2n, a clobber at 2n - 1), an
   insn's first output is tied to the first of its register inputs that dies there and is itself a local candidate
   already given a quantity (combine_regs): the two become one quantity with both refs. A tie to or from a hard
   register instead records a suggested register (qty_phys_sugg; `copy` ones when the source is the register
   itself). Not through a sign/zero extension inside an operation, not across SF/DF and integer modes, not between
   a HI/LO-class pseudo and a general one (reg_meets_class_p), not for an `=&` (earlyclobber) asm output; a
   conditional move (if_then_else) only tries its two arms, not the condition's register; a multi-output asm numbers
   its outputs last first.
3. Hard registers live into the block, set or clobbered in it hold their register over their life.
4. Quantities with a suggested register are coloured first (qty_sugg_compare: the copy-suggested ones first, fewest
   suggestions first, then priority), each taking the first free suggested one; then all the others by priority
   `floor_log2(refs) * refs * size * 10000 / (death - birth)`, highest first, ties by quantity number. With exactly 2
   or 3 quantities the block isn't qsorted: slots are swapped by comparing quantities 0, 1 and 2 by number.
5. Each takes the first free register in number order ($v0 $v1 $a0-$a3 $t0-$t7 $s0-$s7 $t8 $t9 $ra, or the FPRs),
   call-saved ones only if it crosses a call. It first tries the fake lifetime: its life widened by one insn each
   side, so it avoids a register held just before its birth or just after its death; only if that fails its real
   life. Whatever range it got is marked held (post_mark_life), the widened one too.
6. HI/LO preferred quantities (the multiply unit's classes) aren't modelled: they take the dump's register,
   holding it over their life if it's a GPR. A quantity whose class can't hold its mode (an int punned as a float:
   FP_REGS and SImode) gets no register.
"""
import math

from . import rtl
from .rtl import head, mode, regno, sets_of, dest_reg, strip_subreg, reg_name

# the GPRs local-alloc may give (GENERAL_REGS minus the fixed ones): $v0-$t9 and $ra
LOCAL_GPRS = [r for r in range(2, 32) if r not in (26, 27, 28, 29, 30)]

# QTY_CMP_SUGG's FIRST_PSEUDO_REGISTER: any value above the number of hard registers orders the same
SUGG_SCALE = 1000

# a sign or zero extension inside a binary operation is one operand of the pattern (a predicate on the expression),
# not the register under it: no tie through it (skyblit.c's _rwSkyRasterClearRect)
NESTED_OPERANDS = ('sign_extend', 'zero_extend')


def src_operands(src):
    """the top-level register operands of a source, in operand order (no addresses)"""
    if head(src) in ('reg', 'subreg'):
        return [src]
    if head(src) == 'mem':
        return []
    if head(src) == 'call':  # call_value: the address register is an operand of its own
        a = src[1][1] if head(src[1]) == 'mem' else None
        return [a] if head(a) == 'reg' else []
    if head(src) == 'if_then_else':
        # a conditional move (movn/movz): each alternative has one arm matching operand 0 ("0"), so block_alloc
        # skips the operands that never match it, the condition's register among them, and tries the arms in order
        return [y for y in src[2:4] if head(y) in ('reg', 'subreg')]
    if head(src) == 'asm_operands':
        vec = [v for v in src[1:] if isinstance(v, list) and v and v[0] == '[']
        return [y for y in vec[0][1:]] if vec else []
    res = []
    if isinstance(src, list):
        for y in src[1:]:
            if head(y) in ('reg', 'subreg'):
                res.append(y)
            elif isinstance(y, list) and head(y) not in ('mem', 'const_int', 'symbol_ref', 'label_ref', None) \
                    and head(y) not in NESTED_OPERANDS:
                res += src_operands(y)
    return res


def priority(q):
    return int((math.floor(math.log2(q['refs'])) * q['refs'] * q['size'] if q['refs'] > 0 else 0)
               / max(1, q['death'] - q['birth']) * 10000)


def is_float_mode(m):
    return m in ('SF', 'DF')


def replay(func, refs=None, only_block=None):
    """block_alloc over each block. Returns (result, quantities): result {pseudo: hard register or None}, and each
    block's quantities in colouring order as dicts with their inputs and an `why` explanation. `refs` {pseudo: n}
    overrides the dump's refs (a what-if)."""
    first = func.first_pseudo
    regs = func.pseudos
    disp = func.local_disp
    refs = refs or {}
    res = {}
    allq = []
    for b in func.blocks:
        if only_block is not None and b.n != only_block:
            continue
        cand = {r for r, v in regs.items() if v.block == b.n and not v.dies_twice}
        reg_qty = {}
        qtys = []
        live_hard = {r for r in b.live if r < 64}
        live_at = {}
        holder = {}  # (index, hard register) -> what holds it there, for the explanations
        n = 0

        def ref_count(r):
            return refs.get(r, regs[r].refs)

        def newq(r, birth):
            p = regs[r]
            q = dict(id=len(qtys), block=b.n, regs=[r], birth=birth, death=-1, refs=ref_count(r), size=p.size,
                     calls=p.calls, sugg=[], copy_sugg=[], fp=p.fp, fits=p.fits_class, special=p.special, ties=[])
            qtys.append(q)
            reg_qty[r] = q
            return q

        def hold(i, r, who):
            live_at.setdefault(i, set()).add(r)
            holder.setdefault((i, r), who)

        def scan_insn(ins, n):
            uid = ins[1]
            pat = ins[4]
            dead = rtl.dead_regs(ins, 'REG_DEAD')
            unused = rtl.dead_regs(ins, 'REG_UNUSED')
            ss = sets_of(pat)
            realsets = [s for s in ss if s[0] == 'set' and dest_reg(s[1]) is not None]
            combined = None
            outs = realsets
            is_asm = any(head(s[2]) == 'asm_operands' for s in realsets)
            if is_asm and len(realsets) > 1:
                outs = list(reversed(realsets))  # gcc numbers a multi-output asm last output first
            if outs:
                kind, d, src = outs[0]
                earlyclobber = head(src) == 'asm_operands' and any(
                    isinstance(v, list) and v and isinstance(v[0], tuple) and v[0][1].startswith('=&')
                    for v in src[2:3])
                s0 = regno(dest_reg(d))
                if not earlyclobber:
                    copy = head(src) in ('reg', 'subreg')
                    for op in src_operands(src):
                        r1 = strip_subreg(op)
                        if head(r1) != 'reg':
                            continue
                        u = regno(r1)
                        if u == s0:
                            continue
                        if u < first and s0 < first:
                            continue
                        if u >= first and u not in reg_qty:
                            continue
                        if s0 >= first and s0 not in cand:
                            continue
                        if u < first:
                            if u >= 64:
                                continue
                            q = reg_qty.get(s0) or newq(s0, 2 * n)
                            (q['copy_sugg'] if copy else q['sugg']).append(u)
                            continue
                        if s0 < first:
                            if s0 < 64:
                                q = reg_qty[u]
                                (q['copy_sugg'] if copy else q['sugg']).append(s0)
                            continue
                        if s0 in reg_qty:
                            continue
                        if is_float_mode(mode(r1)) != is_float_mode(mode(dest_reg(d))):
                            continue  # MODES_TIEABLE_P
                        if u in dead and regs[s0].special != reg_qty[u]['special']:
                            # reg_meets_class_p: a multiply's HI/LO-class result and a general register quantity
                            # don't tie (neither class contains the other)
                            continue
                        if u in dead:
                            q = reg_qty[u]
                            q['regs'].append(s0)
                            reg_qty[s0] = q
                            q['refs'] += ref_count(s0)
                            q['calls'] += regs[s0].calls
                            q['size'] = max(q['size'], regs[s0].size)
                            q['ties'].append((s0, u, uid))
                            combined = u
                            break
            # deaths
            for r in dead:
                if r == combined:
                    continue
                if r < first:
                    live_hard.discard(r)
                elif r in reg_qty:
                    reg_qty[r]['death'] = 2 * n
            # births (note_stores walks a PARALLEL backwards)
            for kind, d, src in reversed(ss):
                r = dest_reg(d)
                if r is None:
                    continue
                rn = regno(r)
                birth = 2 * n - (1 if kind == 'clobber' else 0)
                if rn < first:
                    if rn < 64:
                        live_hard.add(rn)
                        if birth < 2 * n:
                            hold(birth, rn, 'hard register (clobbered)')
                elif rn in cand:
                    q = reg_qty.get(rn) or newq(rn, birth)
                    q['death'] = -1
            for r in unused:
                if r < first:
                    live_hard.discard(r)
                    hold(2 * n, r, 'hard register (set, unused)')
                elif r in reg_qty:
                    reg_qty[r]['death'] = 2 * n + 1
            return combined

        for ins in b.insns:
            if head(ins) != 'note':
                n += 1
            if head(ins) in rtl.INSN_CODES:
                scan_insn(ins, n)
            # the hard registers live after it (a block starting with notes records the incoming ones at 0)
            for i in (2 * n, 2 * n + 1):
                for r in live_hard:
                    hold(i, r, 'hard register (live)')
        last = n
        for q in qtys:
            if q['death'] < 0:
                q['death'] = 2 * last + 1
            q['pri'] = priority(q)

        def blocked(q, b0, d0):
            """{register: reason} for the registers this quantity can't take over [b0, d0)"""
            why = {}
            if q['calls']:
                for r in rtl.CALL_USED_GPRS | rtl.CALL_USED_FPRS:
                    why[r] = 'call-used, crosses %d call%s' % (q['calls'], 's' if q['calls'] > 1 else '')
            for i in range(b0, d0):
                for r in live_at.get(i, ()):
                    why.setdefault(r, holder.get((i, r), '?') + ' at %d' % i)
            return why

        def find_free(q, b0, d0, sugg=None):
            if not q['fits']:
                return None
            used = set(range(0, 64)) - (set(range(32, 64)) if q['fp'] else set(LOCAL_GPRS))
            if q['calls']:
                used |= rtl.CALL_USED_GPRS | rtl.CALL_USED_FPRS
            for i in range(b0, d0):
                used |= live_at.get(i, set())
            avoid = used if sugg is None else used | (set(range(64)) - set(sugg))
            for r in range(64):
                if r not in avoid:
                    who = 'q%d (%s)' % (q['id'], ','.join(map(str, q['regs'])))
                    for i in range(b0, d0):  # post_mark_life over the range searched (the fake one too)
                        hold(i, r, who)
                    return r
            return None

        def sugg_count(q):
            # qty_sugg_compare's QTY_CMP_SUGG: the number of copy suggestions, else the number of others times
            # FIRST_PSEUDO_REGISTER (so the copy-suggested quantities go first), 0 for none
            return len(set(q['copy_sugg'])) or len(set(q['sugg'])) * SUGG_SCALE

        def small_sort(keyf):
            # block_alloc sorts 2 or 3 quantities by hand, comparing quantities 0, 1 and 2 by number, not the
            # ones in those slots: case 3 swaps slots 0/1 if q0 > q1, slots 1/2 if q1 > q2, then (case 2)
            # slots 0/1 if q0 > q1
            order = list(qtys)
            cmp = lambda a, c: keyf(qtys[a]) > keyf(qtys[c])
            if len(qtys) == 3:
                if cmp(0, 1):
                    order[0], order[1] = order[1], order[0]
                if cmp(1, 2):
                    order[2], order[1] = order[1], order[2]
            if len(qtys) in (2, 3):
                if cmp(0, 1):
                    order[0], order[1] = order[1], order[0]
                return order
            return sorted(qtys, key=lambda q: (keyf(q), q['id']))

        quirk = len(qtys) == 3  # with 2 the hand sort is an ordinary one
        step = 0
        sq = [q for q in small_sort(lambda q: (sugg_count(q), -q['pri'])) if q['sugg'] or q['copy_sugg']]
        for q in sq:
            r = None
            tried = []
            if q['copy_sugg']:
                why = blocked(q, q['birth'], q['death'])
                r = find_free(q, q['birth'], q['death'], q['copy_sugg'])
                tried.append(('copy', q['copy_sugg'], why))
            if r is None and q['sugg']:
                why = blocked(q, q['birth'], q['death'])
                r = find_free(q, q['birth'], q['death'], q['sugg'])
                tried.append(('', q['sugg'], why))
            q['reg'] = r
            q['step'] = step
            step += 1
            notes = []
            for kind, sugg, why in tried:
                s = ', '.join('%s%s' % (reg_name(x), ' (%s)' % why[x] if x in why else '') for x in sorted(set(sugg)))
                notes.append('suggested%s %s' % (' by a copy' if kind else '', s))
            q['why'] = '; '.join(notes) + (' -> taken' if r is not None else ' -> none free, left to the priority pass')
        order = small_sort(lambda q: -q['pri'])
        for q in order:
            if q.get('special'):
                # a multiply's HI/LO scratch that found its class taken falls back to the alternate class (a GPR,
                # over its real life): it holds that register for the quantities coloured after it
                r = q['reg'] = disp.get(q['regs'][0])
                if r is not None and r < 64:
                    for i in range(q['birth'], q['death']):
                        hold(i, r, 'q%d (%s)' % (q['id'], ','.join(map(str, q['regs']))))
                q['why'] = 'HI/LO class: not modelled, the dump\'s register'
                q['step'] = step
                step += 1
                continue
            if q.get('reg') is not None:
                continue
            if not q['fits']:
                q['reg'] = None
                q['step'] = step
                step += 1
                q['why'] = 'its class (FP_REGS) can\'t hold its mode (%s): no register, left to global-alloc' % \
                    regs[q['regs'][0]].mode
                continue
            fb = max(0, q['birth'] - 2 + q['birth'] % 2)
            fd = min(last * 2 + 1, q['death'] + 2 - q['death'] % 2)
            why_fake = blocked(q, fb, fd)
            r = find_free(q, fb, fd)
            if r is not None:
                how, why = 'fake lifetime [%d,%d)' % (fb, fd), why_fake
            else:
                why = blocked(q, q['birth'], q['death'])
                r = find_free(q, q['birth'], q['death'])
                how = 'real lifetime (the fake one [%d,%d) had nothing free)' % (fb, fd)
            q['reg'] = r
            q['step'] = step
            step += 1
            allowed = range(32, 64) if q['fp'] else LOCAL_GPRS
            skipped = [(x, why[x]) for x in allowed if x in why and (r is None or x < r)]
            prev = q.get('why')
            q['why'] = (prev + '; ' if prev else '') + 'by priority, ' + how + \
                ('; skipped ' + rtl.skip_text(skipped) if skipped else '; first free')
        if quirk:
            for q in qtys:
                q['quirk'] = True
        for q in qtys:
            for r in q['regs']:
                res[r] = q['reg']
        allq += sorted(qtys, key=lambda q: q['step'])
    return res, allq


def mismatches(func, res):
    """the pseudos whose replayed register isn't the dump's (GPR/FPR dispositions only)"""
    return [r for r in func.local_disp if r in res and res[r] != func.local_disp[r] and func.local_disp[r] < 64]
