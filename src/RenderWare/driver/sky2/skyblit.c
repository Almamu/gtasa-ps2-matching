#include <rwcore.h>

extern RwRaster *skyCurRas;
extern RwRaster *blitRaster[2];
extern RwInt32 rasterNum;
extern RwRect destClipRect;

extern RwInt32 skyRasterExt;
extern RwInt32 _rwSkyFindMSB(RwUInt32 value);
extern RwBool _rwSkyRasterClearRect(void *unused, void *rectangle, RwInt32 color);

// The sky driver's raster plugin as the blits use it.
typedef struct SkyBlitRasterExt
{
    RwUInt8 pad0[8];
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
    RwUInt32 paletteOffset;
    RwUInt16 tex1State;
    RwUInt8 maxMipLevel;
    RwUInt8 pad17;
    RwUInt32 mipTbp1Low;
    RwUInt32 mipTbp1High;
    RwUInt32 mipTbp2Low;
    RwUInt32 mipTbp2High;
    RwUInt32 sysMemSize;
    RwUInt32 hasPalette;
    RwUInt32 texCacheSize;
    RwUInt8 pad34[2];
    RwUInt8 flags;
    RwUInt8 pad37;
    void *palette;
    void *mipPixels[7];
} SkyBlitRasterExt;

// A second set of memory functions the driver frees raster palettes with.
extern RwMemoryFunctions D_008251E4;

RwBool _rwSkyRasterFinaliseStart(void)
{
    skyCurRas = NULL;
    blitRaster[0] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
    if (blitRaster[0])
    {
        blitRaster[1] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
        if (blitRaster[1])
        {
            rasterNum = 0;
            return TRUE;
        }
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    return FALSE;
}

void _rwSkyRasterInitiateStop(void)
{
    if (blitRaster[0])
    {
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    if (blitRaster[1])
    {
        RwRasterDestroy(blitRaster[1]);
        blitRaster[1] = NULL;
    }
}

RwBool _rwSkyRasterClear(void *unusedOut, void *unusedIn, RwInt32 color)
{
    RwBool success = FALSE;
    if (skyCurRas)
    {
        RwRect rectangle;
        rectangle.y = 0;
        rectangle.x = 0;
        rectangle.w = skyCurRas->width;
        rectangle.h = skyCurRas->height;
        success = _rwSkyRasterClearRect(NULL, &rectangle, color);
    }
    return success;
}

RwBool _rwSkyRasterSetContext(void *unusedOut, void *rasterIn, RwInt32 unused)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    skyCurRas = raster;
    destClipRect.x = raster->nOffsetX;
    destClipRect.y = raster->nOffsetY;
    destClipRect.w = raster->width;
    destClipRect.h = raster->height;
    return TRUE;
}

// Clips an unscaled destination rectangle and offsets the matching source rectangle.
RwBool unScaledSpriteClip(RwRect *source, RwRect *destination)
{
    if (destination->x + destination->w > destClipRect.x &&
        destination->y + destination->h > destClipRect.y &&
        destination->x < destClipRect.x + destClipRect.w &&
        destination->y < destClipRect.y + destClipRect.h)
    {
        if (destination->x < destClipRect.x)
        {
            const RwInt32 clipped = destClipRect.x - destination->x;
            destination->w -= clipped;
            source->x += clipped;
            destination->x = destClipRect.x;
        }

        if (destination->x + destination->w > destClipRect.x + destClipRect.w)
            destination->w = destClipRect.x + destClipRect.w - destination->x;

        if (destination->y < destClipRect.y)
        {
            const RwInt32 clipped = destClipRect.y - destination->y;
            destination->h -= clipped;
            source->y += clipped;
            destination->y = destClipRect.y;
        }

        if (destination->y + destination->h > destClipRect.y + destClipRect.h)
            destination->h = destClipRect.y + destClipRect.h - destination->y;

        if (destination->w > 0 && destination->h > 0)
        {
            source->w = destination->w;
            source->h = destination->h;
            return TRUE;
        }
    }
    return FALSE;
}

// Scale the source crop by the current destination dimensions before each clipped edge.
RwBool scaledSpriteClip(RwRect *source, RwRect *destination)
{
    if (destination->x + destination->w > destClipRect.x &&
        destination->y + destination->h > destClipRect.y &&
        destination->x < destClipRect.x + destClipRect.w &&
        destination->y < destClipRect.y + destClipRect.h)
    {
        if (destination->x < destClipRect.x)
        {
            const RwInt32 clipped = destClipRect.x - destination->x;
            const RwInt32 sourceClip = clipped * source->w / destination->w;
            destination->w -= clipped;
            source->w -= sourceClip;
            destination->x = destClipRect.x;
            source->x += sourceClip;
        }

        if (destination->x + destination->w > destClipRect.x + destClipRect.w)
        {
            const RwInt32 clipped = destination->x + destination->w - (destClipRect.x + destClipRect.w);
            const RwInt32 sourceClip = clipped * source->w / destination->w;
            destination->w -= clipped;
            source->w -= sourceClip;
        }

        if (destination->y < destClipRect.y)
        {
            const RwInt32 clipped = destClipRect.y - destination->y;
            const RwInt32 sourceClip = clipped * source->h / destination->h;
            destination->h -= clipped;
            source->h -= sourceClip;
            destination->y = destClipRect.y;
            source->y += sourceClip;
        }

        if (destination->y + destination->h > destClipRect.y + destClipRect.h)
        {
            const RwInt32 clipped = destination->y + destination->h - (destClipRect.y + destClipRect.h);
            const RwInt32 sourceClip = clipped * source->h / destination->h;
            destination->h -= clipped;
            source->h -= sourceClip;
        }

        if (destination->w > 0 && destination->h > 0 && source->w > 0 && source->h > 0)
            return TRUE;
    }
    return FALSE;
}

// 0x0035C490: name invented. Rebuilds a blit raster's TEX0, MIPTBP and texture cache sizes once the raster
// render functions have made it a sub raster of their source, freeing the palette and mip level copies it had.
// TODO(#1269): near-miss (260/273 words). Left: the original computes `width >> 6` after the mip loop's pointer
// set-up and puts the MIPTBP low word's `li $fp, 0x4000` (not the pointer's addiu) in the first test's delay slot; the
// 32-bit case multiplies into $v1 (here $v0, then `sll $v1`); the palettised case keeps the page count in $v0 and the
// palette offset in $v1 (swapped here) with hasPalette's `li` before the shift.
void skyBlitRasterSetTexRegs(RwRaster *raster)
{
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwUInt32 width = 1 << (_rwSkyFindMSB(raster->width - 1) + 1);
    RwUInt32 height = 1 << (_rwSkyFindMSB(raster->height - 1) + 1);
    RwInt32 bytesPerPixel = (raster->depth + 7) >> 3;
    RwInt32 i;
    RwUInt32 tbw;
    RwUInt32 size;
    RwUInt32 mipTbp;

    if (ext->palette)
    {
        D_008251E4.rwfree(ext->palette);
        ext->palette = NULL;
    }
    tbw = width >> 6;
    mipTbp = 1 << 14; // MIPTBP1/2's low word: no mip levels, buffer width 1
    for (i = 0; i < 7; i++)
    {
        if (ext->mipPixels[i])
        {
            RwFree(ext->mipPixels[i]);
            ext->mipPixels[i] = NULL;
        }
    }

    ext->tex0Low = (tbw ? tbw : 1) << 14 | (_rwSkyFindMSB(width) & 0xF) << 26 |
                   (_rwSkyFindMSB(height) & 0xF) << 30;
    ext->tex0High = (_rwSkyFindMSB(height) & 0xF) >> 2;
    ext->tex1State = 0;

    switch (raster->cFormat & 0x6F)
    {
    case rwRASTERFORMAT1555 >> 8:
        ext->tex0Low |= 0xA00000;
        ext->tex0High |= 0x2C;
        break;
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT1555) >> 8:
        ext->tex0High |= 0x50002C;
        ext->tex0Low |= 0x1300000;
        ext->tex0High |= 0x20000000;
        break;
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT8888) >> 8:
        ext->tex0Low |= 0x1300000;
        ext->tex0High |= 0x2000002C;
        break;
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT1555) >> 8:
        ext->tex0High |= 0x50002C;
        ext->tex0Low |= 0x1400000;
        ext->tex0High |= 0x20000000;
        break;
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT8888) >> 8:
        ext->tex0Low |= 0x1400000;
        ext->tex0High |= 0x2000002C;
        break;
    case rwRASTERFORMAT888 >> 8:
        ext->tex0Low |= 0x100000;
        break;
    case rwRASTERFORMAT8888 >> 8:
        ext->tex0High |= 0x2C;
        break;
    }

    ext->sysMemSize = height * width * bytesPerPixel;

    // GS pages: 64x32 texels at 32 bits, 64x64 at 16, 128x64 at 8 and 128x128 at 4. Below 32 bits the original
    // multiplies the page counts in 64 bits (__muldi3, the row count zero-extended), so an unsigned long operand.

    if (raster->depth > 16)
    {
        size = ((raster->height + 31) / 32) * ((raster->width + 63) / 64) << 11;
        ext->texCacheSize = size;
        ext->hasPalette = 0;
    }
    else if (raster->depth == 16)
    {
        ext->texCacheSize = (RwInt32)(((raster->width + 63) / 64) * (unsigned long)(RwUInt32)((raster->height + 63) / 64)) << 11;
        ext->hasPalette = 0;
    }
    else
    {
        if (raster->depth == 8)
            size = (RwInt32)(((raster->width + 127) / 128) * (unsigned long)(RwUInt32)((raster->height + 63) / 64)) << 11;
        else
            size = (RwInt32)(((raster->width + 127) / 128) * (unsigned long)(RwUInt32)((raster->height + 127) / 128)) << 11;
        ext->hasPalette = 1;
        ext->texCacheSize = size + 0x1000;
        ext->paletteOffset = (size + 0x800) >> 6;
    }

    ext->mipTbp1Low = mipTbp;
    ext->mipTbp1High = 0x400004;
    ext->mipTbp2Low = mipTbp;
    ext->mipTbp2High = 0x400004;
    ext->maxMipLevel = 0;
}
