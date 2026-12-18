"""Check floating and mixed integer/float operands in game-register comparisons."""

import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gccsim import gamemap, rtl

# Literal R5900 instructions cover both ends of the FPR file, arithmetic, memory
# operands and transfers between the two register files. f0 must not mean $zero.
for word, expected in [
    (0xC4800000, ('lwc1', [32, 4])),       # lwc1 $f0, 0($a0)
    (0xE4BF0004, ('swc1', [63, 5])),      # swc1 $f31, 4($a1)
    (0x46010080, ('add.s', [34, 32, 33])),
    (0x460520C2, ('mul.s', [35, 36, 37])),
    (0x44866000, ('mtc1', [6, 44])),
    (0x4402F800, ('mfc1', [2, 63])),
    (0x46010032, ('c.eq.s', [32, 33])),
    (0x8FC20000, ('lw', [2, 30])),        # GPR $fp remains distinct from FPRs
]:
    assert gamemap.disasm(word) == expected, (hex(word), gamemap.disasm(word))

# A synthetic RTL block and two instruction sequences with different allocations.
# Test the complete vote path, including a floating output, a pointer input, and
# transfers whose integer and floating registers must be attributed separately.
insns, _ = rtl.parse(rtl.tokenize('''
(insn 1 0 2 (set (reg:SF 119) (reg:SI 120)))
(insn 2 1 3 (set (reg:SF 116) (mem:SF (reg:SI 117))))
(insn 3 2 4 (set (reg:SF 118) (plus:SF (reg:SF 116) (reg:SF 119))))
(insn 4 3 5 (set (mem:SF (plus:SI (reg:SI 117) (const_int 4))) (reg:SF 118)))
(insn 5 4 0 (set (reg:SI 121) (reg:SF 118)))
'''))
func = rtl.Function('mixed', ';; Function mixed', '', None, 116,
                    local_disp={116: 32, 117: 4, 118: 34, 119: 33, 120: 6, 121: 2},
                    blocks=[rtl.Block(0, [], insns)])
ours = [(0x44860800, 1), (0xC4800000, 2), (0x46010080, 3),
        (0xE4820004, 4), (0x44021000, 5)]
game = [0x44871000, 0xC4A30000, 0x46021900, 0xE4A40004, 0x44032000]
votes, aligned = gamemap.game_registers(func, ours, game)
assert aligned == 5
assert dict(votes) == {
    116: Counter({35: 2}), 117: Counter({5: 2}), 118: Counter({36: 3}),
    119: Counter({34: 2}), 120: Counter({7: 1}), 121: Counter({3: 1}),
}, votes
print('Floating and mixed GPR/FPR operands vote for the correct pseudo registers')
