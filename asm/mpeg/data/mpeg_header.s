.include "macro.inc"

.section .data, "wa"

nonmatching __mpeg_header_databin

dlabel __mpeg_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/mpeg_header.databin.bin"
enddlabel __mpeg_header_databin
