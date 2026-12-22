#include <rwcore.h>

RwRaster *GetRasterTex0(RwRaster *pRaster, RwUInt32 *pHigh, RwUInt32 *pLow);

// Decode TEX0 for the GS transfers used by the gallery and the post-processing raster routines.
extern "C" RwInt32 GetRasterGsBufferInfo(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat)
{
    RwUInt32 tex0High;
    RwUInt32 tex0Low;
    GetRasterTex0(pRaster, &tex0High, &tex0Low);

    const RwInt32 basePointer = tex0Low & 0x3FFF;
    *pBufferWidth = ((tex0Low >> 14) & 0x3F) * 64;
    *pPixelFormat = (tex0Low >> 20) & 0x3F;
    return basePointer;
}

extern "C" RwInt64 D_00667A20;  // Cached GS ZBUF_1 contents.

// Convert ZBUF's base pointer to TEX0 units and restore the depth format prefix.
extern "C" RwInt32 GetZBufferGsBufferInfo(RwInt32 *pPixelFormat)
{
    RwInt64 zbuf = D_00667A20;
    RwInt32 basePointer = (zbuf & 0x1FF) << 5;
    *pPixelFormat = (zbuf >> 24) & 0xF;
    *pPixelFormat |= 0x30;
    return basePointer;
}
