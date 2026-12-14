#include <string.h>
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
    RwInt32 dmaRefCount; // DMA chains still referencing the raster, counted with interrupts off
    RwInt32 dmaClearCount;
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

extern RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);
extern RwBool RpSkyTexCacheReleaseRaster(RwRaster *raster);
// The sky driver's sprite helpers (no symbols yet): called once before the strips (with 2), once per strip (screen
// corners, texel coordinates in 1/16ths, alpha blending on or off) and once after them.
extern void func_0035B830(RwInt32 count);
extern void func_0035BA88(RwInt32 x0, RwInt32 y0, RwInt32 x1, RwInt32 y1, RwInt32 u0, RwInt32 v0, RwInt32 u1,
                          RwInt32 v1, RwBool blend);
extern void func_0035BC00(void);
extern RwBool func_003689C8(RwRaster *raster, RwBool wait);
extern void func_0034FA68(void *header);
extern int DIntr(void);
extern int func_005459B0(void); // EIntr (0x005459B0), unnamed in the SDK symbols

// A 1555 pixel as a GS 8888 one (alpha 0x80 is opaque).
#define SKY1555TO8888(p) \
    ((((p) & 0x8000) << 16) | (((p) & 0x7C00) << 9) | (((p) & 0x3E0) << 6) | (((p) & 0x1F) << 3))

// A GS 8888 pixel as a 1555 one: opaque from half alpha.
#define SKY8888TO1555(p) \
    ((((p) & 0xF80000) >> 9) | (((p) & 0xF800) >> 6) | ((p) > 0x3FFFFFFF ? 0x8000 : 0) | (((p) & 0xF8) >> 3))

// The GS's 8-bit CLUT order: index bits 3 and 4 swapped.
#define SKYCLUTINDEX(i) (((i) & 0xE7) | (((i) & 0x10) >> 1) | (((i) & 0x08) << 1))

// One 8-bit channel of a blend: GS alpha runs to 0x80.
#define SKYMIX(s, d, a, ia) (((s) * (a) + (d) * (ia)) >> 7)

// Blends a GS 8888 source pixel over a destination one (GS alpha, 0x80 opaque): from alpha 0x7F the source is copied.
#define SKYBLEND8888(dst, p)                                                                                          \
    if ((p) > 0x7F000000)                                                                                             \
        *(dst) = (p);                                                                                                 \
    else                                                                                                              \
    {                                                                                                                 \
        const RwUInt32 d = *(dst);                                                                                    \
        const RwUInt32 alpha = ((p) & 0xFF000000) >> 24;                                                              \
        const RwUInt32 invAlpha = 0x80 - alpha;                                                                       \
                                                                                                                      \
        *(dst) = ((SKYMIX(alpha, (d & 0xFF000000) >> 24, alpha, invAlpha) & 0xFF) << 24) +                            \
                 ((SKYMIX(((p) & 0xFF0000) >> 16, (d & 0xFF0000) >> 16, alpha, invAlpha) & 0xFF) << 16) +             \
                 ((SKYMIX(((p) & 0xFF00) >> 8, (d & 0xFF00) >> 8, alpha, invAlpha) & 0xFF) << 8) +                     \
                 (SKYMIX((p) & 0xFF, d & 0xFF, alpha, invAlpha) & 0xFF);                                              \
    }

// A 1555 source pixel over a GS 8888 destination: only opaque ones are drawn.
#define SKYBLEND1555TO8888(dst, p)                                                                                    \
    if ((p) & 0x8000)                                                                                                 \
        *(dst) = (((p) & 0x7C00) << 9) | (((p) & 0x3E0) << 6) | 0x80000000 | (((p) & 0x1F) << 3)

// Blends a GS 8888 source pixel over a 1555 destination one.
#define SKYBLEND8888TO1555(dst, p)                                                                                    \
    {                                                                                                                 \
        const RwUInt32 alpha = (p) & 0xFF000000;                                                                      \
                                                                                                                      \
        if (alpha > 0x7F000000)                                                                                       \
            *(dst) = (((p) & 0xF80000) >> 9) | (((p) & 0xF800) >> 6) | 0x8000 | (((p) & 0xF8) >> 3);                 \
        else                                                                                                          \
        {                                                                                                             \
            const RwUInt32 d = *(dst);                                                                                \
            const RwUInt32 a = alpha >> 24;                                                                           \
            const RwUInt32 invAlpha = 0x80 - a;                                                                       \
                                                                                                                      \
            *(dst) = (((SKYMIX(a, (d & 0x8000) >> 8, a, invAlpha) + 0x40) & 0x80) << 8) +                             \
                     ((SKYMIX(((p) & 0xFF0000) >> 16, (d & 0x7C00) >> 7, a, invAlpha) & 0xF8) << 7) +                 \
                     ((SKYMIX(((p) & 0xFF00) >> 8, (d & 0x3E0) >> 2, a, invAlpha) & 0xF8) << 2) +                     \
                     ((SKYMIX((p) & 0xFF, (d & 0x1F) << 3, a, invAlpha) & 0xF8) >> 3);                                \
        }                                                                                                             \
    }

// RwRasterRender: draws a raster at a position, alpha blended. A camera destination draws it on the GS as 64-row
// texture strips through the two blit rasters; a system-memory one is blended pixel by pixel.
// TODO(#1269): near-miss (same size within 10 instructions and the same control flow). Left: register allocation
// (the original keeps the raster in $fp and spills the row pads; here the raster is spilled), the shared `return
// FALSE` block that gcc's cross-jumping keeps (the original keeps the one after the raster type test) and scheduling.
RwBool _rwSkyRasterRender(void *rasterIn, void *positionIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *position = (RwRect *)positionIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.x = 0;
    srcRect.y = 0;
    srcRect.w = raster->width;
    srcRect.h = raster->height;
    dstRect.x = position->x + skyCurRas->nOffsetX;
    dstRect.y = position->y + skyCurRas->nOffsetY;
    dstRect.w = raster->width;
    dstRect.h = raster->height;

    if (!unScaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA ||
        skyCurRas->cType == rwRASTERTYPEZBUFFER)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 dstY = dstRect.y;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        func_0035B830(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            func_003689C8(blitRaster[rasterNum], FALSE);
            func_0035BA88(dstRect.x, dstY, dstRect.x + dstRect.w, dstY + rows, 8, 8, (srcRect.w << 4) - 8,
                          (srcRect.h << 4) - 8, TRUE);
            dstY += rows;
            rasterNum ^= 1;
        }
        func_0035BC00();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            func_0034FA68(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwInt32 srcPad, dstPad;

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        if (raster->depth == 4)
            srcPad = raster->stride - dstRect.w / 2 - (srcRect.x & dstRect.w & 1);
        else
            srcPad = raster->stride / srcBpp - dstRect.w;
        dstPad = skyCurRas->stride / dstBpp - dstRect.w;

        switch (dstBpp * 10 + srcBpp)
        {
        case 44:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888(dst, pixel);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 42:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    SKYBLEND1555TO8888(dst, pixel);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 41:
        {
            RwUInt32 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt16 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt32 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt16 pixel = palette[*src >> 4];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt16 pixel = palette[*src & 0xF];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            pixel = palette[*src >> 4];
                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            const RwUInt16 pixel = palette[*src & 0xF];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt32 pixel = palette[*src >> 4];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt32 pixel = palette[*src & 0xF];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                            pixel = palette[*src >> 4];
                            SKYBLEND8888(dst, pixel);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            const RwUInt32 pixel = palette[*src & 0xF];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888TO1555(dst, pixel);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 22:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    if (pixel & 0x8000)
                        *dst = pixel;
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 21:
        {
            RwUInt16 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt16 pixel = palette[SKYCLUTINDEX(*src)];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt32 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt16 pixel = palette[*src >> 4];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt16 pixel = palette[*src & 0xF];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            pixel = palette[*src >> 4];
                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            const RwUInt16 pixel = palette[*src & 0xF];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt32 pixel = palette[*src >> 4];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt32 pixel = palette[*src & 0xF];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            pixel = palette[*src >> 4];
                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            const RwUInt32 pixel = palette[*src & 0xF];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return FALSE;
    }
    }
}

// RwRasterRenderScaled: draws a raster stretched to a rectangle, alpha blended; system-memory destinations step
// through the source with Bresenham-style error terms.
// TODO(#1269): near-miss (1380 of the original's 1432 instructions, the same cases and loops). Left: register
// allocation (the original spills the raster to the stack, here $fp holds it), the shared `return FALSE` block as in
// _rwSkyRasterRender, and some 52 instructions of loop code still to account for.
RwBool _rwSkyRasterRenderScaled(void *rasterIn, void *rectIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *rect = (RwRect *)rectIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.w = raster->width;
    srcRect.h = raster->height;
    srcRect.x = 0;
    srcRect.y = 0;
    dstRect.x = rect->x + skyCurRas->nOffsetX;
    dstRect.y = rect->y + skyCurRas->nOffsetY;
    dstRect.w = rect->w;
    dstRect.h = rect->h;

    if (!scaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA ||
        skyCurRas->cType == rwRASTERTYPEZBUFFER)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 srcH = srcRect.h;
        RwUInt32 dstY = dstRect.y << 16; // 16.16
        RwInt32 dstH = dstRect.h;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        func_0035B830(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;
            RwUInt32 dstEnd;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            dstEnd = dstY + ((rows << 16) * dstH) / srcH;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            func_003689C8(blitRaster[rasterNum], FALSE);
            func_0035BA88(dstRect.x, dstY >> 16, dstRect.x + dstRect.w, dstEnd >> 16, 8, 8, (srcRect.w << 4) - 8,
                          (srcRect.h << 4) - 8, TRUE);
            dstY = dstEnd;
            rasterNum ^= 1;
        }
        func_0035BC00();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            func_0034FA68(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwUInt8 *dstRow, *srcRow;
        RwInt32 dstW, dstH, srcW, srcH;
        RwInt32 rowError;

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        dstW = dstRect.w;
        dstH = dstRect.h;
        srcW = srcRect.w;
        srcH = srcRect.h;
        rowError = -dstH;
        dstRow = skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x;
        if (raster->depth == 4)
            srcRow = raster->cpPixels + raster->stride * srcRect.y;
        else
            srcRow = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;

        switch (dstBpp * 10 + srcBpp)
        {
        case 44:
        {
            while (dstRect.h--)
            {
                RwUInt32 *dst = (RwUInt32 *)dstRow;
                RwUInt32 *src = (RwUInt32 *)srcRow;
                RwInt32 x = dstRect.w;
                RwInt32 colError = -dstW;

                rowError += srcH;
                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888(dst, pixel);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 42:
        {
            while (dstRect.h--)
            {
                RwUInt32 *dst = (RwUInt32 *)dstRow;
                RwUInt16 *src = (RwUInt16 *)srcRow;
                RwInt32 x = dstRect.w;
                RwInt32 colError = -dstW;

                rowError += srcH;
                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    SKYBLEND1555TO8888(dst, pixel);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 41:
        {
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            if (raster->depth == 8)
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt16 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt32 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }
            else
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwInt32 srcX = srcRect.x;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt8 index =
                                (srcX & 1) ? (srcRow[srcX >> 1] >> 4) : (srcRow[srcX >> 1] & 0xF);
                            const RwUInt16 pixel = palette[index];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwInt32 srcX = srcRect.x;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt8 index =
                                (srcX & 1) ? (srcRow[srcX >> 1] >> 4) : (srcRow[srcX >> 1] & 0xF);
                            const RwUInt32 pixel = palette[index];

                            SKYBLEND8888(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            while (dstRect.h--)
            {
                RwUInt16 *dst = (RwUInt16 *)dstRow;
                RwUInt32 *src = (RwUInt32 *)srcRow;
                RwInt32 x = dstRect.w;
                RwInt32 colError = -dstW;

                rowError += srcH;
                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888TO1555(dst, pixel);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 22:
        {
            while (dstRect.h--)
            {
                RwUInt16 *dst = (RwUInt16 *)dstRow;
                RwUInt16 *src = (RwUInt16 *)srcRow;
                RwInt32 x = dstRect.w;
                RwInt32 colError = -dstW;

                rowError += srcH;
                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    if (pixel & 0x8000)
                        *dst = pixel;
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 21:
        {
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            if (raster->depth == 8)
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt16 pixel = palette[SKYCLUTINDEX(*src)];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt32 pixel = palette[SKYCLUTINDEX(*src)];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }
            else
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwInt32 srcX = srcRect.x;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt8 index =
                                (srcX & 1) ? (srcRow[srcX >> 1] >> 4) : (srcRow[srcX >> 1] & 0xF);
                            const RwUInt16 pixel = palette[index];

                            if (pixel & 0x8000)
                                *dst = pixel;
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwInt32 srcX = srcRect.x;
                        RwInt32 x = dstRect.w;
                        RwInt32 colError = -dstW;

                        rowError += srcH;
                        while (x--)
                        {
                            const RwUInt8 index =
                                (srcX & 1) ? (srcRow[srcX >> 1] >> 4) : (srcRow[srcX >> 1] & 0xF);
                            const RwUInt32 pixel = palette[index];

                            SKYBLEND8888TO1555(dst, pixel);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return FALSE;
    }
    }
}

// RwRasterRenderFast: draws a raster at a position without blending (system-memory blits copy or convert rows).
// The column counters are unsigned: as signed ones gcc 2.95 doesn't unroll the inner loops the way the original does.
// TODO(#1269): near-miss (1659 of the original's 1669 instructions, same control flow). Left: register allocation
// (the original keeps the row pads in $s2/$s3 and the pixel pointers in temporaries), the shared `return FALSE` block
// as in _rwSkyRasterRender, and the 32-to-16-bit conversion, which the original builds as a branch around ORing in
// 0x8000 into the green bits while still unrolling that loop four times.
RwBool _rwSkyRasterRenderFast(void *rasterIn, void *positionIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *position = (RwRect *)positionIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.x = 0;
    srcRect.y = 0;
    srcRect.w = raster->width;
    srcRect.h = raster->height;
    dstRect.x = position->x + skyCurRas->nOffsetX;
    dstRect.y = position->y + skyCurRas->nOffsetY;
    dstRect.w = raster->width;
    dstRect.h = raster->height;

    if (!unScaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA ||
        skyCurRas->cType == rwRASTERTYPEZBUFFER)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 dstY = dstRect.y;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        func_0035B830(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            func_003689C8(blitRaster[rasterNum], FALSE);
            func_0035BA88(dstRect.x, dstY, dstRect.x + dstRect.w, dstY + rows, 8, 8, (srcRect.w << 4) - 8,
                          (srcRect.h << 4) - 8, FALSE);
            dstY += rows;
            rasterNum ^= 1;
        }
        func_0035BC00();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            func_0034FA68(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwInt32 srcPad, dstPad;

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        if (raster->depth == 4)
            srcPad = raster->stride - dstRect.w / 2 - (srcRect.x & dstRect.w & 1);
        else
            srcPad = raster->stride / srcBpp - dstRect.w;
        dstPad = skyCurRas->stride / dstBpp - dstRect.w;

        switch (dstBpp * 10 + srcBpp)
        {
        case 22:
        case 44:
        {
            RwUInt8 *dst = skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x;
            RwUInt8 *src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
            RwInt32 bytes = (skyCurRas->depth + 7) >> 3;

            while (dstRect.h--)
            {
                memcpy(dst, src, dstRect.w * bytes);
                src += raster->stride;
                dst += skyCurRas->stride;
            }
            return TRUE;
        }
        case 42:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwUInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt16 pixel = *src++;

                    *dst++ = SKY1555TO8888(pixel);
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 41:
        {
            RwUInt32 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt16 pixel = palette[SKYCLUTINDEX(*src)];

                            src++;
                            *dst++ = SKY1555TO8888(pixel);
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        while (x--)
                        {
                            *dst++ = palette[SKYCLUTINDEX(*src)];
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt16 pixel = palette[*src++ >> 4];

                            *dst++ = SKY1555TO8888(pixel);
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt16 pixel = palette[*src & 0xF];

                            *dst++ = SKY1555TO8888(pixel);
                            pixel = palette[*src >> 4];
                            *dst++ = SKY1555TO8888(pixel);
                            src++;
                            x -= 2;
                        }
                        if (x)
                        {
                            const RwUInt16 pixel = palette[*src & 0xF];

                            *dst++ = SKY1555TO8888(pixel);
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            *dst++ = palette[*src++ >> 4];
                            x--;
                        }
                        while (x >= 2)
                        {
                            *dst++ = palette[*src & 0xF];
                            *dst++ = palette[*src >> 4];
                            src++;
                            x -= 2;
                        }
                        if (x)
                            *dst++ = palette[*src & 0xF];
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                RwUInt32 x = dstRect.w;

                while (x--)
                {
                    const RwUInt32 pixel = *src++;

                    *dst++ = SKY8888TO1555(pixel);
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 21:
        {
            RwUInt16 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if (raster->cFormat == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        while (x--)
                        {
                            *dst++ = palette[SKYCLUTINDEX(*src)];
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        while (x--)
                        {
                            const RwUInt32 pixel = palette[SKYCLUTINDEX(*src)];

                            src++;
                            *dst++ = SKY8888TO1555(pixel);
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if (raster->cFormat == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            *dst++ = palette[*src++ >> 4];
                            x--;
                        }
                        while (x >= 2)
                        {
                            *dst++ = palette[*src & 0xF];
                            *dst++ = palette[*src >> 4];
                            src++;
                            x -= 2;
                        }
                        if (x)
                            *dst++ = palette[*src & 0xF];
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt32 pixel = palette[*src++ >> 4];

                            *dst++ = SKY8888TO1555(pixel);
                            x--;
                        }
                        while (x >= 2)
                        {
                            RwUInt32 pixel = palette[*src & 0xF];

                            *dst++ = SKY8888TO1555(pixel);
                            pixel = palette[*src >> 4];
                            *dst++ = SKY8888TO1555(pixel);
                            src++;
                            x -= 2;
                        }
                        if (x)
                        {
                            const RwUInt32 pixel = palette[*src & 0xF];

                            *dst++ = SKY8888TO1555(pixel);
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return FALSE;
    }
    }
}
