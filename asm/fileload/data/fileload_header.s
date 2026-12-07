.include "macro.inc"

.section .data, "wa"

nonmatching __fileload_header_databin

dlabel __fileload_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/fileload_header.databin.bin"
enddlabel __fileload_header_databin
