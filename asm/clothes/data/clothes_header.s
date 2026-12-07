.include "macro.inc"

.section .data, "wa"

nonmatching __clothes_header_databin

dlabel __clothes_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/clothes_header.databin.bin"
enddlabel __clothes_header_databin
