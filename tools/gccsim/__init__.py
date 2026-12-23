"""Replays of ee-gcc 2.95's register allocators (local-alloc.c's block_alloc, global.c's find_reg) from the compiler's
own RTL dumps, to explain the registers a function gets and to try what-ifs (a pseudo's refs, the allocation order)
before changing the source. The CLI is tools/gcc-regalloc.py; CONTRIBUTING.md's "ee-gcc 2.95 register allocation and
scheduling" describes the rules in terms of the source.

Modules:
    rtl           parses the `.lreg`/`.greg` dumps (pseudo statistics, dispositions, the RTL by basic block)
    local_alloc   block_alloc: quantities, ties, suggested registers, priority order, fake lifetime
    global_alloc  global-alloc: allocno order, conflicts, preferences, find_reg's two passes, caller-save retry
    dumps         compiles a unit (the make build's sources, flags and command: tools/makeinfo.py) with `-dl -dg`
    gamemap       maps the game's registers to the pseudos (our code aligned with the game's through `-dp` and an
                  assembler listing) and searches the --refs changes that give them
    sched         haifa-sched's ready list ranking (rank_for_schedule) re-sorted from the -fsched-verbose dumps,
                  with the rule that ordered each insn issued (`python tools/gccsim/sched.py FUNCTION`)

Both replays read everything from the dumps: flow's refs and live lengths, the register classes regclass chose
(`pref X, else Y`), REG_DEAD/REG_UNUSED notes, the conflict and preference lists global-alloc prints, and how many
registers of each class reload's needs took per insn (`Spilling for insn N`). What they recompute is the
allocators' choices, reload's spill registers and what retry_global_alloc does with the pseudos it spills, and they
compare each with the register the dump gives the pseudo. Over every ee-gcc unit (`gcc-regalloc.py --all`, 1656
functions, with the units' own compilers or all with 2.95.3) both are exact: local-alloc's register for all 40893
local pseudos, global-alloc's and reload's for all 12807 others (also with the 2.9-990721 and 2.9-991111 ports
forced on every unit, but for one pseudo without .lreg statistics).

The register file (rtl.py): the GPRs, the FPRs, the multiply units' HI, LO and HI/LO pair (64-66; the second
unit's 76-78, which only the 2.9 ports allocate), regclass's classes over them (HI01_REG is both units' HI,
HI01_AND_GR_REGS adds the GPRs) and mips.c's REGNO_REG_CLASS, whose one-register classes ($t8's T_REG, each
multiply register) are never suggested by a tie or caller-saved.

Known gaps:

  - allocno_compare's priority is recomputed from the .lreg's statistics; when the recomputed order differs from
    the dump's, the dump's is used (and a --refs what-if can't reorder it).
  - The local pseudos' preferences and copy preferences are approximated (regs_someone_prefers and the copy
    preference merging through dying pseudo-to-pseudo copies).
  - Reload's needs are the dump's (how many registers of each class each insn's reloads took), not recomputed
    from the insns' constraints: a what-if that changes which pseudos are in memory keeps the compiled needs.
  - Tying uses the md's operand order only for asms; other insns tie their output to the first dying register
    operand of the RTL expression, which the R5900 patterns have always matched so far.
"""
