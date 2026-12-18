"""Check that expanded assembler instructions retain every word and RTL uid."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gccsim.gamemap import parse_listing

# GNU as repeats the source line number, without an address, for a macro's extra words.
listing = ''' 3560              initVu1DispatchStuff:
 3569 0014 0D6C143C     dli $20,0x6c0d03f000000000 # 12 movdi_internal2/4
 3569      F0039436
 3569      3CA01400
 3570 0020 0010153C     dli $21,0x1000000d # 9 movdi_internal2/4
 3570      0D00B536
 3573 002c 89A39572     pcpyld $20,$20,$21
 3574              .end initVu1DispatchStuff
 3575              nextFunction:
 3576 0000 0800E00300000000     jr $31 # 20 return_internal
 3577 0008 0D6C043C     dli $4,0x6c0d03f001000404 # 92 movdi_internal2/4
 3577      F0038434
 3577      38240400
 3577      00018434
 3577      38240400
 3577      04048434
 3578 0020 00000000
      0024 00000000
 3579              .end nextFunction
'''
assert parse_listing(listing) == {
    'initVu1DispatchStuff': [
        (0x3C146C0D, 12), (0x369403F0, 12), (0x0014A03C, 12),
        (0x3C151000, 9), (0x36B5000D, 9), (0x7295A389, None),
    ],
    'nextFunction': [(0x03E00008, 20), (0, 20),
                     (0x3C046C0D, 92), (0x348403F0, 92), (0x00042438, 92),
                     (0x34840100, 92), (0x00042438, 92), (0x34840404, 92),
                     (0, 92), (0, 92)],
}
print('Assembler continuation words retain their originating RTL instruction')
