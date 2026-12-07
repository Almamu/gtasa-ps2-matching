.include "macro.inc"

.section .data, "wa"

nonmatching __elf_footer_databin

dlabel __elf_footer_databin
.incbin "/home/almamu/Development/Projects/gtasa-ps2-matching/assets/elf_footer.databin.bin"
enddlabel __elf_footer_databin
