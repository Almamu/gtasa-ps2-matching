/* Linker symbols of SLES_525.41 that aren't backed by any disassembled section; derived from the layout so they
   follow it when code is added or removed. Passed to ld after splat's generated script. */

/* every .PM overlay (MWo3) is loaded right after main's .bss: the 0x40 byte header first, its code after */
_overlay_load = small_BSS_END;

/* crt0 clears .sbss up to here; the slot is as big as the largest overlay, INIT.PM (0x40 + text, data, bss) */
_end = _overlay_load + 0x17880;

/* Metrowerks callers use the expanded spelling of the GCC TEX0 getter. */
GetRasterTex0__FP8RwRasterPUiPUi = GetRasterTex0__FP8RwRasterPUiT1;

/* TODO(#1506): skinsky2.c and ps2allmaterial.c still call RpAtomicGetWorldBoundingSphere by its address-made name;
   remove this once they use the real one. */
func_00377A48 = RpAtomicGetWorldBoundingSphere;
