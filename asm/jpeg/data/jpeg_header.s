.include "macro.inc"

.section .data, "wa"

nonmatching __jpeg_header_databin

dlabel __jpeg_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/jpeg_header.databin.bin"
enddlabel __jpeg_header_databin
