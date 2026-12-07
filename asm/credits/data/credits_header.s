.include "macro.inc"

.section .data, "wa"

nonmatching __credits_header_databin

dlabel __credits_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/credits_header.databin.bin"
enddlabel __credits_header_databin
