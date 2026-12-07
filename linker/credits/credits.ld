SECTIONS
{
    HIDDEN(__romPos = 0);
    _gp = 0x66B1F0;
    credits_header_ROM_START = __romPos;
    credits_header_VRAM = ADDR(.credits_header);
    .credits_header : AT(credits_header_ROM_START)
    {
        FILL(0x00000000);
        credits_header_DATA_START = .;
        build/asm/credits/data/credits_header.s.o(.data);
        credits_header_DATA_END = .;
        credits_header_DATA_SIZE = ABSOLUTE(credits_header_DATA_END - credits_header_DATA_START);
    }
    __romPos += SIZEOF(.credits_header);
    credits_header_ROM_END = __romPos;
    credits_header_VRAM_END = .;

    credits_ROM_START = __romPos;
    credits_VRAM = ADDR(.credits);
    .credits 0x88D9C0 : AT(credits_ROM_START)
    {
        FILL(0x00000000);
        credits_TEXT_START = .;
        build/asm/credits/text/func_0088D9C0.s.o(.text);
        build/asm/credits/text/func_0088DA00.s.o(.text);
        build/asm/credits/text/func_008947D0.s.o(.text);
        build/asm/credits/text/func_00894820.s.o(.text);
        build/asm/credits/text/func_00894830.s.o(.text);
        build/asm/credits/text/func_00894A40.s.o(.text);
        credits_TEXT_END = .;
        credits_TEXT_SIZE = ABSOLUTE(credits_TEXT_END - credits_TEXT_START);
        credits_RODATA_START = .;
        build/asm/credits/text/func_0088D9C0.s.o(.rodata);
        build/asm/credits/text/func_0088DA00.s.o(.rodata);
        build/asm/credits/text/func_008947D0.s.o(.rodata);
        build/asm/credits/text/func_00894820.s.o(.rodata);
        build/asm/credits/text/func_00894830.s.o(.rodata);
        build/asm/credits/text/func_00894A40.s.o(.rodata);
        credits_RODATA_END = .;
        credits_RODATA_SIZE = ABSOLUTE(credits_RODATA_END - credits_RODATA_START);
        credits_DATA_START = .;
        build/asm/credits/text/func_0088D9C0.s.o(.data);
        build/asm/credits/text/func_0088DA00.s.o(.data);
        build/asm/credits/text/func_008947D0.s.o(.data);
        build/asm/credits/text/func_00894820.s.o(.data);
        build/asm/credits/text/func_00894830.s.o(.data);
        build/asm/credits/text/func_00894A40.s.o(.data);
        credits_DATA_END = .;
        credits_DATA_SIZE = ABSOLUTE(credits_DATA_END - credits_DATA_START);
    }
    credits_bss_VRAM = ADDR(.credits_bss);
    .credits_bss (NOLOAD) :
    {
        FILL(0x00000000);
        credits_BSS_START = .;
        build/asm/credits/text/func_0088D9C0.s.o(.bss);
        build/asm/credits/text/func_0088DA00.s.o(.bss);
        build/asm/credits/text/func_008947D0.s.o(.bss);
        build/asm/credits/text/func_00894820.s.o(.bss);
        build/asm/credits/text/func_00894830.s.o(.bss);
        build/asm/credits/text/func_00894A40.s.o(.bss);
        credits_BSS_END = .;
        credits_BSS_SIZE = ABSOLUTE(credits_BSS_END - credits_BSS_START);
    }
    __romPos += SIZEOF(.credits);
    __romPos = ALIGN(__romPos, 4);
    credits_ROM_END = __romPos;
    credits_VRAM_END = .;

    /DISCARD/ :
    {
        *(*);
    }
}
