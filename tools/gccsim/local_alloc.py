"""Replay of local-alloc.c's block_alloc (GCC 2.95) from a function's .lreg, block by block.

The model, per basic block:

1. Candidates: the pseudos the .lreg places `in block B` that don't `die in 2 places`.
2. Walking the block's insns (each counts 2: an input dies at 2n, an output is born at 2n, a clobber at 2n - 1), an
   insn's first output is tied to the first of its register inputs that dies there and is itself a local candidate
   already given a quantity (combine_regs): the two become one quantity with both refs. A tie to or from a hard
   register instead records a suggested register (qty_phys_sugg; `copy` ones when the source is the register
   itself; never $t8 or a multiply unit register, one-register REGNO_REG_CLASSes: CLASS_LIKELY_SPILLED_P). Not
   through a sign/zero extension inside an operation, not across SF/DF and integer modes, not between pseudos whose
   preferred classes don't contain one another (reg_meets_class_p: a HI/LO-class pseudo and a general one); a tie
   narrows the quantity's classes (update_qty_class). A conditional move (if_then_else) only tries its two arms,
   not the condition's register. An asm's operands are numbered as extract_insn does (its outputs in the PARALLEL's
   order, then its inputs); operand 0 isn't tied if it's an `=&` (earlyclobber) output, and an input that must
   match it ("0") is the only one tried, and a copy tie.
3. Hard registers live into the block, set or clobbered in it hold their register over their life.
4. Quantities with a suggested register are coloured first (qty_sugg_compare: the copy-suggested ones first, fewest
   suggestions first, then priority), each taking the first free suggested one; then all the others by priority
   `floor_log2(refs) * refs * size * 10000 / (death - birth)`, highest first, ties by quantity number. With exactly 2
   or 3 quantities the block isn't qsorted: slots are swapped by comparing quantities 0, 1 and 2 by number.
5. Each takes the first free register of its preferred class (regclass.c's, from the .lreg's `pref X, else Y` /
   `X or none`) in number order ($v0 $v1 $a0-$a3 $t0-$t7 $s0-$s7 $t8 $t9 $ra, the FPRs, then the multiply unit's
   HI 64, LO 65, HI/LO pair 66) that can hold its mode, call-saved ones only if it crosses a call (else the
   call-used ones when CALLER_SAVE_PROFITABLE, never $t8 or HI/LO: losing_caller_save_reg_set). It first tries the
   fake lifetime: its life widened by one insn each side, so it avoids a register held just before its birth or
   just after its death; only if that fails its real life. Whatever range it got is marked held (post_mark_life),
   the widened one too.
6. If its preferred class has nothing free (a multiply's HI/LO scratch whose register another multiply holds), it
   tries the alternate class (HI01_AND_GR_REGS: the GPRs) over the fake lifetime and then, whatever that found,
   over the real one: block_alloc doesn't stop after the first search, so the register the fake search marked stays
   held and the quantity takes the next one. A multiply's three scratches next to another multiply so hold six
   GPRs (skyblit.c's _rwSkyRasterRender: the blend loops' t5-s1). The 2.9 ports give the second multiply unit's
   registers (76-78) first; the 2.95 ports never do (rtl.unavailable_hard). A quantity whose class can't hold its
   mode (an int punned as a float: FP_REGS and SImode) gets no register.
"""
import math

from . import rtl
from .rtl import head, mode, regno, sets_of, dest_reg, strip_subreg, reg_name

# the GPRs local-alloc may give (GENERAL_REGS minus the fixed ones): $v0-$t9 and $ra
LOCAL_GPRS = [r for r in range(2, 32) if r not in (26, 27, 28, 29, 30)]
# what find_free_reg never gives: the fixed registers and the eliminable frame pointer (and rtl.unavailable_hard)
LOCAL_FIXED = frozenset(range(32)) - set(LOCAL_GPRS)
# the hard registers it searches: the GPRs, the FPRs and the multiply units' HI, LO and their pair
HARD_LIMIT = rtl.HARD_LIMIT
CALL_USED = rtl.CALL_USED_GPRS | rtl.CALL_USED_FPRS | rtl.CALL_USED_MULT
# losing_caller_save_reg_set: the registers whose REGNO_REG_CLASS has one register (CLASS_LIKELY_SPILLED_P), which
# caller-save can't use: mips.c's mips_regno_to_class puts $t8 in T_REG (the mips16 T register), and each multiply
# unit register is a class of its own
LOSING_CALLER_SAVE = frozenset({24}) | rtl.CALL_USED_MULT


def meets_class(rclass, qclass):
    """reg_meets_class_p: one class contains the other"""
    return rtl.class_subset(rclass, qclass) or rtl.class_subset(qclass, rclass)


def update_qty_class(q, p):
    """update_qty_class: a tied pseudo's narrower preferred or alternate class becomes the quantity's"""
    if rtl.class_subset(p.pref_class, q['min_class']):
        q['min_class'] = p.pref_class
    if rtl.class_subset(p.alt_class, q['alt_class']):
        q['alt_class'] = p.alt_class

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


def requires_inout(p):
    """local-alloc.c's requires_inout: the number of alternatives of constraint `p` that need operand 0's register"""
    n = 0
    found_zero = reg_allowed = False
    i = 0
    while i < len(p):
        c = p[i]
        i += 1
        if c in '=+?#&!*%m<>VoEFGHsinIJKLMNOPX':
            continue
        if c == ',':
            if found_zero and not reg_allowed:
                n += 1
            found_zero = reg_allowed = False
        elif c == '0':
            found_zero = True
        elif c.isdigit():
            while i < len(p) and p[i].isdigit():
                i += 1
        else:
            reg_allowed = True
    if found_zero and not reg_allowed:
        n += 1
    return n


def string_of(x):
    """a string operand of the RTL (`"=r"`, or `("0")` inside an asm_input)"""
    while isinstance(x, list) and x:
        x = x[0]
    return x[1] if isinstance(x, tuple) else ''


def asm_tie_operands(pat):
    """an asm's operands as extract_insn numbers them (decode_asm_operands: the outputs in the PARALLEL's order,
    then the inputs) and the ones block_alloc may tie to operand 0: ([sets in operand order], ([operands to try],
    may_save_copy)), or (sets, None) when operand 0 can't be tied (an earlyclobber, or a lone operand). When an
    input must match operand 0 ("0" in every alternative) only it is tried, and a tie to it is a copy."""
    sets = []
    for kind, d, src in sets_of(pat):
        if kind != 'set':
            break
        sets.append((kind, d, src))
    asm = sets[0][2]
    vecs = [v for v in asm[1:] if isinstance(v, list) and v and v[0] == '[']
    inputs = vecs[0][1:] if vecs else []
    in_cons = [string_of(x[1]) for x in vecs[1][1:]] if len(vecs) > 1 else []
    ops = [d for _, d, _ in sets] + list(inputs)
    cons = [string_of(src[2]) for _, _, src in sets] + in_cons
    if len(ops) < 2 or not cons[0].startswith('=') or cons[0][1:2] == '&':
        return sets, None
    n_alts = cons[0].count(',') + 1
    must_match_0 = -1
    n_matching = 0
    for i in range(1, len(ops)):
        m = requires_inout(cons[i])
        n_matching += m
        if m == n_alts:
            must_match_0 = i
    tries = []
    for i in range(1, len(ops)):
        if must_match_0 >= 0 and i != must_match_0 \
                and not (i == must_match_0 + 1 and cons[i - 1][:1] == '%') \
                and not (i == must_match_0 - 1 and cons[i][:1] == '%'):
            continue
        if n_matching == n_alts and requires_inout(cons[i]) == 0:
            continue
        if head(ops[i]) in ('reg', 'subreg'):
            tries.append(ops[i])
    return sets, (tries, must_match_0 >= 0)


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
    fixed = LOCAL_FIXED | rtl.unavailable_hard(func)
    for b in func.blocks:
        if only_block is not None and b.n != only_block:
            continue
        cand = {r for r, v in regs.items() if v.block == b.n and not v.dies_twice}
        reg_qty = {}
        qtys = []
        live_hard = {r for r in b.live if r < HARD_LIMIT}
        live_at = {}
        holder = {}  # (index, hard register) -> what holds it there, for the explanations
        n = 0

        def ref_count(r):
            return refs.get(r, regs[r].refs)

        def newq(r, birth):
            p = regs[r]
            q = dict(id=len(qtys), block=b.n, regs=[r], birth=birth, death=-1, refs=ref_count(r), size=p.size,
                     calls=p.calls, sugg=[], copy_sugg=[], ties=[], mode=p.mode,
                     min_class=p.pref_class, alt_class=p.alt_class)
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
            tie_ops = None
            if is_asm:
                outs, tie_ops = asm_tie_operands(pat)
            if outs:
                kind, d, src = outs[0]
                earlyclobber = head(src) == 'asm_operands' and tie_ops is None
                s0 = regno(dest_reg(d))
                if not earlyclobber:
                    copy = head(src) in ('reg', 'subreg')
                    if tie_ops is not None:
                        copy = tie_ops[1]
                    for op in (tie_ops[0] if tie_ops is not None else src_operands(src)):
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
                            if u >= 64 or u == 24:  # REGNO_REG_CLASS one register: CLASS_LIKELY_SPILLED_P
                                continue
                            q = reg_qty.get(s0) or newq(s0, 2 * n)
                            (q['copy_sugg'] if copy else q['sugg']).append(u)
                            continue
                        if s0 < first:
                            if s0 < 64 and s0 != 24:
                                q = reg_qty[u]
                                (q['copy_sugg'] if copy else q['sugg']).append(s0)
                            continue
                        if s0 in reg_qty:
                            continue
                        if is_float_mode(mode(r1)) != is_float_mode(mode(dest_reg(d))):
                            continue  # MODES_TIEABLE_P
                        if u in dead and not meets_class(regs[s0].pref_class, reg_qty[u]['min_class']):
                            # reg_meets_class_p: a multiply's HI/LO-class result and a general register quantity
                            # don't tie (neither class contains the other)
                            continue
                        if u in dead:
                            q = reg_qty[u]
                            update_qty_class(q, regs[s0])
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
                    if rn < HARD_LIMIT:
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

        def find_free(q, b0, d0, sugg=None, cls=None, accept_call_used=False):
            """find_free_reg: the first register of the class (number order) free over [b0, d0) that can hold
            the quantity's mode, only the suggested ones if `sugg`; marks it held over that range. A quantity
            crossing calls avoids the call-used registers unless CALLER_SAVE_PROFITABLE lets the retry take one."""
            cls = q['min_class'] if cls is None else cls
            used = set(fixed)
            if accept_call_used:
                used |= LOSING_CALLER_SAVE
            elif q['calls']:
                used |= CALL_USED
            for i in range(b0, d0):
                used |= live_at.get(i, set())
            used |= set(range(HARD_LIMIT)) - rtl.class_regs(cls)
            avoid = used if sugg is None else used | (set(range(HARD_LIMIT)) - set(sugg))
            for r in range(HARD_LIMIT):
                if r not in avoid and rtl.hard_regno_mode_ok(r, q['mode']):
                    who = 'q%d (%s)' % (q['id'], ','.join(map(str, q['regs'])))
                    for i in range(b0, d0):  # post_mark_life over the range searched (the fake one too)
                        hold(i, r, who)
                    return r
            if sugg is None and not accept_call_used and q['calls'] and q['refs'] > 4 * q['calls']:
                return find_free(q, b0, d0, None, cls, True)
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
            if q.get('reg') is not None:
                continue
            fb = max(0, q['birth'] - 2 + q['birth'] % 2)
            fd = min(last * 2 + 1, q['death'] + 2 - q['death'] % 2)
            why = blocked(q, fb, fd)
            r = None
            how = []
            if q['min_class'] != 'NO_REGS':
                r = find_free(q, fb, fd)
                if r is not None:
                    how.append('fake lifetime [%d,%d)' % (fb, fd))
                else:
                    why = blocked(q, q['birth'], q['death'])
                    r = find_free(q, q['birth'], q['death'])
                    how.append('real lifetime (the fake one [%d,%d) had nothing free)' % (fb, fd))
            cls = q['min_class']
            if r is None and q['alt_class'] != 'NO_REGS':
                # the alternate class: block_alloc searches it over the fake lifetime and then, whatever that
                # found, over the real one; the fake search's register stays marked held (post_mark_life), so
                # the real one takes the next free register and both are lost to the quantities coloured later
                cls = q['alt_class']
                leaked = find_free(q, fb, fd, cls=cls)
                why = blocked(q, q['birth'], q['death'])
                r = find_free(q, q['birth'], q['death'], cls=cls)
                how = ['%s found nothing free; alternate class %s%s' % (
                    q['min_class'], cls, ', the fake lifetime\'s search holding %s' % reg_name(leaked)
                    if leaked is not None else '')]
            q['reg'] = r
            q['step'] = step
            step += 1
            allowed = [x for x in range(HARD_LIMIT) if x in rtl.class_regs(cls) and x not in fixed]
            skipped = [(x, why[x]) for x in allowed if x in why and (r is None or x < r)]
            prev = q.get('why')
            if r is None and not any(rtl.hard_regno_mode_ok(x, q['mode']) for x in allowed):
                text = 'its class (%s) can\'t hold its mode (%s): no register, left to global-alloc' % (
                    cls, q['mode'])
            else:
                text = 'by priority, ' + '; '.join(how) + \
                    ('; skipped ' + rtl.skip_text(skipped) if skipped else '; first free')
            q['why'] = (prev + '; ' if prev else '') + text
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
    return [r for r in func.local_disp if r in res and res[r] != func.local_disp[r] and func.local_disp[r] < HARD_LIMIT]
