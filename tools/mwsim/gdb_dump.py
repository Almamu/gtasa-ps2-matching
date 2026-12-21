"""gdb script: run mwccps2.exe (3.0b52) under wibo and write its register allocator's input and output as JSON lines.

Run by tools/mwsim/dump.py as `gdb -nx --batch -x gdb_dump.py --args wibo mwccps2.exe <the unit's command line>`, in
gdb's own Python (it imports nothing from tools/). Settings come from the environment:

    MWSIM_OUT    the JSON lines file to write
    MWSIM_FUNC   dump only functions whose link name contains this ('' for all)
    MWSIM_EXACT  '1': only the function whose link name is MWSIM_FUNC
    MWSIM_PCODE  '0': leave out the code (faster; the replay then can't name values or map them to the game's code)

wibo maps mwccps2.exe at its own image base and runs it as native 32-bit code, so the compiler's addresses are the
ones in the executable. The image isn't mapped at `starti`, so the first stop is a *hardware* breakpoint on the
per-function back end; once it's hit the others are set as ordinary breakpoints. Every breakpoint's stop() reads
memory and returns False, so the compile runs through.

Where things are (Coloring.c and its callers):

    0x436b50  the back end for one function; [esp+4] is its object, whose link name is a name node at +0x30 (or +8),
              the string at +0xa of the node
    0x4c4b00  allocates each register class in turn: the class is the byte at 0x5b7f5d (0 integer, 1 float). For
              each: build the interference graph and coalesce (0x4bc7b0), simplify (0x4c4480), select (0x4c47f0,
              its argument the stack: the node last pushed, linked through +0), then rewrite the operands with the
              colours (0x4c4970) or, if something spilled, insert spill code (0x517580) and go round again
    0x436e39  in 0x436b50, the first scheduling pass (0x4c4440, every block; 0x4c4430 sets the machine model up):
              the code before it is in code generation order (after the back end's CSE, loop-invariant motion and
              coalescing), 0x436e3e is after it
    0x436eb0  in 0x436b50 after the allocation: the code with physical registers

    u32[0x5b6348 + 4c]  a class's number of physical registers (virtual ones follow them up to u32[0x5b6880 + 4c])
    u8[0x5a6a00 + 32c + r]  non-zero: physical register r is reserved (zero, at, k0, k1, gp, sp, ra for integers);
              K, the number of colours, is the count of the others
    u32[0x5a47f0 + 4(32c + i)]  the volatile registers in select's order (count u32[0x5b4d18 + 4c])
    u32[0x5a51b0 + 4(32c + i)]  the saved registers in the order they're handed out (count u32[0x5b6370 + 4c]);
              u32[0x5b5420 + 4c] how many are in use, s16[0x59d250] select's starting index into them

    u32[0x5b63c4]  the interference graph's nodes, 0x1e bytes per register number (physical ones included):
        +0x04 the local variable's object when the value is a named local (its name node at +8)
        +0x08 non-zero for a rematerialisable value (a constant or an address)
        +0x0c the spill cost (s32)
        +0x12 the colour (s16)
        +0x14 flags: 1 spilled, 2 pushed, 4 precoloured, 0x200 a register pair, 0x80 cost FLT_MAX, 0x400 FLT_MAX/2
        +0x16 the degree (s16)
        +0x1a the edge list: an edge holds its two register numbers at +0xc/+0xe, the lower one's list continues
              at +4 and the higher one's at +8

    u32[0x5b639c]  the code: blocks linked through +0, with the weight at +0x28 and the first instruction at +0x14;
        instructions linked through +0, flags at +0xc, the source line of the statement it came from at +0x20
        (an inlined call's code carries the caller's line; 0xffffffff for code the back end adds), opcode at +0x28 (its name *u32[0x5a8488 + 0x2c op]), operand
        count at +0x2a, operands from +0x3c, 0x16 bytes each: kind byte (0 a register, 2 an immediate), class byte,
        flags halfword (1 use, 2 definition, 0x10/0x40 the cost flags above), the register number (s16) at +4

Records written (one JSON object per line):

    {"ev": "func", "name": link name}
    {"ev": "graph", "cls", "round", "info": the class's registers, "nodes": [...], "pcode": blocks or null}
        at simplify: the coalesced graph a round starts from
    {"ev": "select", "cls", "order": the stack, popped first first, "costs": {n: [cost, flags, degree]}}
        at select: the push order and the spill costs simplify computed
    {"ev": "result", "cls", "ok": false if this round spilled, "regs": {n: [colour, flags]}, "saved_used"}
    {"ev": "sched", "when": "before"/"after", "pcode": blocks}   the first scheduling pass's input and output
    {"ev": "after", "pcode": blocks}   the code with the final registers
"""
import json
import os
import struct

import gdb

INFERIOR = gdb.selected_inferior()
OUT = open(os.environ.get('MWSIM_OUT', 'mwsim.jsonl'), 'w')
FUNC = os.environ.get('MWSIM_FUNC', '')
EXACT = os.environ.get('MWSIM_EXACT', '') == '1'
PCODE = os.environ.get('MWSIM_PCODE', '1') == '1'
SCHED = os.environ.get('MWSIM_SCHED', '')      # '1': each block's graph without its edges; '2': with them and
                                                # each pick's cycle (far slower)

NODE_SIZE = 0x1e
OPERAND_SIZE = 0x16


def rd(a, n):
    return bytes(INFERIOR.read_memory(a, n))


def u8(a):
    return rd(a, 1)[0]


def s16(a):
    return struct.unpack('<h', rd(a, 2))[0]


def u32(a):
    return struct.unpack('<I', rd(a, 4))[0]


def esp():
    return int(gdb.parse_and_eval('$rsp')) & 0xffffffff


def cstr(a, n=128):
    b = rd(a, n)
    return (b[:b.index(0)] if 0 in b else b).decode('latin-1')


def name_node(node):
    return cstr(node + 0xa) if node else None


_opnames = {}


def opname(op):
    if op not in _opnames:
        p = u32(0x5a8488 + op * 0x2c)
        _opnames[op] = cstr(p, 32) if p else f'op{op}'
    return _opnames[op]


def emit(rec):
    OUT.write(json.dumps(rec) + '\n')
    OUT.flush()


def register_class():
    return u8(0x5b7f5d)


def class_info(c):
    nphys = u32(0x5b6348 + 4 * c)
    reserved = [u8(0x5a6a00 + c * 32 + r) for r in range(nphys)]
    return dict(nphys=nphys, nreg=u32(0x5b6880 + 4 * c), K=sum(1 for r in reserved if r == 0), reserved=reserved,
                volatile=[u32(0x5a47f0 + 4 * (c * 32 + i)) for i in range(u32(0x5b4d18 + 4 * c))],
                saved=[u32(0x5a51b0 + 4 * (c * 32 + i)) for i in range(u32(0x5b6370 + 4 * c))],
                saved_used=u32(0x5b5420 + 4 * c), saved_base=s16(0x59d250))


def node(base, n):
    b = rd(base + n * NODE_SIZE, NODE_SIZE)
    _, obj, remat, cost = struct.unpack_from('<IIIi', b, 0)
    _, reg, flags, deg = struct.unpack_from('<hhHh', b, 0x10)
    edges = struct.unpack_from('<I', b, 0x1a)[0]
    return dict(n=n, obj=obj, remat=remat, cost=cost, reg=reg, flags=flags, deg=deg), edges


def neighbours(n, e):
    out = []
    while e:
        b = rd(e, 0x10)
        next_lo, next_hi = struct.unpack_from('<II', b, 4)
        lo, hi = struct.unpack_from('<hh', b, 0xc)
        if n < hi:
            out.append(hi)
            e = next_lo
        else:
            out.append(lo)
            e = next_hi
    return out


def object_name(o):
    if not o:
        return None
    try:
        return name_node(u32(o + 8))
    except gdb.MemoryError:
        return None


def pcode():
    blocks = []
    b = u32(0x5b639c)
    while b:
        ins = []
        i = u32(b + 0x14)
        while i:
            ib = rd(i, 0x3c)
            op, nops = struct.unpack_from('<Hh', ib, 0x28)
            ops = []
            if 0 < nops < 256:
                ob = rd(i + 0x3c, OPERAND_SIZE * nops)
                for k in range(nops):
                    kind, oc, of = struct.unpack_from('<BBH', ob, k * OPERAND_SIZE)
                    val = struct.unpack_from('<h', ob, k * OPERAND_SIZE + 4)[0]
                    ops.append([kind, oc, of, val])
            ins.append(dict(a=i, op=opname(op), o=op, f=struct.unpack_from('<I', ib, 0xc)[0],
                            ln=struct.unpack_from('<I', ib, 0x20)[0], ops=ops))
            i = u32(i)
        blocks.append(dict(a=b, w=u32(b + 0x28), ins=ins))
        b = u32(b)
    return blocks


def graph(c):
    info = class_info(c)
    base = u32(0x5b63c4)
    nodes = []
    for n in range(info['nphys'], info['nreg']):
        d, e = node(base, n)
        d['adj'] = neighbours(n, e)
        d['name'] = object_name(d['obj'])
        nodes.append(d)
    return info, nodes


state = {'on': False, 'round': {}}


class FunctionStart(gdb.Breakpoint):
    def stop(self):
        obj = u32(esp() + 4)
        name = name_node(u32(obj + 0x30)) or name_node(u32(obj + 8))
        state['on'] = (name == FUNC) if EXACT else (FUNC in (name or ''))
        state['round'] = {}
        _alias.clear()
        if state['on']:
            emit(dict(ev='func', name=name))
        return False


class Simplify(gdb.Breakpoint):
    def stop(self):
        if state['on']:
            c = register_class()
            r = state['round'].get(c, 0)
            state['round'][c] = r + 1
            info, nodes = graph(c)
            emit(dict(ev='graph', cls=c, round=r, info=info, nodes=nodes, pcode=pcode() if PCODE else None))
        return False


class Select(gdb.Breakpoint):
    def stop(self):
        if state['on']:
            c = register_class()
            base = u32(0x5b63c4)
            order = []
            p = u32(esp() + 4)
            while p:
                order.append((p - base) // NODE_SIZE)
                p = u32(p)
            info = class_info(c)
            costs = {}
            for n in range(info['nphys'], info['nreg']):
                d, _ = node(base, n)
                costs[n] = [d['cost'], d['flags'], d['deg']]
            emit(dict(ev='select', cls=c, order=order, costs=costs))
        return False


class Result(gdb.Breakpoint):
    def __init__(self, spec, ok):
        super().__init__(spec, internal=True)
        self.ok = ok

    def stop(self):
        if state['on']:
            c = register_class()
            base = u32(0x5b63c4)
            info = class_info(c)
            regs = {}
            for n in range(info['nphys'], info['nreg']):
                d, _ = node(base, n)
                regs[n] = [d['reg'], d['flags']]
            emit(dict(ev='result', cls=c, ok=self.ok, regs=regs, saved_used=u32(0x5b5420 + 4 * c)))
        return False


class AfterAllocation(gdb.Breakpoint):
    def stop(self):
        if state['on'] and PCODE:
            emit(dict(ev='after', pcode=pcode()))
        return False


class Schedule(gdb.Breakpoint):
    """the code before and after the first scheduling pass (virtual registers) and the second (0x4371ea, after the
    allocation and the prologue: physical registers)"""
    def __init__(self, spec, when):
        super().__init__(spec, internal=True)
        self.when = when

    def stop(self):
        state['pass'] = self.when
        if state['on'] and PCODE:
            emit(dict(ev='sched', when=self.when, pcode=pcode()))
        return False


_alias = {}


def location_key(loc):
    """what FUN_004ba840 compares two alias objects' locations by: the same object, or two objects with the same
    +4/+8 and kind 0 or 3 whose names (FUN_00453650, cached at +0x38/+0x30) are the same"""
    if not loc:
        return 0
    k = u8(loc + 2)
    if k in (0, 3):
        name = u32(loc + (0x38 if k == 0 else 0x30))
        return [u32(loc + 8), u32(loc + 4), k, name or loc]
    return loc


def alias_info(ins):
    """a load or store's alias object (instruction +0x18), as FUN_004bab70 compares them: [kind (0 one object,
    1 a range of a location, 2 a set), its location's key, offset, size, its index, the set's members]"""
    if not u32(ins + 0xc) & 0x60006:
        return None
    a = u32(ins + 0x18)
    if not a:
        return None
    if a not in _alias:
        kind = u8(a + 0x2c)
        bits = []
        if kind == 2 and u32(a + 0x24):
            n = (u32(0x58acb4) + 31) >> 5
            words = struct.unpack(f'<{n}I', rd(u32(a + 0x24), 4 * n))
            bits = [32 * i + j for i, w in enumerate(words) for j in range(32) if w >> j & 1]
        _alias[a] = [kind, location_key(u32(a + 0x10)), struct.unpack('<i', rd(a + 0x14, 4))[0],
                     struct.unpack('<i', rd(a + 0x18, 4))[0], u32(a + 0x28), bits, a]
    return _alias[a]


class SchedulerGraph(gdb.Breakpoint):
    """in the per-block scheduler (0x4c42f0) once the dependence graph is built: the nodes in list order, each with
    its instruction, latency, kind, height, slack and successors, and the register-pressure state"""
    def stop(self):
        if state['on'] and SCHED:
            _alias.clear()   # the second pass rebuilds the sets (0x4baa60) with the frame's slots in them
            nodes = []
            p = u32(0x59d24a)
            while p:
                b = rd(p, 0x1c)
                nxt, _, succ, ins = struct.unpack_from('<IIII', b, 0)
                lat, kind, _, latest, height, npred = struct.unpack_from('<HHHHHH', b, 0x10)
                ss = []
                while succ and SCHED == '2':
                    e = rd(succ, 10)
                    ss.append([u32(struct.unpack_from('<I', e, 4)[0] + 0xc), struct.unpack_from('<H', e, 8)[0]])
                    succ = struct.unpack_from('<I', e, 0)[0]
                nodes.append(dict(a=ins, lat=lat, kind=kind, latest=latest, h=height, np=npred, s=ss,
                                  m=alias_info(ins)))
                p = nxt
            avail = [u32(0x59d1ac + 4 * c) for c in range(7)]
            live = [u32(0x59d1c8 + 4 * c) for c in range(7)]
            uses = {}
            for c in range(7):
                arr = u32(0x59d190 + 4 * c)
                n = u32(0x5b6880 + 4 * c)
                if arr and 0 < n < 100000:
                    raw = struct.unpack(f'<{n}i', rd(arr, 4 * n))
                    uses[c] = {r: k for r, k in enumerate(raw) if k}
            # physical registers marked 2 in the reserved table don't count towards the pressure
            res2 = {c: [r for r in range(min(u32(0x5b6348 + 4 * c), 32)) if u8(0x5a6a00 + 32 * c + r) == 2]
                    for c in range(7)}
            emit(dict(ev='dag', when=state.get('pass'), pre=u8(0x5b4e0c), block=u32(esp() + 0x1c), nodes=nodes,
                      avail=avail, live=live, uses=uses, res2=res2))
        return False


class SchedulerPick(gdb.Breakpoint):
    """each instruction the scheduler issues, with its cycle"""
    def stop(self):
        if state['on'] and SCHED == '2':
            node = int(gdb.parse_and_eval('$rsi')) & 0xffffffff
            emit(dict(ev='pick', a=u32(node + 0xc), c=struct.unpack('<H', rd(esp() + 4, 2))[0]))
        return False


class FirstFunction(gdb.Breakpoint):
    """the hardware breakpoint that waits for the image to be mapped, then sets the others"""
    def stop(self):
        if not state.get('armed'):
            state['armed'] = True
            FunctionStart('*0x436b50', internal=True)
            Simplify('*0x4c4480', internal=True)
            Select('*0x4c47f0', internal=True)
            Result('*0x4c4970', True)
            Result('*0x517580', False)
            AfterAllocation('*0x436eb0', internal=True)
            Schedule('*0x436e39', 'before')
            Schedule('*0x436e3e', 'after')
            Schedule('*0x4371ea', 'before2')
            Schedule('*0x4371ef', 'after2')
            if SCHED:
                SchedulerGraph('*0x4c4384', internal=True)
            if SCHED == '2':
                SchedulerPick('*0x4c43c5', internal=True)
            if SCHED:   # the opcode table's unit word (+0x26 of each 0x2c-byte entry), filled in at run time
                raw = rd(0x5a8488, 0x500 * 0x2c)
                emit(dict(ev='optab', units=[struct.unpack_from('<I', raw, op * 0x2c + 0x26)[0]
                                             for op in range(0x500)]))
            FunctionStart.stop(self)   # this stop is the first function's
        return False


gdb.execute('set pagination off')
gdb.execute('set startup-with-shell off')
# gdb decodes the compiler's 32-bit code as 64-bit when it steps over a breakpoint out of line (a `call` or an absolute
# address becomes RIP-relative and the compile crashes): step over in place
gdb.execute('set displaced-stepping off')
gdb.execute('handle SIGSEGV nostop noprint pass')
gdb.execute('handle SIGUSR1 nostop noprint pass')
gdb.execute('starti')
FirstFunction('*0x436b50', type=gdb.BP_HARDWARE_BREAKPOINT, internal=True)
gdb.execute('continue')
OUT.close()
