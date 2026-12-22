#include <rwcore.h>

extern RwInt32 skyRasterExt;
extern "C" void skyUploadRaster(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

struct SkyRasterRegisters
{
    RwUInt8 rasterState[8];
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
    RwUInt32 clutOffset;
    RwUInt8 tex1State[4];
    RwUInt32 mipTbp1Low;
    RwUInt32 mipTbp1High;
    RwUInt32 mipTbp2Low;
    RwUInt32 mipTbp2High;
};

RwRaster *SetRasterTex0(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->tex0Low = low;
    ext->tex0High = high;

    return raster;
}

RwRaster *GetRasterTex0(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low = ext->tex0Low;
    *high = ext->tex0High;

    return raster;
}

// The names of these texture base pointer helpers are inferred.
RwUInt32 GetRasterTex0BasePointer(RwRaster *raster)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    return ext->tex0Low & 0x3FFF;
}

RwRaster *SetRasterTex0BasePointer(RwRaster *raster, RwUInt32 basePointer)
{
    skyUploadRaster(raster, basePointer, 0);
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    const RwUInt32 clutBasePointer = (basePointer + ext->clutOffset) & 0x3FFF;
    const RwUInt32 rasterBasePointer = basePointer & 0x3FFF;
    const RwUInt32 tex0Low = ext->tex0Low & ~0x3FFFu;
    const RwUInt32 tex0High = ext->tex0High & ~(0x3FFFu << 5);
    ext->tex0Low = tex0Low | rasterBasePointer;
    ext->tex0High = tex0High | (clutBasePointer << 5);
    return raster;
}

RwRaster *SetRasterMipTbp1(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->mipTbp1Low = low;
    ext->mipTbp1High = high;
    return raster;
}

RwRaster *GetRasterMipTbp1(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low = ext->mipTbp1Low;
    *high = ext->mipTbp1High;
    return raster;
}

RwRaster *SetRasterMipTbp(RwRaster *raster, RwUInt32 high1, RwUInt32 low1, RwUInt32 high2, RwUInt32 low2)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->mipTbp1Low = low1;
    ext->mipTbp1High = high1;
    ext->mipTbp2Low = low2;
    ext->mipTbp2High = high2;
    return raster;
}

RwRaster *GetRasterMipTbp(RwRaster *raster, RwUInt32 *high1, RwUInt32 *low1, RwUInt32 *high2, RwUInt32 *low2)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low1 = ext->mipTbp1Low;
    *high1 = ext->mipTbp1High;
    *low2 = ext->mipTbp2Low;
    *high2 = ext->mipTbp2High;
    return raster;
}

// Name inferred. Builds the raster's GS TEX1 register: K (bits 32-43) and L (bits 19-20) from the mipmap parameters at
// 0x14, LCM and MXL from the byte at 0x16, and MMAG/MMIN from the filter mode.
// Keep the existing assembly linkage name with the corrected 64-bit parameter type.
void GetRasterTex1(RwRaster *raster, RwUInt64 *tex1, RwTextureFilterMode filtering)
    __asm__("GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode");

// Handwritten: the filter mode is decoded by repeated `addi $at, ..., -2` (0x00369830, 0x00369844, 0x00369858),
// an instruction on $at that ee-gcc never emits (spimdisasm flags the function as handwritten), so it stays assembly
__asm__(
    ".section .text.GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode\n"
    ".type GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode, @function\n"
    ".ent GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode\n"
    "GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    ".extern skyRasterExt, 4\n"
    "    lw      $7, skyRasterExt\n"
    "    daddu   $2, $4, $0\n"
    "    addu    $7, $2, $7\n"
    "    lhu     $4, 0x14($7)\n"           // K | L << 12
    "    lbu     $3, 0x16($7)\n"           // LCM | MXL << 2
    "    srl     $8, $4, 12\n"
    "    andi    $4, $4, 0xFFF\n"
    "    andi    $8, $8, 0x3\n"
    "    dsll32  $4, $4, 0\n"
    "    dsll    $8, $8, 19\n"
    "    or      $3, $3, $4\n"
    "    or      $3, $3, $8\n"
    "    addi    $1, $6, -2\n"             // rwFILTERLINEAR: MMAG and MMIN linear
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x60\n"
    "    bltzl   $1, 1f\n"                 // rwFILTERNEAREST
    "     ori    $3, $3, 0x0\n"
    "    addi    $1, $1, -2\n"             // rwFILTERMIPLINEAR
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x120\n"
    "    bltzl   $1, 1f\n"                 // rwFILTERMIPNEAREST
    "     ori    $3, $3, 0x80\n"
    "    addi    $1, $1, -2\n"             // rwFILTERLINEARMIPLINEAR
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x160\n"
    "    ori     $3, $3, 0xC0\n"           // rwFILTERLINEARMIPNEAREST
    "1:\n"
    "    nop\n"
    "    jr      $31\n"
    "     sd     $3, 0($5)\n"
    ".set pop\n"
    ".end GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode\n"
    ".size GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode, . - GetRasterTex1__FP8RwRasterPUx19RwTextureFilterMode\n"
    ".previous\n");

extern "C" void skyUploadImageRows(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                              RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride);

// The DMA upload at 0x00369940 requires a 16-byte source address. Name inferred.
RwBool SkyRasterUploadAlignedPixels(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                                   RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride)
{
    if ((reinterpret_cast<RwUInt32>(pixels) & 0xF) == 0)
        skyUploadImageRows(width, height, pixels, basePointer, bufferWidth, bitsPerPixel, pixelStorageMode, stride);
    return TRUE;
}
