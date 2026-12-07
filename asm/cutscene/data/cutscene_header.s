.include "macro.inc"

.section .data, "wa"

nonmatching __cutscene_header_databin

dlabel __cutscene_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/cutscene_header.databin.bin"
enddlabel __cutscene_header_databin
