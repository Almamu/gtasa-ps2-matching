#include <string.h>
#include <rpworld.h>

#include "batextur.h"
#include "plcore/batkreg.h"
#include "plcore/bamemory.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/batextur.c#2 $";

enum { rwID_COREPLUGIN = 1, E_RW_READTEXMASK = 0x16, rwMEMHINTDUR_EVENT = 0x30000, rwMEMHINTDUR_GLOBAL = 0x40000,
       rwTEXTUREMAXMIPLEVELS = 16, rwID_TEXTUREMODULE = 0x408 };

static const RwChar textureMipmapSuffixDigits[] = "0123456789abcdef";
RwPluginRegistry textureTKList = { sizeof(RwTexture), sizeof(RwTexture), 0, 0, NULL, NULL };
RwPluginRegistry texDictTKList = { sizeof(RwTexDictionary), sizeof(RwTexDictionary), 0, 0, NULL, NULL };
RwTexDictionary *dummyTexDict = NULL;
RwModuleInfo textureModule;
/* the free lists' sizes, defined at the end of the file (RenderWare's are statics, defined by their setters there) */
extern RwInt32 _rwTextureFreeListBlockSize;
extern RwInt32 _rwTextureFreeListPreallocBlocks;
extern RwInt32 _rwTexDictionaryFreeListBlockSize;
extern RwInt32 _rwTexDictionaryFreeListPreallocBlocks;

extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 id);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);

RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *maskName);
RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName);

#define SetTextureError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = _rwerror args; \
        RwErrorSet(&error); \
    } while (0)

/* plcore's error codes carry the top bit (the code _rwerror is given at 0x003462A4) */
#define E_RW_STRING_TRUNCATION 0x8000001E
#define E_RW_INVIMAGEFORMAT 0x80000009

#define rwstrncpy(_dst, _src, _count) RWSRCGLOBAL(stringFuncs).vecStrncpy(_dst, _src, _count)

/* RenderWare's bounded string copy, a MACRO_START/MACRO_STOP (do { } while (0)) statement macro as in RenderWare 3.6:
   its loop notes put the vecStrncpy call's length in the call's delay slot (0x00346280) */
#define rwstrncpyChecked(_dst, _src, _size)                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        rwstrncpy(_dst, _src, _size);                                                                                  \
        if (rwstrlen(_src) >= (_size))                                                                                 \
        {                                                                                                              \
            SetTextureError((E_RW_STRING_TRUNCATION, _src, _size, (_size) - 1, (_src)[(_size) - 1]));                  \
            (_dst)[(_size) - 1] = '\0';                                                                                \
        }                                                                                                              \
    } while (0)

#define RWTEXTUREGLOBAL(var) (RWPLUGINOFFSET(rwTextureGlobals, RwEngineInstance, textureModule.globalsOffset)->var)

/* a mip level's name buffers */
#define rwTEXTUREMIPMAPNAMELENGTH 256 /* real name unknown */

/* a palette's most entries (an 8-bit one's) */
#define rwTEXTUREMAXPALETTEENTRIES 256 /* real name unknown */

/* PalettizeMipmaps sets the level to this, past any count, when two levels' palettes differ */
#define rwTEXTUREMIPPALETTEMISMATCH 64 /* real name unknown */

/* Static in the SDK's object (names from the PC build's batextur.obj): every level sharing the first level's palette
   keeps it; a difference sets mipLevel past any level count, which ends both loops and fails the test after them */
static RwBool PalettizeMipmaps(RwRGBA *MipPalette, RwImage *sourceImage, RwImage **mipArray, RwInt32 totalMipLevels,
                               RwInt32 logpalsize)
{
    RwInt32 mipLevel, i;
    RwPalQuant palQuant;

    if (mipArray[0]->palette)
    {
        for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
        {
            RwUInt32 *pal1 = (RwUInt32 *)mipArray[0]->palette;
            RwUInt32 *pal2 = (RwUInt32 *)mipArray[mipLevel]->palette;

            if (!pal1 || !pal2)
            {
                mipLevel = rwTEXTUREMIPPALETTEMISMATCH;
                break;
            }

            for (i = 0; i < (1 << logpalsize); i++)
            {
                if (pal1[i] != pal2[i])
                {
                    mipLevel = rwTEXTUREMIPPALETTEMISMATCH;
                    break;
                }
            }
        }

        if (mipLevel == totalMipLevels)
        {
            memcpy(MipPalette, mipArray[0]->palette, sizeof(RwRGBA) * (1UL << mipArray[0]->depth));

            return TRUE;
        }
    }

    if (!RwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
    {
        RwPalQuantAddImage(&palQuant, mipArray[mipLevel], 1.0f);
    }

    RwPalQuantResolvePalette(MipPalette, 1 << logpalsize, &palQuant);

    for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
    {
        RwImage *dcimg = mipArray[mipLevel];
        RwImage *palImage = RwImageCreate(dcimg->width, dcimg->height, logpalsize);

        if (!palImage)
        {
            return FALSE;
        }

        RwImageAllocatePixels(palImage);
        RwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, dcimg);
        palImage->palette = MipPalette;
        mipArray[mipLevel] = palImage;

        if (dcimg != sourceImage)
        {
            RwImageDestroy(dcimg);
        }
    }

    RwPalQuantTerm(&palQuant);

    return TRUE;
}

/* Inlined in both places */
static RwBool PalettizeImage(RwImage **image, RwInt32 depth)
{
    RwRGBA palette[rwTEXTUREMAXPALETTEENTRIES];
    RwImage *palImage;
    RwPalQuant palQuant;

    if (!RwPalQuantInit(&palQuant))
    {
        return FALSE;
    }

    RwPalQuantAddImage(&palQuant, *image, 1.0f);
    RwPalQuantResolvePalette(palette, 1UL << depth, &palQuant);

    palImage = RwImageCreate((*image)->width, (*image)->height, depth);
    if (!palImage)
    {
        return FALSE;
    }

    RwImageAllocatePixels(palImage);
    RwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, *image);
    memcpy(palImage->palette, palette, sizeof(RwRGBA) * (1UL << depth));

    RwImageDestroy(*image);
    *image = palImage;

    RwPalQuantTerm(&palQuant);

    return TRUE;
}

/* Static in the SDK's object */
static RwImage *TextureImageReadAndSize(const RwChar *name, const RwChar *maskName, RwInt32 format,
                                        RwInt32 *rasterWidth, RwInt32 *rasterHeight, RwInt32 *rasterDepth,
                                        RwInt32 *rasterFlags)
{
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    const RwChar *filenameExt;
    const RwChar *masknameExt;
    RwImage *image;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    filenameExt = RwImageFindFileType(name);
    if (filenameExt)
    {
        rwstrcat(mipName, filenameExt);
    }

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);

        masknameExt = RwImageFindFileType(maskName);
        if (masknameExt)
        {
            rwstrcat(mipmaskName, masknameExt);
        }
    }

    image = RwImageReadMaskedImage(mipName, mipmaskName);
    if (!image)
    {
        return NULL;
    }

    if (*rasterWidth == 0 || *rasterHeight == 0)
    {
        if (!RwImageFindRasterFormat(image, format, rasterWidth, rasterHeight, rasterDepth, rasterFlags))
        {
            RwImageDestroy(image);
            SetTextureError((E_RW_INVIMAGEFORMAT));
            return NULL;
        }
    }

    if (image->width != *rasterWidth || image->height != *rasterHeight)
    {
        RwImage *resampledImage;
        RwImage *origImage;
        RwInt32 originalDepth;

        originalDepth = image->depth;

        if (originalDepth != 32)
        {
            origImage = image;

            image = RwImageCreate(origImage->width, origImage->height, 32);
            if (!image)
            {
                RwImageDestroy(origImage);
                return NULL;
            }

            if (!RwImageAllocatePixels(image))
            {
                RwImageDestroy(image);
                RwImageDestroy(origImage);
                return NULL;
            }

            RwImageCopy(image, origImage);
            RwImageDestroy(origImage);
        }

        resampledImage = RwImageCreate(*rasterWidth, *rasterHeight, 32);
        if (!resampledImage)
        {
            RwImageDestroy(image);
            return NULL;
        }

        if (!RwImageAllocatePixels(resampledImage))
        {
            RwImageDestroy(resampledImage);
            RwImageDestroy(image);
            return NULL;
        }

        RwImageResample(resampledImage, image);
        RwImageDestroy(image);
        image = resampledImage;

        if (originalDepth == 4)
        {
            PalettizeImage(&image, 4);
        }
        else if (originalDepth == 8)
        {
            PalettizeImage(&image, 8);
        }
    }

    return image;
}

RwTexture *TextureDefaultNormalRead(const RwChar *name, const RwChar *maskName)
{
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwImage *image;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, rwRASTERTYPETEXTURE);

    rasterWidth = 0;
    rasterHeight = 0;
    image = TextureImageReadAndSize(mipName, mipmaskName, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight,
                                    &rasterDepth, &rasterFlags);
    if (!image)
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(image);
        return NULL;
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 4);
        }
        else
        {
            PalettizeMipmaps(MipPalette, NULL, &image, 1, 8);
        }

        image->palette = MipPalette;
    }

    RwImageGammaCorrect(image);

    if (!RwRasterSetFromImage(raster, image))
    {
        RwRasterDestroy(raster);
        RwImageDestroy(image);
        return NULL;
    }

    RwImageDestroy(image);

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

RwTexture *TextureDefaultMipmapRead(const RwChar *name, const RwChar *maskName)
{
    RwImage *mipArray[rwTEXTUREMAXMIPLEVELS];
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];
    RwChar mipName[rwTEXTUREMIPMAPNAMELENGTH];
    RwChar mipmaskName[rwTEXTUREMIPMAPNAMELENGTH];
    RwInt32 format;
    RwInt32 rasterWidth, rasterHeight, rasterDepth, rasterFlags;
    RwRaster *raster;
    RwTexture *texture;

    rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

    mipmaskName[0] = '\0';
    if (maskName && maskName[0])
    {
        rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
    }

    format = rwRASTERTYPETEXTURE;
    if (RWTEXTUREGLOBAL(mipmapping))
    {
        format |= rwRASTERFORMATMIPMAP;

        if (RWTEXTUREGLOBAL(autoMipmapping))
        {
            format |= rwRASTERFORMATAUTOMIPMAP;
        }
    }

    RwTextureGenerateMipmapName(mipName, mipmaskName, 0, format);

    rasterWidth = 0;
    rasterHeight = 0;
    mipArray[0] =
        TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight, &rasterDepth, &rasterFlags);
    if (!mipArray[0])
    {
        return NULL;
    }

    raster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
    if (!raster)
    {
        RwImageDestroy(mipArray[0]);
        return NULL;
    }

    if (rasterFlags & rwRASTERFORMATMIPMAP)
    {
        if (rasterFlags & rwRASTERFORMATAUTOMIPMAP)
        {
            if (!RwRasterSetFromImage(raster, mipArray[0]))
            {
                RwRasterDestroy(raster);
                RwImageDestroy(mipArray[0]);
                return NULL;
            }

            RwImageDestroy(mipArray[0]);
        }
        else
        {
            RwInt32 mipLevel;
            RwInt32 totalMipLevels;

            totalMipLevels = RwRasterGetNumLevels(raster);

            for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
            {
                rwstrncpyChecked(mipName, name, rwTEXTUREMIPMAPNAMELENGTH);

                mipmaskName[0] = '\0';
                if (maskName && maskName[0])
                {
                    rwstrncpyChecked(mipmaskName, maskName, rwTEXTUREMIPMAPNAMELENGTH);
                }

                RwTextureGenerateMipmapName(mipName, mipmaskName, (RwUInt8)mipLevel, format);

                RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
                rasterWidth = raster->width;
                rasterHeight = raster->height;
                rasterDepth = raster->depth;
                rasterFlags = RwRasterGetFormat(raster) | raster->cType;
                RwRasterUnlock(raster);

                mipArray[mipLevel] = TextureImageReadAndSize(mipName, mipmaskName, format, &rasterWidth, &rasterHeight,
                                                             &rasterDepth, &rasterFlags);
                if (!mipArray[mipLevel])
                {
                    while (--mipLevel >= 0)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    RwRasterDestroy(raster);
                    return NULL;
                }
            }

            if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
            {
                if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 4);
                }
                else
                {
                    PalettizeMipmaps(MipPalette, NULL, mipArray, totalMipLevels, 8);
                }

                /* the levels share MipPalette: correcting the first level's corrects them all */
                RwImageGammaCorrect(mipArray[0]);
            }
            else
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    RwImageGammaCorrect(mipArray[mipLevel]);
                }
            }

            for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
            {
                if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
                {
                    if (!RwRasterSetFromImage(raster, mipArray[mipLevel]))
                    {
                        for (; mipLevel < totalMipLevels; mipLevel++)
                        {
                            RwImageDestroy(mipArray[mipLevel]);
                        }

                        RwRasterDestroy(raster);
                        return NULL;
                    }

                    RwRasterUnlock(raster);
                }

                RwImageDestroy(mipArray[mipLevel]);
            }
        }
    }
    else
    {
        RwImageGammaCorrect(mipArray[0]);

        if (!RwRasterSetFromImage(raster, mipArray[0]))
        {
            RwRasterDestroy(raster);
            RwImageDestroy(mipArray[0]);
            return NULL;
        }

        RwImageDestroy(mipArray[0]);
    }

    texture = RwTextureCreate(raster);
    if (!texture)
    {
        RwRasterDestroy(raster);
        return NULL;
    }

    RwTextureSetName(texture, name);

    if (maskName)
    {
        RwTextureSetMaskName(texture, maskName);
    }
    else
    {
        RwTextureSetMaskName(texture, "");
    }

    return texture;
}

/* The cleanup loop pre-decrements, as the original's layout has it */
RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage)
{
    RwInt32 mipLevel, totalMipLevels;
    RwImage *mipArray[rwTEXTUREMAXMIPLEVELS];
    RwInt32 rasterWidth;
    RwInt32 rasterHeight;
    RwUInt32 autoMipmap;
    RwRGBA MipPalette[rwTEXTUREMAXPALETTEENTRIES];

    rasterWidth = RwRasterGetWidth(raster);
    rasterHeight = RwRasterGetHeight(raster);

    if (!sourceImage)
    {
        mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, 32);
        if (mipArray[0])
        {
            if (RwImageAllocatePixels(mipArray[0]) == NULL)
            {
                return NULL;
            }
            RwImageSetFromRaster(mipArray[0], raster);
        }
    }
    else
    {
        if (RwImageGetDepth(sourceImage) != 32)
        {
            mipArray[0] = RwImageCreate(rasterWidth, rasterHeight, 32);
            if (mipArray[0])
            {
                if (RwImageAllocatePixels(mipArray[0]) == NULL)
                {
                    return NULL;
                }
                RwImageCopy(mipArray[0], sourceImage);
            }
        }
        else
        {
            mipArray[0] = sourceImage;
        }
    }

    if (!mipArray[0])
    {
        return NULL;
    }

    /* the levels are built here: auto-mipmapping is off until they're written, and restored after */
    autoMipmap = raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8);
    raster->cFormat &= ~autoMipmap;

    totalMipLevels = RwRasterGetNumLevels(raster);

    for (mipLevel = 1; mipLevel < totalMipLevels; mipLevel++)
    {
        mipArray[mipLevel] = NULL;

        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKREAD))
        {
            mipArray[mipLevel] =
                RwImageCreateResample(mipArray[mipLevel - 1], RwRasterGetWidth(raster), RwRasterGetHeight(raster));
            RwRasterUnlock(raster);
        }

        if (!mipArray[mipLevel])
        {
            while (--mipLevel >= 0)
            {
                if (mipArray[mipLevel] != sourceImage)
                {
                    RwImageDestroy(mipArray[mipLevel]);
                }
            }

            raster->cFormat |= autoMipmap;
            return NULL;
        }
    }

    if (RwRasterGetFormat(raster) & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (RwRasterGetFormat(raster) & rwRASTERFORMATPAL4)
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 4))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }
        else
        {
            if (!PalettizeMipmaps(MipPalette, sourceImage, mipArray, totalMipLevels, 8))
            {
                for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
                {
                    if (mipArray[mipLevel] != sourceImage)
                    {
                        RwImageDestroy(mipArray[mipLevel]);
                    }

                    raster->cFormat |= autoMipmap;
                    return NULL;
                }
            }
        }

        /* the levels share MipPalette: correcting the first level's corrects them all */
        RwImageGammaCorrect(mipArray[0]);
    }
    else
    {
        for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
        {
            RwImageGammaCorrect(mipArray[mipLevel]);
        }
    }

    for (mipLevel = 0; mipLevel < totalMipLevels; mipLevel++)
    {
        if (RwRasterLock(raster, (RwUInt8)mipLevel, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
        {
            RwRasterSetFromImage(raster, mipArray[mipLevel]);
            RwRasterUnlock(raster);
        }

        if (mipArray[mipLevel] != sourceImage)
        {
            RwImageDestroy(mipArray[mipLevel]);
        }
    }

    raster->cFormat |= autoMipmap;

    return raster;
}

RwBool RwTextureSetMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(mipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetMipmapping(void)
{
    return RWTEXTUREGLOBAL(mipmapping);
}

RwBool RwTextureSetAutoMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(autoMipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetAutoMipmapping(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback)
{
    RWTEXTUREGLOBAL(mipmapGenerationFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc);
}

RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback)
{
    RWTEXTUREGLOBAL(mipmapNameFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapNameFunc);
}

RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    if (RWTEXTUREGLOBAL(mipmapNameFunc))
    {
        return RWTEXTUREGLOBAL(mipmapNameFunc)(name, maskName, mipLevel, format);
    }

    return FALSE;
}

RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc)(raster, image) != NULL;
}

RwBool _rwTextureGetAutoMipMapState(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwTextureCallBackRead RwTextureGetReadCallBack(void)
{
    return RWTEXTUREGLOBAL(textureReadFunc);
}

void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTexDictionaryFreeListBlockSize = blockSize;
    _rwTexDictionaryFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTextureFreeListBlockSize = blockSize;
    _rwTextureFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwTexture *RwTextureCreate(RwRaster *raster)
{
    RwTexture *texture;

    texture = (RwTexture *)RWSRCGLOBAL(memoryAlloc)(RWTEXTUREGLOBAL(textureFreeList), rwMEMHINTDUR_EVENT | rwID_TEXTURE);
    if (texture)
    {
        texture->dict = NULL;
        texture->name[0] = '\0';
        texture->mask[0] = '\0';
        texture->raster = raster;
        texture->refCount = 1;
        texture->filterAddressing = 0;
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        _rwPluginRegistryInitObject(&textureTKList, texture);
    }

    return texture;
}

RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster)
{
    if (raster)
    {
        if (RWSRCGLOBAL(stdFunc[rwSTANDARDTEXTURESETRASTER])(texture, raster, 0))
        {
            return texture;
        }

        return NULL;
    }

    texture->raster = NULL;

    return texture;
}

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
    if (texture->dict)
    {
        texture->dict = NULL;
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    return texture;
}

RwTexDictionary *RwTexDictionaryGetCurrent(void)
{
    return RWTEXTUREGLOBAL(currentTexDict);
}

RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict)
{
    RWTEXTUREGLOBAL(currentTexDict) = dict;

    return dict;
}

RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&textureTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&texDictTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&textureTKList, pluginID);
}

RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&texDictTKList, pluginID);
}

RwBool RwTextureValidatePlugins(const RwTexture *texture)
{
    return TRUE;
}

RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict)
{
    return TRUE;
}

RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack)
{
    RWTEXTUREGLOBAL(textureFindFunc) = fpCallBack;

    return TRUE;
}

RwTextureCallBackFind RwTextureGetFindCallBack(void)
{
    return RWTEXTUREGLOBAL(textureFindFunc);
}

RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack)
{
    RWTEXTUREGLOBAL(textureReadFunc) = fpCallBack;

    return TRUE;
}

RwBool _rwTextureSetAutoMipMapState(RwBool enable)
{
    RWTEXTUREGLOBAL(mipmapping) = enable;
    RWTEXTUREGLOBAL(autoMipmapping) = enable;

    return TRUE;
}

RwTexDictionary *RwTexDictionaryCreate(void)
{
    RwTexDictionary *dict;

    dict = (RwTexDictionary *)RWSRCGLOBAL(memoryAlloc)(RWTEXTUREGLOBAL(texDictFreeList), rwMEMHINTDUR_EVENT | rwID_TEXDICTIONARY);
    if (!dict)
    {
        return NULL;
    }

    rwObjectInitialize(dict, rwTEXDICTIONARY, 0);
    rwLinkListAddLLLink(&RWTEXTUREGLOBAL(texDictList), &dict->lInInstance);
    rwLinkListInitialize(&dict->texturesInDict);
    _rwPluginRegistryInitObject(&texDictTKList, dict);

    return dict;
}

static RwBool TextureDictionaryDestroy(RwTexDictionary *dict)
{
    if (RWTEXTUREGLOBAL(currentTexDict) == dict)
    {
        RWTEXTUREGLOBAL(currentTexDict) = NULL;
    }

    RwTexDictionaryForAllTextures(dict, (RwTextureCallBack)RwTextureDestroy, NULL);

    _rwPluginRegistryDeInitObject(&texDictTKList, dict);

    rwLinkListRemoveLLLink(&dict->lInInstance);

    RWSRCGLOBAL(memoryFree)(RWTEXTUREGLOBAL(texDictFreeList), dict);

    return TRUE;
}

RwBool RwTexDictionaryDestroy(RwTexDictionary *dict)
{
    return TextureDictionaryDestroy(dict);
}

RwBool RwTextureDestroy(RwTexture *texture)
{
    if (--texture->refCount <= 0)
    {
        texture->refCount++;
        _rwPluginRegistryDeInitObject(&textureTKList, texture);

        if (texture->dict)
        {
            rwLinkListRemoveLLLink(&texture->lInDictionary);
        }

        if (texture->raster)
        {
            RwRasterDestroy(texture->raster);
            texture->raster = NULL;
        }

        texture->refCount--;
        RWSRCGLOBAL(memoryFree)(RWTEXTUREGLOBAL(textureFreeList), texture);
    }

    return TRUE;
}

static RwTexture *TextureDictionaryAdd(RwTexDictionary *dict, RwTexture *texture)
{
    if (texture->dict)
    {
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    texture->dict = dict;
    rwLinkListAddLLLink(&dict->texturesInDict, &texture->lInDictionary);

    return texture;
}

RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture)
{
    return TextureDictionaryAdd(dict, texture);
}

RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    texture = RWTEXTUREGLOBAL(textureFindFunc)(name);
    if (texture)
    {
        texture->refCount++;
        return texture;
    }

    texture = RWTEXTUREGLOBAL(textureReadFunc)(name, maskName);
    if (!texture)
    {
        if (maskName)
        {
            SetTextureError((E_RW_READTEXMASK, name, maskName));
        }
        else
        {
            SetTextureError((E_RW_READTEXMASK, name, RWSTRING("(null)")));
        }

        return NULL;
    }

    if (RWTEXTUREGLOBAL(currentTexDict))
    {
        TextureDictionaryAdd(RWTEXTUREGLOBAL(currentTexDict), texture);
    }

    return texture;
}

RwFreeList _rwTextureFreeList;
RwFreeList _rwTexDictionaryFreeList;
RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);
RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName);
RwTexture *TextureDefaultFind(const RwChar *name);
extern RwRaster *TextureRasterDefaultBuildMipmaps(RwRaster *raster, RwImage *sourceImage);

void *_rwTextureClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWTEXTUREGLOBAL(scratchMem))
    {
        RwFree(RWTEXTUREGLOBAL(scratchMem));
        RWTEXTUREGLOBAL(scratchMem) = NULL;
        RWTEXTUREGLOBAL(scratchMemSize) = 0;
    }

    if (RWTEXTUREGLOBAL(textureFreeList) && RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwLLLink *cur, *end;

        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));
        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);
            RwLLLink *next = rwLLLinkGetNext(cur);

            if (dict == dummyTexDict)
            {
                TextureDictionaryDestroy(dummyTexDict);
                dummyTexDict = NULL;
                break;
            }

            cur = next;
        }
    }

    if (RWTEXTUREGLOBAL(textureFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
    }

    if (RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
    }

    textureModule.numInstances--;

    return instance;
}

/* The callbacks are stored directly: the setters' code isn't called (0x00345FB8). RwTexDictionaryCreate, defined
   above, is inlined here (0x00345F2C) */
void *_rwTextureOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    textureModule.globalsOffset = offset;

    RWTEXTUREGLOBAL(textureFreeList) =
        RwFreeListCreateAndPreallocateSpace(textureTKList.sizeOfStruct, _rwTextureFreeListBlockSize, sizeof(void *),
                      _rwTextureFreeListPreallocBlocks, &_rwTextureFreeList, rwMEMHINTDUR_GLOBAL | rwID_TEXTURE);
    if (!RWTEXTUREGLOBAL(textureFreeList))
    {
        return NULL;
    }

    RWTEXTUREGLOBAL(texDictFreeList) =
        RwFreeListCreateAndPreallocateSpace(texDictTKList.sizeOfStruct, _rwTexDictionaryFreeListBlockSize, sizeof(void *),
                      _rwTexDictionaryFreeListPreallocBlocks, &_rwTexDictionaryFreeList,
                      rwMEMHINTDUR_GLOBAL | rwID_TEXTUREMODULE);
    if (!RWTEXTUREGLOBAL(texDictFreeList))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    rwLinkListInitialize(&RWTEXTUREGLOBAL(texDictList));

    textureModule.numInstances++;

    dummyTexDict = RwTexDictionaryCreate();
    RWTEXTUREGLOBAL(currentTexDict) = dummyTexDict;
    if (!RWTEXTUREGLOBAL(currentTexDict))
    {
        RwFreeListDestroy(RWTEXTUREGLOBAL(texDictFreeList));
        RWTEXTUREGLOBAL(texDictFreeList) = NULL;
        RwFreeListDestroy(RWTEXTUREGLOBAL(textureFreeList));
        RWTEXTUREGLOBAL(textureFreeList) = NULL;
        return NULL;
    }

    RWTEXTUREGLOBAL(textureFindFunc) = TextureDefaultFind;
    RWTEXTUREGLOBAL(textureReadFunc) = TextureDefaultRead;
    RWTEXTUREGLOBAL(mipmapGenerationFunc) = TextureRasterDefaultBuildMipmaps;
    RWTEXTUREGLOBAL(mipmapNameFunc) = TextureDefaultMipmapName;

    RWTEXTUREGLOBAL(mipmapping) = FALSE;
    RWTEXTUREGLOBAL(autoMipmapping) = FALSE;
    RWTEXTUREGLOBAL(scratchMem) = NULL;
    RWTEXTUREGLOBAL(scratchMemSize) = 0;

    return instance;
}

RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name)
{
    rwstrncpyChecked(texture->name, name, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName)
{
    rwstrncpyChecked(texture->mask, maskName, rwTEXTUREBASENAMELENGTH);

    return texture;
}

RwTexture *TextureDefaultRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    if (RWTEXTUREGLOBAL(mipmapping))
    {
        texture = TextureDefaultMipmapRead(name, maskName);
    }
    else
    {
        texture = TextureDefaultNormalRead(name, maskName);
    }

    return texture;
}


RwTexture *TextureDefaultFind(const RwChar *name)
{
    RwTexDictionary *dict;
    RwTexture *result;

    dict = RWTEXTUREGLOBAL(currentTexDict);
    if (dict)
    {
        result = RwTexDictionaryFindNamedTexture(dict, name);
        return result;
    }
    else
    {
        RwLLLink *end, *cur;

        end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
        cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

        while (cur != end)
        {
            dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

            result = RwTexDictionaryFindNamedTexture(dict, name);
            if (result)
            {
                return result;
            }

            cur = rwLLLinkGetNext(cur);
        }
    }

    return NULL;
}


static RwChar CalculateIndexCharacter(RwUInt8 mipLevel)
{
    RwChar result;

    if (mipLevel > 0 && mipLevel < rwTEXTUREMAXMIPLEVELS)
    {
        result = textureMipmapSuffixDigits[mipLevel];
    }
    else
    {
        result = '\0';
    }

    return result;
}


RwBool TextureDefaultMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    RwChar suffix;
    RwChar mipCharacterString[3]; /* "m", the level's character and the terminator */

    mipCharacterString[0] = 'm';
    suffix = CalculateIndexCharacter(mipLevel);
    mipCharacterString[1] = suffix;
    mipCharacterString[2] = '\0';

    if (suffix)
    {
        rwstrcat(name, mipCharacterString);

        if (maskName && maskName[0])
        {
            rwstrcat(maskName, mipCharacterString);
        }
    }

    return TRUE;
}

static RwBool StringCompare(const RwChar *cpA, const RwChar *cpB)
{
    while (*cpA && *cpB)
    {
        RwChar cA = *cpA;
        RwChar cB = *cpB;

        if ((cA >= 'a') && (cA <= 'z'))
        {
            cA = cA - 'a' + 'A';
        }

        if ((cB >= 'a') && (cB <= 'z'))
        {
            cB = cB - 'a' + 'A';
        }

        if (cA != cB)
        {
            return FALSE;
        }

        cpA++;
        cpB++;
    }

    if (*cpA == *cpB)
    {
        return TRUE;
    }

    return FALSE;
}

RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);
    end = rwLinkListGetTerminator(&dict->texturesInDict);

    while (cur != end)
    {
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        /* The SDK checks the name address before scanning it (0x00346728–0x00346738). */
        if (texture->name && StringCompare(texture->name, name))
        {
            return texture;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

/* Defined after RwTexDictionaryDestroy and _rwTextureClose, which call it (0x00346494, 0x00345D74): at the unit's -O3,
   gcc would expand it into them if it came first, as it does RwTexDictionaryCreate into _rwTextureOpen */
const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack, void *pData)
{
    const RwLLLink *cur;
    const RwLLLink *end;

    end = rwLinkListGetTerminator(&dict->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);

    while (cur != end)
    {
        const RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (!fpCallBack(texture, pData))
        {
            break;
        }

        cur = next;
    }

    return dict;
}

RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData)
{
    RwLLLink *cur;
    RwLLLink *end;

    end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
    cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

    while (cur != end)
    {
        RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

        if (!fpCallBack(dict, pData))
        {
            break;
        }

        cur = next;
    }

    return TRUE;
}

/* last in the original's .sdata, after the functions' constants and strings ("(null)"); batextur.c shares them */
RwInt32 _rwTextureFreeListBlockSize = 128;
RwInt32 _rwTextureFreeListPreallocBlocks = 1;
RwInt32 _rwTexDictionaryFreeListBlockSize = 5;
RwInt32 _rwTexDictionaryFreeListPreallocBlocks = 1;
