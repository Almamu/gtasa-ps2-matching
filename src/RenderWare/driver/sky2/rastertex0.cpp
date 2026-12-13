#include <rwcore.h>

extern RwInt32 skyRasterExt;
extern "C" void func_003675B8(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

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
    func_003675B8(raster, basePointer, 0);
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

extern "C" void func_00367258(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                              RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride);

// The DMA upload at 0x00369940 requires a 16-byte source address. Name inferred.
RwBool SkyRasterUploadAlignedPixels(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                                   RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride)
{
    if ((reinterpret_cast<RwUInt32>(pixels) & 0xF) == 0)
        func_00367258(width, height, pixels, basePointer, bufferWidth, bitsPerPixel, pixelStorageMode, stride);
    return TRUE;
}
