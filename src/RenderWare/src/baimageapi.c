#include "baimage.h"
#include "plcore/batkreg.h"

#include <math.h>
#include <string.h>

/* The unit is built with -finline-functions (as RenderWare's release build was): gcc 2.95 then expands any small
   function defined earlier in the file into its callers, and outputs the inlinable ones at the end of the object, which
   is why RwImageCreate and the other small API functions sit after RwImageGammaCorrect in the executable. So the order
   of definitions here is the original's where it matters: RwImageCreate, RwImageAllocatePixels, RwImageDestroy and
   RwImageFreePixels come before RwImageApplyMask and RwImageStreamRead (which expand them), while RwImageSetGamma
   comes after _rwImageOpen and RwImageCopy after RwImageApplyMask (which call them) */
extern RwBool ImageConvertDepth(RwImage *destImage, const RwImage *sourceImage);
extern RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage);
extern RwBool RwImageSetGamma(RwReal gammaValue);

enum
{
    rwIMAGEGAMMACORRECTED = 2,
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwIMAGEALLOCATED = 1,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwIMAGEPATHINITIALSIZE = 256,
    rwIMAGESCRATCHINITIALSIZE = 256,
    rwID_IMAGEMODULE = 0x406,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000
};

typedef struct _rwImage
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
} _rwImage;

extern RwPluginRegistry imageTKList;
extern RwModuleInfo imageModule;
extern RwInt32 _rwImageFreeListBlockSize;
extern RwInt32 _rwImageFreeListPreallocBlocks;
extern RwInt32 _rwImageFormatFreeListBlockSize;
extern RwInt32 _rwImageFormatFreeListPreallocBlocks;
extern RwFreeList _rwImageFreeList;
extern RwFreeList _rwImageFormatFreeList;
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 blockSize, RwInt32 alignment,
                               RwInt32 preallocatedBlocks, RwFreeList *freeList, RwUInt32 hint);
extern RwImage *RwImageFreePixels(RwImage *image);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);

#define RWIMAGEGLOBAL(var) (RWPLUGINOFFSET(rwImageGlobals, RwEngineInstance, imageModule.globalsOffset)->var)
#define rwstrncpy(dst, src, count) RWSRCGLOBAL(stringFuncs).vecStrncpy(dst, src, count)
#define rwstrlwr(str) RWSRCGLOBAL(stringFuncs).vecStrLwr(str)
#define rwstrupr(str) RWSRCGLOBAL(stringFuncs).vecStrUpr(str)
#define RwStreamWriteChunkHeader(stream, type, size) \
    func_00332E50(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)
RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead imageRead,
                                  RwImageCallBackWrite imageWrite)
{
    RwChar lcExtension[rwIMAGEFORMATEXTENSIONLENGTH];
    rwImageFormat *imageFormat;
    rwImageFormat *newFormat;

    lcExtension[0] = '.';
    rwstrncpy(&lcExtension[1], extension, rwIMAGEFORMATEXTENSIONLENGTH - 2);
    lcExtension[rwIMAGEFORMATEXTENSIONLENGTH - 1] = '\0';
    rwstrlwr(lcExtension);

    imageFormat = RWIMAGEGLOBAL(imageFormats);
    newFormat = NULL;
    while (imageFormat && !newFormat)
    {
        if (!rwstrcmp(imageFormat->lcExtension, lcExtension))
        {
            newFormat = imageFormat;
        }
        else
        {
            imageFormat = imageFormat->nextFormat;
        }
    }

    if (!newFormat)
    {
        newFormat = (rwImageFormat *)RWSRCGLOBAL(memoryAlloc)(RWIMAGEGLOBAL(imageFormatFreeList),
                                                             rwID_IMAGEMODULE | rwMEMHINTDUR_EVENT);
        if (!newFormat)
        {
            return FALSE;
        }

        memcpy(newFormat->lcExtension, lcExtension, sizeof(lcExtension));

        newFormat->ucExtension[0] = '.';
        rwstrncpy(&newFormat->ucExtension[1], extension, rwIMAGEFORMATEXTENSIONLENGTH - 2);
        newFormat->ucExtension[rwIMAGEFORMATEXTENSIONLENGTH - 1] = '\0';
        rwstrupr(newFormat->ucExtension);

        newFormat->readImage = NULL;
        newFormat->writeImage = NULL;

        newFormat->nextFormat = RWIMAGEGLOBAL(imageFormats);
        RWIMAGEGLOBAL(imageFormats) = newFormat;
    }

    if (imageRead)
    {
        newFormat->readImage = imageRead;
    }

    if (imageWrite)
    {
        newFormat->writeImage = imageWrite;
    }

    return TRUE;
}

void RwImageSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwImageFreeListBlockSize = blockSize;
    _rwImageFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RwImageFormatSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwImageFormatFreeListBlockSize = blockSize;
    _rwImageFormatFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth)
{
    RwImage *image;

    image = (RwImage *)RWSRCGLOBAL(memoryAlloc)(RWIMAGEGLOBAL(imageFreeList), rwMEMHINTDUR_EVENT | rwID_IMAGE);
    if (!image)
    {
        return NULL;
    }

    image->width = width;
    image->height = height;
    image->depth = depth;
    image->cpPixels = NULL;
    image->palette = NULL;
    image->flags = 0;

    _rwPluginRegistryInitObject(&imageTKList, image);

    return image;
}

RwBool RwImageDestroy(RwImage *image)
{
    if (image->flags & rwIMAGEALLOCATED)
    {
        RwImageFreePixels(image);
    }

    _rwPluginRegistryDeInitObject(&imageTKList, image);
    RWSRCGLOBAL(memoryFree)(RWIMAGEGLOBAL(imageFreeList), image);

    return TRUE;
}

RwImage *RwImageFreePixels(RwImage *image)
{
    RwFree(image->cpPixels);
    image->cpPixels = NULL;
    image->palette = NULL;
    image->flags &= ~rwIMAGEALLOCATED;

    return image;
}

RwChar *RwImageGetPath(void)
{
    return RWIMAGEGLOBAL(imagePath);
}

RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat)
{
    RwUInt32 pixelValue;

    RWSRCGLOBAL(stdFunc[rwSTANDARDRGBTODEVICE])(&pixelValue, rgbIn, rasterFormat);

    return pixelValue;
}

RwRGBA *RwRGBASetFromPixel(RwRGBA *rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat)
{
    RwUInt32 nInPixel = pixelValue;

    RWSRCGLOBAL(stdFunc[rwSTANDARDDEVICETORGB])(rgbOut, &nInPixel, rasterFormat);

    return rgbOut;
}

RwReal RwImageGetGamma(void)
{
    return RWIMAGEGLOBAL(gammaVal);
}

RwRGBA *RwRGBAGammaCorrect(RwRGBA *rgb)
{
    rgb->red = RWIMAGEGLOBAL(gammaTable)[rgb->red];
    rgb->green = RWIMAGEGLOBAL(gammaTable)[rgb->green];
    rgb->blue = RWIMAGEGLOBAL(gammaTable)[rgb->blue];

    return rgb;
}

RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&imageTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwImageGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&imageTKList, pluginID);
}

RwBool RwImageValidatePlugins(const RwImage *image)
{
    return TRUE;
}

static inline RwInt32 ImageStreamGetSize(const RwImage *image)
{
    RwUInt32 size = image->height * image->stride + sizeof(_rwImage) + rwCHUNKHEADERSIZE;

    if (image->depth <= 8)
    {
        size += (1 << image->depth) * sizeof(RwRGBA);
    }

    return size;
}

RwInt32 RwImageStreamGetSize(const RwImage *image)
{
    return ImageStreamGetSize(image);
}

const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream)
{
    _rwImage imageDesc;

    if (!RwStreamWriteChunkHeader(stream, rwID_IMAGE, ImageStreamGetSize(image)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(imageDesc)))
    {
        return NULL;
    }

    imageDesc.width = image->width;
    imageDesc.height = image->height;
    imageDesc.depth = image->depth;
    imageDesc.stride = image->stride;
    RwStreamWrite(stream, &imageDesc, sizeof(imageDesc));

    RwStreamWrite(stream, image->cpPixels, image->height * image->stride);

    if (image->depth <= 8)
    {
        RwStreamWrite(stream, image->palette, (1 << image->depth) * sizeof(RwRGBA));
    }

    return image;
}

/* The retail image module uses the image block size for its format free list. */
void *_rwImageOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    imageModule.globalsOffset = offset;

    RWIMAGEGLOBAL(imageFreeList) = func_00335D38(
        imageTKList.sizeOfStruct, _rwImageFreeListBlockSize, sizeof(RwUInt32), _rwImageFreeListPreallocBlocks,
        &_rwImageFreeList, rwID_IMAGE | rwMEMHINTDUR_GLOBAL);
    if (!RWIMAGEGLOBAL(imageFreeList))
    {
        return NULL;
    }

    RWIMAGEGLOBAL(imageFormatFreeList) = func_00335D38(
        sizeof(rwImageFormat), _rwImageFreeListBlockSize, sizeof(RwUInt32), _rwImageFormatFreeListPreallocBlocks,
        &_rwImageFormatFreeList, rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL);
    if (!RWIMAGEGLOBAL(imageFormatFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    RWIMAGEGLOBAL(imagePathSize) = rwIMAGEPATHINITIALSIZE;
    RWIMAGEGLOBAL(imagePath) = (RwChar *)RwMalloc(RWIMAGEGLOBAL(imagePathSize),
                                                  rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
    if (!RWIMAGEGLOBAL(imagePath))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    RWIMAGEGLOBAL(imagePath)[0] = '\0';

    imageModule.numInstances++;

    RwImageSetGamma((RwReal)1);

    RWIMAGEGLOBAL(imageFormats) = NULL;

    RWIMAGEGLOBAL(scratchMemSize) = rwIMAGESCRATCHINITIALSIZE;
    RWIMAGEGLOBAL(scratchMem) = (RwUInt8 *)RwMalloc(RWIMAGEGLOBAL(scratchMemSize),
                                                    rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
    if (!RWIMAGEGLOBAL(scratchMem))
    {
        RwFree(RWIMAGEGLOBAL(imagePath));
        RWIMAGEGLOBAL(imagePath) = NULL;
        RWIMAGEGLOBAL(imagePathSize) = 0;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    return instance;
}

RwBool RwImageSetGamma(RwReal gammaValue)
{
    RwReal inverseGamma = 1.0f / gammaValue;
    RwInt32 i;

    RWIMAGEGLOBAL(gammaVal) = gammaValue;
    RWIMAGEGLOBAL(gammaTable)[0] = 0;
    RWIMAGEGLOBAL(invGammaTable)[0] = 0;

    for (i = 1; i < rwIMAGEGAMMATABLESIZE; i++)
    {
        RwReal channel = (RwReal)i * (1.0f / 255.0f);
        RwReal corrected;
        RwInt32 quantized;

        corrected = powf(channel, inverseGamma) * 255.0f;
        quantized = (RwInt32)(corrected + 0.5f);
        RWIMAGEGLOBAL(gammaTable)[i] = (RwUInt8)quantized;

        corrected = powf(channel, gammaValue) * 255.0f;
        quantized = (RwInt32)(corrected + 0.5f);
        RWIMAGEGLOBAL(invGammaTable)[i] = (RwUInt8)quantized;
    }

    return TRUE;
}

void *_rwImageClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWIMAGEGLOBAL(scratchMem))
    {
        RwFree(RWIMAGEGLOBAL(scratchMem));
        RWIMAGEGLOBAL(scratchMem) = NULL;
        RWIMAGEGLOBAL(scratchMemSize) = 0;
    }

    if (RWIMAGEGLOBAL(imagePath))
    {
        RwFree(RWIMAGEGLOBAL(imagePath));
        RWIMAGEGLOBAL(imagePath) = NULL;
        RWIMAGEGLOBAL(imagePathSize) = 0;
    }

    while (RWIMAGEGLOBAL(imageFormats))
    {
        rwImageFormat *formatToDestroy = RWIMAGEGLOBAL(imageFormats);

        RWIMAGEGLOBAL(imageFormats) = formatToDestroy->nextFormat;
        RWSRCGLOBAL(memoryFree)(RWIMAGEGLOBAL(imageFormatFreeList), formatToDestroy);
    }

    if (RWIMAGEGLOBAL(imageFormatFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
    }

    if (RWIMAGEGLOBAL(imageFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
    }

    imageModule.numInstances--;

    return instance;
}

typedef struct _imageReadData imageReadData;

struct _imageReadData
{
    RwImageCallBackRead readImage;
    RwImage *image;
};

typedef RwChar *rwPathCallBack(RwChar *pathname, void *data);
extern RwBool IsAbsolutePath(const RwChar *path);

RwChar *ImageAttempRead(RwChar *pathname, void *data);
static RwChar *ImageDetermineExtender(RwChar *pathname, void *data);

/* Extra bytes for the file path passed to the image reader. */
#define rwIMAGEREADPATHEXTRABYTES 5
#define rwstrrchr(str, c) RWSRCGLOBAL(stringFuncs).vecStrrchr(str, c)

enum
{
    rwID_COREPLUGIN = 1,
    E_RW_INVIMAGEDEPTH = 0x80000008,
    E_RW_INVIMAGEFORMAT = 0x80000009,
    E_RW_INVIMAGEMASK = 0x8000000A,
    E_RW_NOMEM = 0x80000013,
    E_RW_NULLP = 0x80000016
};

#define SetImageError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8 args; \
        func_003332A0(&error); \
    } while (0)

RwImage *RwImageWrite(RwImage *image, const RwChar *imageName)
{
    const RwChar *extender;

    extender = rwstrrchr(imageName, '.');
    if (extender)
    {
        rwImageFormat *format = RWIMAGEGLOBAL(imageFormats);

        while (format)
        {
            if (!rwstrcmp(format->lcExtension, extender) || !rwstrcmp(format->ucExtension, extender))
            {
                if (format->writeImage)
                {
                    goto writeImage;
                }
            }

            format = format->nextFormat;
        }
        return NULL;

    writeImage:
        return format->writeImage(image, imageName);
    }

    return NULL;
}

RwChar *RwImageSetPath(const RwChar *path)
{
    RwInt32 size = (RwInt32)rwstrlen(path) + 1;

    if (size > RWIMAGEGLOBAL(imagePathSize))
    {
        RwChar *newPath;

        newPath = (RwChar *)RwRealloc(RWIMAGEGLOBAL(imagePath), size,
                                      rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        if (!newPath)
        {
            SetImageError((E_RW_NOMEM, size));
            return NULL;
        }

        RWIMAGEGLOBAL(imagePath) = newPath;
        RWIMAGEGLOBAL(imagePathSize) = size;
    }

    memcpy(RWIMAGEGLOBAL(imagePath), path, size);

    return (RwChar *)path;
}

/* Retail writes the current path to the outputs and then back to the module globals. */
void _rwImageSwapPath(RwChar **path, RwInt32 *size)
{
    *path = RWIMAGEGLOBAL(imagePath);
    *size = RWIMAGEGLOBAL(imagePathSize);
    RWIMAGEGLOBAL(imagePath) = *path;
    RWIMAGEGLOBAL(imagePathSize) = *size;
}

RwImage *RwImageAllocatePixels(RwImage *image)
{
    RwBool hasPalette;
    RwInt32 paletteSize;
    RwInt32 pixelsSize;
    RwInt32 total;
    RwInt32 depth = image->depth;

    hasPalette = (depth == 4 || depth == 8);
    paletteSize = hasPalette ? (1L << depth) * sizeof(RwRGBA) : 0;

    image->stride = (((image->depth + 7) >> 3) * image->width + 3) & ~3;
    pixelsSize = image->stride * image->height;
    total = pixelsSize + paletteSize;

    image->cpPixels = (RwUInt8 *)RwMalloc(total, rwMEMHINTDUR_EVENT | rwID_IMAGE);
    if (!image->cpPixels)
    {
        SetImageError((E_RW_NOMEM, total));
        return NULL;
    }

    image->palette = hasPalette ? (RwRGBA *)(image->cpPixels + pixelsSize) : NULL;

    image->flags |= rwIMAGEALLOCATED;

    return image;
}

RwImage *RwImageResize(RwImage *image, RwInt32 width, RwInt32 height)
{
    if ((image->flags & rwIMAGEALLOCATED) && image->cpPixels)
    {
        RwInt32 i;
        RwInt32 minWidth;
        RwInt32 minHeight;
        RwInt32 spanLength;
        RwUInt8 *cpNewPixels;
        RwRGBA *newPalette;
        RwInt32 stride;
        const RwUInt8 *cpSrc;
        RwUInt8 *cpDst;
        RwUInt32 pixelsSize;
        RwUInt32 totalSize;
        const RwBool imagePalette = (image->depth == 4) || (image->depth == 8);

        {
            const RwUInt32 paletteSize = imagePalette ? ((1L << image->depth) * sizeof(RwRGBA)) : 0;

            stride = (image->depth + 7) >> 3;
            stride *= width;
            stride = (stride + 3) & ~3;
            pixelsSize = stride * height;

            totalSize = pixelsSize + paletteSize;

            cpNewPixels = (RwUInt8 *)RwMalloc(totalSize, rwID_IMAGE | rwMEMHINTDUR_EVENT);
            if (!cpNewPixels)
            {
                SetImageError((E_RW_NOMEM, totalSize));
                return NULL;
            }

            newPalette = imagePalette ? (RwRGBA *)(cpNewPixels + pixelsSize) : NULL;

            if (imagePalette)
            {
                memcpy(newPalette, image->palette, paletteSize);
            }
        }

        minWidth = (width < image->width) ? width : image->width;
        minHeight = (height < image->height) ? height : image->height;

        spanLength = ((image->depth + 7) >> 3) * minWidth;
        cpSrc = image->cpPixels;
        cpDst = cpNewPixels;
        for (i = 0; i < minHeight; i++)
        {
            memcpy(cpDst, cpSrc, spanLength);
            cpDst += stride;
            cpSrc += image->stride;
        }

        RwFree(image->cpPixels);

        image->cpPixels = cpNewPixels;
        image->palette = newPalette;
        image->stride = stride;
    }

    image->width = width;
    image->height = height;

    return image;
}

static inline RwUInt8 *ImageGetScratchMem(RwInt32 size)
{
    if (size > RWIMAGEGLOBAL(scratchMemSize))
    {
        RwUInt8 *newBuf;

        if (RWIMAGEGLOBAL(scratchMem))
        {
            newBuf = (RwUInt8 *)RwRealloc(RWIMAGEGLOBAL(scratchMem), size,
                                          rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        }
        else
        {
            newBuf = (RwUInt8 *)RwMalloc(size, rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        }

        if (!newBuf)
        {
            SetImageError((E_RW_NOMEM, size));
            return NULL;
        }

        RWIMAGEGLOBAL(scratchMem) = newBuf;
        RWIMAGEGLOBAL(scratchMemSize) = size;
    }

    return RWIMAGEGLOBAL(scratchMem);
}

const RwChar *ImagePathForAllFullNames(const RwChar *filename, RwInt32 extraBytes, rwPathCallBack *callBack,
                                              void *data)
{
    RwInt32 pathsize;
    RwChar *fullname;
    RwChar *pathElement;

    pathElement = RWIMAGEGLOBAL(imagePath);

    if (IsAbsolutePath(filename) || !pathElement || !pathElement[0])
    {
        pathsize = (RwInt32)rwstrlen(filename) + extraBytes;

        fullname = (RwChar *)ImageGetScratchMem(pathsize);
        if (!fullname)
        {
            return NULL;
        }

        rwstrcpy(fullname, filename);
        callBack(fullname, data);

        return filename;
    }

    while (pathElement && pathElement[0])
    {
        RwChar *nextPathElement;
        RwInt32 pathElementLength;

        /* The PS2 path lookup calls the string search twice for each element. */
        nextPathElement = rwstrchr(pathElement, ';');
        nextPathElement = rwstrchr(pathElement, ';');
        if (nextPathElement)
        {
            pathElementLength = (RwInt32)(nextPathElement - pathElement);
            nextPathElement++;
        }
        else
        {
            pathElementLength = (RwInt32)rwstrlen(pathElement);
        }

        pathsize = pathElementLength + (RwInt32)rwstrlen(filename) + extraBytes;

        fullname = (RwChar *)ImageGetScratchMem(pathsize);
        if (!fullname)
        {
            return NULL;
        }

        memcpy(fullname, pathElement, pathElementLength);
        rwstrcpy(&fullname[pathElementLength], filename);

        if (!callBack(fullname, data))
        {
            return filename;
        }

        pathElement = nextPathElement;
    }

    return filename;
}

RwImage *RwImageRead(const RwChar *imageName)
{
    const RwChar *lastSeparator;
    const RwChar *testSeparator;
    const RwChar *extender;

    lastSeparator = imageName;
    testSeparator = rwstrrchr(imageName, ':');
    if (testSeparator)
    {
        lastSeparator = testSeparator;
    }

    testSeparator = rwstrrchr(lastSeparator, '/');
    lastSeparator = testSeparator ? testSeparator : lastSeparator;

    testSeparator = rwstrrchr(lastSeparator, '\\');
    lastSeparator = testSeparator ? testSeparator : lastSeparator;

    extender = rwstrrchr(lastSeparator, '.');
    if (extender)
    {
        rwImageFormat *imageFormat = RWIMAGEGLOBAL(imageFormats);
        if (!imageFormat)
        {
            return NULL;
        }

        do
        {
            if (!rwstrcmp(imageFormat->lcExtension, extender) || !rwstrcmp(imageFormat->ucExtension, extender))
            {
                if (!imageFormat->readImage)
                {
                    return NULL;
                }
                goto readImage;
            }
            imageFormat = imageFormat->nextFormat;
        } while (imageFormat);
        return NULL;

    readImage:
        {
            imageReadData imageData;

            imageData.readImage = imageFormat->readImage;
            imageData.image = NULL;
            ImagePathForAllFullNames(imageName, rwIMAGEREADPATHEXTRABYTES, ImageAttempRead, &imageData);
            return imageData.image;
        }
    }

    return NULL;
}

RwChar *ImageAttempRead(RwChar *pathname, void *data)
{
    imageReadData *imageData = (imageReadData *)data;

    if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
    {
        imageData->image = imageData->readImage(pathname);
        if (imageData->image)
        {
            return NULL;
        }
    }

    return pathname;
}

const RwChar *RwImageFindFileType(const RwChar *imageName)
{
    RwChar *extender = NULL;

    ImagePathForAllFullNames(imageName, rwIMAGEFORMATEXTENSIONLENGTH, ImageDetermineExtender, &extender);

    return extender;
}

static RwChar *ImageDetermineExtender(RwChar *pathname, void *data)
{
    RwChar **extender = (RwChar **)data;
    rwImageFormat *imageFormat;
    RwChar *extPos;

    extPos = pathname + rwstrlen(pathname);
    imageFormat = RWIMAGEGLOBAL(imageFormats);

    while (imageFormat)
    {
        rwstrcpy(extPos, imageFormat->lcExtension);
        if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
        {
            *extender = imageFormat->lcExtension;
            return NULL;
        }

        rwstrcpy(extPos, imageFormat->ucExtension);
        if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
        {
            *extender = imageFormat->ucExtension;
            return NULL;
        }

        imageFormat = imageFormat->nextFormat;
    }

    return pathname;
}

/* ImageCopy's switch: the source's depth in the high byte, the destination's in the low one */
#define IMAGECOPYDEPTHS(_srcDepth, _dstDepth) (((_srcDepth) << 8) | (_dstDepth))  /* real name unknown */

void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls)
{
    RwUInt8 *gammaTab = RWIMAGEGLOBAL(invGammaTable);

    while (numEls--)
    {
        rgbaOut->red = gammaTab[rgbaIn->red];
        rgbaOut->green = gammaTab[rgbaIn->green];
        rgbaOut->blue = gammaTab[rgbaIn->blue];
        rgbaOut->alpha = rgbaIn->alpha;

        /* rgbaOut first: the original adds 4 to it before rgbaIn */
        rgbaOut++;
        rgbaIn++;
    }
}

void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls)
{
    RwUInt8 *gammaTab = RWIMAGEGLOBAL(gammaTable);

    while (numEls--)
    {
        rgbaOut->red = gammaTab[rgbaIn->red];
        rgbaOut->green = gammaTab[rgbaIn->green];
        rgbaOut->blue = gammaTab[rgbaIn->blue];
        rgbaOut->alpha = rgbaIn->alpha;

        /* rgbaOut first: the original adds 4 to it before rgbaIn */
        rgbaOut++;
        rgbaIn++;
    }
}

RwImage *RwImageMakeMask(RwImage *image)
{
    RwInt32 i;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwInt32 palSize = 1 << image->depth;
        RwRGBA *rpPal = image->palette;

        for (i = 0; i < palSize; i++)
        {
            RwInt32 nOpacity;

            nOpacity = rpPal[i].red;
            if (rpPal[i].green > nOpacity)
            {
                nOpacity = rpPal[i].green;
            }
            if (rpPal[i].blue > nOpacity)
            {
                nOpacity = rpPal[i].blue;
            }

            rpPal[i].alpha = (RwUInt8)nOpacity;
        }

        break;
    }
    case 32:
    {
        RwUInt8 *cpSpan = image->cpPixels;
        RwInt32 j;

        for (i = 0; i < image->height; i++)
        {
            for (j = 0; j < image->width; j++)
            {
                RwRGBA *rpCur = &((RwRGBA *)cpSpan)[j];

                {
                    RwInt32 nOpacity;

                    nOpacity = rpCur->red;
                    if (rpCur->green > nOpacity)
                    {
                        nOpacity = rpCur->green;
                    }
                    if (rpCur->blue > nOpacity)
                    {
                        nOpacity = rpCur->blue;
                    }

                    rpCur->alpha = (RwUInt8)nOpacity;
                }
            }

            cpSpan += image->stride;
        }

        break;
    }
    }

    return image;
}

RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask)
{
    if ((image->width != mask->width) || (image->height != mask->height))
    {
        SetImageError((E_RW_INVIMAGEMASK));
        return NULL;
    }

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwImage *tempImage;

        tempImage = RwImageCreate(image->width, image->height, image->depth);
        if (!tempImage)
        {
            return NULL;
        }

        if (!RwImageAllocatePixels(tempImage))
        {
            RwImageDestroy(tempImage);
            return NULL;
        }

        RwImageCopy(tempImage, image);

        if (image->flags & rwIMAGEALLOCATED)
        {
            RwImageFreePixels(image);
        }

        image->depth = 32;
        RwImageAllocatePixels(image);

        RwImageCopy(image, tempImage);

        RwImageFreePixels(tempImage);
        RwImageDestroy(tempImage);
    }
    case 32:
    {
        RwInt32 i, j;
        const RwUInt8 *cpSrc = mask->cpPixels;
        const RwRGBA *rpPal = mask->palette;
        RwUInt8 *cpDst = image->cpPixels;

        for (i = 0; i < image->height; i++)
        {
            RwRGBA *dstRGB = (RwRGBA *)cpDst;

            switch (mask->depth)
            {
            case 4:
            case 8:
            {
                const RwUInt8 *srcInd = cpSrc;

                for (j = 0; j < image->width; j++)
                {
                    dstRGB->alpha = rpPal[*srcInd].alpha;
                    srcInd++;
                    dstRGB++;
                }

                break;
            }
            case 32:
            {
                const RwRGBA *srcRGB = (const RwRGBA *)cpSrc;

                for (j = 0; j < image->width; j++)
                {
                    dstRGB->alpha = srcRGB->alpha;
                    srcRGB++;
                    dstRGB++;
                }

                break;
            }
            }

            cpDst += image->stride;
            cpSrc += mask->stride;
        }

        break;
    }
    default:
    {
        SetImageError((E_RW_INVIMAGEFORMAT));
        return NULL;
    }
    }

    return image;
}

/* TODO(#885): near miss. gcc merges the two "destroy both images" blocks the other way round: the original keeps the
   RwImageMakeMask one and branches back to it after RwImageApplyMask (0x341280), here the first jumps to the second;
   and the mask's read failure shares the last RwFreeListFree call's tail here, not in the original */
RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskName)
{
    RwImage *image;

    image = RwImageRead(imageName);
    if (!image)
    {
        return NULL;
    }

    if (maskName && maskName[0])
    {
        RwImage *mask;

        mask = RwImageRead(maskName);
        if (!mask)
        {
            RwImageDestroy(image);
            return NULL;
        }

        if (!RwImageMakeMask(mask))
        {
            RwImageDestroy(image);
            RwImageDestroy(mask);
            return NULL;
        }

        if (!RwImageApplyMask(image, mask))
        {
            RwImageDestroy(image);
            RwImageDestroy(mask);
            return NULL;
        }

        RwImageDestroy(mask);
    }

    return image;
}

/* TODO(#885): near miss (231 of 234 words). The switch's last test, for IMAGECOPYDEPTHS(32, 32), is "branch to the
   default if not equal, then set the result" in the original (0x341440 + 0xcc), "branch to the same-depth case if
   equal, else to the default" here; giving 32 to 32 its own first case body fixes it but then sends 4 to 4, 8 to 8
   and the empty loops there too */
RwBool ImageConvertDepth(RwImage *ipDestin, const RwImage *ipSource)
{
    RwBool result = FALSE;
    RwInt32 i, j;
    RwInt32 width;
    RwInt32 height;
    RwUInt32 switchKey;
    RwUInt8 *cpDst;
    const RwRGBA *rpSrcPalette;
    const RwUInt8 *cpSrc;

    width = ipDestin->width;
    height = ipDestin->height;

    rpSrcPalette = ipSource->palette;

    cpSrc = ipSource->cpPixels;
    cpDst = ipDestin->cpPixels;

    /* The source's depth in the high byte, the destination's in the low one: 0x408 copies 4-bit indices into an 8-bit
       image (both keep one index per byte), 0x420 and 0x820 expand palettised pixels to 32-bit colours */
    switchKey = IMAGECOPYDEPTHS(ipSource->depth, ipDestin->depth);

    switch (switchKey)
    {
    case IMAGECOPYDEPTHS(4, 8):
        for (i = 0; i < height; i++)
        {
            memcpy(cpDst, cpSrc, width);
            cpSrc += ipSource->stride;
            cpDst += ipDestin->stride;
        }
        result = TRUE;
        break;
    case IMAGECOPYDEPTHS(4, 32):
    case IMAGECOPYDEPTHS(8, 32):
        for (i = 0; i < height; i++)
        {
            RwRGBA *rpDst = (RwRGBA *)cpDst;

            for (j = 0; j < width; j++)
            {
                rpDst[j] = rpSrcPalette[cpSrc[j]];
            }

            cpSrc += ipSource->stride;
            cpDst += ipDestin->stride;
        }
        result = TRUE;
        break;
    case IMAGECOPYDEPTHS(4, 4):
    case IMAGECOPYDEPTHS(8, 8):
    case IMAGECOPYDEPTHS(32, 32):
        result = TRUE;
        break;
    case IMAGECOPYDEPTHS(32, 4):
    case IMAGECOPYDEPTHS(32, 8):
    default:
        SetImageError((E_RW_INVIMAGEFORMAT));
        break;
    }

    return result;
}

RwImage *RwImageStreamRead(RwStream *stream)
{
    /* NULL from the start: the expanded RwImageCreate's failure then leaves it as it is (0x3417E8 clears it first) */
    RwImage *image = NULL;
    _rwImage imageDesc;
    RwUInt32 size;
    RwUInt32 version;
    RwInt32 newStride;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    RwStreamRead(stream, &imageDesc, sizeof(imageDesc));

    /* original bug: neither the image nor its pixels are checked before use */
    image = RwImageCreate(imageDesc.width, imageDesc.height, imageDesc.depth);
    RwImageAllocatePixels(image);

    newStride = image->stride;
    if (newStride == imageDesc.stride)
    {
        RwStreamRead(stream, image->cpPixels, image->height * newStride);
    }
    else
    {
        RwInt32 y;

        for (y = 0; y < imageDesc.height; y++)
        {
            if (newStride > imageDesc.stride)
            {
                RwStreamRead(stream, image->cpPixels + (y * newStride), imageDesc.stride);
            }
            else
            {
                RwStreamRead(stream, image->cpPixels + (y * newStride), newStride);
                RwStreamSkip(stream, imageDesc.stride - newStride);
            }
        }
    }

    if (image->depth <= 8)
    {
        RwStreamRead(stream, image->palette, (1 << image->depth) * sizeof(RwRGBA));
    }

    return image;
}

RwImage *RwImageGammaCorrect(RwImage *image)
{
    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *pal = image->palette;
        RwUInt32 palSize = 1 << image->depth;

        if (!pal)
        {
            SetImageError((E_RW_NULLP));
            return NULL;
        }

        _rwImageGammaCorrectArrayOfRGBA(pal, pal, palSize);
        break;
    }
    case 32:
    {
        RwUInt8 *curLine = image->cpPixels;
        RwInt32 width = image->width;
        RwInt32 height = image->height;
        RwInt32 y;

        if (!curLine)
        {
            SetImageError((E_RW_NULLP));
            return NULL;
        }

        for (y = 0; y < height; y++)
        {
            _rwImageGammaCorrectArrayOfRGBA((RwRGBA *)curLine, (RwRGBA *)curLine, width);
            curLine += image->stride;
        }
        break;
    }
    default:
    {
        SetImageError((E_RW_INVIMAGEDEPTH));
        return NULL;
    }
    }

    image->flags |= rwIMAGEGAMMACORRECTED;

    return image;
}

static inline RwBool ImageStraightCopy(RwImage *ipDestin, const RwImage *ipSource)
{
    RwInt32 i;
    RwInt32 nSpanLength;
    const RwUInt8 *cpSrc;
    RwUInt8 *cpDst;

    if (ipDestin->palette && ipSource->palette && (ipSource->depth <= 8))
    {
        memcpy(ipDestin->palette, ipSource->palette, (1 << ipSource->depth) * sizeof(RwRGBA));
    }

    nSpanLength = ((ipDestin->depth + 7) >> 3) * ipDestin->width;
    cpSrc = ipSource->cpPixels;
    cpDst = ipDestin->cpPixels;
    for (i = 0; i < ipDestin->height; i++)
    {
        memcpy(cpDst, cpSrc, nSpanLength);
        cpDst += ipDestin->stride;
        cpSrc += ipSource->stride;
    }

    return TRUE;
}

RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage)
{
    if (destImage->depth == sourceImage->depth)
    {
        if (!ImageStraightCopy(destImage, sourceImage))
        {
            destImage = NULL;
        }
    }
    else
    {
        if (!ImageConvertDepth(destImage, sourceImage))
        {
            destImage = NULL;
        }
    }

    destImage->flags &= ~rwIMAGEGAMMACORRECTED;
    destImage->flags |= sourceImage->flags & rwIMAGEGAMMACORRECTED;

    return destImage;
}
