#ifndef RW_BAIMAGE_H
#define RW_BAIMAGE_H

#include <rwcore.h>

/* an image format's extension, with its dot and terminator (rwImageFormat's lcExtension and ucExtension) */
#define rwIMAGEFORMATEXTENSIONLENGTH 20  /* real name unknown */

/* the gamma tables: one entry per 8-bit channel value */
#define rwIMAGEGAMMATABLESIZE 256  /* real name unknown */

typedef RwImage *(*RwImageCallBackRead)(const RwChar *imageName);
typedef RwImage *(*RwImageCallBackWrite)(RwImage *image, const RwChar *imageName);

typedef struct rwImageFormat rwImageFormat;

struct rwImageFormat
{
    RwChar lcExtension[rwIMAGEFORMATEXTENSIONLENGTH];
    RwChar ucExtension[rwIMAGEFORMATEXTENSIONLENGTH];
    RwImageCallBackRead readImage;
    RwImageCallBackWrite writeImage;
    rwImageFormat *nextFormat;
};

typedef struct rwImageGlobals rwImageGlobals;

struct rwImageGlobals
{
    RwFreeList *imageFreeList;
    RwChar *imagePath;
    RwInt32 imagePathSize;
    RwUInt8 gammaTable[rwIMAGEGAMMATABLESIZE];
    RwUInt8 invGammaTable[rwIMAGEGAMMATABLESIZE];
    RwReal gammaVal;
    RwUInt8 *scratchMem;
    RwInt32 scratchMemSize;
    RwFreeList *imageFormatFreeList;
    rwImageFormat *imageFormats;
};

/* functions (defined in baimage.c); the rest are declared in rwcore.h */
void *_rwImageOpen(void *instance, RwInt32 offset, RwInt32 size);

void *_rwImageClose(void *instance, RwInt32 offset, RwInt32 size);

void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls);

void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls);

#endif
