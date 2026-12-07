.include "macro.inc"

.section .data, "wa"

nonmatching __elf_header_databin

dlabel __elf_header_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/elf_header.databin.bin"
enddlabel __elf_header_databin
