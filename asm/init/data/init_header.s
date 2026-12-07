.include "macro.inc"

.section .data, "wa"

nonmatching __init_header_databin

dlabel __init_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/init_header.databin.bin"
enddlabel __init_header_databin
