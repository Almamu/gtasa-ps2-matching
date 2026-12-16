/* The Sky driver's device (basky.c: its RCS id is in .rodata at 0x0064E510). */
#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libgraph.h>
#include <libdma.h>

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

extern RwUInt128 *D_0066C270;
extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);
extern RwBool skyRenderTimeInProgress;
extern RwMatrix D_0082A2C0;
extern RwUInt32 D_0066C320;
extern void func_0035A420(RwRaster *raster);
extern RwBool SkyCreateFrameBufferRasters(void);
extern RwInt32 D_00667A74;
extern u_long D_00667A50;
extern RwInt32 D_0066C31C;
extern RwInt32 D_00667A70;
extern const RwInt32 D_00600D58[]; /* read with %hi/%lo (0x00357CC8): not small data */
extern u_long skyPrim_State;
extern u_long skyClamp_1;
extern RwBool D_0066C318;
extern RwBool skyAlphaTex;
extern RwRaster *D_0066C310;
extern RwBool func_0034FE58(RwInt32 state, RwInt32 value);
extern void _rwSkyOverloadPipelines(void);
extern void _rwSkyUnOverloadPipelines(void);
extern RwBool _rwSkyRasterFinaliseStart(void);
extern RwBool _rwMatrixSetMultFn(void (*multMat)(RwMatrix *, const RwMatrix *, const RwMatrix *));
extern RwV3d *_rwSkyV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints,
                                       const RwMatrix *matrix);
extern RwV3d *_rwSkyV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numVectors,
                                        const RwMatrix *matrix);
extern RwBool _rwVectorSetMultFn(RwV3d *(*multPoint)(RwV3d *, const RwV3d *, const RwMatrix *),
                                 RwV3d *(*multPoints)(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *),
                                 RwV3d *(*multVector)(RwV3d *, const RwV3d *, const RwMatrix *),
                                 RwV3d *(*multVectors)(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *));

/* The render states only the Sky driver has (GetSkyRenderState at 0x0035AF68 reads them back); names inferred. */
enum SkyRenderState
{
    skyRENDERSTATEDITHER = 1,
    skyRENDERSTATEALPHABLEND,
    skyRENDERSTATEALPHATEST,
    skyRENDERSTATEFOGDISTANCE,
    skyRENDERSTATEMIPMAPLEVELS
};

extern RwBool D_0066C330;
extern RwUInt32 D_0066C334;
extern RwBool D_0066C360;
extern RwReal D_0066C364;
/* The GS ALPHA_1 and TEST_1 shadows (the game's pipelines read them too) and the mipmap level count */
u_long D_00667A58 = 0;
u_long skyTest_1 = 0;
RwInt32 D_00667A78 = 7;

/* Resets the VIFs, the GIF and VU0 and VU1, then the GS path and the DMA controller. Name invented. The VU resets are
 * written to VU0's FBRST control register with ctc2, which ee-gcc never emits (0x0034FE1C-0x0034FE34). */
void func_0034FDF0(void)
{
    u_int vu1;
    u_int vu0;

    *VIF1_FBRST = 1;
    *VIF0_FBRST = 1;
    *GIF_CTRL = 1;
    /* reset VU1, then VU0 */
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu1));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu1 | 0x200));
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu0));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu0 | 0x2));
    sceGsResetPath();
    sceDmaReset(1);
}

/* Near-miss (32/128 words): the game keeps the dither case's return-FALSE block in place after the device test
 * (0x00350D44, a bnez over it with an empty slot) and sends the other failures there; here gcc merges them into the
 * default's block at the end. The register allocation of the GIF tags also differs (tag in $a0, qword in $a2). */
RwBool SetSkyRenderState(RwInt32 state, void *value)
{
    switch (state)
    {
    case skyRENDERSTATEDITHER:
        if (!D_0066C330)
            return FALSE;
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        MACRO_START
        {
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            if (!value)
            {
                D_0066C334 = 0;
                tmp = 0;
            }
            else if ((RwUInt32)value == 0x55555555)
            {
                D_0066C334 = (RwUInt32)value;
                tmp = 0x1212303012123030L;
            }
            else
            {
                D_0066C334 = 1;
                tmp = 0x6071243571603524L;
            }
            tmp1 = SCE_GS_DIMX;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;
    case skyRENDERSTATEALPHABLEND:
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        MACRO_START
        {
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            D_00667A58 = ((RwUInt32)value & 0xFF) | ((u_long)((RwUInt32)value & 0xFF000000) << 8);
            tmp1 = SCE_GS_ALPHA_1;
            MAKE128(ltmp, tmp1, D_00667A58);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;
    case skyRENDERSTATEALPHATEST:
        if (!func_0034E968(0x80000000, 2))
            return FALSE;
        MACRO_START
        {
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            skyTest_1 = (skyTest_1 & ~0xFFFFL) | ((RwUInt32)value & 0xFFFF);
            tmp1 = SCE_GS_TEST_1;
            MAKE128(ltmp, tmp1, skyTest_1);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;
    case skyRENDERSTATEFOGDISTANCE:
        D_0066C360 = FALSE;
        D_0066C364 = *(RwReal *)value;
        break;
    case skyRENDERSTATEMIPMAPLEVELS:
    {
        RwInt32 levels = *(RwInt32 *)value;

        if (levels < 1 || levels > 7)
            return FALSE;
        D_00667A78 = levels;
        break;
    }
    default:
        return FALSE;
    }

    return TRUE;
}

/* rwSTANDARDCAMERAENDUPDATE (name inferred): flushes the texture cache after a camera raster's frame, rebuilds its
 * mipmaps when it asks for automatic ones, and ends the frame's render timing */
RwBool SkyCameraEndUpdate(void *out, void *cameraIn, RwInt32 flags)
{
    RwCamera *camera = (RwCamera *)cameraIn;

    if ((camera->frameBuffer->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        func_0034E968(0x80000000, 2);
        {
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp = 0;
            tmp1 = SCE_GS_TEXFLUSH;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }

        if ((camera->frameBuffer->cFormat & ((rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) >> 8)) ==
            ((rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) >> 8))
            func_0035A420(camera->frameBuffer);
    }

    if (skyRenderTimeInProgress)
        skyRenderTimeInProgress = FALSE;

    return TRUE;
}

extern RwInt32 skyRasterExt;
extern void RpSkyTexCacheReleaseRaster(RwRaster *raster);
extern RwBool SetRasterCacheLock__FP8RwRasteri(RwRaster *raster, RwBool lock); /* texturecache.cpp's C++ name */
extern void func_0034DD70(void);
/* A second set of memory functions the driver frees raster pixels and palettes with (skyblit.c) */
extern RwMemoryFunctions D_008251E4;

/* The Sky raster's plugin data (names after the SDK's _SkyRasterExt) */
typedef struct SkyRasterExt SkyRasterExt;
struct SkyRasterExt
{
    RwInt32 dmaRefCount; /* DMA chains still referencing the raster */
    RwInt32 dmaClrCount;
    RwUInt32 lsb;
    RwUInt32 msb;
    RwUInt32 palOffset;
    RwUInt16 mipmapKL;
    RwUInt8 maxMipLevel;
    RwUInt8 cacheLocked;
    RwUInt32 miptbp1Lsb;
    RwUInt32 miptbp1Msb;
    RwUInt32 miptbp2Lsb;
    RwUInt32 miptbp2Msb;
    RwUInt32 sysMemSize;
    RwUInt32 sysMemPalSize;
    RwUInt32 nTexCacheSize;
    RwUInt8 cpPixelsLocked;
    RwUInt8 lockedMipLevel;
    RwUInt8 flags;
    RwUInt8 pad37;
    void *palette;
    void *mipPixels[7];
};

#define RASTEREXTFROMRASTER(raster) ((SkyRasterExt *)(((RwUInt8 *)(raster)) + skyRasterExt))

extern long D_00667A28; /* the GS FRAME_1 register shadow (skyblit.c) */

/* The bit number of a value's highest set bit (-1 for none) */
static RwInt32 SkyFindMSB(RwUInt32 value)
{
    RwInt32 msb = -1;

    while (value)
    {
        value >>= 1;
        msb++;
    }

    return msb;
}

/* rwSTANDARDRASTERSUBRASTER (name inferred): a texture subraster shares its parent's swizzle, a camera texture
 * subraster of the frame buffer is grown to whole GS pages and powers of two and gets its own TEX0; then the pixels
 * are found in the parent's */
RwBool _rwSkyRasterSubRaster(void *out, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)out;
    RwRaster *in = (RwRaster *)rasterIn;
    SkyRasterExt *inExt = RASTEREXTFROMRASTER(in);
    SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);
    RwRaster *pixelOwner = in->parent;

    if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPETEXTURE)
    {
        ext->flags &= ~1;
        if (inExt->flags & 2)
            ext->flags |= 2;
        else
            ext->flags &= ~2;
    }

    if (inExt->flags & 2)
    {
        /* gcc tests both offsets with one load of their word (0x003555EC) */
        if ((raster->nOffsetX & 0x15) || (raster->nOffsetY & 7))
            return FALSE;
        ext->flags |= 2;
    }

    raster->cFormat = in->cFormat;
    raster->stride = in->stride;
    raster->depth = in->depth;

    if ((in->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA &&
        (raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        RwInt32 extra, msb;
        long tbp;
        SkyRasterExt *rasExt;

        raster->cType = in->cType | rwRASTERDONTALLOCATE;

        /* start on a page column, and round the width up to a power of two */
        extra = raster->nOffsetX & 0x3F;
        raster->nOffsetX -= extra;
        raster->width += extra;
        msb = SkyFindMSB(raster->width);
        extra = raster->width & ((1 << msb) - 1);
        if (extra)
            raster->width = (raster->width - extra) * 2;
        extra = raster->nOffsetX + raster->width - in->width;
        if (extra > 0 && extra < raster->nOffsetX)
            raster->nOffsetX -= extra;

        /* and the same down the page rows */
        extra = raster->nOffsetY & (320 / (in->stride >> 8) - 1);
        raster->nOffsetY -= extra;
        raster->height += extra;
        msb = SkyFindMSB(raster->height);
        extra = raster->height & ((1 << msb) - 1);
        if (extra)
            raster->height = (raster->height - extra) * 2;
        extra = raster->nOffsetY + raster->height - in->height;
        if (extra > 0 && extra < raster->nOffsetY)
            raster->nOffsetY -= extra;

        rasExt = RASTEREXTFROMRASTER(raster);
        tbp = raster->nOffsetY * (in->stride >> 8);
        tbp += (raster->nOffsetX & 0xFFF) >> 1;
        rasExt->lsb = (RwInt32)(tbp & 0x1FF) |
                      ((RwInt32)((D_00667A28 >> GS_FRAME_FBW_O) & 0x3F) << GS_TEX0_TBW_O) |
                      ((RwInt32)((D_00667A28 >> GS_FRAME_PSM_O) & 0x3F) << GS_TEX0_PSM_O);
        msb = SkyFindMSB(raster->width);
        rasExt->msb = 0;
        rasExt->lsb |= (msb & 0xF) << GS_TEX0_TW_O;
        msb = SkyFindMSB(raster->height);
        rasExt->lsb |= msb << GS_TEX0_TH_O;
        msb = SkyFindMSB(raster->height);
        rasExt->msb |= (msb & 0xF) >> (32 - GS_TEX0_TH_O);
        rasExt->maxMipLevel = 0;
    }
    else
        raster->cType = in->cType;

    raster->cpPixels = pixelOwner->cpPixels + pixelOwner->stride * raster->nOffsetY +
                       ((raster->nOffsetX * ((pixelOwner->depth + 3) >> 2)) >> 1);
    raster->palette = pixelOwner->palette;
    raster->originalPixels = raster->cpPixels;
    raster->originalWidth = raster->width;
    raster->originalHeight = raster->height;
    raster->originalStride = raster->stride;

    return TRUE;
}

/* rwSTANDARDRASTERDESTROY (name inferred): unlocks the raster from the texture cache, waits for the DMA chains that
 * still use it and frees its pixels, palette and mip level copies */
RwBool _rwSkyRasterDestroy(void *out, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    SkyRasterExt *ext;
    RwInt32 i;

    if (RASTEREXTFROMRASTER(raster)->cacheLocked)
        SetRasterCacheLock__FP8RwRasteri(raster, FALSE);
    RpSkyTexCacheReleaseRaster(raster);

    if (!(raster->cFlags & rwRASTERDONTALLOCATE))
    {
        ext = RASTEREXTFROMRASTER(raster);
        while (ext->dmaRefCount > 0)
        {
            func_0034DD70();
            func_0034DD70();
        }
        ext->dmaRefCount = 0;

        if (raster->originalPixels)
            D_008251E4.rwfree(raster->originalPixels);

        if (!ext->dmaRefCount)
        {
            if (ext->palette)
            {
                D_008251E4.rwfree(ext->palette);
                ext->palette = NULL;
            }
            for (i = 0; i < 7; i++)
            {
                if (ext->mipPixels[i])
                {
                    RwFree(ext->mipPixels[i]);
                    ext->mipPixels[i] = NULL;
                }
            }
        }
        else
        {
            if (ext->palette)
                ext->palette = NULL;
            for (i = 0; i < 7; i++)
            {
                if (ext->mipPixels[i])
                    ext->mipPixels[i] = NULL;
            }
        }
    }

    return TRUE;
}

extern void SyncDCache(void *start, void *end);
extern RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image);
extern void func_003561F0(RwRaster *raster);
extern void func_003564D0(RwRaster *raster);

/* The raster's private lock flags: locked for reading and writing, and locked raw (without twiddling the pixels back) */
enum
{
    skyRASTERPIXELLOCKEDREAD = 0x02,
    skyRASTERPIXELLOCKEDWRITE = 0x04,
    skyRASTERPIXELLOCKED = skyRASTERPIXELLOCKEDREAD | skyRASTERPIXELLOCKEDWRITE,
    skyRASTERPIXELLOCKEDRAW = 0x20
};

/* rwSTANDARDRASTERUNLOCK (name inferred): twiddles a texture's 8 and 4 bit pixels back for the GS, writes the
 * pixels back from the data cache, gives the raster its whole size again and rebuilds automatic mipmaps after a write */
RwBool _rwSkyRasterUnlock(void *out, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;

    if (!(raster->privateFlags & skyRASTERPIXELLOCKED))
        return FALSE;

    switch (raster->cType & rwRASTERTYPEMASK)
    {
    case rwRASTERTYPEZBUFFER:
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPECAMERATEXTURE:
        if (raster->cpPixels)
            SyncDCache(raster->cpPixels,
                       raster->cpPixels + raster->width * raster->height * raster->depth / 8 + 127);
        break;

    default:
    {
        SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);

        if (raster->cpPixels)
        {
            if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8 && raster->stride >= 16 &&
                !(raster->privateFlags & skyRASTERPIXELLOCKEDRAW))
                func_003561F0(raster);
            else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4 && raster->stride >= 16 &&
                     !(raster->privateFlags & skyRASTERPIXELLOCKEDRAW))
                func_003564D0(raster);
            SyncDCache(raster->cpPixels,
                       raster->cpPixels + raster->width * raster->height * raster->depth / 8 + 127);
        }

        raster->width = raster->originalWidth;
        raster->height = raster->originalHeight;
        raster->stride = raster->originalStride;
        raster->cpPixels = raster->originalPixels;
        if (ext->flags & 1)
            raster->cpPixels = ((RwUInt8 **)raster->originalPixels)[1] + 80;
        break;
    }
    }

    if ((raster->privateFlags & skyRASTERPIXELLOCKEDWRITE) &&
        (raster->cFormat & ((rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) >> 8)) ==
            ((rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP) >> 8))
    {
        raster->privateFlags &= ~(skyRASTERPIXELLOCKED | skyRASTERPIXELLOCKEDRAW);
        RwTextureRasterGenerateMipmaps(raster, NULL);
    }
    else
        raster->privateFlags &= ~(skyRASTERPIXELLOCKED | skyRASTERPIXELLOCKEDRAW);

    return TRUE;
}

/* Where a PSMT8 page column's swizzle puts byte i of a 16x4 pixel block (as row * 16 + column): the column's rows are
 * interleaved four bytes at a time, and every other block of four rows has its byte pairs swapped (odd) */
#define SKYTWIDDLE8ROWS(i) \
    ((((i) & 0x02) << 2) | (((i) & 0x04) >> 2) | (((i) & 0x08) >> 2) | (((i) & 0x10) >> 2) | (((i) & 0x20) >> 1))

/* Twiddles a locked 8 bit texture's pixels back into the GS's PSMT8 order, four rows at a time (name invented).
 * Not matched yet: the game reloads the raster's stride and pixels inside the row loops, and its byte loop counts j up
 * and adds i + j in both arms of the odd-row test (0x00356360-0x00356438); here gcc reverses that loop and steps a
 * pointer */
void func_003561F0(RwRaster *raster)
{
    RwUInt8 rows[4][1024];
    RwUInt8 block[64];
    RwInt32 y, x, row, i, j;

    for (y = 0; y < raster->height; y += 4)
    {
        for (row = 0; row < 4; row++)
        {
            RwUInt128 *src = (RwUInt128 *)(raster->cpPixels + (y + row) * raster->stride);
            RwUInt128 *dst = (RwUInt128 *)rows[row];

            for (x = 0; x < raster->width; x += 16)
                *dst++ = *src++;
        }

        for (x = 0; x < raster->width; x += 16)
        {
            for (i = 0; i < 64; i += 16)
            {
                for (j = 0; j < 16; j++)
                {
                    RwInt32 k = i + j;
                    RwInt32 index;

                    if (y & 4)
                        index = SKYTWIDDLE8ROWS(k) ^ (((k & 1) << 5) | ((~k & 1) << 2));
                    else
                        index = SKYTWIDDLE8ROWS(k) ^ (((k & 1) << 5) | ((k & 1) << 2));
                    block[i + j] = rows[index >> 4][x + (index & 0xF)];
                }
            }

            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[0] = ((RwUInt128 *)block)[0];
            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[1] = ((RwUInt128 *)block)[1];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[0] = ((RwUInt128 *)block)[2];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[1] = ((RwUInt128 *)block)[3];
        }
    }
}

/* The VU0 matrix and vector functions the device installs with _rwMatrixSetMultFn and _rwVectorSetMultFn (0x00358140,
 * 0x00358164); names invented. The bodies are VU0 macro-mode code (lqc2, vmulax/vmadday/vmaddz, qmtc2/qmfc2), which
 * ee-gcc never emits from C, and the vector ones use $at (0x0035B670, 0x0035B75C), which ee-gcc never allocates. */
void _rwSkyMatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    /* the product keeps the destination's flags (its right.w). The game leaves the return's delay slot empty
     * (0x0035B658): without noreorder the assembler moves the last sqc2 into it. TODO(#1495) */
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noreorder\n\t"
        "lqc2 $vf1, 0x0(%1)\n\t"
        "lqc2 $vf2, 0x10(%1)\n\t"
        "lqc2 $vf3, 0x20(%1)\n\t"
        "lqc2 $vf4, 0x30(%1)\n\t"
        "lqc2 $vf5, 0x0(%2)\n\t"
        "lqc2 $vf6, 0x10(%2)\n\t"
        "lqc2 $vf7, 0x20(%2)\n\t"
        "lqc2 $vf8, 0x30(%2)\n\t"
        "lqc2 $vf13, 0x0(%0)\n\t"
        "vmulax.xyz ACC, $vf5, $vf1x\n\t"
        "vmadday.xyz ACC, $vf6, $vf1y\n\t"
        "vmaddz.xyz $vf9, $vf7, $vf1z\n\t"
        "vmulax.xyz ACC, $vf5, $vf2x\n\t"
        "vmadday.xyz ACC, $vf6, $vf2y\n\t"
        "vmaddz.xyz $vf10, $vf7, $vf2z\n\t"
        "vmove.w $vf9, $vf13\n\t"
        "vmulax.xyz ACC, $vf5, $vf3x\n\t"
        "vmadday.xyz ACC, $vf6, $vf3y\n\t"
        "vmaddz.xyz $vf11, $vf7, $vf3z\n\t"
        "vmulax.xyz ACC, $vf5, $vf4x\n\t"
        "vmadday.xyz ACC, $vf6, $vf4y\n\t"
        "vmaddaz.xyz ACC, $vf7, $vf4z\n\t"
        "vmaddw.xyz $vf12, $vf8, $vf0w\n\t"
        "sqc2 $vf9, 0x0(%0)\n\t"
        "sqc2 $vf10, 0x10(%0)\n\t"
        "sqc2 $vf11, 0x20(%0)\n\t"
        "sqc2 $vf12, 0x30(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(dstMat), "r"(matA), "r"(matB)
        : "memory");
}

RwV3d *_rwSkyV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noat\n\t"
        "lqc2 $vf1, 0x0(%2)\n\t"
        "lqc2 $vf2, 0x10(%2)\n\t"
        "lqc2 $vf3, 0x20(%2)\n\t"
        "lqc2 $vf4, 0x30(%2)\n\t"
        "lwu $3, 0x0(%1)\n\t"
        "lwu $1, 0x4(%1)\n\t"
        "lwu $2, 0x8(%1)\n\t"
        "dsll32 $1, $1, 0\n\t"
        "or $1, $1, $3\n\t"
        "pcpyld $2, $2, $1\n\t"
        "qmtc2.ni $2, $vf5\n\t"
        "vmulax.xyz ACC, $vf1, $vf5x\n\t"
        "vmadday.xyz ACC, $vf2, $vf5y\n\t"
        "vmaddaz.xyz ACC, $vf3, $vf5z\n\t"
        "vmaddw.xyz $vf5, $vf4, $vf0w\n\t"
        "qmfc2.ni $1, $vf5\n\t"
        "dsrl32 $2, $1, 0\n\t"
        "pcpyud $3, $1, $1\n\t"
        "sw $1, 0x0(%0)\n\t"
        "sw $2, 0x4(%0)\n\t"
        "sw $3, 0x8(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(pointOut), "r"(pointIn), "r"(matrix)
        : "$2", "$3", "memory");

    return pointOut;
}

/* Handwritten, as are the vector loop below: the counters and pointers step with addi (0x0035B6F4, 0x0035B714,
 * 0x0035B744), which ee-gcc never emits (spimdisasm flags both functions as handwritten). Each point is loaded while
 * the previous one is transformed */
__asm__(
    ".section .text._rwSkyV3dTransformPoints, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl _rwSkyV3dTransformPoints\n"
    ".type _rwSkyV3dTransformPoints, @function\n"
    ".ent _rwSkyV3dTransformPoints\n"
    "_rwSkyV3dTransformPoints:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    "    daddu   $8, $4, $0\n"
    "    lqc2    $vf1, 0x0($7)\n"
    "    lqc2    $vf2, 0x10($7)\n"
    "    lqc2    $vf3, 0x20($7)\n"
    "    lqc2    $vf4, 0x30($7)\n"
    "    lwu     $13, 0x0($5)\n"
    "    lwu     $11, 0x4($5)\n"
    "    lwu     $12, 0x8($5)\n"
    "    dsll32  $11, $11, 0\n"
    "    or      $11, $11, $13\n"
    "    pcpyld  $12, $12, $11\n"
    "    qmtc2.ni $12, $vf5\n"
    "1:\n"
    "    blez    $6, 2f\n"
    "     addi   $5, $5, 0xC\n"
    "    vmulax.xyz ACC, $vf1, $vf5x\n"
    "    vmadday.xyz ACC, $vf2, $vf5y\n"
    "    vmaddaz.xyz ACC, $vf3, $vf5z\n"
    "    vmaddw.xyz $vf6, $vf4, $vf0w\n"
    "    lwu     $13, 0x0($5)\n"
    "    lwu     $11, 0x4($5)\n"
    "    lwu     $12, 0x8($5)\n"
    "    addi    $6, $6, -1\n"
    "    dsll32  $11, $11, 0\n"
    "    or      $11, $11, $13\n"
    "    pcpyld  $12, $12, $11\n"
    "    qmtc2.ni $12, $vf5\n"
    "    qmfc2.ni $25, $vf6\n"
    "    dsrl32  $2, $25, 0\n"
    "    pcpyud  $3, $25, $25\n"
    "    sw      $25, 0x0($4)\n"
    "    sw      $2, 0x4($4)\n"
    "    sw      $3, 0x8($4)\n"
    "    b       1b\n"
    "     addi   $4, $4, 0xC\n"
    "2:\n"
    "    jr      $31\n"
    "     daddu  $2, $8, $0\n"
    ".set pop\n"
    ".end _rwSkyV3dTransformPoints\n"
    ".size _rwSkyV3dTransformPoints, . - _rwSkyV3dTransformPoints\n"
    ".previous\n");

RwV3d *_rwSkyV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    __asm__ __volatile__(
        ".set push\n\t"
        ".set noat\n\t"
        "lqc2 $vf1, 0x0(%2)\n\t"
        "lqc2 $vf2, 0x10(%2)\n\t"
        "lqc2 $vf3, 0x20(%2)\n\t"
        "lwu $1, 0x0(%1)\n\t"
        "lwu $2, 0x4(%1)\n\t"
        "lwu $3, 0x8(%1)\n\t"
        "dsll32 $2, $2, 0\n\t"
        "or $2, $2, $1\n\t"
        "pcpyld $3, $3, $2\n\t"
        "qmtc2.ni $3, $vf4\n\t"
        "vmulax.xyz ACC, $vf1, $vf4x\n\t"
        "vmadday.xyz ACC, $vf2, $vf4y\n\t"
        "vmaddz.xyz $vf4, $vf3, $vf4z\n\t"
        "qmfc2.ni $1, $vf4\n\t"
        "dsrl32 $2, $1, 0\n\t"
        "pcpyud $3, $1, $1\n\t"
        "sw $1, 0x0(%0)\n\t"
        "sw $2, 0x4(%0)\n\t"
        "sw $3, 0x8(%0)\n\t"
        ".set pop\n\t"
        :
        : "r"(vectorOut), "r"(vectorIn), "r"(matrix)
        : "$2", "$3", "memory");

    return vectorOut;
}

/* Handwritten (addi at 0x0035B7D8, 0x0035B7F4, 0x0035B824): the vectors' version, without the translation */
__asm__(
    ".section .text._rwSkyV3dTransformVectors, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl _rwSkyV3dTransformVectors\n"
    ".type _rwSkyV3dTransformVectors, @function\n"
    ".ent _rwSkyV3dTransformVectors\n"
    "_rwSkyV3dTransformVectors:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    "    daddu   $8, $4, $0\n"
    "    lqc2    $vf1, 0x0($7)\n"
    "    lqc2    $vf2, 0x10($7)\n"
    "    lqc2    $vf3, 0x20($7)\n"
    "    lwu     $24, 0x0($5)\n"
    "    lwu     $14, 0x4($5)\n"
    "    lwu     $15, 0x8($5)\n"
    "    dsll32  $14, $14, 0\n"
    "    or      $14, $14, $24\n"
    "    pcpyld  $15, $15, $14\n"
    "    qmtc2.ni $15, $vf5\n"
    "1:\n"
    "    blez    $6, 2f\n"
    "     addi   $5, $5, 0xC\n"
    "    vmulax.xyz ACC, $vf1, $vf5x\n"
    "    vmadday.xyz ACC, $vf2, $vf5y\n"
    "    vmaddz.xyz $vf6, $vf3, $vf5z\n"
    "    lwu     $24, 0x0($5)\n"
    "    lwu     $14, 0x4($5)\n"
    "    lwu     $15, 0x8($5)\n"
    "    addi    $6, $6, -1\n"
    "    dsll32  $14, $14, 0\n"
    "    or      $14, $14, $24\n"
    "    pcpyld  $15, $15, $14\n"
    "    qmtc2.ni $15, $vf5\n"
    "    qmfc2.ni $25, $vf6\n"
    "    dsrl32  $2, $25, 0\n"
    "    pcpyud  $3, $25, $25\n"
    "    sw      $25, 0x0($4)\n"
    "    sw      $2, 0x4($4)\n"
    "    sw      $3, 0x8($4)\n"
    "    b       1b\n"
    "     addi   $4, $4, 0xC\n"
    "2:\n"
    "    jr      $31\n"
    "     daddu  $2, $8, $0\n"
    ".set pop\n"
    ".end _rwSkyV3dTransformVectors\n"
    ".size _rwSkyV3dTransformVectors, . - _rwSkyV3dTransformVectors\n"
    ".previous\n");

/* The device's start (name invented): overloads the 2D pipelines, creates the frame buffer rasters and installs the
 * VU0 maths, then resets the identity matrix the camera code uses */
RwBool SkyStart(void)
{
    RwBool result = FALSE;

    _rwSkyOverloadPipelines();
    if (_rwSkyRasterFinaliseStart())
        result = SkyCreateFrameBufferRasters() != FALSE;

    if (!result)
        _rwSkyUnOverloadPipelines();
    else
    {
        _rwMatrixSetMultFn(_rwSkyMatrixMultiply);
        _rwVectorSetMultFn(_rwSkyV3dTransformPoint, _rwSkyV3dTransformPoints, _rwSkyV3dTransformVector,
                           _rwSkyV3dTransformVectors);
    }

    RwMatrixSetIdentity(&D_0082A2C0);
    D_0066C320 = 0xDEADDEAD;

    return result;
}

/* Resets the render state shadows and sends the GS their defaults (ResumeGameGraphics calls it too).
 * Near miss (45/94 words): the code is the game's, but the qwords are built in another order and other saved
 * registers (0x00357CA0-0x00357D38) */
void func_00357C90(void)
{
    RwUInt128 gifTag, alpha, clamp, pabe, texa, dimx, colclamp;

    D_00667A74 = 3;
    D_00667A50 = 0x60;
    D_0066C31C = 2;
    D_0066C334 = 1;
    D_00667A70 = 2;
    D_00667A58 = D_00600D58[0];
    skyPrim_State = 8;
    D_0066C318 = FALSE;
    skyAlphaTex = FALSE;
    D_0066C310 = NULL;
    skyClamp_1 = 0;

    MAKE128(gifTag, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1));
    MAKE128(alpha, SCE_GS_ALPHA_1, D_00667A58);
    MAKE128(pabe, SCE_GS_PABE, 0);
    MAKE128(clamp, SCE_GS_CLAMP_1, skyClamp_1);
    MAKE128(texa, SCE_GS_TEXA, (u_long)0x80 << 32);
    MAKE128(dimx, SCE_GS_DIMX, 0x6071243571603524L);
    MAKE128(colclamp, SCE_GS_COLCLAMP, 1);

    func_0034E968(0x80000000, 7);
    ADD_TO_PKT(gifTag);
    ADD_TO_PKT(alpha);
    ADD_TO_PKT(clamp);
    ADD_TO_PKT(pabe);
    ADD_TO_PKT(texa);
    ADD_TO_PKT(dimx);
    ADD_TO_PKT(colclamp);

    func_0034FE58(6, 1);
    func_0034FE58(8, 1);
}
