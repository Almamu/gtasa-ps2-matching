#include <string.h>
#include <rwcore.h>

// The GS stores full opacity as 0x80. The SDK scales alpha in the packed high byte (0x00363690, 0x0036378C).
enum
{
    skyAlphaShift = 24,
    skyAlphaOne = 128,
    skyAlphaMaxByte = 255,
    skyPackedAlphaOne = (RwUInt32)skyAlphaOne << skyAlphaShift,
    skyAlphaToPixel = (skyPackedAlphaOne + skyAlphaMaxByte - 1u) / skyAlphaMaxByte,
    skyAlphaFromPixel = skyPackedAlphaOne / skyAlphaMaxByte
};

RwBool _rwSkyRGBToPixel(void *pixelOut, void *colorIn, RwInt32 format)
{
    const RwRGBA *color = (const RwRGBA *)colorIn;
    RwUInt32 *pixel = (RwUInt32 *)pixelOut;

    switch (format & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT1555:
        *pixel = ((color->blue << 7) & 0x7C00) | ((color->green << 2) & 0x3E0) |
                 (color->red >> 3) | ((color->alpha << 8) & 0x8000);
        break;
    case rwRASTERFORMAT8888:
        *pixel = (color->blue << 16) | (color->green << 8) | color->red |
                 ((color->alpha * skyAlphaToPixel) & 0xFF000000);
        break;
    case rwRASTERFORMAT888:
        *pixel = color->red | skyPackedAlphaOne | (color->green << 8) | (color->blue << 16);
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

RwBool _rwSkyPixelToRGB(void *colorOut, void *pixelIn, RwInt32 format)
{
    RwRGBA *color = (RwRGBA *)colorOut;
    const RwUInt32 pixel = *(const RwUInt32 *)pixelIn;

    switch (format & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMATDEFAULT:
    case rwRASTERFORMAT1555:
        color->blue = (pixel >> 7) & 0xF8;
        color->green = (pixel >> 2) & 0xF8;
        color->red = pixel << 3;
        if (pixel & 0x8000)
            color->alpha = skyAlphaMaxByte;
        else
            color->alpha = 0;
        break;
    case rwRASTERFORMAT8888:
        color->blue = pixel >> 16;
        color->green = pixel >> 8;
        color->red = pixel;
        color->alpha = (pixel & 0xFF000000) / skyAlphaFromPixel;
        break;
    case rwRASTERFORMAT888:
        color->red = pixel;
        color->green = pixel >> 8;
        color->blue = pixel >> 16;
        color->alpha = skyAlphaMaxByte;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

enum
{
    rwRASTERPIXELLOCKEDREAD = 0x02,
    rwRASTERPIXELLOCKEDWRITE = 0x04,
    rwRASTERPALETTELOCKEDREAD = 0x08,
    rwRASTERPALETTELOCKEDWRITE = 0x10,
    skyPaletteFormatMask = (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8,
    skyRasterFormatMask = (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8 | rwRASTERFORMATPIXELFORMATMASK) >> 8
};

extern void SyncDCache(void *start, void *end);

// An RwRGBA as a 1555 pixel (expanded in place). The unsigned alpha mask keeps the 16-bit store's narrowed AND an
// andi 0x8000; an int mask narrows to a signed short, whose -32768 gets hoisted into a register (0x00362F18). (invented
// name)
static RwUInt16 SkyRGBATo1555(const RwRGBA *color)
{
    return ((color->blue << 7) & 0x7C00) | ((color->green << 2) & 0x3E0) | (color->red >> 3) |
           ((color->alpha << 8) & 0x8000u);
}

// The GS reads a 256-entry CLUT in blocks of 8 with the middle two blocks of every 32 swapped: index bits 3 and 4 trade
// places (0x0064F1E8).
static const RwUInt32 skyClutSwizzle[4] = {0, 16, 8, 24};

// Converts an RwRGBA palette into the raster's locked palette in its pixel format (0x00362708). (invented name)
void SkyRasterConvertPalette(RwRaster *raster, const RwRGBA *palette)
{
    RwInt32 i;

    switch (raster->cFormat & skyRasterFormatMask)
    {
    case (rwRASTERFORMATPAL4 | rwRASTERFORMATDEFAULT) >> 8:
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT1555) >> 8:
    {
        RwUInt16 *dst = (RwUInt16 *)raster->palette;

        // TODO(#1413): spelled out rather than calling SkyRGBATo1555 as the other loops do: gcc 2.95 counts the
        // inlined call's extra moves, which changes how it unrolls this 16-entry loop and which pointer ends it.
        for (i = 0; i < 16; i++)
        {
            *dst++ = ((palette[i].blue << 7) & 0x7C00) | ((palette[i].green << 2) & 0x3E0) | (palette[i].red >> 3) |
                     ((palette[i].alpha << 8) & 0x8000u);
        }
        SyncDCache(raster->palette, raster->palette + 16 * sizeof(RwUInt16) + 127);
        break;
    }
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT8888) >> 8:
    {
        RwUInt32 *dst = (RwUInt32 *)raster->palette;

        for (i = 0; i < 16; i++)
        {
            *dst++ = (palette[i].blue << 16) | (palette[i].green << 8) | palette[i].red |
                     ((palette[i].alpha * skyAlphaToPixel) & 0xFF000000);
        }
        SyncDCache(raster->palette, raster->palette + 16 * sizeof(RwUInt32) + 127);
        break;
    }
    case (rwRASTERFORMATPAL8 | rwRASTERFORMATDEFAULT) >> 8:
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT1555) >> 8:
    {
        RwUInt16 *dst = (RwUInt16 *)raster->palette;

        for (i = 0; i < 256; i++)
        {
            const RwRGBA *color = &palette[(i & 0xE7) | skyClutSwizzle[(i >> 3) & 3]];

            dst[i] = SkyRGBATo1555(color);
        }
        SyncDCache(raster->palette, raster->palette + 256 * sizeof(RwUInt16) + 127);
        break;
    }
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT8888) >> 8:
    {
        RwUInt32 *dst = (RwUInt32 *)raster->palette;

        for (i = 0; i < 256; i++)
        {
            const RwRGBA *color = &palette[(i & 0xE7) | skyClutSwizzle[(i >> 3) & 3]];

            dst[i] = (color->blue << 16) | (color->green << 8) | color->red |
                     ((color->alpha * skyAlphaToPixel) & 0xFF000000);
        }
        SyncDCache(raster->palette, raster->palette + 256 * sizeof(RwUInt32) + 127);
        break;
    }
    }
}

// Quantises a 32-bit (or 8-bit) image to the raster's palette size and fills both (expanded in place). (invented name)
static RwBool SkyRasterQuantiseImage(RwRaster *raster, const RwImage *image)
{
    RwPalQuant palQuant;
    RwRGBA palette[RWPALQUANT_MAXCOLOR];
    const RwInt32 numColors = 1 << raster->depth;
    RwBool result = FALSE;

    if (RwPalQuantInit(&palQuant))
    {
        RwUInt8 *pixels;

        RwPalQuantAddImage(&palQuant, (RwImage *)image, 1.0f);
        RwPalQuantResolvePalette(palette, numColors, &palQuant);
        pixels = raster->cpPixels;
        RwPalQuantMatchImage(pixels, raster->stride, raster->depth, TRUE, &palQuant, (RwImage *)image);
        SyncDCache(pixels, pixels + raster->stride * raster->height + 127);
        SkyRasterConvertPalette(raster, palette);
        RwPalQuantTerm(&palQuant);
        result = TRUE;
    }

    return result;
}

// Fills a palettised raster from an image: palettised images keep their palette (a 4-bit raster packs two pixels to a
// byte), 32-bit ones (and 8-bit ones going into 4 bits) are quantised first (0x00362B80).
RwBool SkyRasterSetImageNormalPalettised(RwRaster *raster, const RwImage *image)
{
    RwUInt8 *dstPixels = raster->cpPixels;
    RwUInt8 *srcPixels = image->cpPixels;
    RwRGBA *srcPalette = image->palette;
    RwBool result = TRUE;
    RwInt32 x, y;

    switch (raster->cFormat & skyPaletteFormatMask)
    {
    case rwRASTERFORMATPAL4 >> 8:
        switch (image->depth)
        {
        case 4:
            SkyRasterConvertPalette(raster, srcPalette);
            for (y = 0; y < image->height; y++)
            {
                RwUInt8 *dst = dstPixels;
                RwUInt8 *src = srcPixels;

                for (x = 0; x < image->width; x++)
                {
                    if ((x + raster->nOffsetX) & 1)
                    {
                        *dst &= 0x0F;
                        *dst |= (*src & 0x0F) << 4;
                        dst++;
                    }
                    else
                    {
                        *dst &= 0xF0;
                        *dst |= *src & 0x0F;
                    }
                    src++;
                }

                srcPixels += image->stride;
                dstPixels += raster->stride;
            }
            break;
        case 8:
        case 32:
            result = SkyRasterQuantiseImage(raster, image);
            break;
        default:
            result = FALSE;
            break;
        }
        break;
    case rwRASTERFORMATPAL8 >> 8:
        switch (image->depth)
        {
        case 4:
            SkyRasterConvertPalette(raster, srcPalette);
            for (y = 0; y < image->height; y++)
            {
                memcpy(dstPixels, srcPixels, image->width);
                srcPixels += image->stride;
                dstPixels += raster->stride;
            }
            break;
        case 8:
            SkyRasterConvertPalette(raster, srcPalette);
            for (y = 0; y < image->height; y++)
            {
                memcpy(dstPixels, srcPixels, image->width);
                srcPixels += image->stride;
                dstPixels += raster->stride;
            }
            break;
        case 32:
            result = SkyRasterQuantiseImage(raster, image);
            break;
        default:
            result = FALSE;
            break;
        }
        break;
    default:
        result = FALSE;
        break;
    }

    return result;
}

// Fills a true-colour raster from an image, a row at a time (0x00362F18).
RwBool SkyRasterSetImageNormal(RwRaster *raster, const RwImage *image)
{
    RwUInt8 *dstPixels = raster->cpPixels;
    RwUInt8 *srcPixels = image->cpPixels;
    RwInt32 x, y;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        const RwRGBA *palette = image->palette;

        for (y = 0; y < raster->height; y++)
        {
            switch (raster->cFormat & skyRasterFormatMask)
            {
            case rwRASTERFORMATDEFAULT >> 8:
            case rwRASTERFORMAT1555 >> 8:
            {
                RwUInt16 *dst = (RwUInt16 *)dstPixels;

                for (x = 0; x < raster->width; x++)
                {
                    const RwRGBA *color = &palette[srcPixels[x]];

                    *dst++ = SkyRGBATo1555(color);
                }
                break;
            }
            case rwRASTERFORMAT888 >> 8:
            {
                RwUInt8 *dst = dstPixels;

                for (x = 0; x < raster->width; x++)
                {
                    const RwRGBA *color = &palette[srcPixels[x]];
                    const RwUInt32 pixel = color->red | skyPackedAlphaOne | (color->green << 8) | (color->blue << 16);

                    *dst++ = pixel;
                    *dst++ = pixel >> 8;
                    *dst++ = pixel >> 16;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                RwUInt32 *dst = (RwUInt32 *)dstPixels;

                for (x = 0; x < raster->width; x++)
                {
                    const RwRGBA *color = &palette[srcPixels[x]];

                    *dst++ = (color->blue << 16) | (color->green << 8) | color->red |
                             ((color->alpha * skyAlphaToPixel) & 0xFF000000);
                }
                break;
            }
            default:
                return FALSE;
            }

            SyncDCache(dstPixels, dstPixels + raster->stride + 127);
            dstPixels += raster->stride;
            srcPixels += image->stride;
        }
        break;
    }
    case 32:
        for (y = 0; y < raster->height; y++)
        {
            switch (raster->cFormat & skyRasterFormatMask)
            {
            case rwRASTERFORMATDEFAULT >> 8:
            case rwRASTERFORMAT1555 >> 8:
            {
                RwUInt16 *dst = (RwUInt16 *)dstPixels;
                const RwRGBA *color = (const RwRGBA *)srcPixels;

                for (x = 0; x < raster->width; x++)
                {
                    *dst++ = SkyRGBATo1555(color);
                    color++;
                }
                break;
            }
            case rwRASTERFORMAT888 >> 8:
            {
                RwUInt8 *dst = dstPixels;
                const RwRGBA *color = (const RwRGBA *)srcPixels;

                for (x = 0; x < raster->width; x++)
                {
                    const RwUInt32 pixel = color->red | skyPackedAlphaOne | (color->green << 8) | (color->blue << 16);

                    *dst++ = pixel;
                    *dst++ = pixel >> 8;
                    *dst++ = pixel >> 16;
                    color++;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                RwUInt32 *dst = (RwUInt32 *)dstPixels;
                const RwRGBA *color = (const RwRGBA *)srcPixels;

                for (x = 0; x < raster->width; x++)
                {
                    *dst++ = (color->blue << 16) | (color->green << 8) | color->red |
                             ((color->alpha * skyAlphaToPixel) & 0xFF000000);
                    color++;
                }
                break;
            }
            default:
                return FALSE;
            }

            dstPixels += raster->stride;
            srcPixels += image->stride;
        }
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

static inline RwBool RasterIsLocked(const RwRaster *raster, RwUInt32 flag)
{
    return (raster->privateFlags & flag) != 0;
}

RwBool _rwSkyRasterSetImage(void *rasterIn, void *imageIn, RwInt32 unused)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwImage *image = (const RwImage *)imageIn;
    const RwBool rasterLocked = RasterIsLocked(raster, rwRASTERPIXELLOCKEDWRITE);
    RwBool paletteLocked = FALSE;
    RwBool success;

    if (!rasterLocked && !RwRasterLock(raster, 0, rwRASTERLOCKWRITE))
        return FALSE;

    if (raster->cFormat & skyPaletteFormatMask)
    {
        paletteLocked = RasterIsLocked(raster, rwRASTERPALETTELOCKEDWRITE);
        // The retail palette lock failure exits immediately (0x00363870).
        if (!paletteLocked && !RwRasterLockPalette(raster, rwRASTERLOCKWRITE))
            return FALSE;
    }

    switch (raster->cFormat & skyPaletteFormatMask)
    {
    case rwRASTERFORMATPAL4 >> 8:
    case rwRASTERFORMATPAL8 >> 8:
        success = SkyRasterSetImageNormalPalettised(raster, image);
        break;
    default:
        success = SkyRasterSetImageNormal(raster, image);
        break;
    }

    if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
        RwRasterUnlockPalette(raster);
    if (!rasterLocked)
        RwRasterUnlock(raster);

    return success;
}

// A 1555 pixel as an RwRGBA (expanded in place). (invented name)
static void SkyRGBAFrom1555(RwRGBA *color, RwUInt16 pixel)
{
    color->blue = (pixel >> 7) & 0xF8;
    color->green = (pixel >> 2) & 0xF8;
    color->red = (pixel << 3) & 0xF8;
    if (pixel & 0x8000)
        color->alpha = skyAlphaMaxByte;
    else
        color->alpha = 0;
}

// An 8888 pixel as an RwRGBA (expanded in place). (invented name)
static void SkyRGBAFrom8888(RwRGBA *color, RwUInt32 pixel)
{
    color->blue = pixel >> 16;
    color->green = pixel >> 8;
    color->red = pixel;
    color->alpha = (pixel & 0xFF000000) / skyAlphaFromPixel;
}

// Reads a raster back into an image of its size: palettised images take the raster's palette (and its indices, a 4-bit
// raster's unpacked to a byte each), 32-bit ones the colours themselves (0x003617C0).
// TODO(#1283): 942/978 words match; same size and shape. One counter, i, serves the palette loops and the pixel loops
// alike (a separate x was 630/978). The palette loops walk the image's palette pointer itself: loop.c then ends them
// on the source pointer (src + 0x20, 0x003618D8), as the original does, where &palette[i] (or a copy of the pointer
// walked instead) ends them on the palette giv. Left: the 32-bit image's palettised pixel loops, where the original
// keeps the index and the pixel in $a1 (0x00362268, 0x00362320, 0x0036246C), here $v0 and $v1.
RwBool _rwSkyImageGetRaster(void *imageIn, void *rasterIn, RwInt32 unused)
{
    RwImage *image = (RwImage *)imageIn;
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwBool rasterLocked = RasterIsLocked(raster, rwRASTERPIXELLOCKEDREAD);
    RwBool paletteLocked = FALSE;
    RwUInt8 *srcPixels;
    RwUInt8 *dstPixels;
    RwRGBA *palette;
    RwInt32 i, y;

    if (!rasterLocked && !RwRasterLock(raster, 0, rwRASTERLOCKREAD))
        return FALSE;

    if (raster->cFormat & skyPaletteFormatMask)
    {
        paletteLocked = RasterIsLocked(raster, rwRASTERPALETTELOCKEDREAD);
        if (!paletteLocked && !RwRasterLockPalette(raster, rwRASTERLOCKREAD))
            return FALSE;
    }

    srcPixels = raster->cpPixels;
    dstPixels = image->cpPixels;
    palette = image->palette;

    switch (image->depth)
    {
    case 4:
        if (raster->cFormat & (rwRASTERFORMATPAL4 >> 8))
        {
            switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
            {
            case rwRASTERFORMAT1555 >> 8:
            {
                const RwUInt16 *src = (const RwUInt16 *)raster->palette;

                for (i = 0; i < 16; i++)
                {
                    SkyRGBAFrom1555(palette, src[i]);
                    palette++;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                const RwUInt32 *src = (const RwUInt32 *)raster->palette;

                for (i = 0; i < 16; i++)
                {
                    SkyRGBAFrom8888(palette, src[i]);
                    palette++;
                }
                break;
            }
            }

            for (y = 0; y < raster->height; y++)
            {
                const RwUInt8 *src = srcPixels;
                RwUInt8 *dst = dstPixels;

                for (i = 0; i < raster->width; i++)
                {
                    if ((i + raster->nOffsetX) & 1)
                        *dst = *src++ >> 4;
                    else
                        *dst = *src & 0x0F;
                    dst++;
                }

                dstPixels += image->stride;
                srcPixels += raster->stride;
            }
        }
        else
        {
            if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
                RwRasterUnlockPalette(raster);
            if (!rasterLocked)
                RwRasterUnlock(raster);
            return FALSE;
        }
        break;
    case 8:
        switch (raster->cFormat & skyPaletteFormatMask)
        {
        case rwRASTERFORMATPAL4 >> 8:
            switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
            {
            case rwRASTERFORMAT1555 >> 8:
            {
                const RwUInt16 *src = (const RwUInt16 *)raster->palette;

                for (i = 0; i < 16; i++)
                {
                    SkyRGBAFrom1555(palette, src[i]);
                    palette++;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                const RwUInt32 *src = (const RwUInt32 *)raster->palette;

                for (i = 0; i < 16; i++)
                {
                    SkyRGBAFrom8888(palette, src[i]);
                    palette++;
                }
                break;
            }
            }

            for (y = 0; y < raster->height; y++)
            {
                const RwUInt8 *src = srcPixels;
                RwUInt8 *dst = dstPixels;

                for (i = 0; i < raster->width; i++)
                {
                    if ((i + raster->nOffsetX) & 1)
                        *dst = *src++ >> 4;
                    else
                        *dst = *src & 0x0F;
                    dst++;
                }

                dstPixels += image->stride;
                srcPixels += raster->stride;
            }
            break;
        case rwRASTERFORMATPAL8 >> 8:
            switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
            {
            case rwRASTERFORMAT1555 >> 8:
            {
                const RwUInt16 *src = (const RwUInt16 *)raster->palette;

                for (i = 0; i < 256; i++)
                {
                    SkyRGBAFrom1555(palette, src[(i & 0xE7) | skyClutSwizzle[(i >> 3) & 3]]);
                    palette++;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                const RwUInt32 *src = (const RwUInt32 *)raster->palette;

                for (i = 0; i < 256; i++)
                {
                    SkyRGBAFrom8888(palette, src[(i & 0xE7) | skyClutSwizzle[(i >> 3) & 3]]);
                    palette++;
                }
                break;
            }
            }

            for (y = 0; y < raster->height; y++)
            {
                memcpy(dstPixels, srcPixels, raster->width);
                dstPixels += image->stride;
                srcPixels += raster->stride;
            }
            break;
        default:
            if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
                RwRasterUnlockPalette(raster);
            if (!rasterLocked)
                RwRasterUnlock(raster);
            return FALSE;
        }
        break;
    case 32:
        for (y = 0; y < raster->height; y++)
        {
            RwRGBA *dst = (RwRGBA *)dstPixels;

            switch (raster->cFormat & skyRasterFormatMask)
            {
            case (rwRASTERFORMATPAL4 | rwRASTERFORMATDEFAULT) >> 8:
            case (rwRASTERFORMATPAL4 | rwRASTERFORMAT1555) >> 8:
            {
                const RwUInt16 *rasterPalette = (const RwUInt16 *)raster->palette;
                const RwUInt8 *src = srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    RwUInt32 index;

                    if ((i + raster->nOffsetX) & 1)
                        index = *src++ >> 4;
                    else
                        index = *src & 0x0F;
                    SkyRGBAFrom1555(dst, rasterPalette[index]);
                    dst++;
                }
                break;
            }
            case (rwRASTERFORMATPAL4 | rwRASTERFORMAT8888) >> 8:
            {
                const RwUInt32 *rasterPalette = (const RwUInt32 *)raster->palette;
                const RwUInt8 *src = srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    RwUInt32 index;

                    if ((i + raster->nOffsetX) & 1)
                        index = *src++ >> 4;
                    else
                        index = *src & 0x0F;
                    SkyRGBAFrom8888(dst, rasterPalette[index]);
                    dst++;
                }
                break;
            }
            case (rwRASTERFORMATPAL8 | rwRASTERFORMATDEFAULT) >> 8:
            case (rwRASTERFORMATPAL8 | rwRASTERFORMAT1555) >> 8:
            {
                const RwUInt16 *rasterPalette = (const RwUInt16 *)raster->palette;
                const RwUInt8 *src = srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    const RwUInt32 index = *src++;

                    SkyRGBAFrom1555(dst, rasterPalette[(index & 0xE7) | skyClutSwizzle[(index >> 3) & 3]]);
                    dst++;
                }
                break;
            }
            case (rwRASTERFORMATPAL8 | rwRASTERFORMAT8888) >> 8:
            {
                const RwUInt32 *rasterPalette = (const RwUInt32 *)raster->palette;
                const RwUInt8 *src = srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    const RwUInt32 index = *src++;

                    SkyRGBAFrom8888(dst, rasterPalette[(index & 0xE7) | skyClutSwizzle[(index >> 3) & 3]]);
                    dst++;
                }
                break;
            }
            case rwRASTERFORMATDEFAULT >> 8:
            case rwRASTERFORMAT1555 >> 8:
            {
                const RwUInt16 *src = (const RwUInt16 *)srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    SkyRGBAFrom1555(dst, *src++);
                    dst++;
                }
                break;
            }
            case rwRASTERFORMAT888 >> 8:
            {
                const RwUInt8 *src = srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    const RwUInt32 pixel = src[0] | (src[1] << 8) | (src[2] << 16);

                    dst->red = pixel;
                    dst->green = pixel >> 8;
                    dst->blue = pixel >> 16;
                    dst->alpha = skyAlphaMaxByte;
                    dst++;
                    src += 3;
                }
                break;
            }
            case rwRASTERFORMAT8888 >> 8:
            {
                const RwUInt32 *src = (const RwUInt32 *)srcPixels;

                for (i = 0; i < raster->width; i++)
                {
                    SkyRGBAFrom8888(dst, *src++);
                    dst++;
                }
                break;
            }
            default:
                if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
                    RwRasterUnlockPalette(raster);
                if (!rasterLocked)
                    RwRasterUnlock(raster);
                return FALSE;
            }

            dstPixels += image->stride;
            srcPixels += raster->stride;
        }
        break;
    default:
        if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
            RwRasterUnlockPalette(raster);
        if (!rasterLocked)
            RwRasterUnlock(raster);
        return FALSE;
    }

    if ((raster->cFormat & skyPaletteFormatMask) && !paletteLocked)
        RwRasterUnlockPalette(raster);
    if (!rasterLocked)
        RwRasterUnlock(raster);

    return TRUE;
}

extern const RwVideoMode *D_006679F8;
extern RwInt32 _rwImageFindAlphaType(const RwImage *image);
extern RwInt32 _rwSkyFindMSB(RwUInt32 value);

enum
{
    skyTextureDimensionLimit = 1024,
    skyImageFractionalAlpha = 3 // Inferred from the alpha classifier used at 0x003616A8.
};

RwBool _rwSkyImageFindRasterFormat(void *rasterIn, void *imageIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwImage *image = (const RwImage *)imageIn;
    const RwInt32 rasterType = flags & rwRASTERTYPEMASK;
    const RwUInt32 mipmapFlags = flags & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP);

    raster->width = image->width;
    raster->height = image->height;
    raster->cType = rasterType;
    raster->cFlags = flags & ~rwRASTERTYPEMASK;
    raster->depth = 0;

    switch (raster->cType)
    {
    case rwRASTERTYPETEXTURE:
    {
        const RwInt32 alphaType = _rwImageFindAlphaType(image);
        RwVideoMode mode;
        RwInt32 format;
        RwEngineGetVideoModeInfo(&mode, RwEngineGetCurrentVideoMode());
        format = rwRASTERFORMAT8888;
        if (mode.depth == 16 && alphaType != skyImageFractionalAlpha)
            format = rwRASTERFORMAT1555;

        if (image->depth == 4)
            format |= rwRASTERFORMATPAL4;
        else if (image->depth == 8)
            format |= rwRASTERFORMATPAL8;
        raster->cFormat = (format >> 8) | (mipmapFlags >> 8);

        raster->width = 1 << _rwSkyFindMSB(image->width);
        if (raster->width > skyTextureDimensionLimit)
            raster->width = skyTextureDimensionLimit;
        raster->height = 1 << _rwSkyFindMSB(image->height);
        if (raster->height > skyTextureDimensionLimit)
            raster->height = skyTextureDimensionLimit;
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
        raster->cFormat = (flags & rwRASTERFORMATPIXELFORMATMASK) >> 8;
        if (raster->cFormat == rwRASTERFORMATDEFAULT)
            raster->cFormat = rwRASTERFORMAT1555 >> 8;
        return TRUE;
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPECAMERATEXTURE:
        raster->cFormat = D_006679F8->depth == 32 ? rwRASTERFORMAT8888 >> 8 : rwRASTERFORMAT1555 >> 8;
        return TRUE;
    default:
        break;
    case rwRASTERTYPEZBUFFER:
        raster->cFormat = rwRASTERFORMATDEFAULT >> 8;
        return TRUE;
    }

    return FALSE;
}
