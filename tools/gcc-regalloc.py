#!/usr/bin/env python3
"""Replay ee-gcc 2.95's register allocators on one function and explain each pseudo's register.

    python tools/gcc-regalloc.py FUNCTION [--src SRC] [--file COPY] [--refs R=N ...] [--move X:before:Y ...]
    python tools/gcc-regalloc.py --all [--compiler ee-gcc2.95.3-136] [-v]
    python tools/gcc-regalloc.py FUNCTION --game [--file COPY] [--refs R=N ...]

Compiles the unit defining FUNCTION (found by searching the ee-gcc units' sources, or --src) with its flags and `-dl
-dg` (dumps in build/gccsim/), then replays local-alloc's block_alloc on its .lreg and global-alloc's find_reg and
reload's spilling (retry_global_alloc) on its .greg, and prints, per quantity / pseudo, the priority's inputs (refs,
with the loop depths of the RTL's mentions; live range or length; size), the register chosen, whether it agrees with the
dump, and why (suggested and preferred registers, conflicts, the fake lifetime, find_reg's first-pass skips). What-ifs:
--refs changes a pseudo's refs (both allocators' priorities; the global order is then recomputed), --move / --order
change the global allocation order. --file compiles another file (a variant of the source) with the unit's flags.

--game maps the game's register to each pseudo (our instructions aligned with the game's, each tied to its RTL insn
through -dp and an assembler listing) and searches --refs changes that give the game's registers: one change per
block for local-alloc, a greedy series for global-alloc (--refs given with it are kept fixed).

--all replays every function of every ee-gcc unit and prints how many pseudos and functions the replay gets exactly
as the dumps have them. See tools/gccsim/__init__.py for the model and its known gaps, and CONTRIBUTING.md's
"ee-gcc 2.95 register allocation and scheduling" for what the rules mean for the source.
"""
import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gccsim import rtl, dumps, local_alloc, global_alloc, gamemap  # noqa: E402
from gccsim.rtl import reg_name  # noqa: E402


def depth_text(depths):
    """`d1x3 d2x2`: the RTL's mentions of a pseudo by loop depth (flow weights each by its depth)"""
    if not depths:
        return ''
    if set(depths) == {1}:
        return ''
    return ' (' + ' '.join('d%dx%d' % (d, depths[d]) for d in sorted(depths)) + ')'


def show_local(func, refs, block, mismatches_only):
    res, qtys = local_alloc.replay(func, refs, block)
    bad = set(local_alloc.mismatches(func, res))
    depths = rtl.ref_depths(func)
    print(f'local-alloc: {len(res)} pseudos in {len(qtys)} quantities, {len(bad)} differ from the dump')
    cur = None
    for q in qtys:
        if mismatches_only and not any(r in bad for r in q['regs']):
            continue
        if q['block'] != cur:
            cur = q['block']
            b = next(x for x in func.blocks if x.n == cur)
            n = sum(1 for q2 in qtys if q2['block'] == cur)
            print(f'  block {cur}' + (f' (loop depth {b.loop_depth})' if b.loop_depth > 1 else '') +
                  (' [3 quantities: hand-sorted by number, not priority]' if q.get('quirk') else ''))
        dump = {func.local_disp.get(r) for r in q['regs']}
        ok = 'ok' if dump == {q['reg']} else \
            'DUMP ' + ','.join(reg_name(x) for x in sorted(dump, key=lambda x: (x is None, x)))
        regs = ','.join('%d%s' % (r, depth_text(depths.get(r))) for r in q['regs'])
        calls = f' calls {q["calls"]}' if q['calls'] else ''
        print(f'    q{q["id"]:<3d} {regs:18s} [{q["birth"]},{q["death"]}) refs {q["refs"]} size {q["size"]}{calls} '
              f'pri {q["pri"]} -> {reg_name(q["reg"])}  {ok}')
        for s0, u, uid in q['ties']:
            print(f'           tied: {s0} to {u}, which dies in insn {uid}')
        print(f'           {q["why"]}')
    return bad


def show_global(func, refs, order, moves, mismatches_only):
    g = global_alloc.Replay(func, refs, order, moves)
    bad = set(g.mismatches())
    depths = rtl.ref_depths(func)
    doubled = rtl.constant_equiv_first_set(func)
    print(f'global-alloc: {len(g.order)} pseudos, {len(bad)} differ from the dump')
    for n in g.notes:
        print('  note: ' + n)
    for p in sorted(g.order, key=lambda p: g.info[p]['step']):
        if mismatches_only and p not in bad:
            continue
        ps = func.pseudos.get(p)
        i = g.info[p]
        r = g.result[p]
        dump = g.disp.get(p)
        ok = 'ok' if p not in bad else 'DUMP ' + reg_name(dump)
        if ps:
            inputs = (f'refs {g.refs[p]}{depth_text(depths.get(p))} length {ps.live_length}'
                      f'{" (doubled: constant equivalence on its first set)" if p in doubled else ""} size {ps.size}'
                      f'{" calls %d" % ps.calls if ps.calls else ""}')
        else:
            inputs = 'no .lreg statistics'
        print(f'  #{i["step"]:<3d} {p:5d} pri {g.pri.get(p, 0):7d} {inputs} -> {reg_name(r)}  {ok}')
        prefs = sorted(g.pref.get(p, ()))
        copies = g.copies.get(p, set())
        if prefs:
            print('         prefers ' + ' '.join(reg_name(x) + ('(copy)' if x in copies else '') for x in prefs))
        print('         ' + i['why'])
    return bad


def show_game(unit, func, words, fixed):
    ours = words.get(func.name) or next((w for k, w in words.items() if k.startswith(func.name + '__')), None)
    game = gamemap.game_words(unit, func.name, len(ours) + 16) if ours else None
    if not game:
        raise SystemExit(f'{func.name}: no listing or no address for the game\'s code')
    votes, pairs = gamemap.game_registers(func, ours, game)
    target = gamemap.report(func, votes, pairs, len(ours), len(game) - 16)
    for block, ok, n, best in gamemap.local_suggestions(func, target):
        line = f'local block {block}: {ok}/{n} as the game'
        if best:
            line += (f'; --refs {best[1]}={best[2]} (was {func.pseudos[best[1]].refs}) gives {best[0]}/{n}')
        print(line)
    if not func.greg or 'regs to allocate' not in func.greg:
        return
    pseudos, steps = gamemap.search_refs(func, target, fixed=fixed)
    print(f'global pseudos with a game register: {len(pseudos)}')
    for refs, score, res in steps:
        changes = ' '.join(f'--refs {p}={n} (was {func.pseudos[p].refs})' for p, n in refs.items()) or 'as compiled'
        wrong = [p for p in pseudos if res.get(p) != target[p]]
        print(f'  {score}/{len(pseudos)} as the game: {changes}')
        print('      still differ: ' + (' '.join(f'{p}:{reg_name(res.get(p))}/game {reg_name(target[p])}'
                                            for p in wrong) or '-'))


def pick_function(funcs, name):
    found = [f for f in funcs if f.name == name] or [f for f in funcs if name in f.header]
    return found[0] if found else None


def replay_one(args):
    refs = {}
    for x in args.refs:
        r, v = x.split('=')
        refs[int(r)] = int(v)
    moves = []
    for x in args.move:
        a, where, b = x.split(':')
        if where not in ('before', 'after'):
            raise SystemExit('--move X:before:Y or X:after:Y')
        moves.append((int(a), where, int(b)))
    order = [int(x) for x in args.order.split(',')] if args.order else None
    units = [dumps.find_unit(args.src)] if args.src else dumps.units_defining(args.function)
    if not units:
        raise SystemExit(f'{args.function}: no ee-gcc unit mentions it (give --src)')
    words = None
    for unit in units:
        if args.game:
            funcs, words = gamemap.listing(unit, source=args.file, compiler=args.compiler, extra=args.cflags or ())
        else:
            funcs = dumps.unit_functions(unit, source=args.file, compiler=args.compiler, extra=args.cflags or ())
        func = pick_function(funcs, args.function)
        if func:
            break
    else:
        raise SystemExit(f'{args.function}: not in the dumps of ' + ', '.join(u.src for u in units))
    print(f'{func.header[3:]}  ({args.file or unit.src}, {args.compiler or unit.compiler} {" ".join(unit.flags)})')
    if args.game:
        show_game(unit, func, words, refs)
        return
    if not args.global_only:
        show_local(func, refs, args.block, args.mismatches)
    if not args.local_only:
        if func.greg and 'regs to allocate' in func.greg:
            show_global(func, refs, order, moves, args.mismatches)
        else:
            print('global-alloc: nothing to allocate')


def evaluate_unit(unit, compiler):
    """(unit, totals, [(function, local misses, global misses)]) or (unit, error, None)"""
    try:
        funcs = dumps.unit_functions(unit, compiler=compiler)
    except RuntimeError as e:
        return unit, str(e), None
    t = dict(lp=0, lbad=0, gp=0, gbad=0, fn=0, lfn_ok=0, gfn_ok=0)
    rows = []
    for f in funcs:
        t['fn'] += 1
        lbad = gbad = None
        try:
            res, _ = local_alloc.replay(f)
            lbad = local_alloc.mismatches(f, res)
            t['lp'] += len(res)
            t['lbad'] += len(lbad)
            if not lbad:
                t['lfn_ok'] += 1
        except Exception as e:  # noqa: BLE001 - a dump the replay can't read counts as a miss
            lbad = ['error: %s' % e]
        if f.greg and 'regs to allocate' in f.greg:
            try:
                g = global_alloc.Replay(f)
                gbad = g.mismatches()
                t['gp'] += len(g.order)
                t['gbad'] += len(gbad)
                if not gbad:
                    t['gfn_ok'] += 1
            except Exception as e:  # noqa: BLE001
                gbad = ['error: %s' % e]
        else:
            t['gfn_ok'] += 1
        if lbad or gbad:
            rows.append((f.name, lbad, gbad))
    return unit, t, rows


def replay_all(args):
    units = dumps.ee_gcc_units()
    tot = dict(lp=0, lbad=0, gp=0, gbad=0, fn=0, lfn_ok=0, gfn_ok=0)
    with ThreadPoolExecutor(args.jobs) as pool:
        for unit, t, rows in pool.map(lambda u: evaluate_unit(u, args.compiler), units):
            if rows is None:
                print(f'{unit.src}: {t}')
                continue
            for k in tot:
                tot[k] += t[k]
            print(f'{unit.src}: local {t["lbad"]}/{t["lp"]} differ, global {t["gbad"]}/{t["gp"]} differ', flush=True)
            if args.verbose:
                for name, lbad, gbad in rows:
                    print(f'    {name}: local {lbad or "-"} global {gbad or "-"}')
    pct = lambda bad, n: 100.0 * (n - bad) / n if n else 100.0
    print(f'{len(units)} units, {tot["fn"]} functions')
    print(f'local:  {tot["lp"] - tot["lbad"]}/{tot["lp"]} pseudos as the dumps ({pct(tot["lbad"], tot["lp"]):.2f}%), '
          f'{tot["lfn_ok"]}/{tot["fn"]} functions exactly')
    print(f'global: {tot["gp"] - tot["gbad"]}/{tot["gp"]} pseudos as the dumps ({pct(tot["gbad"], tot["gp"]):.2f}%), '
          f'{tot["gfn_ok"]}/{tot["fn"]} functions exactly')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('function', nargs='?', help='the function (its name in the dump: a C++ one without arguments)')
    ap.add_argument('--src', help='the unit\'s source (default: search the ee-gcc units\' sources for the name)')
    ap.add_argument('--file', help='compile this file instead of the unit\'s source, with the unit\'s flags')
    ap.add_argument('--compiler', help='another ee-gcc (a tools/compilers folder) instead of the unit\'s')
    ap.add_argument('--cflags', nargs='*', help='extra compiler flags')
    ap.add_argument('--refs', action='append', default=[], metavar='R=N', help='what-if: pseudo R has N refs')
    ap.add_argument('--move', action='append', default=[], metavar='X:before:Y',
                    help='what-if: allocate pseudo X just before (or after) Y in the global order')
    ap.add_argument('--order', metavar='A,B,...', help='what-if: this global allocation order')
    ap.add_argument('--game', action='store_true',
                    help='map the game\'s registers to the pseudos (our code aligned with the game\'s through '
                         '-dp) and search --refs changes that give them')
    ap.add_argument('--block', type=int, help='only this basic block\'s local allocation')
    ap.add_argument('--local', dest='local_only', action='store_true', help='only local-alloc')
    ap.add_argument('--global', dest='global_only', action='store_true', help='only global-alloc')
    ap.add_argument('-m', '--mismatches', action='store_true', help='only the pseudos that differ from the dump')
    ap.add_argument('--all', action='store_true', help='replay every function of every ee-gcc unit')
    ap.add_argument('-j', '--jobs', type=int, default=8, help='--all: compiles at once')
    ap.add_argument('-v', '--verbose', action='store_true', help='--all: list the functions that differ')
    args = ap.parse_args()
    if args.all:
        replay_all(args)
    elif args.function:
        replay_one(args)
    else:
        ap.error('a function, or --all')


if __name__ == '__main__':
    main()
