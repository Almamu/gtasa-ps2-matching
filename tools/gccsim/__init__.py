"""Replays of ee-gcc 2.95's register allocators (local-alloc.c's block_alloc, global.c's find_reg) from the compiler's
own RTL dumps, to explain the registers a function gets and to try what-ifs (a pseudo's refs, the allocation order)
before changing the source. The CLI is tools/gcc-regalloc.py; CONTRIBUTING.md's "ee-gcc 2.95 register allocation and
scheduling" describes the rules in terms of the source.

Modules:
    rtl           parses the `.lreg`/`.greg` dumps (pseudo statistics, dispositions, the RTL by basic block)
    local_alloc   block_alloc: quantities, ties, suggested registers, priority order, fake lifetime
    global_alloc  global-alloc: allocno order, conflicts, preferences, find_reg's two passes, caller-save retry
    dumps         compiles a unit (tools/build.py's units, flags and compiler command) with `-dl -dg`
    gamemap       maps the game's registers to the pseudos (our code aligned with the game's through `-dp` and an
                  assembler listing) and searches the --refs changes that give them
    sched         haifa-sched's ready list ranking (rank_for_schedule) re-sorted from the -fsched-verbose dumps,
                  with the rule that ordered each insn issued (`python tools/gccsim/sched.py FUNCTION`)

Both replays read everything from the dumps: flow's refs and live lengths, REG_DEAD/REG_UNUSED notes, the conflict
and preference lists global-alloc prints. What they recompute is the allocators' choices, and they compare each one
with the register the dump gives the pseudo. Over every ee-gcc unit (`gcc-regalloc.py --all`, 1647 functions, the
units' own compilers or all with 2.95.3) local-alloc's register is replayed for 99.96% of the pseudos (1640 functions
exactly) and global-alloc's for 99.3% (1628 functions exactly).

Known gaps (what the remaining misses come from):

local-alloc
  - The multiply unit's HI/LO-class pseudos (`pref HI01_REG` and the like: a multiply's result and scratch registers)
    take the dump's register: their class search (preferred class over the fake and the real lifetime, then the
    alternate class) isn't modelled, and the GPRs it ends up holding are only marked over their real life. A
    quantity born across such a multiply can find more registers taken in gcc than in the replay (rtinterp.c's
    RtAnimInterpolator* functions: an indirect call's address in `$t3`).
  - A multi-output `asm` with matching ("0", "1") input constraints: recog's operand numbering and must_match_0 are
    approximated by "the last output is operand 0, tied to its first dying input" (skinsky2.c's func_003C2ED8).
  - Quantities whose class is a mix of a multiply register and the GPRs (LO01_AND_GR_REGS): update_qty_class isn't
    modelled (basky.c's func_003522D8).

global-alloc
  - The .greg's dispositions are after reload: a pseudo reload spilled (its register taken as a spill register) and
    gave another one with retry_global_alloc, often `$fp` once the frame pointer is eliminated, isn't replayed, and
    the pseudos allocated after it in the replay then differ too (bamemory.c's RwFreeListPurgeAllFreeLists,
    bameshopapi.c's TriStripBinEntryArrayCreate, motion_compensation.c's _motionComp0).
  - Between call-saved registers nothing has used yet (the second pass), the dump sometimes has two pseudos the
    other way round from their order in `;; N regs to allocate` (stdkeystream.c's RpHAnimKeyFrameStreamRead,
    `$s5`/`$s6`); the order or the caller-save bookkeeping behind it isn't understood yet.
  - The local pseudos' preferences and copy preferences are approximated (regs_someone_prefers and the copy
    preference merging through dying pseudo-to-pseudo copies), as is allocno_compare's priority (from the .lreg's
    statistics; when the recomputed order differs from the dump's the dump's is used).
"""
