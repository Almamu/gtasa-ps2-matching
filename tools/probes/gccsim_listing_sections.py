"""A switch table inside a function's listing is data, not instruction words."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gccsim.gamemap import parse_listing

listing = '''
 1              .section .text.switchFunction,"ax",@progbits
 2              switchFunction:
 3 0000 08008000 j $4 # 190 tablejump_internal1
 3      00000000
 4              .rdata
 5 02b4 00000000 .align 4
 5      00000000
 5      00000000
 6              switchTable:
 7 02c0 70000000 .word $Lcase
 8              .section .text.switchFunction,"ax",@progbits
 9              $Lcase:
10 0008 01000224 li $2,1 # 200 movsi_internal
11              .section .rodata.other,"a",@progbits
12 0000 FFFFFFFF .word -1
13              .section .text.switchFunction,"ax",@progbits
14 000c 0800E003 jr $31 # 210 return_internal
14      00000000
15              .end switchFunction
16              .data
17              trailingData:
18 0000 78563412 .word 0x12345678
19              .text
20              nextFunction:
21 0000 0800E00300000000 jr $31 # 20 return_internal
22              .end nextFunction
'''

assert parse_listing(listing) == {
    'switchFunction': [(0x00800008, 190), (0, 190), (0x24020001, 200),
                       (0x03E00008, 210), (0, 210)],
    'nextFunction': [(0x03E00008, 20), (0, 20)],
}
print('Switch-table words and alignment padding are excluded from instruction listings')
