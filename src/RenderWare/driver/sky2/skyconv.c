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

extern RwBool SkyRasterSetImageNormalPalettised(RwRaster *raster, const RwImage *image);
extern RwBool SkyRasterSetImageNormal(RwRaster *raster, const RwImage *image);

enum
{
    rwRASTERPIXELLOCKEDWRITE = 0x04,
    rwRASTERPALETTELOCKEDWRITE = 0x10,
    skyPaletteFormatMask = (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8
};

static inline RwBool RasterIsWriteLocked(const RwRaster *raster, RwUInt32 flag)
{
    return (raster->privateFlags & flag) != 0;
}

RwBool _rwSkyRasterSetImage(void *rasterIn, void *imageIn, RwInt32 unused)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwImage *image = (const RwImage *)imageIn;
    const RwBool rasterLocked = RasterIsWriteLocked(raster, rwRASTERPIXELLOCKEDWRITE);
    RwBool paletteLocked = FALSE;
    RwBool success;

    if (!rasterLocked && !RwRasterLock(raster, 0, rwRASTERLOCKWRITE))
        return FALSE;

    if (raster->cFormat & skyPaletteFormatMask)
    {
        paletteLocked = RasterIsWriteLocked(raster, rwRASTERPALETTELOCKEDWRITE);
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
