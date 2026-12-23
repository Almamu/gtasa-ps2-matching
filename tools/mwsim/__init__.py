"""Replays of Metrowerks' register colouring (mwccps2.exe 3.0b52's Coloring.c) on input read out of a real compile, to
explain the registers a function gets and to try what-ifs before changing the source. The CLI is
tools/mwcc-regalloc.py; CONTRIBUTING.md's "Metrowerks register allocation" describes the rules in terms of the
source.

Modules:
    gdb_dump  the gdb script: stops mwccps2.exe (under wibo) at the allocator's entry points and writes the
              interference graph, the push order, the spill costs, the colours and the code as JSON lines (its
              docstring has the breakpoints and the compiler's data layout)
    dump      compiles a unit (the make build's sources, flags and command: tools/makeinfo.py) under gdb and loads the dump
    colour    replays simplify and select on a round, checks the push order and colours against the compiler's,
              names values (a local's name, or the instruction that defines it) and explains each colour
    gamemap   aligns our code with the game's and gives each value the game's register
    sched     replays the list scheduler (Scheduler.c) on each block of both scheduling passes: builds the dependence
              graph, issues with the R5900 model and the first pass's register-pressure choice or the second pass's
              critical-path one, and says which rule picked each instruction

The model (colour.py has the details): each register class (integer, then float) is coloured in rounds. A round
starts from the coalesced interference graph. simplify pushes values with fewer than K neighbours, sweeping from the
lowest number up until a sweep pushes nothing, then pushes the cheapest value per neighbour optimistically and
sweeps again; select pops the stack (so a later sweep's values are coloured before an earlier sweep's) and gives
each value the lowest-numbered register no coloured neighbour holds, among the volatile registers and the saved
registers handed out so far, handing out the next saved one ($s0, $s1, ... / $f20, ...) when none is free. If a value
gets no register the compiler inserts spill code and colours the class again: every round is dumped and replayed.

What is read from the compile rather than replayed: the graph itself (liveness, coalescing, the physical registers a
value interferes with: calls, arguments, returns, registers an asm names), the numbering of the values, and the spill
costs (recomputed from the code only as a check). Over every Metrowerks unit of every target
(`mwcc-regalloc.py --all`) the replay gives the compiler's push order and colours for every round. So a register that
differs from the game's comes from a different graph or numbering: the replay says which neighbour took the game's
register and in which sweep, and --edge/--drop-edge/--cost show what a different graph would have given.
"""
