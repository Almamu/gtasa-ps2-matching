#!/usr/bin/env python3
"""Replay Metrowerks' register colouring on one function and explain each value's register.

    python tools/mwcc-regalloc.py FUNCTION [--src SRC] [--target T] [--file COPY]
    python tools/mwcc-regalloc.py FUNCTION --explain [--values 52,60] [--class 0] [--round 0]
    python tools/mwcc-regalloc.py FUNCTION --why 52=a0 [--why 60=s0]
    python tools/mwcc-regalloc.py FUNCTION --game [--diff]
    python tools/mwcc-regalloc.py FUNCTION --numbering [--class 0] [--values 32,40]
    python tools/mwcc-regalloc.py FUNCTION --schedule [--blocks 92] [--lines 850-860]
    python tools/mwcc-regalloc.py FUNCTION --edge 52,60 --drop-edge 52,61 --cost 60=4 [--values 52,60]
    python tools/mwcc-regalloc.py --all [--target T] [-v]

Compiles the unit defining FUNCTION (a link name, `Class::Method`, or a name its source spells; found by searching
the Metrowerks units' sources, or --src) with its flags under gdb, which reads mwccps2's interference graph, push
order, spill costs and colours at the allocator's entry points (tools/mwsim/gdb_dump.py; dumps in build/mwsim/), then
replays simplify and select on each round of each register class and checks the push order and colours against the
compiler's. Values are named by the local variable they hold, or by where they are first defined (`B3.4 lw`: block 3,
instruction 4 of the code the allocator saw: --listing prints it).

--explain lists the values in the order select coloured them: their register, how they were pushed (the simplify
sweep and their degree then, or optimistically with their cost per neighbour) and which neighbours held each lower
register. --numbering lists the values in number order (creation order, the colourer's tie-break) with the source line each
one's first definition came from (an inlined call's code has the caller's line). --schedule prints blocks in code generation order (the first scheduling
pass's input, read at its call) with each instruction's position after that pass. --why V=REG says who holds REG among V's neighbours and whether they were coloured first. --game aligns our
code with the game's and prints, for each value whose register differs, ours and the game's register and what holds
the game's register in ours. --edge/--drop-edge/--cost replay a changed graph and print the values whose register
moves. --all compiles every Metrowerks unit under gdb and replays every round.
"""
import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from mwsim import colour, dump, gamemap  # noqa: E402
from mwsim.colour import rname  # noqa: E402


def pairs(items, sep):
    out = []
    for x in items:
        a, b = x.split(sep)
        out.append((int(a.lstrip('v')), b))
    return out


def selected_rounds(func, args):
    for rnd in func.rounds:
        if args.cls is not None and rnd.cls != args.cls:
            continue
        if args.round is not None and rnd.number != args.round:
            continue
        yield rnd


def round_header(func, rp, msgs):
    optimistic = sum(1 for w in rp.why.values() if w[0] != 'simplify')
    sweeps = max((w[1] for w in rp.why.values() if w[0] == 'simplify'), default=0)
    return (f"{func.name} {colour.CLASS_NAMES.get(rp.c, rp.c)} round {rp.round.number}: {len(rp.nodes)} values, "
            f"K={rp.K}, {sweeps} sweeps, {optimistic} pushed optimistically, saved handed out "
            f"[{' '.join(rname(rp.c, r) for r, _ in rp.handed_out)}]"
            + (f", spilled {rp.spilled}" if rp.spilled else '') + ': ' + ('as compiled' if not msgs else 'MISMATCH'))


def numbering(rp, source_lines, values=None):
    """the values in number order (the order they were created in): register, name, first definition and the
    source line it came from, so a value can be tied to the expression that made it"""
    out = []
    occ = rp.occurrences()
    for n in sorted(rp.nodes):
        if values and n not in values:
            continue
        refs = occ.get(n)
        if not refs:
            continue
        first = next((o for o in refs if 'd' in o[3]), refs[0])
        ln = first[4] if first[4] and first[4] < 0x10000000 else None
        text = source_lines[ln - 1].strip() if ln and ln <= len(source_lines) else ''
        w = rp.why.get(n)
        how = '' if w is None else (f's{w[1]}' if w[0] == 'simplify' else 'opt')
        out.append(f"  v{n:<5} {rname(rp.c, rp.colour[n]):<5} #{rp.pop_index.get(n, '-'):<4} {how:<4} "
                   f"{rp.nodes[n]['name'] or '':<18} B{first[0]}.{first[1]} {first[2]:<7} "
                   + (f"L{ln}: {text[:70]}" if ln else '(made by the optimiser or the back end)'))
    return out


def operand_text(op, nphys):
    kind, oc, of, val = op
    if kind == 0:
        if oc in (0, 1) and val >= nphys.get(oc, 32):
            return ('v' if oc == 0 else 'fv') + str(val)
        return '$' + rname(oc, val)
    if kind == 2:
        return str(of - 0x10000 if of & 0x8000 else of)
    return f'k{kind}'


def schedule(func, blocks=None, lines=None):
    """each block's code in generation order (the first scheduling pass's input), with where the pass put each
    instruction (its index after it) and the source line"""
    before, after = func.sched.get('before'), func.sched.get('after')
    if not before or not after:
        raise SystemExit('the dump has no schedule (compile it with the code)')
    nphys = {r.cls: r.graph['info']['nphys'] for r in func.rounds}
    out = []
    for bi, (b, a) in enumerate(zip(before, after)):
        if blocks and bi not in blocks:
            continue
        lns = {i['ln'] for i in b['ins'] if i.get('ln', 0) < 0x10000000}
        if lines and not lns & lines:
            continue
        pos = {i['a']: k for k, i in enumerate(a['ins'])}
        out.append(f'  B{bi} (weight {b["w"]}): generation order -> scheduled position')
        for k, i in enumerate(b['ins']):
            ln = i.get('ln', 0)
            ops = ', '.join(operand_text(o, nphys) for o in i['ops'])
            out.append(f"    {k:3} -> {pos.get(i['a'], '-'):>3}  {i['op']:<8} {ops:<36}"
                       + (f' L{ln}' if ln and ln < 0x10000000 else ''))
    return out


def show_function(args):
    unit, func, obj = dump.function_dump(args.function, args.src, args.target, args.file)
    print(f'{func.name}  ({args.file or unit.src}, {unit.target}, {" ".join(unit.flags)})')
    values = {int(v.lstrip('v')) for v in args.values.split(',')} if args.values else None
    source_lines = (Path(args.file or unit.src).read_text(errors='replace').splitlines()
                    if args.numbering else [])
    whatif = args.edge or args.drop_edge or args.cost
    if args.schedule:
        blocks = {int(x.lstrip('B')) for x in args.blocks.split(',')} if args.blocks else None
        lines = None
        if args.lines:
            lo, _, hi = args.lines.partition('-')
            lines = set(range(int(lo), int(hi or lo) + 1))
        print('\n'.join(schedule(func, blocks, lines)))
        return
    for rnd in selected_rounds(func, args):
        rp = colour.Replay(rnd).run()
        msgs = rp.check()
        print(round_header(func, rp, msgs))
        for m in msgs:
            print('    ' + m)
        if args.listing:
            print('\n'.join(rp.listing()))
        if args.numbering:
            print('\n'.join(numbering(rp, source_lines, values)))
        if args.explain or (values and not whatif):
            for n in reversed(rp.stack):
                if not values or n in values:
                    print('\n'.join('  ' + x for x in rp.explain(n)))
        for v, reg in pairs(args.why, '='):
            if v in rp.nodes:
                print('\n'.join('  ' + x for x in rp.why_not(v, reg)))
        if whatif:
            edges = [tuple(int(x.lstrip('v')) for x in e.split(',')) for e in args.edge]
            drop = [tuple(int(x.lstrip('v')) for x in e.split(',')) for e in args.drop_edge]
            costs = [(v, int(c)) for v, c in pairs(args.cost, '=')]
            alt = colour.Replay(colour.what_if(rnd, edges, drop, costs)).run()
            moved = [n for n in rp.nodes if alt.colour[n] != rp.colour[n]]
            print(f'  what if: {len(moved)} values move')
            for n in sorted(set(moved) | (values or set()), key=lambda n: alt.pop_index.get(n, 0)):
                if n in alt.nodes:
                    print(f'    v{n:<5} {rname(rp.c, rp.colour[n]):>5} -> {rname(rp.c, alt.colour[n]):<5} '
                          f'#{rp.pop_index.get(n)} -> #{alt.pop_index.get(n)}  {alt.describe(n)}')
    if args.game:
        replays = {c: colour.Replay(r).run() for c, r in func.last_rounds().items()}
        summary, diff, votes = gamemap.compare(func, replays, obj, unit.target,
                                               int(args.addr, 16) if args.addr else None)
        print(summary)
        if args.diff:
            print('\n'.join(diff))
        print('\n'.join(gamemap.report(replays, votes)))


def check_unit(unit):
    """(unit, totals or an error, [(function, class, round, messages)])"""
    try:
        out, _ = dump.compile_dump(unit, pcode=False)
        funcs = dump.load(out)
    except RuntimeError as e:
        return unit, str(e), None
    t = dict(functions=len(funcs), rounds=0, bad=0, spill_rounds=0, values=0)
    rows = []
    for f in funcs:
        for rnd in f.rounds:
            rp = colour.Replay(rnd).run()
            msgs = rp.check()
            t['rounds'] += 1
            t['values'] += len(rp.nodes)
            t['spill_rounds'] += bool(rnd.result and not rnd.result['ok'])
            if msgs:
                t['bad'] += 1
                rows.append((f.name, rnd.cls, rnd.number, msgs))
    return unit, t, rows


def check_all(args):
    units = dump.mwcc_units(args.target)
    tot = dict(functions=0, rounds=0, bad=0, spill_rounds=0, values=0)
    errors = 0
    with ThreadPoolExecutor(args.jobs) as pool:
        for unit, t, rows in pool.map(check_unit, units):
            if rows is None:
                errors += 1
                print(f'{unit.target} {unit.src}: {t}', flush=True)
                continue
            for k in tot:
                tot[k] += t[k]
            if args.verbose or t['bad']:
                print(f"{unit.target} {unit.src}: {t['functions']} functions, {t['rounds']} colourings, "
                      f"{t['bad']} differ", flush=True)
            for name, c, r, msgs in rows:
                print(f'    {name} class {c} round {r}: ' + '; '.join(msgs))
    print(f"{len(units)} units ({errors} failed to compile), {tot['functions']} functions, {tot['rounds']} colourings "
          f"({tot['spill_rounds']} spilled and went round again), {tot['values']} values: "
          f"{tot['rounds'] - tot['bad']}/{tot['rounds']} replayed as compiled")
    if tot['bad'] or errors:
        sys.exit(1)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('function', nargs='?', help='the function: its link name, Class::Method, or its name in the source')
    ap.add_argument('--src', help='the unit\'s source (default: search the Metrowerks units\' sources for the name)')
    ap.add_argument('--target', help='the unit\'s target (main, mc, init, ...; default: any)')
    ap.add_argument('--file', help='compile this file instead of the unit\'s source, with the unit\'s flags')
    ap.add_argument('--class', dest='cls', type=int, help='only this register class (0 integer, 1 float)')
    ap.add_argument('--round', type=int, help='only this round of a class (0; 1 and up after spilling)')
    ap.add_argument('-e', '--explain', action='store_true', help='every value: register, push, lower registers')
    ap.add_argument('--values', help='only these values (comma separated) for --explain and the what-ifs')
    ap.add_argument('-w', '--why', action='append', default=[], metavar='V=REG',
                    help='why value V didn\'t get REG')
    ap.add_argument('-n', '--numbering', action='store_true',
                    help='the values in number order, each with the source line of its first definition')
    ap.add_argument('-s', '--schedule', action='store_true',
                    help='the code in generation order, each instruction with its place after the first scheduling '
                    'pass (--blocks, --lines to pick)')
    ap.add_argument('--blocks', help='--schedule: only these blocks (comma separated)')
    ap.add_argument('--lines', help='--schedule: only blocks with code from these source lines (850-860)')
    ap.add_argument('-l', '--listing', action='store_true', help='the code the allocator saw, with the registers')
    ap.add_argument('--game', action='store_true', help='compare with the game: per value, ours and the game\'s '
                    'register and what holds the game\'s in ours')
    ap.add_argument('--diff', action='store_true', help='--game: also the aligned instructions that differ')
    ap.add_argument('--addr', help='--game: the game\'s address of the function (default: its symbol\'s)')
    ap.add_argument('--edge', action='append', default=[], metavar='A,B', help='what-if: A and B interfere')
    ap.add_argument('--drop-edge', action='append', default=[], metavar='A,B', help='what-if: A and B don\'t')
    ap.add_argument('--cost', action='append', default=[], metavar='V=N', help='what-if: V\'s spill cost is N')
    ap.add_argument('--all', action='store_true', help='replay every round of every Metrowerks unit')
    ap.add_argument('-j', '--jobs', type=int, default=8, help='--all: compiles at once')
    ap.add_argument('-v', '--verbose', action='store_true', help='--all: every unit, not only those that differ')
    args = ap.parse_args()
    dump.environment_ok()
    if args.all:
        check_all(args)
    elif args.function:
        show_function(args)
    else:
        ap.error('a function, or --all')


if __name__ == '__main__':
    main()
