"""Reading ee-gcc 2.95's RTL dumps: the `.lreg` (after local-alloc) and `.greg` (after global-alloc and reload) a
compile with `-dl -dg` writes.

A dump is a series of functions, each starting with `;; Function <name>`. The `.lreg` part of a function has one
`Register N used R times across L insns ...` line per pseudo (flow's and local-alloc's statistics), the
`;; Register N in H.` lines of local-alloc's choices, then the RTL between `;; Start of basic block` / `;; End of basic
block` markers. The `.greg` part has the allocation order (`;; N regs to allocate: ...`), each allocno's conflicts and
preferences and the final dispositions. Everything here is parsed from that text; nothing is taken from GCC.
"""
import re
from dataclasses import dataclass, field

GPR_NAMES = ['zero', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7',
             's0', 's1', 's2', 's3', 's4', 's5', 's6', 's7', 't8', 't9', 'k0', 'k1', 'gp', 'sp', 'fp', 'ra']

# the R5900 port's register file as the allocators see it: 0-31 the GPRs, 32-63 the FPRs, then HI/LO, the second
# multiply unit's HI1/LO1, the accumulator and others, which neither replay models (they're taken from the dump)
FIRST_FPR = 32
LAST_FPR = 63
CALL_USED_GPRS = frozenset(range(1, 16)) | {24, 25, 31}  # $at, $v0-$t7, $t8, $t9, $ra
CALL_USED_FPRS = frozenset(range(32, 52))                 # $f0-$f19


def reg_name(r):
    """a hard register's name ($v0 as `v0`, an FPR as `f12`), `MEM` for no register"""
    if r is None or r < 0:
        return 'MEM'
    if r < 32:
        return GPR_NAMES[r]
    if r <= LAST_FPR:
        return 'f%d' % (r - FIRST_FPR)
    return 'h%d' % r


def skip_text(skipped):
    """[(register, reason)] as `v0 v1 a0: hard conflict; a1: conflicts with 349`, runs of one reason together"""
    out = []
    for r, why in skipped:
        if out and out[-1][1] == why:
            out[-1][0].append(r)
        else:
            out.append(([r], why))
    return '; '.join('%s: %s' % (' '.join(reg_name(r) for r in rs), why) for rs, why in out)


# --- RTL s-expressions -------------------------------------------------------------------------------------------

def tokenize(text):
    toks = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c in ' \t\n':
            i += 1
        elif c in '()[]':
            toks.append(c)
            i += 1
        elif c == '"':
            j = i + 1
            while text[j] != '"':
                j += 2 if text[j] == '\\' else 1
            toks.append(('str', text[i + 1:j]))
            i = j + 1
        else:
            j = i
            while j < n and text[j] not in ' \t\n()[]"':
                j += 1
            toks.append(text[i:j])
            i = j
    return toks


def parse(toks, i=0):
    """nested lists; a vector `[...]` becomes a list whose first element is '['"""
    out = []
    while i < len(toks):
        t = toks[i]
        if t in ('(', '['):
            sub, i = parse(toks, i + 1)
            out.append(sub if t == '(' else ['['] + sub)
        elif t in (')', ']'):
            return out, i + 1
        else:
            out.append(t)
            i += 1
    return out, i


def head(x):
    """an expression's code (`set`, `reg`, `plus`...), without its mode and flags"""
    return x[0].split(':')[0].split('/')[0] if isinstance(x, list) and x and isinstance(x[0], str) else None


def mode(x):
    p = x[0].split(':')
    return p[1] if len(p) > 1 else None


def regno(x):
    return int(x[1])


def notes_of(insn):
    """an insn's REG_NOTES as [(kind, expression)]"""
    k = 5
    while k < len(insn) and not isinstance(insn[k], list):
        k += 1
    # insn[k] is LOG_LINKS, insn[k + 1] REG_NOTES
    notes = insn[k + 1] if k + 1 < len(insn) else ['nil']
    res = []
    while isinstance(notes, list) and notes and notes[0] != 'nil':
        kind = notes[0].split(':')[1] if ':' in notes[0] else 'REG_DEP'
        res.append((kind, notes[1]))
        notes = notes[2] if len(notes) > 2 else ['nil']
    return res


def dead_regs(insn, kind='REG_DEAD'):
    return [regno(x) for k, x in notes_of(insn) if k == kind and head(x) == 'reg']


def sets_of(pat):
    """a pattern's [(kind, dest, src)], kind 'set' or 'clobber', a PARALLEL's in order"""
    h = head(pat)
    if h == 'set':
        return [('set', pat[1], pat[2])]
    if h == 'clobber':
        return [('clobber', pat[1], None)]
    if h == 'parallel':
        res = []
        for y in pat[1][1:]:
            res += sets_of(y)
        return res
    return []


def dest_reg(d):
    """the register a destination sets, through strict_low_part, extracts and subregs (None for memory)"""
    while head(d) in ('strict_low_part', 'zero_extract', 'sign_extract'):
        d = d[1]
    while head(d) == 'subreg':
        d = d[1]
    return d if head(d) == 'reg' else None


def strip_subreg(x):
    while head(x) == 'subreg':
        x = x[1]
    return x


def reg_mentions(x, out):
    """every (reg N) in an expression, in order"""
    if not isinstance(x, list):
        return out
    if head(x) == 'reg':
        out.append(regno(x))
        return out
    for y in x[1:]:
        reg_mentions(y, out)
    return out


def reg_modes(x, out):
    """{register: the mode of its first mention}"""
    if not isinstance(x, list):
        return out
    if head(x) == 'reg':
        out.setdefault(regno(x), mode(x))
        return out
    for y in x[1:]:
        reg_modes(y, out)
    return out


INSN_CODES = ('insn', 'jump_insn', 'call_insn')


# --- dumps -------------------------------------------------------------------------------------------------------

@dataclass
class Pseudo:
    """one `Register N used R times across L insns ...` line of the .lreg"""
    n: int
    refs: int            # REG_N_REFS: each set and use weighted by the loop depth of its block (1 outside loops)
    live_length: int     # REG_LIVE_LENGTH after sched1 and update_equiv_regs
    block: int | None    # the one basic block it lives in (REG_BASIC_BLOCK), None if global
    bytes: int
    calls: int           # calls crossed
    dies_twice: bool     # `dies in 2 places`: not a candidate for local allocation
    fp: bool             # preferred class FP_REGS
    special: bool        # preferred class HI/LO (the multiply/divide unit): not modelled
    lo: bool             # preferred class LO (the global replay leaves these to last)
    text: str
    mode: str | None = None  # its machine mode in the RTL

    @property
    def fits_class(self):
        """whether its preferred class can hold its mode: an FPR only holds SF (DF) values, so an int punned as a
        float (`(subreg:SF (reg:SI N) 0)`, class FP_REGS) gets no register at all"""
        return not self.fp or self.mode in (None, 'SF', 'DF')

    @property
    def size(self):
        """the allocators' size, in 8-byte words (a TImode quadword is 2)"""
        return max(1, (self.bytes + 7) // 8)


@dataclass
class Block:
    n: int
    live: list           # registers live at its start
    insns: list          # parsed insns, code_labels, barriers and notes
    loop_depth: int = 1  # flow's loop depth at the block's head


@dataclass
class Function:
    name: str
    header: str          # the `;; Function` line
    lreg: str            # this function's part of the .lreg
    greg: str | None     # and of the .greg
    first_pseudo: int    # registers below it are hard ones
    pseudos: dict = field(default_factory=dict)
    local_disp: dict = field(default_factory=dict)   # local-alloc's `;; Register N in H`
    blocks: list = field(default_factory=list)


REGISTER_LINE = re.compile(r'^Register (\d+) used (\d+) times across (\d+) insns(.*)$', re.M)


def parse_pseudos(text):
    regs = {}
    for m in REGISTER_LINE.finditer(text):
        r, rest = int(m.group(1)), m.group(4)
        b = re.search(r' in block (\d+)', rest)
        by = re.search(r'(\d+) bytes', rest)
        cc = re.search(r'crosses (\d+) call', rest)
        regs[r] = Pseudo(n=r, refs=int(m.group(2)), live_length=int(m.group(3)),
                         block=int(b.group(1)) if b else None, bytes=int(by.group(1)) if by else 8,
                         calls=int(cc.group(1)) if cc else 0, dies_twice='dies in' in rest, fp='FP_REGS' in rest,
                         special=bool(re.search(r'pref \w*(HI|LO)\w*_REG', rest)),
                         lo=bool(re.search(r'pref LO', rest)), text=m.group(0))
    return regs


def parse_blocks(text):
    """the RTL between the basic block markers, with each block's loop depth (flow.c's calculate_loop_depth: the
    loop notes seen before the block's head, wherever they are)"""
    blocks = []
    cur = None
    if ';; Start of basic block' not in text:
        return blocks
    body = text[text.index(';; Start of basic block'):]
    depth = 1
    before = text[:text.index(';; Start of basic block')]
    depth += before.count('NOTE_INSN_LOOP_BEG') - before.count('NOTE_INSN_LOOP_END')
    for chunk in re.split(r'^(;; (?:Start|End) of basic block .*)$', body, flags=re.M):
        if chunk.startswith(';; Start'):
            live = [int(x) for x in re.findall(r' (\d+)(?= \[\$)', chunk)]
            cur = dict(n=int(re.search(r'block (\d+)', chunk).group(1)), live=live, text='', depth=depth)
            blocks.append(cur)
        elif chunk.startswith(';; End'):
            cur = None
        else:
            if cur is not None:
                cur['text'] += chunk
            depth += chunk.count('NOTE_INSN_LOOP_BEG') - chunk.count('NOTE_INSN_LOOP_END')
    res = []
    for b in blocks:
        tree, _ = parse(tokenize(b['text']))
        insns = [x for x in tree if isinstance(x, list)
                 and head(x) in ('insn', 'jump_insn', 'call_insn', 'code_label', 'barrier', 'note')]
        res.append(Block(n=b['n'], live=b['live'], insns=insns, loop_depth=b['depth']))
    return res


def function_name(header):
    """`;; Function RwBBoxCalculate` -> RwBBoxCalculate; a C++ one's `;; Function struct X * Name(args)` -> Name"""
    s = header[len(';; Function '):].strip()
    if '(' in s:
        s = s[:s.index('(')]
    return s.split()[-1].lstrip('*&') if s.split() else s


def split_functions(text):
    """{header line: that function's text}"""
    parts = re.split(r'^(?=;; Function )', text, flags=re.M)[1:]
    return {p.splitlines()[0]: p for p in parts}


def load_unit_dumps(lreg_text, greg_text):
    """every function of a unit's dumps, in the .lreg's order"""
    # the hard registers end below the unit's lowest pseudo (116 for 2.95.3's R5900 port, 84 for the 2.9 ones):
    # pseudo numbers restart at the same value in each function
    first_pseudo = min((int(x) for x in re.findall(r'^Register (\d+) used', lreg_text, re.M)), default=None)
    gfuncs = split_functions(greg_text) if greg_text else {}
    funcs = []
    for hdr, text in split_functions(lreg_text).items():
        f = Function(name=function_name(hdr), header=hdr, lreg=text, greg=gfuncs.get(hdr),
                     first_pseudo=first_pseudo if first_pseudo is not None else 1 << 30)
        f.pseudos = parse_pseudos(text)
        f.local_disp = {int(a): int(b) for a, b in re.findall(r'^;; Register (\d+) in (\d+)\.', text, re.M)}
        f.blocks = parse_blocks(text)
        modes = {}
        for b in f.blocks:
            for ins in b.insns:
                if head(ins) in INSN_CODES:
                    reg_modes(ins[4], modes)
        for r, p in f.pseudos.items():
            p.mode = modes.get(r)
        funcs.append(f)
    return funcs


def ref_depths(func):
    """{pseudo: {loop depth: mentions}} from the RTL: where its sets and uses are. The dump's refs are flow's count
    weighted by depth (a mention at depth 2 counts 2), taken before combine and sched1, so this is a guide to the
    loop weighting rather than an exact recount"""
    res = {}
    for b in func.blocks:
        for ins in b.insns:
            if head(ins) not in INSN_CODES:
                continue
            for r in reg_mentions(ins[4], []):
                if r >= func.first_pseudo:
                    d = res.setdefault(r, {})
                    d[b.loop_depth] = d.get(b.loop_depth, 0) + 1
    return res


EQUIV_CONSTANT = ('const_int', 'const_double', 'symbol_ref', 'label_ref', 'const', 'high')


def constant_equiv_first_set(func):
    """pseudos whose first set (in insn order) carries a REG_EQUAL/REG_EQUIV note of a constant or symbol address:
    local-alloc.c's update_equiv_regs doubles their live length, which halves their global priority"""
    seen, res = set(), set()
    for b in func.blocks:
        for ins in b.insns:
            if head(ins) not in INSN_CODES:
                continue
            for kind, d, _ in sets_of(ins[4]):
                r = dest_reg(d) if kind == 'set' else None
                if r is None or regno(r) < func.first_pseudo or regno(r) in seen:
                    continue
                seen.add(regno(r))
                if any(k in ('REG_EQUAL', 'REG_EQUIV') and head(x) in EQUIV_CONSTANT for k, x in notes_of(ins)):
                    res.add(regno(r))
    return res
