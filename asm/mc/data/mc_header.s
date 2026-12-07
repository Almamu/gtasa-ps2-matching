.include "macro.inc"

.section .data, "wa"

nonmatching __mc_header_databin

dlabel __mc_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/mc_header.databin.bin"
enddlabel __mc_header_databin
