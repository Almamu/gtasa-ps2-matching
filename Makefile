# Builds the game the way the original was built: every source compiled, the SDK libraries' objects as they are,
# and one whole-object link with Metrowerks' mwldps2 in the original's file order (main and the eight MWo3 overlays),
# with CodeWarrior's stock PS2 linker command file.
#
#   make            build/SLES_525.41 and build/*.PM, the shipped files
#   make check      ... and compare them with the original's (link/SLES_525.41.sha1)
#   make elf        build/elf/SLES_525.41.elf: the same link with its symbols (-keep on) and link map
#   make clean
#
# Run it from the devenv shell (wibo, the MIPS binutils, $EE_GCC_GLIBC), with the compilers and SDKs in place
# (tools/fetch-compilers.py, deps/). The committed inputs are under link/: the LCF, the link order (objects.mk) and
# the sources' compilers and flags (flags.mk). CONTRIBUTING.md's "Building with make" says how to maintain them.

O := build

WIBO := wibo
CROSS := mips64el-unknown-linux-gnuabi64-
MW := tools/compilers/mwcps2-3.0b52-030722
MWCC := $(MW)/mwccps2.exe
MWLD := $(MW)/mwldps2.exe
MWASM := $(MW)/asm_r5900_elf.exe
# the SDK the game's libraries are from, and the one whose headers, crt0.s and VU assembler the build uses
SDK_LIBS := deps/sdk-3.0/ee
SDK := deps/sdk-3.0.3/rtlibs
MSL := deps/codewarrior-ps2-r3.04/PS2_Support/Msl

# ---------------------------------------------------------------- compilers

# Metrowerks: -inline level=8 is the project's "Inline Depth" 8; a source's own FLAGS come after it, so its own
# `-inline` wins. -gccinc: "..." includes look in the including file's folder first.
MWCC_DEFAULT_FLAGS := -O4,p
MWCC_COMMON_FLAGS := -nostdinc -gccinc -wchar_t on -str noreuse -Iinclude \
	-I$(MSL)/MSL_C++/MSL_MIPS/Include -I$(MSL)/MSL_C++/MSL_Common/Include -I$(MSL)/MSL_C/MSL_MIPS/Include/PS2/cname \
	-I$(SDK)/ee/gcc/ee/include -I$(SDK)/ee/gcc/lib/gcc-lib/ee/3.2-ee-040921/include -Isrc -I$(SDK)/ee/include \
	-prefix ps2_prefix.h
MWCC_CMD = MWCIncludes=. $(WIBO) $(MWCC) -c -inline level=8 $(or $(FLAGS.$<),$(MWCC_DEFAULT_FLAGS)) \
	$(if $(filter %.cpp %.cp,$<),-lang c++) $(MWCC_COMMON_FLAGS)

# EE GCC (the RenderWare driver, Sony's and the game's PS2 pipeline code): a native build of the compiler where
# tools/compilers has one, else the Windows one under wibo
EE_GCC := ee-gcc2.95.3-136
EE_GCC_VERSION.ee-gcc2.95.3-136 := 2.95.3
EE_GCC_VERSION.ee-gcc2.9-991111 := 2.9-ee-991111
EE_GCC_VERSION.ee-gcc2.9-991111-01-dtls13010 := 2.9-ee-991111-01
EE_GCC_DEFAULT_FLAGS := -O2
EE_GCC_COMMON_FLAGS := -Iinclude -Isrc -I$(SDK)/ee/gcc/ee/include -I$(SDK)/ee/include
ee_gcc = $(if $(wildcard tools/compilers/$1/bin/ee-gcc),tools/compilers/$1/bin/ee-gcc -B tools/compilers/$1/bin/,$(WIBO) \
	tools/compilers/$1/bin/ee-gcc.exe -B tools/compilers/$1/lib/gcc-lib/ee/$(EE_GCC_VERSION.$1)/)
EE_GCC_CMD = $(call ee_gcc,$(COMPILER.$<)) $(or $(FLAGS.$<),$(EE_GCC_DEFAULT_FLAGS)) $(EE_GCC_COMMON_FLAGS)

# Sony's VU assembler (the .dsm microcode), a 32-bit Linux executable run through the 32-bit glibc's loader
DVP_AS = $(if $(EE_GCC_GLIBC),$(EE_GCC_GLIBC)/ld-linux.so.2 --library-path $(EE_GCC_GLIBC),/lib/ld-linux.so.2) \
	$(SDK)/ee/gcc/bin/ee-dvp-as

include link/flags.mk
include link/objects.mk

# ---------------------------------------------------------------- objects

# how each source compiles: by its suffix (.dsm) or COMPILER.<source> (link/flags.mk), else Metrowerks'
kind = $(if $(filter %.dsm,$<),dvp,$(if $(COMPILER.$<),$(if $(filter $<,$(TOP_LEVEL_ASM_SOURCES)),gcc_asm,gcc),mwcc))
# (-MM: its dependencies; the sed skips any message before them)
COMPILE.mwcc = $(MWCC_CMD) -o $@ $< && $(MWCC_CMD) -MM -w off $< | sed -n '/^[^ \t][^ ]*\.o: /,$$p' > $@.d.tmp && $(fix_deps)
COMPILE.gcc = $(EE_GCC_CMD) -Wp,-MD,$@.d.tmp -c $< -o $@ && $(fix_deps)
# (TODO, link/flags.mk's TOP_LEVEL_ASM_SOURCES: their `.text.<name>` made `.text`)
COMPILE.gcc_asm = $(EE_GCC_CMD) -Wp,-MD,$@.d.tmp -S $< -o $@.s && \
	sed -i -E 's/\.section \.text\.[A-Za-z0-9_.$$]+, \\?"ax\\?", @progbits/.text/' $@.s && \
	$(EE_GCC_CMD) -c $@.s -o $@ && $(fix_deps)
COMPILE.dvp = $(DVP_AS) -I $(patsubst %/,%,$(dir $<)) -o $@ $<
# a compiler's dependency list (mwccps2's has Windows paths) as make's, the object's, with a rule for each header so
# that a deleted one doesn't stop the build
fix_deps = tr -d '\r' < $@.d.tmp | sed -e 's|\\\([^ ]\)|/\1|g' -e 's|Z:/|/|g' -e '1s|^[^:]*:|$@:|' > $@.d.tmp2 && \
	sed -e '1s|^[^:]*:||' -e 's|\\$$||' $@.d.tmp2 | tr ' \t' '\n\n' | sed -n 's|^\(..*\)$$|\1:|p' | \
	cat $@.d.tmp2 - > $@.d && rm -f $@.d.tmp $@.d.tmp2

$(O)/obj/%.o: %
	@mkdir -p $(@D)
	@$(if $(V),:,echo "  $(kind)  $<")
	$(Q)$(COMPILE.$(kind))

# the SDK libraries' objects, as their archives have them
ARCHIVE.libc := $(SDK_LIBS)/gcc/ee/lib/libc.a
ARCHIVE.libm := $(SDK_LIBS)/gcc/ee/lib/libm.a
ARCHIVE.libgcc := $(SDK_LIBS)/gcc/lib/gcc-lib/ee/2.96-ee-001003-1/libgcc.a
ARCHIVE.libcdvd := $(SDK_LIBS)/lib/libcdvd.a
ARCHIVE.libdma := $(SDK_LIBS)/lib/libdma.a
ARCHIVE.libgraph := $(SDK_LIBS)/lib/libgraph.a
ARCHIVE.libkernl := $(SDK_LIBS)/lib/libkernl.a
ARCHIVE.libmc := $(SDK_LIBS)/lib/libmc.a
ARCHIVE.libpad := $(SDK_LIBS)/lib/libpad.a
ARCHIVE.libscf := $(SDK_LIBS)/lib/libscf.a
ARCHIVE.libipu := $(SDK_LIBS)/lib/libipu.a
ARCHIVE.libmpeg := $(SDK_LIBS)/lib/libmpeg.a
ARCHIVE.libsdr := $(SDK_LIBS)/lib/libsdr.a

.SECONDEXPANSION:
$(O)/lib/%.o: $$(ARCHIVE.$$(notdir $$(*D)))
	@mkdir -p $(@D)
	$(Q)cd $(@D) && $(CROSS)ar x $(abspath $<) $(@F)

# crt0: the SDK's crt0.s as CodeWarrior's stationery builds it (the LCF's `crt0.o (.text)`): preprocessed without
# __GNUC__ (the game's crt0 has no _init/_fini calls) and assembled by Metrowerks' assembler (`move` as `or`)
$(O)/obj/crt0.s: $(SDK)/ee/lib/crt0.s
	@mkdir -p $(@D)
	$(Q)$(call ee_gcc,$(EE_GCC)) -E -P -x assembler-with-cpp -U__GNUC__ $< -o $@
$(O)/obj/crt0.o: $(O)/obj/crt0.s
	$(Q)cd $(@D) && $(WIBO) $(abspath $(MWASM)) -o crt0.o crt0.s
# Metrowerks' assembler writes no .reginfo, which the LCF takes from crt0 (`crt0.o (.reginfo)`) and the linker ORs
# into the executable's: ee-gcc's assembler gives crt0's GPRs, as an object of that section alone
$(O)/obj/crt0_gnu.o: $(O)/obj/crt0.s
	$(Q)$(call ee_gcc,$(EE_GCC)) -c -Wa,-mips2 -x assembler $< -o $@
$(O)/obj/crt0_reginfo.o: $(O)/obj/crt0_gnu.o
	$(Q)$(CROSS)objcopy -R .text -R .rel.text -R .data -R .bss -R .mdebug $< $@

# TEMPORARY: the library data nothing builds yet, as the original's bytes (link/temporary/, which .incbin
# iso/SLES_525.41: this needs the game). Going away as those objects are built from their sources.
-include link/temporary/align.mk
$(O)/temporary/%.o: link/temporary/%.s iso/SLES_525.41
	@mkdir -p $(@D)
	$(Q)$(CROSS)as -EL -march=r5900 -mabi=eabi -mgp64 -G 0 -no-pad-sections -o $@ $<
	$(Q)$(if $(ALIGN.$(@:$(O)/%=%)),$(CROSS)objcopy --set-section-alignment $(ALIGN.$(@:$(O)/%=%)) $@)

# ---------------------------------------------------------------- link

OVERLAYS := mpeg credits init clothes jpeg fileload mc cutscene
OVERLAY_SLOT := 0x88D980
TARGETS := SLES_525.41 MPEG.PM CREDITS.PM INIT.PM CLOTHES.PM JPEG.PM FILELOAD.PM MC.PM CUTSCENE.PM
LCF := link/SLES_525.41.lcf
uc = $(shell echo $1 | tr a-z A-Z)
ALL_OBJECTS := $(MAIN_OBJECTS) $(foreach o,$(OVERLAYS),$($(call uc,$o)_OBJECTS))

# the link's arguments, from its folder: main's objects, then the overlay group (-og) and each overlay's (-ol)
link_args = $(abspath $(LCF)) $(addprefix $1,$(MAIN_OBJECTS)) -og overlays,$(OVERLAY_SLOT) \
	$(foreach o,$(OVERLAYS),-ol $o.pm $(addprefix $1,$($(call uc,$o)_OBJECTS)))

# Dead stripping is on (-dead) as in the original; the entries are FORCE_ACTIVE in the LCF. -keep off leaves the
# ELF the original is, byte for byte (no symbols or relocations). One link writes all nine files (into its folder).
$(addprefix $(O)/,$(TARGETS)) &: $(addprefix $(O)/,$(ALL_OBJECTS)) $(LCF)
	@echo "  mwldps2  $(TARGETS)"
	$(Q)cd $(O) && $(WIBO) $(abspath $(MWLD)) -nostdlib -m _start -map -keep off -dead -o SLES_525.41 $(call link_args,)

# the same link with its symbols and link map (SLES_525.41.elf.xMAP), for debugging and tools: in its own folder,
# as it writes the .PM files too
$(O)/elf/SLES_525.41.elf: $(addprefix $(O)/,$(ALL_OBJECTS)) $(LCF)
	@mkdir -p $(@D)
	$(Q)cd $(@D) && $(WIBO) $(abspath $(MWLD)) -nostdlib -m _start -map -keep on -dead -o SLES_525.41.elf \
		$(call link_args,../)

# ---------------------------------------------------------------- phony

Q := $(if $(V),,@)

.DEFAULT_GOAL := all
.PHONY: all check elf clean
all: $(addprefix $(O)/,$(TARGETS))
elf: $(O)/elf/SLES_525.41.elf
check: all
	@cd $(O) && sha1sum -c $(abspath link/SLES_525.41.sha1)
clean:
	rm -rf $(O)/obj $(O)/lib $(O)/temporary $(O)/elf $(addprefix $(O)/,$(TARGETS) SLES_525.41.xMAP)

.DELETE_ON_ERROR:

-include $(patsubst %,$(O)/%.d,$(filter obj/%,$(ALL_OBJECTS)))
