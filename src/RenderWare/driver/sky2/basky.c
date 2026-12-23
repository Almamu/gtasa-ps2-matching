/* The Sky driver's device (basky.c) */
#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libgraph.h>
#include <libdma.h>

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP

extern RwUInt128 *_rwDMAPktPtr;
extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
extern void _rwSkyRasterBuildCameraMipmaps(RwRaster *raster);
extern RwBool SkyCreateFrameBufferRasters(void);
extern const RwInt32 skyAlphaBlendTableDefault[]; /* read with %hi/%lo (0x00357CC8): not small data */
extern RwBool SkyRenderStateSet(RwRenderState state, void *value);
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
extern RwBool skyFogDistanceIsFarPlane;
extern RwReal skyFogDistance;
/* A fog table's DMA packet: its tag, the unpacks' mask, and the VU1 code's 96 fog values, even ones in one unpack and
 * odd ones in the other. Type and member names invented */
typedef struct SkyFogPacket
{
    RwUInt128 tag;
    u_long mask;
    RwUInt32 unpackEven;
    RwUInt16 even[48];
    RwUInt32 unpackOdd;
    RwUInt16 odd[48];
} SkyFogPacket;

extern RwUInt8 skyTransType; /* the VU1 code's flags: 1 fog, 0x20 back face culling */
extern void skyTexCachePrefetchRaster(RwRaster *raster);
extern RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool context2);

/* One A+D register write: the GIF tag and the register, into the packet the caller opened with _rwDMAOpenVIFPkt (name
 * invented), through the caller's tmp, tmp1 and ltmp as SKYADDREGISTER is: the value and the
 * register number go through tmp and tmp1 as the tag's words do. The packet is opened outside the statement macro, as
 * rwRENDERSTATEZWRITEENABLE's is, so a shadow register's update before it goes into the call's delay slot
 * (0x0034FF74) instead of ahead of the call's arguments. */
#define SKYSENDREGISTER(_reg, _value)                                                                                  \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);                                                                       \
        tmp1 = SCE_GIF_PACKED_AD;                                                                                      \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
        tmp = (_value);                                                                                                \
        tmp1 = (_reg);                                                                                                 \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

extern RwInt32 _rwerror(RwInt32 code, ...); /* _rwerror */
extern RwError *RwErrorSet(RwError *error); /* RwErrorSet */

/* RWERROR with the core plugin's ID (name invented) */
#define SKYRWERROR(ecode)                                                                                              \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwError error;                                                                                                 \
                                                                                                                       \
        error.pluginID = 1;                                                                                            \
        error.errorCode = _rwerror(ecode);                                                                        \
        RwErrorSet(&error);                                                                                         \
    }                                                                                                                  \
    MACRO_STOP
extern void RpSkyTexCacheReleaseRaster(RwRaster *raster);
extern RwBool skyTexCacheRasterLock(RwRaster *raster, RwBool lock); /* texcache.c */
extern void _rwDMAForceBufferSwap(void);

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
    void *cacheEntry; /* its texture cache entry (texcache.c's): a camera texture's lock needs it (0x00356B80) */
};

#define RASTEREXTFROMRASTER(raster) ((SkyRasterExt *)(((RwUInt8 *)(raster)) + skyRasterExt))

extern void _rwDMAWaitQueue(void);
/* What follows the double buffer (0x003596DC, 0x0035975C; names invented): the display registers the second
 * field shows, the display environments as the start left them, and a copy of the first. A member, not a cast on
 * raw bytes: the device start addresses it from skyDBuffDc's base like the rest (0x003595B8). */
typedef struct SkyFieldDisplay
{
    tGS_DISPFB2 dispfb0;
    tGS_DISPLAY2 display0;
    tGS_DISPFB2 dispfb1;
    tGS_DISPLAY2 display1;
} SkyFieldDisplay;

typedef struct SkyDisplayShadow
{
    SkyFieldDisplay field;
    sceGsDispEnv disp[2];
    SkyFieldDisplay fieldCopy; /* copied whole (0x003597F8) */
} SkyDisplayShadow;

/* The double buffer and, after it, the DMA chains each flip sends (DisplayGs.cpp's GsDisplayState); type and member
 * names invented */
typedef struct SkyDisplayBuffers
{
    sceGsDBuffDc dBuff;
    SkyDisplayShadow shadow;
    void *chain[4];
} SkyDisplayBuffers;

extern SkyDisplayBuffers skyDBuffDc;
/* the DMA's interlace state: whether the field matters, and its parity bits (skyblit.c's) */
extern RwUInt8 _rwDMAFieldMode;
extern RwUInt8 _rwDMAFieldShown;
extern volatile RwUInt8 _rwDMAFlipsQueued;
extern volatile RwUInt8 _rwDMAFlipPending;

/* eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver inlines DI's loop and EI (as skyblit.c)
 * TODO(#1496) EI is a memory barrier here as well: the packet pointer is read again after it (0x00351D0C). */
#undef DI
#undef EI
#define EI() __asm__ volatile("ei" : : : "memory")
/* DI() as the SDK sample _DIntr's asm loop without its pre-test, one variable holding the mask and then Status: with two
 * sets and two deaths it goes to global-alloc, where the dying input and the earlyclobber output share $v0, and reload
 * moves the unused output to a spill register, $v1 (0x003510D4), with no copy. That reload is what rotates
 * SkyCameraBeginUpdate's block copies to $a0 (0x003514C0). The mask is set up outside the loop (0x00351CBC) */
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        u_int _stat = 0x00010000;                                                                                      \
                                                                                                                       \
        __asm__ volatile("0:\n\tdi\n\tsync.p\n\tmfc0 %0, $12\n\tand %0, %0, %1\n\tbnez %0, 0b"                         \
                         : "=&r"(_stat)                                                                                \
                         : "r"(_stat));                                                                                \
    } while (0)

/* The camera's plugin data (name invented): its frustum widened to the GS guard band, which the pipelines cull and clip
 * against (ps2allatomic.c's frustum test reads the planes) */
typedef struct SkyCameraExt SkyCameraExt;
struct SkyCameraExt
{
    RwV3d frustumCorners[8];
    RwFrustumPlane frustumPlanes[6];
};
extern void skyTexCacheRestoreRaster(void);
extern void skyVU1CameraSetup(RwCamera *camera);
/* the guard band's half size: a literal both this file and the other sky2 file use (the game's one
 * pool entry at 0x663240 is the linker sharing them) */
#define SKYGUARDBANDHALFSIZE ((RwReal)2047.9374f)
extern RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in);

#define E_RW_INVRASTERSIZE 0x80000010 /* name guessed */

/* As RenderWare's camera code sets a frustum plane's closest corner, from its normal's sign bits. A plain block, not
 * MACRO_START/STOP: the game loads the normal while the plane's distance is worked out and stores the flags around
 * it (0x003515A0-0x003515D8), which a do-while's barrier prevents */
#define SkyFrustumPlaneSetClosest(p)                                                                                   \
    {                                                                                                                  \
        (p)->closestX = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.x >> 31));                                \
        (p)->closestY = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.y >> 31));                                \
        (p)->closestZ = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.z >> 31));                                \
    }



/* The display mode the driver opened: the frame and display buffers' depths and raster formats */
typedef struct SkyDisplayMode
{
    RwInt32 frameWidth, frameHeight, frameDepth;
    RwUInt8 frameModeData[8];
    RwInt32 frameRasterFormat;
    RwInt32 displayWidth, displayHeight, displayDepth;
    RwUInt32 flags;
    RwUInt8 displayModeData[4];
    RwInt32 displayRasterFormat;
    RwUInt8 fieldData[2]; /* the frame and display buffers' counts (SkyCheckDisplayMode) */
    RwUInt8 gsMode;
    RwUInt8 sharedDisplay; /* the display buffers are in the frame buffers' memory (name invented) */
} SkyDisplayMode;

#define E_RW_INVRASTERDEPTH 0x8000000C
#define E_RW_INVRASTERFORMAT 0x8000000D

/* The GS block number a block has within its page for each pixel format, from its number counted across the page's
 * rows (the GS manual's block arrangements) */
#define SKYBLOCKPSMCT32(_b) \
    (((_b) & ~0x1E) | (((_b) & 2) << 1) | (((_b) & 4) << 2) | (((_b) & 8) >> 2) | (((_b) & 0x10) >> 1))
#define SKYBLOCKPSMCT16(_b) \
    (((_b) & ~0x1F) | (((_b) & 1) << 1) | (((_b) & 2) << 2) | (((_b) & 4) >> 2) | (((_b) & 8) >> 1) | ((_b) & 0x10))
#define SKYBLOCKPSMCT16S(_b) \
    (((_b) & ~0x1F) | (((_b) & 1) << 1) | (((_b) & 2) << 3) | (((_b) & 4) >> 2) | ((_b) & 8) | (((_b) & 0x10) >> 2))

/* A block's number with the buffer's pages taken across its rows, for a buffer wider than a page: the bits of the page
 * column move up past the page row's (the blocks of a row of the buffer's pages, of the buffer's width and of a page's
 * width, in blocks) */
#define SKYBLOCKPAGES(_b, _bufWidth, _pageWidth, _blockWidth)                                                          \
    (((_b) & ~((((_bufWidth) << 11) / (_pageWidth)) - ((_pageWidth) / (_blockWidth)))) |                               \
     (((_b) & ((((_bufWidth) << 6) / (_blockWidth)) - ((_pageWidth) / (_blockWidth)))) *                               \
      ((((_bufWidth) << 11) / (_pageWidth)) / (((_bufWidth) << 6) / (_blockWidth)))) |                                 \
     (((_b) & ((((_bufWidth) << 11) / (_pageWidth)) - (((_bufWidth) << 6) / (_blockWidth)))) /                         \
      ((((_bufWidth) << 6) / (_blockWidth)) / ((_pageWidth) / (_blockWidth)))))

/* A block number in the GS's block order for a pixel format (name invented): a statement macro, as its loop note
 * shows (the offsets loop's cases count one loop deeper for global-alloc's priorities, 0x0035306C) */
#define SKYGSBLOCK(_block, _b, _psm)                                                                                   \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        switch (_psm)                                                                                                  \
        {                                                                                                              \
        case SCE_GS_PSMCT32:                                                                                           \
        case SCE_GS_PSMCT24:                                                                                           \
        case SCE_GS_PSMT8H:                                                                                            \
        case SCE_GS_PSMT4HL:                                                                                           \
        case SCE_GS_PSMT4HH:                                                                                           \
            (_block) = SKYBLOCKPSMCT32(_b);                                                                            \
            break;                                                                                                     \
        case SCE_GS_PSMCT16:                                                                                           \
            (_block) = SKYBLOCKPSMCT16(_b);                                                                            \
            break;                                                                                                     \
        case SCE_GS_PSMCT16S:                                                                                          \
            (_block) = SKYBLOCKPSMCT16S(_b);                                                                           \
            break;                                                                                                     \
        case SCE_GS_PSMT8:                                                                                             \
            (_block) = SKYBLOCKPSMCT32(_b);                                                                            \
            break;                                                                                                     \
        case SCE_GS_PSMT4:                                                                                             \
            (_block) = SKYBLOCKPSMCT16(_b);                                                                            \
            break;                                                                                                     \
        case SCE_GS_PSMZ32:                                                                                            \
        case SCE_GS_PSMZ24:                                                                                            \
            (_block) = SKYBLOCKPSMCT32(_b) ^ 0x18;                                                                     \
            break;                                                                                                     \
        case SCE_GS_PSMZ16:                                                                                            \
            (_block) = SKYBLOCKPSMCT16(_b) ^ 0x18;                                                                     \
            break;                                                                                                     \
        case SCE_GS_PSMZ16S:                                                                                           \
            (_block) = SKYBLOCKPSMCT16S(_b) ^ 0x18;                                                                    \
            break;                                                                                                     \
        default:                                                                                                       \
            (_block) = (_b);                                                                                           \
            break;                                                                                                     \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* The DMA packets a raster's originalPixels points to: one for each mip level's upload and the
 * palette's, each a DMA ref tag (the first's qword count word holding the number of packets sent, and its address
 * the pixels, each level's behind a five quadword header) with a VIF DIRECT, then the transfer's GIF registers.
 * Names invented */
typedef struct SkyRasterPacket SkyRasterPacket;
struct SkyRasterPacket
{
    RwUInt32 numLevels;
    RwUInt8 *pixels;
    RwUInt32 numPackets;
    RwUInt32 vifDirect;
    u_long gifTag[2];
    u_long reg0[2];
    u_long bitBltBuf[2];
};

/* The smallest width and height a texture's mip level keeps for its pixel format (name invented). The 24 bit, 8 bit
 * and 4 bit formats are three cases of their own, all 8 wide: jump2 cross-jumps them into the game's one arm, but the
 * width counts 9 references in global allocation, not 7, and outranks the format, so the two take the game's $a1 and
 * $a2 in SkyRasterLock (0x00356EF4) and _rwSkyRasterSwapUploadFormat (0x003551D8), where the width lives 2 insns longer */
static void SkyRasterMinMipSize(RwUInt8 flags, u_long psm, RwInt32 *minWidth, RwInt32 *minHeight)
{
    RwInt32 width = 0;
    RwInt32 height = 1;

    switch (psm)
    {
    case SCE_GS_PSMCT32:
    case SCE_GS_PSMZ32:
        width = 2;
        break;
    case SCE_GS_PSMCT16:
    case SCE_GS_PSMCT16S:
    case SCE_GS_PSMZ16:
    case SCE_GS_PSMZ16S:
        width = 4;
        break;
    case SCE_GS_PSMCT24:
    case SCE_GS_PSMZ24:
        width = 8;
        break;
    case SCE_GS_PSMT8:
    case SCE_GS_PSMT8H:
        width = 8;
        break;
    case SCE_GS_PSMT4:
    case SCE_GS_PSMT4HL:
    case SCE_GS_PSMT4HH:
        width = 8;
        break;
    }

    if ((flags & 2) && psm == SCE_GS_PSMT8)
    {
        width = 16;
        height = 4;
    }
    if ((flags & 4) && psm == SCE_GS_PSMT4)
    {
        width = 32;
        height = 4;
    }

    *minWidth = width;
    *minHeight = height;
}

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
extern void skyPrepareUploadRaster(RwRaster *raster);

#define E_RW_NOMEM 0x80000013

/* SKYRWERROR for an error that takes an argument (name invented) */
#define SKYRWERRORARG(ecode, arg)                                                                                      \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwError error;                                                                                                 \
                                                                                                                       \
        error.pluginID = 1;                                                                                            \
        error.errorCode = _rwerror(ecode, arg);                                                                   \
        RwErrorSet(&error);                                                                                         \
    }                                                                                                                  \
    MACRO_STOP

extern void SyncDCache(void *start, void *end);
extern RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image);
extern void _rwSkyRasterTwiddle8(RwRaster *raster);
extern void _rwSkyRasterTwiddle4(RwRaster *raster);

/* The raster's private lock flags: locked for reading and writing, and locked raw (without twiddling the pixels back) */
enum
{
    skyRASTERPIXELLOCKEDREAD = 0x02,
    skyRASTERPIXELLOCKEDWRITE = 0x04,
    skyRASTERPIXELLOCKED = skyRASTERPIXELLOCKEDREAD | skyRASTERPIXELLOCKEDWRITE,
    skyRASTERPIXELLOCKEDRAW = 0x20
};

extern void _rwSkyRasterUntwiddle8(RwRaster *raster);
extern void _rwSkyRasterUntwiddle4(RwRaster *raster);

#define E_RW_INVRASTERLOCKREQ 0x8000000E
#define E_RW_INVRASTERMIPLEVEL 0x8000000F


/* Reads a camera raster's pixels back from GS memory into its system memory copy, as many rows at a time as a
 * transfer takes (less than a megabyte, a quadword multiple), and locks it for reading. Name invented.
 * Plain braces, as RenderWare's walk macros are: in a do-while(0) every reference counts twice (flow's loop depth),
 * the read back's numRows outranks the raster in global allocation and the raster loses $s1 to it (0x00356894). */
#define SkyRasterReadBack(_raster, _sbp, _sbw, _spsm)                                                                  \
    {                                                                                                                  \
        RwInt32 rows, y, numRows;                                                                                      \
        RwUInt8 *dst;                                                                                                  \
                                                                                                                       \
        if (!(_raster)->cpPixels || ((RwUInt32)(_raster)->cpPixels & 0xF))                                             \
            return FALSE;                                                                                              \
                                                                                                                       \
        _rwDMAForceBufferSwap();                                                                                               \
        _rwDMAForceBufferSwap();                                                                                               \
        sceGsSyncPath(0, 0);                                                                                           \
                                                                                                                       \
        rows = (_raster)->height;                                                                                      \
        y = (_raster)->nOffsetY;                                                                                       \
        dst = (_raster)->cpPixels;                                                                                     \
        numRows = 0xFFFF0 / (((_raster)->width * (_raster)->depth) >> 3);                                              \
        if (numRows < rows)                                                                                            \
        {                                                                                                              \
            RwInt32 size = numRows * (((_raster)->width * (_raster)->depth) >> 3);                                     \
                                                                                                                       \
            while (size & 0xF)                                                                                         \
            {                                                                                                          \
                numRows--;                                                                                             \
                size = numRows * (((_raster)->width * (_raster)->depth) >> 3);                                         \
            }                                                                                                          \
            if (!numRows)                                                                                              \
                return FALSE;                                                                                          \
        }                                                                                                              \
        else                                                                                                           \
            numRows = rows;                                                                                            \
                                                                                                                       \
        SyncDCache((_raster)->cpPixels, (_raster)->cpPixels + (((_raster)->width * (_raster)->depth) >> 3) *           \
                                                                  (_raster)->height);                                  \
                                                                                                                       \
        while (rows)                                                                                                   \
        {                                                                                                              \
            RwInt32 result;                                                                                            \
                                                                                                                       \
            sceGsSetDefStoreImage(&skyStoreImage, (_sbp), (_sbw), (_spsm), (_raster)->nOffsetX & 0x7FF, y & 0x7FF,     \
                                  (_raster)->width, numRows);                                                          \
            SyncDCache(&skyStoreImage, (RwUInt8 *)&skyStoreImage + 0x70);                                              \
            while (*(volatile u_int *)&sceDmaGetChan(1)->chcr & D_CHCR_STR_M)                                          \
                ;                                                                                                      \
            while (*(volatile u_int *)&sceDmaGetChan(2)->chcr & D_CHCR_STR_M)                                          \
                ;                                                                                                      \
            sceGsSyncPath(0, 0);                                                                                       \
            result = sceGsExecStoreImage(&skyStoreImage, (u_long128 *)dst);                                            \
            if (result == -1 && sceGsExecStoreImage(&skyStoreImage, (u_long128 *)dst) == result)                       \
                return FALSE;                                                                                          \
                                                                                                                       \
            rows -= numRows;                                                                                           \
            y += numRows;                                                                                              \
            dst += (((_raster)->width * (_raster)->depth) >> 3) * numRows;                                             \
            if (rows < numRows)                                                                                        \
                numRows = rows;                                                                                        \
        }                                                                                                              \
                                                                                                                       \
        (_raster)->stride = ((_raster)->width * (_raster)->depth) >> 3;                                                \
        *pixels = (_raster)->cpPixels;                                                                                 \
        (_raster)->privateFlags |= skyRASTERPIXELLOCKEDREAD;                                                           \
        return TRUE;                                                                                                   \
    }

/* Where a PSMT8 page column's swizzle puts byte i of a 16x4 pixel block (as row * 16 + column): the column's rows are
 * interleaved four bytes at a time, and every other block of four rows has its byte pairs swapped (odd) */
#define SKYTWIDDLE8ROWS(i) \
    ((((i) & 0x02) << 2) | (((i) & 0x04) >> 2) | (((i) & 0x08) >> 2) | (((i) & 0x10) >> 2) | (((i) & 0x20) >> 1))
/* Where a PSMT4 page column's swizzle puts nibble i of a 32x4 pixel block (as row * 32 + column) */
#define SKYTWIDDLE4ROWS(i) \
    ((((i) & 0x02) << 2) | (((i) & 0x20) >> 1) | (((i) & 0x04) >> 2) | (((i) & 0x08) >> 2) | (((i) & 0x10) >> 2) | \
     (((i) & 0x40) >> 1))
/* The byte of the four rows copied out that holds the nibble a block's index picks */
#define SKYTWIDDLE4PIXEL(rows, x, index) (((RwUInt8 *)(rows))[((x) + ((index) & 0x1F) + (((index) >> 5) << 10)) >> 1])
/* A byte's high or low nibble, in the low four bits */
#define SKYNIBBLE(byte, high) ((high) ? (byte) >> 4 : (byte) & 0xF)

/* the video modes (0x006004B0, read with %hi/%lo; name invented), the one in use and its texture memory. 0x100 and
 * 0x200 are flags of the Sky driver's own (names invented) */
#define SKYNUMVIDEOMODES 89 /* real name unknown */
extern float powf(float x, float y);
extern void SyncDCache(void *start, void *end);


/* FRAME_1 for a display buffer (name invented) */
#define SKYDISPLAYFRAME(_dispfb) \
    (((_dispfb).PSM << 24) | ((skyDisplayMode.displayWidth >> 6) << 16) | (_dispfb).FBP)

/* The GS memory a buffer of this size and depth takes: whole pages, 64x64 pixels at 16 bits, 64x32 at 32 (name
 * invented) */
#define SKYBUFFERSIZE(_size, _width, _height, _depth)                                                                 \
    _size = (((_width) + 63) & ~63) * (((_depth) == 16) ? (((_height) + 63) & ~63) : (((_height) + 31) & ~31));     \
    if ((_depth) == 16)                                                                                              \
        _size *= 2;                                                                                                  \
    else                                                                                                             \
        _size *= 4

/* The GS clear the device's start sends first: a GIF tag and 12 A+D registers (name and layout invented) */
typedef struct SkyStartPacket
{
    sceGifTag tag;
    u_long ad[12][2];
} SkyStartPacket;
/* The DMA chain the start sends on VIF1 (name invented): STCYCL 4/4, STMASK 0 and STMOD 0, then DIRECT to the GS with
 * TEST_1, TEXA and ALPHA_1, and an end tag; after it, at 0x0064B680, a second chain that only puts a NOP through
 * A+D. At the end of the game's .data, after SpritePipelinePS2.cpp's (what's before it there is its 128-byte
 * alignment), up to the read-only data at 0x0064B700. Words, as ee-gcc has no 128-bit constants. */
RwUInt32 skyStartVif1Chain[64] __attribute__((aligned(128))) = {
    0x10000001, 0x00000000, 0x01000404, 0x20000000, /* DMA cnt 1: STCYCL, STMASK */
    0x00000000, 0x05000000, 0x00000000, 0x00000000, /* the mask, STMOD */
    0x10000004, 0x00000000, 0x00000000, 0x50000004, /* DMA cnt 4: DIRECT 4 */
    0x00008003, 0x10000000, 0x0000000E, 0x00000000, /* GIF tag: 3 A+D, EOP */
    0x0005140B, 0x00000000, 0x00000047, 0x00000000, /* TEST_1 */
    0x00000000, 0x00000080, 0x0000003B, 0x00000000, /* TEXA */
    0x00000044, 0x00000000, 0x00000042, 0x00000000, /* ALPHA_1 */
    0x70000000, 0x00000000, 0x00000000, 0x00000000, /* DMA end */
    0x10000002, 0x00000000, 0x00000000, 0x50000002, /* DMA cnt 2: DIRECT 2 */
    0x00008001, 0x10000000, 0x0000000E, 0x00000000, /* GIF tag: 1 A+D, EOP */
    0x00000000, 0x00000000, 0x0000007F, 0x00000000, /* NOP */
    0x70000000, 0x00000000, 0x00000000, 0x00000000, /* DMA end */
};
extern void _rwDMAResetPaths(void);
extern RwBool _rwDMAHook(void);
extern RwBool skyTexCacheOpenCache(RwInt32 base, RwInt32 size);
extern RwBool skyTexCacheCloseCache(void);
extern void SkyBuildDisplayChains(SkyDisplayBuffers *buffers);

/* The pages (2048 words) a buffer of this size and depth takes (name invented) */
#define SKYBUFFERPAGES(_pages, _width, _height, _depth)                                                               \
    {                                                                                                                 \
        _pages = (((_width) + 63) & ~63) * (((_depth) == 16) ? (((_height) + 63) & ~63) : (((_height) + 31) & ~31)); \
        if ((_depth) == 16)                                                                                           \
            _pages >>= 1;                                                                                             \
        _pages >>= 11;                                                                                                \
    }

/* RenderWare's device system requests */
enum RwCoreDeviceSystemFn
{
    rwDEVICESYSTEMOPEN = 0,
    rwDEVICESYSTEMCLOSE,
    rwDEVICESYSTEMSTART,
    rwDEVICESYSTEMSTOP,
    rwDEVICESYSTEMREGISTER,
    rwDEVICESYSTEMGETNUMMODES,
    rwDEVICESYSTEMGETMODEINFO,
    rwDEVICESYSTEMUSEMODE,
    rwDEVICESYSTEMFOCUS,
    rwDEVICESYSTEMINITPIPELINE,
    rwDEVICESYSTEMGETMODE,
    rwDEVICESYSTEMSTANDARDS,
    rwDEVICESYSTEMGETTEXMEMSIZE,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS,
    rwDEVICESYSTEMGETSUBSYSTEMINFO,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM,
    rwDEVICESYSTEMSETSUBSYSTEM,
    rwDEVICESYSTEMFINALIZESTART,
    rwDEVICESYSTEMINITIATESTOP,
    rwDEVICESYSTEMGETMAXTEXTURESIZE,
    rwDEVICESYSTEMRXPIPELINEREQUESTPIPE,
    rwDEVICESYSTEMGETMETRICBLOCK,
    rwDEVICESYSTEMGETID
};

/* The Sky driver's device ID (what rwDEVICESYSTEMGETID gives) */
#define rwDEVICE_SKY2 6 /* real name unknown */

/* The device's standard functions, by number (0x00600D98); names inferred from RenderWare's other drivers */
typedef struct SkyStandard
{
    RwInt32 nStandard;
    RwStandardFunc fpStandard;
} SkyStandard; /* RenderWare's RwStandard, which the headers give the standards' enum */
extern RwBool _rwSkyRGBToPixel(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyPixelToRGB(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterSetImage(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyImageGetRaster(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyImageFindRasterFormat(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterClear(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterClearRect(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterRender(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterRenderScaled(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterRenderFast(void *out, void *inOut, RwInt32 in);
extern RwBool _rwSkyRasterSetContext(void *out, void *inOut, RwInt32 in);
extern RwBool SkyNativeTextureRead(void *out, void *inOut, RwInt32 in);
/* The functions gcc writes at the end of the file (small enough to inline), declared in the order it writes them */
RwDevice *_rwDeviceGetHandle(void);
RwBool DestroyGalleryRasters(void);
const SkyDisplayMode *RpSkyGetDisplayMode(void);
RwInt32 _rwSkyFindMSB(RwUInt32 value);
RwBool _rwSkyFSAAMode0SetVisibleWidth(RwInt32 width);
RwBool RpSkySuspend(void);
RwBool _skyRasterGetTwiddling(const RwRaster *raster);
RwRaster *_skyRasterSetTwiddling(RwRaster *raster, RwBool enabled);
RwBool RpSkySelectDeepZBuffer(RwBool enabled);
RwReal RpSkyTextureSetDefaultMipmapK(RwReal bias);
RwUInt32 RpSkyTextureSetDefaultMipmapL(RwUInt32 l);
RwReal RpSkyTextureGetDefaultMipmapK(void);
RwUInt32 RpSkyTextureGetDefaultMipmapL(void);
RwTexture *RpSkyTextureSetMipmapK(RwTexture *texture, RwReal bias);
RwTexture *RpSkyTextureSetMipmapL(RwTexture *texture, RwUInt32 l);
RwReal RpSkyTextureGetMipmapK(const RwTexture *texture);
RwInt32 RpSkyTextureGetMipmapL(const RwTexture *texture);
RwBool RpSkySelectTrueTSClipper(RwBool enabled);
RwBool RpSkyGetTrueTSClipper(void);
RwBool RpSkySelectTrueTLClipper(RwBool enabled);
RwBool RpSkyGetTrueTLClipper(void);
RwBool GetSkyRenderState(RwInt32 state, void *value);
RwRaster *RpSkyGetDisplayBufferRaster(void);
RwRaster *GetGalleryRaster(void);
RwBool _rwDeviceRegisterPlugin(void);
static RwStream *SkyMipmapStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
static RwStream *SkyMipmapStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size);
static RwInt32 SkyMipmapStreamGetSize(const void *object, RwInt32 offset, RwInt32 size);
RwBool SkyCameraEndUpdate(void *out, void *cameraIn, RwInt32 flags);
RwBool SkyRasterShowRaster(void *unused, void *unused2, RwInt32 unused3);
RwBool SkyTextureSetRaster(void *out, void *inOut, RwInt32 unused);
RwBool SkyRasterLockPalette(void *paletteOut, void *rasterIn, RwInt32 lockMode);
RwBool SkyRasterUnlockPalette(void *unused, void *rasterIn, RwInt32 unused2);
RwBool SkyRasterGetMipLevels(void *out, void *rasterIn, RwInt32 unused);
RwBool SkyNativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32 unused);
RwBool SkyNativeTextureWrite(void *streamIn, void *textureIn, RwInt32 unused);
RwBool SkyHintRenderFront2Back(void *unused, void *unused2, RwInt32 unused3);
RwBool SkyNoStandard(void *unused, void *unused2, RwInt32 unused3);
void matrixASMMult(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB);
RwV3d *_rwSkyV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
RwV3d *_rwSkyV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix);

RwBool SkyRenderStateSet(RwRenderState state, void *value);
RwBool SkyRenderStateGet(RwRenderState state, void *value);
RwBool SkyCameraBeginUpdate(void *out, void *cameraIn, RwInt32 flags);
RwBool SkyCameraClear(void *cameraIn, void *colour, RwInt32 clearMode);
RwBool SkyRasterCreate(void *out, void *rasterIn, RwInt32 flags);
RwBool SkyRasterSubRaster(void *out, void *rasterIn, RwInt32 flags);
RwBool _rwSkyRasterDestroy(void *out, void *rasterIn, RwInt32 flags);
void _rwSkyRasterUntwiddle8(RwRaster *raster);
void _rwSkyRasterUntwiddle4(RwRaster *raster);
void _rwSkyRasterTwiddle8(RwRaster *raster);
void _rwSkyRasterTwiddle4(RwRaster *raster);
RwBool SkyRasterLock(void *pixelsIn, void *rasterIn, RwInt32 accessMode);
RwBool SkyRasterUnlock(void *out, void *rasterIn, RwInt32 flags);
RwRaster *writeTEXToStream(RwStream *stream, RwRaster *raster, RwUInt32 size);
RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 unused);
RwBool SkyNativeTextureRead(void *streamIn, void *textureOut, RwInt32 unused);
void _rwSkyInitRenderState(void);
RwBool SkyOpen(void);
void SkyBuildDisplayChains(SkyDisplayBuffers *buffers);
RwBool SkyDeviceSystemStart(void);
RwBool SkySystem(RwInt32 request, void *out, void *inOut, RwInt32 in);
RwBool SkyCreateFrameBufferRasters(void);
void _rwSkyRasterBuildCameraMipmaps(RwRaster *raster);
extern RwBool SkyOpen(void);
extern RwBool SkyDeviceSystemStart(void);
extern void _rwDMADmaClose(void);
extern RwBool skyTexCacheCloseCache(void);
extern void _rwSkyRasterInitiateStop(void);

/* The material pipelines' default VU1 programs, ps2allmaterial.c's when a pipeline wasn't given its own: the empty
 * program (ps2allmaterial.dsm) in every one of the 32 slots (name invented; the file it's in a guess from its address,
 * after the device) */
extern const RwUInt32 vu_005A31B0[];

#include <string.h>

#include "RenderWare/src/plcore/baerr.h"

// The SDK Sky reader calls _rwStringStreamFindAndRead here (0x00357B08).
extern RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
extern RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 length);
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


struct SkyNativeTextureReadHeader
{
    RwUInt32 platform;
    RwInt32 filterAddressing;
};

enum
{
    skyNativeTexturePlatform = 0x00325350, // The PS2 tag is read as a word at 0x00357AF0.
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwID_COREPLUGIN = 1,
    rwTEXTURESTREAMNAMELENGTH = 128,
    E_RW_BADVERSION = 0x80000004
};
extern void SyncDCache(void *start, void *end);

/* The Sky raster's plugin data as the stream holds it (names from the SDK's _SkyRasterExt) */
/* The native raster's header in the stream */
typedef struct SkyNativeRasterHeader SkyNativeRasterHeader;
struct SkyNativeRasterHeader
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwUInt16 rasterFormat;
    RwUInt16 version;
    RwUInt32 lsb;
    RwUInt32 msb;
    RwUInt32 palOffset;
    RwUInt32 maxMipLevel;
    RwUInt32 miptbp1Lsb;
    RwUInt32 miptbp1Msb;
    RwUInt32 miptbp2Lsb;
    RwUInt32 miptbp2Msb;
    RwUInt32 sysMemSize;
    RwUInt32 sysMemPalSize;
    RwUInt32 nTexCacheSize;
    RwUInt32 mipmapKL; /* a word in the stream: the raster takes its low half (0x00357754) */
};

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);



RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor construct,
                                           RwPluginObjectDestructor destruct, RwPluginObjectCopy copy);
RwInt32 RwTextureRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                                 RwPluginDataChunkWriteCallBack write, RwPluginDataChunkGetSizeCallBack size);

enum
{
    rwID_SKY = 0x40C,
    rwID_SKYMIPMAP = 0x110,
    skyRasterPluginSize = 0x5C,
    skyCameraPluginSize = 0xD8
};

RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);

typedef struct SkyTextureCacheEntry SkyTextureCacheEntry;

struct SkyRasterStreamState
{
    RwUInt8 rasterState[0x14];
    RwUInt16 mipmapParameters;
    RwUInt8 maxMipLevel; // the low byte of TEX1: the MXL field is bits 2-4
    RwUInt8 rasterState17[0x28 - 0x17];
    RwUInt32 pixelDataSize;
    RwUInt32 paletteDataSize;
    RwUInt8 rasterState30[0x36 - 0x30];
    RwUInt8 twiddlingFlags;
    RwUInt8 rasterState37[0x58 - 0x37];
    SkyTextureCacheEntry *cacheEntry;
};
typedef struct SkyRasterStreamState SkyRasterStreamState;

// The names of these Sky mipmap controls are inferred.
static inline RwInt32 ClampTextureMipmapK(RwReal bias)
{
    RwInt32 k = (RwInt32)(bias * 16.0f);
    if (k < -0x800)
        k = -0x800;
    else if (k > 0x7FF)
        k = 0x7FF;
    return k;
}

void RpSkyTexCacheReleaseRaster(RwRaster *raster);

enum
{
    skyRASTER_RETAIN_PALETTE_CACHE = 0x40, // Inferred from the invalidation guard at 0x0035B37C.
    rwRASTERPALETTELOCKEDREAD = 0x08,
    rwRASTERPALETTELOCKEDWRITE = 0x10
};

RwInt32 _rwerror(RwInt32 code, ...);
RwError *RwErrorSet(RwError *error);
RwBool skyTexCacheReuploadPalette(RwRaster *raster);
void SyncDCache(void *start, void *end);

enum
{
    rwRASTERGAMMACORRECTED = 1,
    skyCACHE_LINE_SIZE = 128
};

RwUInt32 _rwStringStreamGetSize(const RwChar *string);

enum
{
    rwCHUNKHEADERSIZE = 12,
    skyNATIVE_TEXTURE_HEADER_SIZE = 8,
    skyNATIVE_RASTER_HEADER_SIZE = 0x40
};

RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
RwRaster *writeTEXToStream(RwStream *stream, RwRaster *raster, RwUInt32 size);

struct SkyNativeTextureHeader
{
    RwChar platform[4];
    RwUInt32 filterAddressing;
};
typedef struct SkyNativeTextureHeader SkyNativeTextureHeader;

enum { rwLIBRARYBUILD = 0xFFFF };

enum
{
    skyRASTERTWIDDLED8 = 0x2,
    skyRASTERTWIDDLED4 = 0x4
};

void _rwDMAUnhook(void);
void _rwSkyInitRenderState(void);
RwBool SkyDMAAddHandlers(void);
void skyTexCacheFlush(void);

struct SkyFrameBufferRasterState
{
    RwUInt8 rasterState[8];
    RwUInt32 tex0Low, tex0High, clutOffset;
    RwUInt16 mipmapParameters;
    RwUInt8 mipmapSettings;
    RwUInt8 cacheLocked;
    RwUInt32 miptbp1Low, miptbp1High, miptbp2Low, miptbp2High;
    RwUInt8 rasterRegistersAndState[0x30];
    struct SkyTextureCacheEntry *cacheEntry;
};
typedef struct SkyFrameBufferRasterState SkyFrameBufferRasterState;

static inline RwInt32 FindRasterDimensionMSB(RwUInt32 value)
{
    RwInt32 exponent = -1;
    while (value)
    {
        value >>= 1;
        ++exponent;
    }
    return exponent;
}

static inline void InitialiseFrameBufferRaster(RwRaster *raster)
{
    RwUInt32 widthRemainder;
    RwUInt32 heightRemainder;

    raster->cType = rwRASTERTYPECAMERATEXTURE | rwRASTERDONTALLOCATE;
    // The active video mode supplies positive dimensions, rounded up to powers of two at 0x00359FDC and 0x0035A1CC.
    widthRemainder = raster->width & ((1u << FindRasterDimensionMSB(raster->width)) - 1);
    if (widthRemainder)
        raster->width = (raster->width - widthRemainder) * 2;
    heightRemainder = raster->height & ((1u << FindRasterDimensionMSB(raster->height)) - 1);
    if (heightRemainder)
        raster->height = (raster->height - heightRemainder) * 2;
}

static inline void SetFrameBufferRasterRegisters(RwRaster *raster, SkyFrameBufferRasterState *ext, RwInt32 bufferWidth, RwInt32 psm)
{
    RwInt32 textureWidth;

    ext->tex0Low = (bufferWidth << GS_TEX0_TBW_O) | (psm << GS_TEX0_PSM_O);
    textureWidth = FindRasterDimensionMSB(raster->width) & 0xF;
    ext->tex0High = 0;
    ext->tex0Low |= textureWidth << GS_TEX0_TW_O;
    ext->tex0Low |= (RwUInt32)(FindRasterDimensionMSB(raster->height)) << GS_TEX0_TH_O;
    ext->tex0High |= (FindRasterDimensionMSB(raster->height) & 0xF) >> (32 - GS_TEX0_TH_O);
    ext->cacheLocked = TRUE;
    ext->mipmapSettings = 0;
}

void skyTexCacheEndFrame(void);
void _rwDMAReqFlip(SkyDisplayBuffers *buffers, RwInt32 frame);

// The texture cache's entry (texcache.c): the raster that owns a span of GS memory.
struct SkyTextureCacheEntry
{
    RwRaster *raster;
    RwInt32 base;
    RwInt32 size;
};

// The frame buffers' entries, one per buffer of each double-buffered pair (name invented): four variables, not two
// arrays, as the game addresses each by its own symbol (%hi/%lo at 0x0035A35C-0x0035A3C4, 0x00359E54-0x00359E74).
struct SkyFrameBufferCacheEntry
{
    SkyTextureCacheEntry entry;
    RwUInt32 unused;
};
typedef struct SkyFrameBufferCacheEntry SkyFrameBufferCacheEntry;

/* Points a frame buffer raster's TEX0 (TBP0, and CBP: its CLUT follows the pixels) at a buffer and makes the raster
   that buffer's owner, taking it from the buffer it owned before. A block, not a MACRO_START/MACRO_STOP do-while: that
   loop puts a label alignment nop into the second copy, which the game doesn't have. The raster is read again from the
   global for the owner store (the game reloads it after the stores through the entries). The entry is taken first,
   then TBP0 set and the base advanced to the CLUT for CBP (0x00359EB4: TBP0 & 0x3FFF is worked out before the
   palette offset is added). Names invented. */
#define SkyFrameBufferRasterUpdateMacro(_raster, _buffer)                                                         \
    {                                                                                                             \
        SkyFrameBufferRasterState *_ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, (_raster), skyRasterExt);    \
        RwUInt32 _basePointer;                                                                                    \
                                                                                                                  \
        if (_ext->cacheEntry)                                                                                     \
        {                                                                                                         \
            _ext->cacheEntry->raster = NULL;                                                                      \
            _ext->cacheEntry = NULL;                                                                              \
        }                                                                                                         \
                                                                                                                  \
        (_buffer)->entry.raster = (_raster);                                                                      \
        _ext->cacheEntry = &(_buffer)->entry;                                                                     \
                                                                                                                  \
        /* the buffer's base in GS words, as a 64-word block address, then the palette's behind it */             \
        _basePointer = (RwUInt32)((_buffer)->entry.base) >> 6;                                         \
        _ext->tex0Low = (_ext->tex0Low & ~GS_TEX0_TBP0_M) | (_basePointer & 0x3FFF);                              \
        _basePointer += _ext->clutOffset;                                                                         \
        _ext->tex0High = (_ext->tex0High & ~(RwUInt32)(GS_TEX0_CBP_M >> 32)) |                         \
                         ((_basePointer & 0x3FFF) << (GS_TEX0_CBP_O - 32));                                       \
    }

RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
extern RwUInt128 *_rwDMAPktPtr; /* the open packet's write position in the scratchpad (badma.c) */

#define SKYADDREGISTER(_reg, _value)                                                                                   \
    {                                                                                                                  \
        tmp = (_value);                                                                                                \
        tmp1 = (_reg);                                                                                                 \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
    }



extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwBool skyFogDistanceIsFarPlane;
extern RwReal skyFogDistance;

/* The four DMA chains the device's flip sends (SkyDisplayBuffers' chain), one per frame buffer and field: each sets
 * the frame buffer up as a texture and draws it as one sprite onto the display buffer, scaled to the display's size,
 * then puts the draw environment back (device START, 0x0035992C; name invented); SkyBuildDisplayChains builds them */
u_long128 skyDisplayChain0[20];
u_long128 skyDisplayChain1[20];
u_long128 skyDisplayChain2[20];
u_long128 skyDisplayChain3[20];
RwMatrix skyCameraViewMatrix;

SkyStartPacket skyClearPacket;

SkyDisplayMode skyDisplayMode;

SkyFrameBufferCacheEntry skyDrawBuffer0Entry;
SkyFrameBufferCacheEntry skyDrawBuffer1Entry;
SkyFrameBufferCacheEntry skyDispBuffer0Entry;
SkyFrameBufferCacheEntry skyDispBuffer1Entry;
SkyFogPacket skyFogTableLinear; /* linear */
SkyFogPacket skyFogTableExp; /* exponential */
SkyFogPacket skyFogTableExp2; /* exponential squared */
SkyFogPacket skyFogTableNone; /* no fog */
sceGsStoreImage skyStoreImage; /* the read back's GS store image packet */
RwVideoMode skyVideoModes[SKYNUMVIDEOMODES] = {
    {256, 256, 16, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT1555},
    {320, 256, 16, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT1555},
    {384, 256, 16, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT1555},
    {512, 256, 16, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT1555},
    {640, 256, 16, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT1555},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | 0x100, 50, rwRASTERFORMAT1555},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | 0x100, 50, rwRASTERFORMAT1555},
    {256, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT1555},
    {320, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT1555},
    {384, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT1555},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT1555},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT1555},
    {256, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT1555},
    {320, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT1555},
    {384, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT1555},
    {512, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT1555},
    {640, 512, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT1555},
    {256, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT1555},
    {320, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT1555},
    {384, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT1555},
    {512, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT1555},
    {640, 256, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT1555},
    {256, 256, 32, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT8888},
    {320, 256, 32, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT8888},
    {384, 256, 32, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT8888},
    {512, 256, 32, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT8888},
    {640, 256, 32, rwVIDEOMODEEXCLUSIVE, 50, rwRASTERFORMAT8888},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | 0x100, 50, rwRASTERFORMAT8888},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | 0x100, 50, rwRASTERFORMAT8888},
    {256, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT8888},
    {320, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT8888},
    {384, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT8888},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT8888},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 50, rwRASTERFORMAT8888},
    {256, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT8888},
    {320, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT8888},
    {384, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT8888},
    {512, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT8888},
    {640, 512, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 50, rwRASTERFORMAT8888},
    {256, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT8888},
    {320, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT8888},
    {384, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT8888},
    {512, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT8888},
    {640, 256, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 50, rwRASTERFORMAT8888},
    {256, 224, 16, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT1555},
    {320, 224, 16, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT1555},
    {384, 224, 16, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT1555},
    {512, 224, 16, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT1555},
    {640, 224, 16, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT1555},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | 0x100, 60, rwRASTERFORMAT1555},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | 0x100, 60, rwRASTERFORMAT1555},
    {256, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT1555},
    {320, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT1555},
    {384, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT1555},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT1555},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT1555},
    {256, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT1555},
    {320, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT1555},
    {384, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT1555},
    {512, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT1555},
    {640, 448, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT1555},
    {256, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT1555},
    {320, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT1555},
    {384, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT1555},
    {512, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT1555},
    {640, 224, 16, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT1555},
    {256, 224, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {320, 224, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {384, 224, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {512, 224, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {640, 224, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | 0x100, 60, rwRASTERFORMAT8888},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | 0x100, 60, rwRASTERFORMAT8888},
    {256, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT8888},
    {320, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT8888},
    {384, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT8888},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT8888},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE, 60, rwRASTERFORMAT8888},
    {256, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT8888},
    {320, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT8888},
    {384, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT8888},
    {512, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT8888},
    {640, 448, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEINTERLACE | 0x200, 60, rwRASTERFORMAT8888},
    {256, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT8888},
    {320, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT8888},
    {384, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT8888},
    {512, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT8888},
    {640, 480, 32, rwVIDEOMODEEXCLUSIVE, 60, rwRASTERFORMAT8888},
    {640, 224, 32, rwVIDEOMODEEXCLUSIVE | rwVIDEOMODEFFINTERLACE, 60, rwRASTERFORMAT8888},
};
/* ALPHA_1 for each destination and source blend (zero, one, source alpha, its inverse, destination alpha, its
 * inverse), -1 where the GS can't; name invented */
RwInt32 skyBlendStates[6][6] = {
    {0x8A, 0x0A, 0x88, 0x02, 0x98, 0x12},
    {0x4A, 0x68, 0x48, -1, 0x58, -1},
    {0x89, 0x09, -1, 0x01, -1, -1},
    {0x46, -1, 0x44, -1, -1, -1},
    {0x99, 0x19, -1, -1, -1, 0x11},
    {0x56, -1, -1, -1, 0x54, -1},
};


/* GTA III's name */
SkyStandard saGStandards[28] = {
    /* Camera ops */
    {rwSTANDARDCAMERABEGINUPDATE, SkyCameraBeginUpdate},
    {rwSTANDARDCAMERAENDUPDATE, SkyCameraEndUpdate},
    {rwSTANDARDCAMERACLEAR, SkyCameraClear},

    /* Raster/Pixel operations */
    {rwSTANDARDRASTERSHOWRASTER, SkyRasterShowRaster},
    {rwSTANDARDRGBTODEVICE, _rwSkyRGBToPixel},
    {rwSTANDARDDEVICETORGB, _rwSkyPixelToRGB},
    {rwSTANDARDRASTERSETIMAGE, _rwSkyRasterSetImage},
    {rwSTANDARDIMAGEGETRASTER, _rwSkyImageGetRaster},

    /* Raster creation and destruction */
    {rwSTANDARDRASTERDESTROY, _rwSkyRasterDestroy},
    {rwSTANDARDRASTERCREATE, SkyRasterCreate},
    {rwSTANDARDRASTERSUBRASTER, SkyRasterSubRaster},

    /* Finding about a raster type */
    {rwSTANDARDIMAGEFINDRASTERFORMAT, _rwSkyImageFindRasterFormat},

    /* Texture operations */
    {rwSTANDARDTEXTURESETRASTER, SkyTextureSetRaster},

    /* Locking and releasing */
    {rwSTANDARDRASTERLOCK, SkyRasterLock},
    {rwSTANDARDRASTERUNLOCK, SkyRasterUnlock},
    {rwSTANDARDRASTERLOCKPALETTE, SkyRasterLockPalette},
    {rwSTANDARDRASTERUNLOCKPALETTE, SkyRasterUnlockPalette},

    /* Raster operations */
    {rwSTANDARDRASTERCLEAR, _rwSkyRasterClear},
    {rwSTANDARDRASTERCLEARRECT, _rwSkyRasterClearRect},

    /* Rendering rasters */
    {rwSTANDARDRASTERRENDER, _rwSkyRasterRender},
    {rwSTANDARDRASTERRENDERSCALED, _rwSkyRasterRenderScaled},
    {rwSTANDARDRASTERRENDERFAST, _rwSkyRasterRenderFast},

    /* Setting a raster as the rendering context */
    {rwSTANDARDSETRASTERCONTEXT, _rwSkyRasterSetContext},

    /* Hints */
    {rwSTANDARDHINTRENDERF2B, SkyHintRenderFront2Back},

    /* Native texture serialisation */
    {rwSTANDARDNATIVETEXTUREGETSIZE, SkyNativeTextureGetSize},
    {rwSTANDARDNATIVETEXTUREWRITE, SkyNativeTextureWrite},
    {rwSTANDARDNATIVETEXTUREREAD, SkyNativeTextureRead},

    /* Mip levels */
    {rwSTANDARDRASTERGETMIPLEVELS, SkyRasterGetMipLevels}
};

/* The Sky driver's device (_rwDeviceGetHandle's; GTA III's name, where it is that function's static) */
RwDevice dGSkyDevice = {
    1.0f,              /* gammaCorrection */
    SkySystem,         /* fpSystem */
    65535.0f,          /* zBufferNear */
    0.0f,              /* zBufferFar */
    SkyRenderStateSet, /* fpRenderStateSet */
    SkyRenderStateGet, /* fpRenderStateGet */
    NULL,              /* the Im2D and Im3D functions, set when the device starts */
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL
};

const RwUInt32 *skyDefaultVifPrograms[32] = {
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0,
    vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0, vu_005A31B0
};

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/sky2/basky.c#2 $";
/* a GS page's width and height in pixels, by depth less one (names invented) */
const RwUInt32 skyPageWidths[32] = {128, 128, 128, 128, 128, 128, 128, 128, 64, 64, 64, 64, 64, 64, 64, 64,
                                    64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
const RwUInt32 skyPageHeights[32] = {128, 128, 128, 128, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
                                     32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32};

/* The GS's block numbers within a page, by 256-word step, for each upload format (the PSMCT32/24, PSMCT16, PSMCT16S,
 * PSMT8 and PSMT4 arrangements) and the page size for each raster depth. Names invented */
/* the block offsets of a mipmap level in its page, by the block it starts in (names invented) */
const RwUInt32 skyBlockOffsetsPSMCT32[8] = {0, 2, 2, 8, 8, 10, 10, 32};
const RwUInt32 skyBlockOffsetsPSMCT16[8] = {0, 1, 4, 5, 16, 17, 20, 21};
const RwUInt32 skyBlockOffsetsPSMCT16S[8] = {0, 1, 8, 9, 4, 5, 12, 13};
const RwUInt32 skyBlockOffsetsPSMT8[8] = {0, 2, 2, 8, 8, 10, 10, 32};
const RwUInt32 skyBlockOffsetsPSMT4[8] = {0, 1, 4, 5, 16, 17, 20, 21};
void *skyMemoryFunctions; /* the memory functions the device was registered with */

RwInt32 skyRasterExt;

RwInt32 skyCameraExt; /* the camera plugin's offset */
RwRaster *skyTextureRaster;
RwBool skyAlphaTex;
RwBool skyVertexAlpha;
RwInt32 skyCullMode;
RwUInt32 skyCameraUpdateCount;

SkyFogPacket *skyFogTable; /* the fog table in use */
RwInt32 skyVideoModeIndex; /* the video mode asked for, -1 for the default */
RwInt32 skyCameraRasterFormat; /* the camera rasters' default format */

RwBool skyDeviceStarted;
RwUInt32 skyDither;
RwInt32 skyTextureExt;
RwUInt32 skyTexCacheBase;
const RwVideoMode *skyCurrentVideoMode = NULL;
RwInt32 skyTexCacheOpened = 0;
RwInt32 skyDeviceStopped = 1;
RwBool8 skyAllowLargeCameraRasters = FALSE; /* camera rasters may be larger than the display */
RwInt32 skyReadingOldNativeTexture = 0; /* set while creating the raster of a version 0 or 1 stream */

/* The variables only the device's own functions further down use */
long skyRenderTime = 0;
RwBool skyRenderTimeInProgress = FALSE;
RwInt32 skyGraphicsSuspended = 0;

u_long skyZbuf_1 = 0; /* the GS ZBUF_1 shadow */

long skyFrame_1 = 0; /* the GS FRAME_1 register shadow (skyblit.c) */
u_long skyTest_1 = 0;
u_long skyXyoffset_1 = 0; /* XYOFFSET_1 */
u_long skyFogcol = 0; /* and FOGCOL's */
u_long skyClamp_1 = 0;
u_long skyTex1_1 = 0;
/* The GS ALPHA_1 and TEST_1 shadows (the game's pipelines read them too) and the mipmap level count */
long skyAlpha_1 = 0;
RwRaster *skyDisplayBufferRaster = NULL;
RwRaster *skyGalleryRaster = NULL;
u_long skyPrim_State = 8;
RwInt32 skySrcBlend = 2;
/* the destination and source blends (skyBlendStates's row and column) */
RwInt32 skyDestBlend = 3;
RwInt32 skyMaxMipLevels = 7;
RwInt32 skyFrameBit = 0;
u_long skyXOffset = 0; /* the display's XYOFFSET x and y */
u_long skyYOffset = 0;
RwUInt32 skyDefaultMipmapKL = 0xFC0; /* the mipmap K and L */
RwInt32 skyZBufferDepth = 16; /* the Z buffer's depth */

RwInt32 skyFrameBufferWidth = 0; /* the display width an interlaced mode keeps (name invented) */
/* two words after it that nothing refers to (names invented) */
RwInt32 skyReserved0 = 0;
RwInt32 skyReserved1 = 0;
RwBool skyTexCacheRestoreRequired = FALSE;

/* The device's render state setter (RwDevice's fpRenderStateSet, 0x00600E88; named after the slot): keeps the GS
 * registers' shadows and sends each register changed.
 * The packets' temporaries are the function's, shared by every case: global allocation then gives the GIF tag and each
 * register's value $a1, and the register number and the quadword $a0 (0x0034FF78-0x0034FF88), as they conflict with
 * the packet pointer and the fog colour, held in $v0 and $v1 where they live. The fog colour is worked out in a
 * variable of its own before the packet's statement macro and its shadow stored inside it, after the tag's constants
 * (0x003506CC). The red term is shifted into tmp1, the register number's temporary (both $a0, 0x003506B0 and
 * 0x003506C8), and the green one has its own: with all three in the colour's statement sched1 issues the green `or`
 * ahead of the shift, and a local red term outranks the green one in local-alloc and takes its $v0. SCE_GS_SET_FOGCOL's
 * 64-bit terms give dsll/dsrl. */
RwBool SkyRenderStateSet(RwRenderState state, void *value)
{
    RwUInt32 param = (RwUInt32)value;
    RwUInt128 ltmp;
    u_long tmp, tmp1;

    switch (state)
    {
    case rwRENDERSTATETEXTURERASTER:
    {
        RwRaster *raster = (RwRaster *)value;
        RwBool result = TRUE;

        skyTextureRaster = raster;
        if (raster)
        {
            skyTexCachePrefetchRaster(raster);
            if (skyTexCacheAccessRaster(skyTextureRaster, FALSE))
            {
                skyPrim_State |= 0x10;
                if ((skyTextureRaster->cFormat & 0xF) == (rwRASTERFORMAT888 >> 8))
                    skyAlphaTex = FALSE;
                else
                    skyAlphaTex = TRUE;
            }
            else
            {
                skyAlphaTex = FALSE;
                result = FALSE;
                skyPrim_State &= ~0x10;
                skyTextureRaster = NULL;
            }
        }
        else
        {
            skyAlphaTex = FALSE;
            skyPrim_State &= ~0x10;
        }

        if (skyVertexAlpha || skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;

        if (skyAlphaTex)
        {
            if (!(skyTest_1 & 1))
            {
                skyTest_1 |= 1;
                _rwDMAOpenVIFPkt(0x80000000, 2);
                SKYSENDREGISTER(SCE_GS_TEST_1, skyTest_1);
            }
        }
        else if ((RwBool)(skyTest_1 & 1))
        {
            skyTest_1 &= ~1;
            _rwDMAOpenVIFPkt(0x80000000, 2);
            SKYSENDREGISTER(SCE_GS_TEST_1, skyTest_1);
        }
        return result;
    }

    case rwRENDERSTATETEXTUREADDRESS:
        switch (param)
        {
        case rwTEXTUREADDRESSWRAP:
            skyClamp_1 = 0;
            break;
        case rwTEXTUREADDRESSMIRROR:
            return FALSE;
        case rwTEXTUREADDRESSCLAMP:
            skyClamp_1 = 5;
            break;
        default:
            return FALSE;
        }
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_CLAMP_1, skyClamp_1);
        break;

    case rwRENDERSTATETEXTUREADDRESSU:
        switch (param)
        {
        case rwTEXTUREADDRESSWRAP:
            skyClamp_1 &= ~3;
            break;
        case rwTEXTUREADDRESSMIRROR:
            return FALSE;
        case rwTEXTUREADDRESSCLAMP:
            skyClamp_1 |= 1;
            break;
        default:
            return FALSE;
        }
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_CLAMP_1, skyClamp_1);
        break;

    case rwRENDERSTATETEXTUREADDRESSV:
        switch (param)
        {
        case rwTEXTUREADDRESSWRAP:
            skyClamp_1 &= ~0xC;
            break;
        case rwTEXTUREADDRESSMIRROR:
            return FALSE;
        case rwTEXTUREADDRESSCLAMP:
            skyClamp_1 |= 4;
            break;
        default:
            return FALSE;
        }
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_CLAMP_1, skyClamp_1);
        break;

    case rwRENDERSTATETEXTUREPERSPECTIVE:
        /* always on */
        if (!param)
            return FALSE;
        skyPrim_State &= ~0x100;
        break;

    case rwRENDERSTATEZTESTENABLE:
        if (param)
            skyTest_1 = (skyTest_1 & ~0x70000L) | 0x50000;
        else
            skyTest_1 = (skyTest_1 & ~0x70000L) | 0x30000;
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_TEST_1, skyTest_1);
        break;

    case rwRENDERSTATESHADEMODE:
        if (param == rwSHADEMODEFLAT)
            skyPrim_State &= ~0x8;
        else if (param == rwSHADEMODEGOURAUD)
            skyPrim_State |= 0x8;
        else
            return FALSE;
        break;

    case rwRENDERSTATEZWRITEENABLE:
        if (param)
        {
            /* the Z test stays on (always passing) while Z is written */
            skyZbuf_1 &= ~((u_long)1 << 32);
            if (!(skyTest_1 & 0x10000))
                skyTest_1 = (skyTest_1 & ~0x70000L) | 0x30000;
        }
        else
            skyZbuf_1 |= (u_long)1 << 32;
        _rwDMAOpenVIFPkt(0x80000000, 3);
        MACRO_START
        {
            tmp = SCE_GIF_SET_TAG(2, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp = skyZbuf_1;
            tmp1 = SCE_GS_ZBUF_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp = skyTest_1;
            tmp1 = SCE_GS_TEST_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;

    case rwRENDERSTATETEXTUREFILTER:
        switch (param)
        {
        case rwFILTERNEAREST:
            skyTex1_1 &= ~0x1E0L;
            break;
        case rwFILTERLINEAR:
            skyTex1_1 = (skyTex1_1 & ~0x1E0L) | 0x60;
            break;
        case rwFILTERMIPNEAREST:
            skyTex1_1 = (skyTex1_1 & ~0x1E0L) | 0x80;
            break;
        case rwFILTERMIPLINEAR:
            skyTex1_1 = (skyTex1_1 & ~0x1E0L) | 0x120;
            break;
        case rwFILTERLINEARMIPNEAREST:
            skyTex1_1 = (skyTex1_1 & ~0x1E0L) | 0xC0;
            break;
        case rwFILTERLINEARMIPLINEAR:
            skyTex1_1 = (skyTex1_1 & ~0x1E0L) | 0x160;
            break;
        default:
            return FALSE;
        }
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_TEX1_1, skyTex1_1);
        break;

    case rwRENDERSTATESRCBLEND:
        switch (param)
        {
        case rwBLENDZERO:
            skySrcBlend = 0;
            break;
        case rwBLENDONE:
            skySrcBlend = 1;
            break;
        case rwBLENDSRCALPHA:
            skySrcBlend = 2;
            break;
        case rwBLENDINVSRCALPHA:
            skySrcBlend = 3;
            break;
        case rwBLENDDESTALPHA:
            skySrcBlend = 4;
            break;
        case rwBLENDINVDESTALPHA:
            skySrcBlend = 5;
            break;
        default:
            return FALSE;
        }
        skyAlpha_1 = skyBlendStates[skyDestBlend][skySrcBlend];
        if ((long)skyAlpha_1 < 0)
            return FALSE;
        if (skySrcBlend == 1 && skyDestBlend == skySrcBlend)
            skyAlpha_1 |= 0x8000000000L;
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_ALPHA_1, skyAlpha_1);
        break;

    case rwRENDERSTATEDESTBLEND:
        switch (param)
        {
        case rwBLENDZERO:
            skyDestBlend = 0;
            break;
        case rwBLENDONE:
            skyDestBlend = 1;
            break;
        case rwBLENDSRCALPHA:
            skyDestBlend = 2;
            break;
        case rwBLENDINVSRCALPHA:
            skyDestBlend = 3;
            break;
        case rwBLENDDESTALPHA:
            skyDestBlend = 4;
            break;
        case rwBLENDINVDESTALPHA:
            skyDestBlend = 5;
            break;
        default:
            return FALSE;
        }
        skyAlpha_1 = skyBlendStates[skyDestBlend][skySrcBlend];
        if ((long)skyAlpha_1 < 0)
            return FALSE;
        if (skySrcBlend == 1 && skyDestBlend == skySrcBlend)
            skyAlpha_1 |= 0x8000000000L;
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_ALPHA_1, skyAlpha_1);
        break;

    case rwRENDERSTATEVERTEXALPHAENABLE:
        skyVertexAlpha = (param != 0);
        if (skyVertexAlpha || skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;
        break;

    case rwRENDERSTATEFOGENABLE:
        if (param)
        {
            skyPrim_State |= 0x20;
            skyTransType |= 1;
        }
        else
        {
            skyPrim_State &= ~0x20;
            skyTransType &= ~1;
        }
        break;

    case rwRENDERSTATEFOGCOLOR:
    {
        u_long col, green;

        _rwDMAOpenVIFPkt(0x80000000, 2);
        /* RwRGBA's red and blue swapped for the GS */
        col = (param >> 16) & 0xFF;
        green = param & 0xFF00;
        tmp1 = (param & 0xFF) << 16;
        col |= green;
        col |= tmp1;
        MACRO_START
        {
            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            skyFogcol = col;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = SCE_GS_FOGCOL;
            MAKE128(ltmp, tmp1, col);
            ADD_TO_PKT(ltmp);
        }
        MACRO_STOP;
        break;
    }

    case rwRENDERSTATEFOGTYPE:
        if (param != rwFOGTYPELINEAR)
            return FALSE;
        skyFogTable = &skyFogTableLinear;
        break;

    case rwRENDERSTATECULLMODE:
        if (param == rwCULLMODECULLNONE)
            skyTransType &= ~0x20;
        else
            skyTransType |= 0x20;
        skyCullMode = param;
        break;

    case rwRENDERSTATEALPHATESTFUNCTION:
        switch (param)
        {
        case rwALPHATESTFUNCTIONNEVER:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0x1;
            break;
        case rwALPHATESTFUNCTIONLESS:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0x5;
            break;
        case rwALPHATESTFUNCTIONEQUAL:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0x9;
            break;
        case rwALPHATESTFUNCTIONLESSEQUAL:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0x7;
            break;
        case rwALPHATESTFUNCTIONGREATER:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0xD;
            break;
        case rwALPHATESTFUNCTIONNOTEQUAL:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0xF;
            break;
        case rwALPHATESTFUNCTIONGREATEREQUAL:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0xB;
            break;
        case rwALPHATESTFUNCTIONALWAYS:
            skyTest_1 = (skyTest_1 & ~0xFL) | 0x2;
            break;
        default:
            return FALSE;
        }
        /* a failing pixel isn't drawn */
        if ((RwBool)(skyTest_1 & 1))
            skyTest_1 &= ~0x3000L;
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_TEST_1, skyTest_1);
        break;

    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        skyTest_1 = (skyTest_1 & ~0xFF0L) | ((RwInt32)((RwReal)(RwInt32)param * 0.50196123f) << 4);
        _rwDMAOpenVIFPkt(0x80000000, 2);
        SKYSENDREGISTER(SCE_GS_TEST_1, skyTest_1);
        break;

    default:
        return FALSE;
    }

    return TRUE;
}

/* The device's render state getter (RwDevice's fpRenderStateGet, 0x00600E8C; named after the slot): reads each state back from the GS registers'
 * shadows. The blend states' ALPHA_1 test is one condition, so each mismatch branches straight to the return FALSE
 * (0x00350AB0) */
RwBool SkyRenderStateGet(RwRenderState state, void *value)
{
    switch (state)
    {
    case rwRENDERSTATETEXTURERASTER:
        *(RwRaster **)value = (skyTextureRaster == (RwRaster *)-1) ? NULL : skyTextureRaster;
        break;
    case rwRENDERSTATETEXTUREADDRESS:
        if ((skyClamp_1 & 0x3) == (skyClamp_1 & 0xC))
        {
            if (skyClamp_1 & 0x3)
                *(RwTextureAddressMode *)value = rwTEXTUREADDRESSCLAMP;
            else
                *(RwTextureAddressMode *)value = rwTEXTUREADDRESSWRAP;
        }
        else
            *(RwTextureAddressMode *)value = rwTEXTUREADDRESSNATEXTUREADDRESS;
        break;
    case rwRENDERSTATETEXTUREADDRESSU:
        if (skyClamp_1 & 0x3)
            *(RwTextureAddressMode *)value = rwTEXTUREADDRESSCLAMP;
        else
            *(RwTextureAddressMode *)value = rwTEXTUREADDRESSWRAP;
        break;
    case rwRENDERSTATETEXTUREADDRESSV:
        if (skyClamp_1 & 0xC)
            *(RwTextureAddressMode *)value = rwTEXTUREADDRESSCLAMP;
        else
            *(RwTextureAddressMode *)value = rwTEXTUREADDRESSWRAP;
        break;
    case rwRENDERSTATETEXTUREPERSPECTIVE:
        if (skyPrim_State & 0x100)
            *(RwBool *)value = FALSE;
        else
            *(RwBool *)value = TRUE;
        break;
    case rwRENDERSTATEZTESTENABLE:
        *(RwBool *)value = (skyTest_1 & 0x60000) == 0x40000;
        break;
    case rwRENDERSTATESHADEMODE:
        *(RwShadeMode *)value = (skyPrim_State & 0x8) ? rwSHADEMODEGOURAUD : rwSHADEMODEFLAT;
        break;
    case rwRENDERSTATEZWRITEENABLE:
        *(RwBool *)value = !((RwInt32)(skyZbuf_1 >> 32) & 1);
        break;
    case rwRENDERSTATETEXTUREFILTER:
        switch ((long)skyTex1_1 & 0x1E0)
        {
        case 0x000:
            *(RwTextureFilterMode *)value = rwFILTERNEAREST;
            break;
        case 0x060:
            *(RwTextureFilterMode *)value = rwFILTERLINEAR;
            break;
        case 0x080:
            *(RwTextureFilterMode *)value = rwFILTERMIPNEAREST;
            break;
        case 0x120:
            *(RwTextureFilterMode *)value = rwFILTERMIPLINEAR;
            break;
        case 0x0C0:
            *(RwTextureFilterMode *)value = rwFILTERLINEARMIPNEAREST;
            break;
        case 0x160:
            *(RwTextureFilterMode *)value = rwFILTERLINEARMIPLINEAR;
            break;
        default:
            return FALSE;
        }
        break;
    case rwRENDERSTATESRCBLEND:
    {
        RwInt32 alpha;

        if ((long)skyAlpha_1 < 0)
            return FALSE;
        alpha = skyBlendStates[skyDestBlend][skySrcBlend];
        if ((skySrcBlend == 1 && skyDestBlend == skySrcBlend) ? skyAlpha_1 != (alpha | 0x8000000000L)
                                                           : skyAlpha_1 != alpha)
            return FALSE;
        switch (skySrcBlend)
        {
        case 0:
            *(RwBlendFunction *)value = rwBLENDZERO;
            break;
        case 1:
            *(RwBlendFunction *)value = rwBLENDONE;
            break;
        case 2:
            *(RwBlendFunction *)value = rwBLENDSRCALPHA;
            break;
        case 3:
            *(RwBlendFunction *)value = rwBLENDINVSRCALPHA;
            break;
        case 4:
            *(RwBlendFunction *)value = rwBLENDDESTALPHA;
            break;
        case 5:
            *(RwBlendFunction *)value = rwBLENDINVDESTALPHA;
            break;
        default:
            return FALSE;
        }
        break;
    }
    case rwRENDERSTATEDESTBLEND:
    {
        RwInt32 alpha;

        if ((long)skyAlpha_1 < 0)
            return FALSE;
        alpha = skyBlendStates[skyDestBlend][skySrcBlend];
        if ((skySrcBlend == 1 && skyDestBlend == skySrcBlend) ? skyAlpha_1 != (alpha | 0x8000000000L)
                                                           : skyAlpha_1 != alpha)
            return FALSE;
        switch (skyDestBlend)
        {
        case 0:
            *(RwBlendFunction *)value = rwBLENDZERO;
            break;
        case 1:
            *(RwBlendFunction *)value = rwBLENDONE;
            break;
        case 2:
            *(RwBlendFunction *)value = rwBLENDSRCALPHA;
            break;
        case 3:
            *(RwBlendFunction *)value = rwBLENDINVSRCALPHA;
            break;
        case 4:
            *(RwBlendFunction *)value = rwBLENDDESTALPHA;
            break;
        case 5:
            *(RwBlendFunction *)value = rwBLENDINVDESTALPHA;
            break;
        default:
            return FALSE;
        }
        break;
    }
    case rwRENDERSTATEVERTEXALPHAENABLE:
        *(RwBool *)value = skyVertexAlpha;
        break;
    case rwRENDERSTATEFOGENABLE:
        *(RwBool *)value = (RwInt32)(skyPrim_State >> 5) & 1;
        break;
    case rwRENDERSTATEFOGCOLOR:
        *(RwInt32 *)value = ((skyFogcol & 0xFF) << 16) | (skyFogcol & 0xFF00) | ((skyFogcol >> 16) & 0xFF) |
                            0xFF000000;
        break;
    case rwRENDERSTATEFOGTYPE:
        if (skyFogTable == &skyFogTableLinear)
            *(RwFogType *)value = rwFOGTYPELINEAR;
        else if (skyFogTable == &skyFogTableExp)
            *(RwFogType *)value = rwFOGTYPEEXPONENTIAL;
        else if (skyFogTable == &skyFogTableExp2)
            *(RwFogType *)value = rwFOGTYPEEXPONENTIAL2;
        else
            *(RwFogType *)value = rwFOGTYPENAFOGTYPE;
        break;
    case rwRENDERSTATECULLMODE:
        *(RwCullMode *)value = skyCullMode;
        break;
    case rwRENDERSTATEALPHATESTFUNCTION:
        if (!(skyTest_1 & 0x1))
            *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONALWAYS;
        else
        {
            switch (skyTest_1 & 0x300E)
            {
            case 0x0:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONNEVER;
                break;
            case 0x2:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONALWAYS;
                break;
            case 0x4:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONLESS;
                break;
            case 0x6:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONLESSEQUAL;
                break;
            case 0x8:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONEQUAL;
                break;
            case 0xA:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONGREATEREQUAL;
                break;
            case 0xC:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONGREATER;
                break;
            case 0xD: /* sic: NOTEQUAL is 0xE (0x00350C3C's table) */
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONNOTEQUAL;
                break;
            default:
                *(RwAlphaTestFunction *)value = rwALPHATESTFUNCTIONNAALPHATESTFUNCTION;
                break;
            }
        }
        break;
    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        /* 1 / 0.50196123, the setter's scale (0x00663238) */
        *(RwInt32 *)value = (RwInt32)((RwReal)(long)((skyTest_1 & 0xFF0) >> 4) * 1.9921883f);
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

/* The packet cases and the mipmap count return FALSE after their `if (ok) { ... break; }`, so each of those return
 * blocks follows a barrier: jump2's cross-jumping (jump.c's find_cross_jump, minimum 2) can then fold them into
 * another copy but never fold another copy into them, and the device test's return, after its conditional jump, is the
 * one kept in place (0x00350D44, a bnez over it with an empty slot) with the others sent there. With
 * `if (!ok) return FALSE;` everywhere every copy is a jump-around and gcc keeps the last. As in SkyRenderStateSet the
 * quadword and the tag are the function's (the game has them in $a2 and $a0 in every case) and the register numbers
 * are written into the packets as constants (each in a register of its own, 0x00350D5C, 0x00350E2C, 0x00350E88); the
 * dither value is set before its shadow (0x00350D84).
 * The GIF tag's register number (A+D) goes through tmp1, as SKYSENDREGISTER's does: assigned in three places it is
 * a global pseudo, so the packet pointer, coloured first by local-alloc, doesn't avoid its register and both take
 * $v0 (0x00350D5C-0x00350D70). The cases' packets are written in plain code, not in a statement macro: the macro's
 * loop depth raises the weight of the shadow values' references, and in the alpha cases local-alloc then coloured
 * them before the packet pointer (ALPHA_1's chain 64000 to the pointer's 36000), which lost its $v0 (0x00350E14,
 * 0x00350E74), so the three GIF cases' last ADD_TO_PKT wasn't cross-jumped into one tail (0x00350EA8). */
RwBool SetSkyRenderState(RwInt32 state, void *value)
{
    RwUInt128 ltmp;
    u_long tmp;
    u_long tmp1;

    switch (state)
    {
    case skyRENDERSTATEDITHER:
        if (!skyDeviceStarted)
            return FALSE;
        if (_rwDMAOpenVIFPkt(0x80000000, 2))
        {
            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            if (!value)
            {
                tmp = 0;
                skyDither = 0;
            }
            else if ((RwUInt32)value == 0x55555555)
            {
                tmp = 0x1212303012123030L;
                skyDither = (RwUInt32)value;
            }
            else
            {
                tmp = 0x6071243571603524L;
                skyDither = 1;
            }
            MAKE128(ltmp, SCE_GS_DIMX, tmp);
            ADD_TO_PKT(ltmp);
            break;
        }
        return FALSE;
    case skyRENDERSTATEALPHABLEND:
        if (_rwDMAOpenVIFPkt(0x80000000, 2))
        {
            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            skyAlpha_1 = ((RwUInt32)value & 0xFF) | ((u_long)((RwUInt32)value & 0xFF000000) << 8);
            MAKE128(ltmp, SCE_GS_ALPHA_1, skyAlpha_1);
            ADD_TO_PKT(ltmp);
            break;
        }
        return FALSE;
    case skyRENDERSTATEALPHATEST:
        if (_rwDMAOpenVIFPkt(0x80000000, 2))
        {
            tmp = SCE_GIF_SET_TAG(1, 1, 0, 0, 0, 1);
            tmp1 = SCE_GIF_PACKED_AD;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            skyTest_1 = (skyTest_1 & ~0xFFFFL) | ((RwUInt32)value & 0xFFFF);
            MAKE128(ltmp, SCE_GS_TEST_1, skyTest_1);
            ADD_TO_PKT(ltmp);
            break;
        }
        return FALSE;
    case skyRENDERSTATEFOGDISTANCE:
        skyFogDistanceIsFarPlane = FALSE;
        skyFogDistance = *(RwReal *)value;
        break;
    case skyRENDERSTATEMIPMAPLEVELS:
    {
        RwInt32 levels = *(RwInt32 *)value;

        if (levels >= 1 && levels <= 7)
        {
            skyMaxMipLevels = levels;
            break;
        }
        return FALSE;
    }
    default:
        return FALSE;
    }

    return TRUE;
}

/* rwSTANDARDCAMERABEGINUPDATE (the standards table's slot 1, 0x00600D98; named after it as SkyCameraEndUpdate): sets the GS up for the camera's raster (FRAME, XYOFFSET, SCISSOR,
 * TEST and DTHE for both contexts), then works out the camera's frustum widened to the guard band.
 * The near and far planes are copied through cameraIn, which the game keeps next to camera (in $s3, 0x003514C0); their
 * block moves start at $a0 because DI()'s reload took $v1 last (0x003510D4). */
RwBool SkyCameraBeginUpdate(void *out, void *cameraIn, RwInt32 flags)
{
    RwCamera *camera = (RwCamera *)cameraIn;
    SkyCameraExt *cameraExt = (SkyCameraExt *)((RwUInt8 *)camera + skyCameraExt);
    RwV3d vUp, vRight, vSum, vDiff;
    RwV3d vTmp, vTmp2;
    RwUInt128 ltmp;
    u_long tmp, tmp1;

    if (RwCameraGetRaster(camera)->width > skyCurrentVideoMode->width ||
        RwCameraGetRaster(camera)->height > skyCurrentVideoMode->height)
    {
        SKYRWERROR(E_RW_INVRASTERSIZE);
        return FALSE;
    }

    _rwDMAWaitQueue();

    if (!skyRenderTimeInProgress)
        skyRenderTimeInProgress = TRUE;

    if ((RwCameraGetRaster(camera)->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        SkyRasterExt *ext = RASTEREXTFROMRASTER(RwCameraGetRaster(camera)->parent);

        if (!ext->cacheLocked)
            return FALSE;
        /* the texture's TBP0, TBW and PSM as FRAME_1's FBP, FBW and PSM */
        skyFrame_1 = ((ext->lsb >> 5) & 0x1FF) | ((ext->lsb << 2) & 0x3F0000) | ((ext->lsb << 4) & 0x3F000000);
    }
    else if (skyFrameBit & 1)
        skyFrame_1 = *(u_long *)&skyDBuffDc.dBuff.draw01.frame1;
    else
        skyFrame_1 = *(u_long *)&skyDBuffDc.dBuff.draw11.frame1;

    if (skyTexCacheRestoreRequired)
    {
        skyTexCacheRestoreRaster();
        skyTexCacheRestoreRequired = FALSE;
    }

    _rwDMAOpenVIFPkt(0x80000000, 9);

    tmp = SCE_GIF_SET_TAG(9, 1, 0, 0, 0, 1);
    tmp1 = SCE_GIF_PACKED_AD;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    if ((RwCameraGetRaster(camera)->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        /* the texture's middle at the GS's */
        skyXyoffset_1 = ((2048 - ((long)RwCameraGetRaster(camera)->parent->width >> 1)) << 4) |
                     ((2048 - ((long)RwCameraGetRaster(camera)->parent->height >> 1)) << 36);
    }
    else
    {
        u_long xyOffset = (skyXOffset << 4) | (skyYOffset << 36);

        if (_rwDMAFieldMode)
        {
            u_long field;

            DI();
            field = _rwDMAFieldShown ^ (_rwDMAFlipsQueued & 1) ^ _rwDMAFlipPending;
            EI();
            xyOffset |= field << 35;
        }
        skyXyoffset_1 = xyOffset;
    }

    tmp1 = SCE_GS_XYOFFSET_1;
    MAKE128(ltmp, tmp1, skyXyoffset_1);
    ADD_TO_PKT(ltmp);
    tmp1 = SCE_GS_XYOFFSET_2;
    MAKE128(ltmp, tmp1, skyXyoffset_1);
    ADD_TO_PKT(ltmp);

    tmp = (RwCameraGetRaster(camera)->nOffsetX & 0x7FF) |
          ((RwCameraGetRaster(camera)->width + RwCameraGetRaster(camera)->nOffsetX - 1) << 16) |
          ((u_long)(RwCameraGetRaster(camera)->nOffsetY & 0x7FF) << 32) |
          (((u_long)(RwCameraGetRaster(camera)->height + RwCameraGetRaster(camera)->nOffsetY) - 1) << 48);
    tmp1 = SCE_GS_SCISSOR_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp1 = SCE_GS_SCISSOR_2;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    tmp1 = SCE_GS_TEST_1;
    MAKE128(ltmp, tmp1, skyTest_1);
    ADD_TO_PKT(ltmp);
    tmp1 = SCE_GS_TEST_2;
    MAKE128(ltmp, tmp1, skyTest_1);
    ADD_TO_PKT(ltmp);

    /* dithered below 24 bits */
    tmp1 = SCE_GS_DTHE;
    MAKE128(ltmp, tmp1, (RwUInt32)RwCameraGetRaster(camera)->depth < 24);
    ADD_TO_PKT(ltmp);

    tmp = skyFrame_1;
    tmp1 = SCE_GS_FRAME_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp1 = SCE_GS_FRAME_2;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    skyVU1CameraSetup(camera);

    /* The frustum widened to the guard band: the corners pushed out along the view window's sides by the share of the
     * guard band outside the raster, then the side planes through them */
    {
        RwReal xScale, yScale;
        RwV3d *frustumVerts = cameraExt->frustumCorners;
        RwFrustumPlane *frustumPlanes = cameraExt->frustumPlanes;

        yScale = ((SKYGUARDBANDHALFSIZE - (RwReal)(RwCameraGetRaster(camera)->height >> 1)) /
                      (RwReal)(RwCameraGetRaster(camera)->height >> 1) -
                  1.0f) *
                 0.5f;
        xScale = ((SKYGUARDBANDHALFSIZE - (RwReal)(RwCameraGetRaster(camera)->width >> 1)) /
                      (RwReal)(RwCameraGetRaster(camera)->width >> 1) -
                  1.0f) *
                 0.5f;

        RwV3dSub(&vUp, &camera->frustumCorners[1], &camera->frustumCorners[2]);
        RwV3dSub(&vRight, &camera->frustumCorners[3], &camera->frustumCorners[2]);
        RwV3dScale(&vUp, &vUp, yScale);
        RwV3dScale(&vRight, &vRight, xScale);
        RwV3dAdd(&vSum, &vUp, &vRight);
        RwV3dSub(&vDiff, &vUp, &vRight);
        RwV3dAdd(&frustumVerts[0], &camera->frustumCorners[0], &vSum);
        RwV3dAdd(&frustumVerts[1], &camera->frustumCorners[1], &vDiff);
        RwV3dSub(&frustumVerts[2], &camera->frustumCorners[2], &vSum);
        RwV3dSub(&frustumVerts[3], &camera->frustumCorners[3], &vDiff);

        RwV3dSub(&vUp, &camera->frustumCorners[5], &camera->frustumCorners[6]);
        RwV3dSub(&vRight, &camera->frustumCorners[7], &camera->frustumCorners[6]);
        RwV3dScale(&vUp, &vUp, yScale);
        RwV3dScale(&vRight, &vRight, xScale);
        RwV3dAdd(&vSum, &vUp, &vRight);
        RwV3dSub(&vDiff, &vUp, &vRight);
        RwV3dAdd(&frustumVerts[4], &camera->frustumCorners[4], &vSum);
        RwV3dAdd(&frustumVerts[5], &camera->frustumCorners[5], &vDiff);
        RwV3dSub(&frustumVerts[6], &camera->frustumCorners[6], &vSum);
        RwV3dSub(&frustumVerts[7], &camera->frustumCorners[7], &vDiff);

        /* the near and far planes stay the camera's */
        frustumPlanes[0] = ((RwCamera *)cameraIn)->frustumPlanes[0];
        frustumPlanes[1] = ((RwCamera *)cameraIn)->frustumPlanes[1];

        RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
        RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
        RwV3dCrossProduct(&frustumPlanes[2].plane.normal, &vTmp, &vTmp2);
        _rwV3dNormalize(&frustumPlanes[2].plane.normal, &frustumPlanes[2].plane.normal);
        frustumPlanes[2].plane.distance = RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[2].plane.normal);
        SkyFrustumPlaneSetClosest(&frustumPlanes[2]);

        RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
        RwV3dCrossProduct(&frustumPlanes[3].plane.normal, &vTmp2, &vTmp);
        _rwV3dNormalize(&frustumPlanes[3].plane.normal, &frustumPlanes[3].plane.normal);
        frustumPlanes[3].plane.distance = RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[3].plane.normal);
        SkyFrustumPlaneSetClosest(&frustumPlanes[3]);

        RwV3dSub(&vTmp, &frustumVerts[3], &frustumVerts[7]);
        RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[7]);
        RwV3dCrossProduct(&frustumPlanes[4].plane.normal, &vTmp, &vTmp2);
        _rwV3dNormalize(&frustumPlanes[4].plane.normal, &frustumPlanes[4].plane.normal);
        frustumPlanes[4].plane.distance = RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[4].plane.normal);
        SkyFrustumPlaneSetClosest(&frustumPlanes[4]);

        RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[7]);
        RwV3dCrossProduct(&frustumPlanes[5].plane.normal, &vTmp2, &vTmp);
        _rwV3dNormalize(&frustumPlanes[5].plane.normal, &frustumPlanes[5].plane.normal);
        frustumPlanes[5].plane.distance = RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[5].plane.normal);
        SkyFrustumPlaneSetClosest(&frustumPlanes[5]);
    }

    skyCameraViewMatrix = camera->viewMatrix;
    skyCameraUpdateCount++;

    return TRUE;
}

/* rwSTANDARDCAMERACLEAR (the standards table's slot 21, 0x00600DA8; named after it): draws the camera's raster over in 32 pixel wide sprites, colour and depth as
 * the clear mode asks; a camera texture is drawn into through its texture's place in GS memory, which it needs to be
 * locked in the texture cache for. The strips are the 32 pixel columns the raster touches. */
RwBool SkyCameraClear(void *cameraIn, void *colour, RwInt32 clearMode)
{
    RwCamera *camera = (RwCamera *)cameraIn;
    RwInt32 numStrips;
    RwInt32 x;
    RwUInt128 ltmp;
    u_long tmp, tmp1;

    _rwDMAWaitQueue();

    if ((RwCameraGetRaster(camera)->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        SkyRasterExt *ext = RASTEREXTFROMRASTER(RwCameraGetRaster(camera)->parent);

        if (!ext->cacheLocked)
            return FALSE;
        /* the texture's TBP0, TBW and PSM as FRAME_1's FBP, FBW and PSM */
        skyFrame_1 = ((ext->lsb >> 5) & 0x1FF) | ((ext->lsb << 2) & 0x3F0000) | ((ext->lsb << 4) & 0x3F000000);
    }
    else if (skyFrameBit & 1)
        skyFrame_1 = *(u_long *)&skyDBuffDc.dBuff.draw01.frame1;
    else
        skyFrame_1 = *(u_long *)&skyDBuffDc.dBuff.draw11.frame1;

    numStrips = (((RwCameraGetRaster(camera)->width + RwCameraGetRaster(camera)->nOffsetX + 31) & ~31) -
                 (RwCameraGetRaster(camera)->nOffsetX & ~31)) >>
                5;
    _rwDMAOpenVIFPkt(0x80000000, numStrips * 3 + 11);

    /* TODO(#1499): the game adds the strip count three times in 64 bits (0x003519FC); "numStrips * 3 + 10" gives a
     * shift and a 32 bit add */
    tmp = SCE_GIF_SET_TAG((u_long)numStrips + 10 + numStrips + numStrips, 1, 0, 0, 0, 1);
    tmp1 = SCE_GIF_PACKED_AD;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    if (clearMode & rwCAMERACLEARIMAGE)
    {
        tmp = (RwUInt32)skyFrame_1;
        tmp1 = SCE_GS_FRAME_1;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }
    else
    {
        tmp = skyFrame_1;
        tmp |= ((u_long)0xFFFFFFFF << 32);
        tmp1 = SCE_GS_FRAME_1;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    tmp = skyZbuf_1;
    if (clearMode & rwCAMERACLEARZ)
    {
        tmp &= ~((u_long)1 << 32);
        tmp1 = SCE_GS_ZBUF_1;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }
    else
    {
        tmp |= ((u_long)1 << 32);
        tmp1 = SCE_GS_ZBUF_1;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    tmp = skyTest_1;
    tmp &= ~0x54001L;
    tmp |= 0x30000;
    tmp1 = SCE_GS_TEST_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp = 0;
    tmp1 = SCE_GS_XYOFFSET_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp = 0x7FFF00007FFF0000L;
    tmp1 = SCE_GS_SCISSOR_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp = SCE_GS_PRIM_SPRITE;
    tmp1 = SCE_GS_PRIM;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    for (x = RwCameraGetRaster(camera)->nOffsetX;
         x < RwCameraGetRaster(camera)->width + RwCameraGetRaster(camera)->nOffsetX; x = (x + 32) & ~31)
    {
        RwInt32 x1;

        tmp = (RwCameraGetRaster(camera)->nOffsetY << 20) | (x << 4);
        tmp1 = SCE_GS_XYZ2;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        if (clearMode & rwCAMERACLEARIMAGE)
        {
            const RwRGBA *rgba = (const RwRGBA *)colour;

            tmp = (RwUInt32)(((RwInt32)(rgba->alpha * 0.502f) << 24) | (rgba->blue << 16) | (rgba->green << 8) |
                             rgba->red);
        }
        else
            tmp = 0;
        tmp1 = SCE_GS_RGBAQ;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        x1 = (RwCameraGetRaster(camera)->width + RwCameraGetRaster(camera)->nOffsetX < x + 32)
                 ? RwCameraGetRaster(camera)->width + RwCameraGetRaster(camera)->nOffsetX
                 : x + 32;
        tmp = ((RwCameraGetRaster(camera)->height + RwCameraGetRaster(camera)->nOffsetY) << 20) | (x1 << 4);
        tmp1 = SCE_GS_XYZ2;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    tmp = skyFrame_1;
    tmp1 = SCE_GS_FRAME_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp = skyZbuf_1;
    tmp1 = SCE_GS_ZBUF_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    {
        u_long xyOffset = skyXyoffset_1 & ~((u_long)1 << 35);

        if (_rwDMAFieldMode)
        {
            u_long field;

            DI();
            field = _rwDMAFieldShown ^ (_rwDMAFlipsQueued & 1) ^ _rwDMAFlipPending;
            EI();
            xyOffset |= field << 35;
        }
        tmp = xyOffset;
    }
    tmp1 = SCE_GS_XYOFFSET_1;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);
    tmp1 = SCE_GS_XYOFFSET_2;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_PKT(ltmp);

    return TRUE;
}

/* Checks a raster's type, depth and format and fills in the defaults (GTA III's name; SkyRasterCreate's first
 * step) */
RwBool SkyGetRasterFormat(void *unused, RwRaster *raster, RwInt32 flags)
{
    RwInt32 mipmapFlags, format, palFlags;

    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFlags = (RwUInt8)(flags & 0xF8);

    mipmapFlags = flags & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP);
    palFlags = flags & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8);
    format = flags & rwRASTERFORMATPIXELFORMATMASK;

    switch (raster->cType)
    {
    case rwRASTERTYPENORMAL:
        if (palFlags || mipmapFlags)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        /* fall through */
    case rwRASTERTYPECAMERATEXTURE:
        if (palFlags)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        /* fall through */
    case rwRASTERTYPETEXTURE:
        if (!format)
        {
            switch (raster->depth)
            {
            case 4:
                format = rwRASTERFORMAT1555;
                palFlags = rwRASTERFORMATPAL4;
                break;
            case 8:
                format = rwRASTERFORMAT1555;
                palFlags = rwRASTERFORMATPAL8;
                break;
            case 16:
                format = rwRASTERFORMAT1555;
                break;
            case 24:
                format = rwRASTERFORMAT888;
                break;
            case 32:
                format = rwRASTERFORMAT8888;
                break;
            default:
                format = rwRASTERFORMAT1555;
                break;
            }
        }
        raster->cFormat = (RwUInt8)((format | mipmapFlags | palFlags) >> 8);

        switch (palFlags)
        {
        case 0:
            switch (format)
            {
            case rwRASTERFORMAT1555:
                if (raster->depth && raster->depth != 16)
                {
                    SKYRWERROR(E_RW_INVRASTERDEPTH);
                    return FALSE;
                }
                raster->depth = 16;
                break;
            case rwRASTERFORMAT888:
                if (raster->depth && raster->depth != 24)
                {
                    SKYRWERROR(E_RW_INVRASTERDEPTH);
                    return FALSE;
                }
                raster->depth = 24;
                break;
            case rwRASTERFORMAT8888:
                if (raster->depth && raster->depth != 32)
                {
                    SKYRWERROR(E_RW_INVRASTERDEPTH);
                    return FALSE;
                }
                raster->depth = 32;
                break;
            default:
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
            break;
        case rwRASTERFORMATPAL4:
            if (raster->depth && raster->depth != 4)
            {
                SKYRWERROR(E_RW_INVRASTERDEPTH);
                return FALSE;
            }
            raster->depth = 4;
            if ((format & rwRASTERFORMATPIXELFORMATMASK) != rwRASTERFORMAT1555 &&
                (format & rwRASTERFORMATPIXELFORMATMASK) != rwRASTERFORMAT8888)
            {
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
            break;
        case rwRASTERFORMATPAL8:
            if (raster->depth && raster->depth != 8)
            {
                SKYRWERROR(E_RW_INVRASTERDEPTH);
                return FALSE;
            }
            raster->depth = 8;
            if ((format & rwRASTERFORMATPIXELFORMATMASK) != rwRASTERFORMAT1555 &&
                (format & rwRASTERFORMATPIXELFORMATMASK) != rwRASTERFORMAT8888)
            {
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
            break;
        default:
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        break;

    case rwRASTERTYPECAMERA:
        if (mipmapFlags || palFlags)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        if (raster->depth && raster->depth != skyDisplayMode.frameDepth && raster->depth != skyDisplayMode.displayDepth)
        {
            SKYRWERROR(E_RW_INVRASTERDEPTH);
            return FALSE;
        }
        if (!raster->depth)
            raster->depth = skyCurrentVideoMode->depth;
        if (format && format != skyCameraRasterFormat && format != skyDisplayMode.frameRasterFormat &&
            format != skyDisplayMode.displayRasterFormat)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        if (!format)
            format = skyCameraRasterFormat;
        if (raster->depth == 32)
        {
            if (format != rwRASTERFORMAT8888)
            {
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
        }
        else if (format != rwRASTERFORMAT1555)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        raster->cFormat = (RwUInt8)(format >> 8);
        break;

    default:
        return FALSE;

    /* last: its format falls into the return (0x003522A8) */
    case rwRASTERTYPEZBUFFER:
        if (mipmapFlags || palFlags)
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        if (raster->depth && raster->depth != skyZBufferDepth)
        {
            SKYRWERROR(E_RW_INVRASTERDEPTH);
            return FALSE;
        }
        raster->depth = skyZBufferDepth;
        if (format && ((raster->depth == 16) ? (format != rwRASTERFORMAT16) : (format != rwRASTERFORMAT32)))
        {
            SKYRWERROR(E_RW_INVRASTERFORMAT);
            return FALSE;
        }
        format = (skyZBufferDepth == 16) ? rwRASTERFORMAT16 : rwRASTERFORMAT32;
        raster->cFormat = (RwUInt8)(format >> 8);
        break;
    }

    return TRUE;
}

/* Lays a texture's mip levels out in GS memory (GTA III's name; SkyRasterCreate's only call, 0x00353D94): each
 * level's base block and buffer width (MIPTBP), the texel offset of the levels that share a buffer with the one before,
 * the palette's block and the texture's size in words. Levels too small for a page are packed beside or below the
 * last one, or in the space left beside earlier ones.
 * The palette's block goes through block, as each level's does (the game's clut cases end in their own xori into
 * $v0, the default copies clutBlock, 0x00353518).
 * One i counts all three loops (the game keeps it in caller-saved $t4). The size at the end indexes the last level
 * by numLevels - 1, as the palette's checks do (the game's hoisted numLevels << 3 and numLevels - 1, 0x00353520):
 * with no i << 3 after the offsets loop, the latch's block store is no longer "isolated" for gcse's PRE (lcm.c), so
 * it goes through the PRE copy as the game's does (0x003532B0).
 * A shared level's texel offset is built in two block-local variables and stored after both: an assignment expands
 * its destination first, so `offsets[i] = x | y` keeps &offsets[i] in a call-saved register across the division
 * calls, where the game computes it after them (0x00352F38) and keeps the swizzle terms in $s1-$s4; `(y << 16) | x`
 * gives the or's operand order (0x00352F3C).
 * The small level's copy of the last level's buffer width indexes it by the last level (last + 1 for this one): its
 * block then has no i << 3 when gcse runs (tbw[i - 1] is tbw - 8 + (i << 3) to the front end, pointer_int_sum), so PRE
 * keeps the slot arm's tbp[i] address (bb 39, its label has two uses) instead of deleting it through the copy in
 * tbw[i]'s, and its one PRE pseudo covers only the offsets loop, as the game's ($fp, while numFree keeps $fp across
 * the first loop; with i, it spans both loops and is spilled: gcc-regalloc --game then gets 52 of 53 at best).
 * levelBase and pageRows (4-byte entries, i << 2) take i there as elsewhere; tbw[i] = tbw[i - 1] or tbw[last] in
 * the test, a variable or a pointer for the last width each bring i << 3 back (133-156 lines, 1217-1219 insns).
 * Both block conversions go through one statement macro (SKYGSBLOCK) and one swizzle expression (SKYBLOCKPAGES), as
 * the two copies of the same code: the macro's loop note puts the offsets loop's nine cases one loop deeper for flow,
 * so gcse's PRE copy of i << 3 ($fp) has 35 refs (from 26: 13 mentions, 9 of them in the cases) and the clut's
 * switch gives clutBlock 101, with no instructions of their own (the jump table's label, in .rdata, is the first
 * after the note, so no case label is aligned as a loop's: a note in each case aligns the next case's label, which
 * the game's T8, T4, Z32 and Z16 cases aren't). The swizzle written out whole (no block count variables) keeps
 * blockWidth's divisions, 163 refs, ahead of the PRE copy; the global order is then the game's (clutBlock $s6,
 * blockWidth $s7, the PRE copy $fp, i $t4; gcc-regalloc --game: 54/54), and the offsets loop, the palette and the
 * size match whole. A macro around the format switch at the top also gives blockWidth its refs, but its note keeps
 * the argument stores ahead of the range check (0x00352314).
 * The format switch keeps CT16, CT16S and Z16 cases separate; Z16S shares the default (the original table
 * entry at 0x0064E778 targets 0x003523B8). Grouping all the identical assignments changes gcse's expression table
 * and the order of the first loop's hoisted values. Reload and jump2 fold the separate bodies into the game's two.
 * Within the small level's beside arm, previousBase shares the previous entry's address between the free-slot
 * calculation and the next base. This makes that arm's 8 * i the loop's induction representative, after pageRows:
 * the levelBase starts stay adjacent for cse's copy swap (addiu at 0x0035259C), and the spill store precedes the
 * three following pointer increments (0x00352BF4). Keeping the pointer inside the arm also leaves the slot arm's
 * address available for PRE, so the offsets loop's copy and numFree can share $fp.
 * The small level's buffer width is copied through a pointer to it, set after the levelBase copy: the DEST_REG
 * &tbw[i] is then tbw's representative for combine_givs (the most combined benefit, 142 from 104, the latest on a
 * tie) and comes between the levelBase and pageRows copies, so loop's second pass numbers the givs' registers in the
 * game's order ($s5 before $s6, 0x00352BF8; with the copy through tbw[last], the short level's arm's &tbw[i], insn
 * 956, stays the representative; a pointer set at the arm's top gives levelBase's first). The level placed below
 * the last adds its height when blockHeight is nonzero, the game's movn (0x00352AC8). Its tbp[i] goes through
 * the loop's &tbp[i] giv, $s3, as the game's: no i << 3 for cse to carry into it across the "beside" test's label.
 * The buffer width and base are a block's own around the offsets loop: the game's spill slots (pseudo order) put
 * them after the first loop's hoisted array addresses and pageWidth >> 6 (0xEC-0xF8, then 0x100 and 0x110), which
 * function-scope variables, numbered before any code, can't give. */
void calcOffsets(RwUInt32 width, RwUInt32 height, RwUInt32 psm, u_long *tbp, u_long *tbw,
                                 RwUInt32 *offsets, RwUInt32 *size, RwUInt32 *clut)
{
    RwUInt32 pageWidth, pageHeight, blockWidth, blockHeight;
    RwInt32 pageRows[8];
    RwInt32 levelBase[8];
    RwUInt32 freeX[8];
    RwUInt32 freeHeight[8];
    RwUInt32 freeWidth[8];
    RwUInt32 freeBase[8];
    RwInt32 numLevels, numFree, i;
    RwUInt32 xOffset, yOffset, below;
    RwInt32 clutBlock, block;

    switch (psm)
    {
    case SCE_GS_PSMCT32:
    case SCE_GS_PSMCT24:
    case SCE_GS_PSMT8H:
    case SCE_GS_PSMT4HL:
    case SCE_GS_PSMT4HH:
        blockWidth = 8;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 32;
        break;
    case SCE_GS_PSMT8:
        blockWidth = 16;
        blockHeight = 16;
        pageWidth = 128;
        pageHeight = 64;
        break;
    case SCE_GS_PSMT4:
        blockWidth = 32;
        blockHeight = 16;
        pageWidth = 128;
        pageHeight = 128;
        break;
    case SCE_GS_PSMZ32:
    case SCE_GS_PSMZ24:
        blockWidth = 8;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 32;
        break;
    case SCE_GS_PSMCT16:
        blockWidth = 16;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 64;
        break;
    case SCE_GS_PSMCT16S:
        blockWidth = 16;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 64;
        break;
    case SCE_GS_PSMZ16:
        blockWidth = 16;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 64;
        break;
    case SCE_GS_PSMZ16S:
    default:
        blockWidth = 16;
        blockHeight = 8;
        pageWidth = 64;
        pageHeight = 64;
        break;
    }

    /* Levels down to 8 texels */
    i = (width < height) ? width : height;
    numLevels = 1;
    while (i > 8 && numLevels < skyMaxMipLevels)
    {
        i >>= 1;
        numLevels++;
    }

    tbp[0] = 0;
    tbw[0] = ((width + pageWidth - 1) / pageWidth) * (pageWidth >> 6);
    pageRows[0] = (height + pageHeight - 1) / pageHeight;
    levelBase[0] = 0;
    numFree = 0;
    xOffset = 0;
    yOffset = 0;
    below = 0;

    for (i = 1; i < numLevels; i++)
    {
        if (width >= pageWidth && height >= pageHeight)
        {
            /* A level of whole pages: the next starts behind it, in a buffer of its own */
            tbp[i] = tbp[i - 1] + (width / blockWidth) * (height / blockHeight);
            tbw[i] = (((width >> 1) + pageWidth - 1) / pageWidth) * (pageWidth >> 6);
            pageRows[i] = ((height >> 1) + pageHeight - 1) / pageHeight;
            levelBase[i] = (RwInt32)tbp[i];
            xOffset = 0;
            yOffset = 0;
        }
        else if (width < pageWidth && height >= pageHeight)
        {
            RwUInt32 levelWidth = (width > blockWidth) ? width : blockWidth;

            levelBase[i] = levelBase[i - 1];
            tbw[i] = tbw[i - 1];
            pageRows[i] = pageRows[i - 1];
            if (xOffset + levelWidth < pageWidth)
            {
                freeX[numFree] = xOffset;
                freeHeight[numFree] = (height > blockHeight) ? height : blockHeight;
                freeWidth[numFree] = levelWidth;
                freeBase[numFree] = (RwUInt32)tbp[i - 1] +
                                    ((height + blockHeight - 1) / blockHeight) * (pageWidth / blockWidth);
                numFree++;
                xOffset += levelWidth;
                tbp[i] = tbp[i - 1] + (width + blockWidth - 1) / blockWidth;
            }
            else if (numFree)
            {
                RwInt32 slot = numFree - 1;
                RwUInt32 nextWidth = ((width >> 1) > blockWidth) ? (width >> 1) : blockWidth;

                tbp[i] = freeBase[slot];
                if (nextWidth < freeWidth[slot])
                {
                    freeBase[slot] += ((width >> 1) + blockWidth - 1) / blockWidth;
                    freeWidth[slot] -= nextWidth;
                }
                else
                {
                    RwUInt32 nextHeight = ((height >> 1) > blockHeight) ? (height >> 1) : blockHeight;

                    if (nextHeight < freeHeight[slot])
                    {
                        freeBase[slot] += ((height >> 1) + blockHeight - 1) / blockHeight *
                                          (pageWidth / blockWidth);
                        freeHeight[slot] -= nextHeight;
                    }
                    else
                    {
                        numFree = slot;
                    }
                }
                below = 1;
            }
            else
            {
                yOffset += (height > blockHeight) ? height : blockHeight;
                tbp[i] = tbp[i - 1] + ((height + blockHeight - 1) / blockHeight) * (pageWidth / blockWidth);
            }
        }
        else if (width >= pageWidth && height < pageHeight)
        {
            RwUInt32 levelHeight = (height > blockHeight) ? height : blockHeight;

            levelBase[i] = levelBase[i - 1];
            tbw[i] = tbw[i - 1];
            pageRows[i] = pageRows[i - 1];
            if (yOffset + levelHeight < pageHeight)
            {
                /* Below the last, across the buffer's pages */
                yOffset += levelHeight;
                tbp[i] = tbp[i - 1] + (u_long)(((height + blockHeight - 1) / blockHeight) *
                                               (pageWidth / blockWidth)) * (tbw[i - 1] / (pageWidth >> 6));
            }
            else
            {
                /* Beside it */
                xOffset += (width > blockWidth) ? width : blockWidth;
                tbp[i] = tbp[i - 1] + (width + blockWidth - 1) / blockWidth;
            }
        }
        else
        {
            RwUInt32 levelWidth = (width > blockWidth) ? width : blockWidth;
            /* TODO(#1585): indexing tbw through last keeps i << 3 out of this
             * prologue for gcse's PRE, as in the game; [last + 1] is a stand-in. */
            RwInt32 last = i - 1;
            u_long *levelTbw;

            levelBase[i] = levelBase[i - 1];
            levelTbw = &tbw[last + 1];
            *levelTbw = levelTbw[-1];
            pageRows[i] = pageRows[i - 1];
            if (xOffset + levelWidth < (*levelTbw << 6))
            {
                u_long *previousBase = &tbp[i - 1];

                freeX[numFree] = xOffset;
                freeHeight[numFree] = (height > blockHeight) ? height : blockHeight;
                freeWidth[numFree] = levelWidth;
                freeBase[numFree] = (RwUInt32)*previousBase +
                                    ((height + blockHeight - 1) / blockHeight) * (pageWidth / blockWidth);
                numFree++;
                xOffset += levelWidth;
                tbp[i] = *previousBase + (width + blockWidth - 1) / blockWidth;
            }
            else if (yOffset + ((height > blockHeight) ? height : blockHeight) < pageRows[i] * pageHeight &&
                     !below)
            {
                below = i;
                if (blockHeight)
                    yOffset += height;
                tbp[i] = tbp[i - 1] + ((height + blockHeight - 1) / blockHeight) * (pageWidth / blockWidth);
            }
            else
            {
                RwInt32 slot = numFree - 1;
                RwUInt32 nextWidth = ((width >> 1) > blockWidth) ? (width >> 1) : blockWidth;

                tbp[i] = freeBase[slot];
                if (nextWidth < freeWidth[slot])
                {
                    freeBase[slot] += ((width >> 1) + blockWidth - 1) / blockWidth;
                    freeWidth[slot] -= nextWidth;
                }
                else
                {
                    RwUInt32 nextHeight = ((height >> 1) > blockHeight) ? (height >> 1) : blockHeight;

                    if (nextHeight < freeHeight[slot])
                    {
                        freeBase[slot] += ((height >> 1) + blockHeight - 1) / blockHeight *
                                          (pageWidth / blockWidth);
                        freeHeight[slot] -= nextHeight;
                    }
                    else
                    {
                        numFree = slot;
                    }
                }
            }
        }
        width >>= 1;
        height >>= 1;
    }

    /* The palette goes in the last level's buffer, behind it */
    if ((tbw[numLevels - 1] << 6) == width && pageRows[numLevels - 1] * pageHeight == height)
    {
        if (psm == SCE_GS_PSMT8 || psm == SCE_GS_PSMT4)
        {
            clutBlock = levelBase[numLevels - 1] +
                        (RwInt32)((tbw[numLevels - 1] << 6) / blockWidth * height / blockHeight);
        }
        else
        {
            clutBlock = 0;
        }
    }
    else if (psm == SCE_GS_PSMT8)
    {
        clutBlock = levelBase[numLevels - 1] +
                    (((tbw[numLevels - 1] << 6) / pageWidth) * pageRows[numLevels - 1] << 5) -
                    ((tbw[numLevels - 1] << 6) / pageWidth) * (pageWidth / blockWidth) - 2;
    }
    else if (psm == SCE_GS_PSMT4)
    {
        clutBlock = levelBase[numLevels - 1] +
                    (((tbw[numLevels - 1] << 6) / pageWidth) * pageRows[numLevels - 1] << 5) - 1;
    }
    else
    {
        clutBlock = 0;
    }

    /* Each level's base block in the GS's page and block order, and its texel offset in the buffer it shares */
    {
        RwUInt32 bufWidth = tbw[0];
        RwUInt32 bufBase = levelBase[0];

        for (i = 0; i < numLevels; i++)
        {
            if (bufWidth != tbw[i] ||
                (tbp[i] - bufBase) * blockWidth / (bufWidth << 6) * blockHeight >= 2048)
            {
                bufWidth = tbw[i];
                bufBase = levelBase[i];
                offsets[i] = 0;
            }
            else
            {
                RwUInt32 offsetX = (RwUInt32)((tbp[i] - bufBase) * blockWidth % (bufWidth << 6));
                RwUInt32 offsetY = (RwUInt32)((tbp[i] - bufBase) * blockWidth / (bufWidth << 6) * blockHeight);

                offsets[i] = (offsetY << 16) | offsetX;
            }

            if ((bufWidth << 6) / pageWidth > 1)
            {
                tbp[i] = SKYBLOCKPAGES(tbp[i], bufWidth, pageWidth, blockWidth);
            }
            SKYGSBLOCK(block, tbp[i], psm);
            tbp[i] = block;
        }

        if ((bufWidth << 6) / pageWidth > 1)
        {
            clutBlock = SKYBLOCKPAGES(clutBlock, bufWidth, pageWidth, blockWidth);
        }
        SKYGSBLOCK(block, clutBlock, psm);
        *clut = block;
    }

    /* The texture's size in words */
    *size = (levelBase[numLevels - 1] + (tbw[numLevels - 1] << 6) / blockWidth *
                                            ((pageRows[numLevels - 1] * pageHeight) / blockHeight)) * 64;
}

/* rwSTANDARDRASTERCREATE (name inferred): lays a texture out in GS memory (TEX0, MIPTBP1/2, the palette's block) and
 * builds its upload's DMA packets in front of the pixels (or allocates plain memory for a version 0/1 stream's or a
 * too large texture); camera, Z buffer and normal rasters only get their sizes.
 * The mip arrays are zeroed three entries to a statement (the stores go last entry first, 0x00353A98), the system
 * memory size is five quadwords a group shifted to bytes (sll/addu/sll, 0x003542D8) and the pixels' start is a pointer
 * sum before the rounding (0x003547B4).
 * The plain texture's system memory size is rounded with an unsigned mask (lui/ori, 0x00353EB8) and the BITBLTBUF's
 * PSM is shifted as a u_long (dsll, 0x00354CF8).
 * The MIPTBP words go through one variable, each stored before the next is built (0x00353DA0), and the plain
 * texture's are chained, high words first, MIPTBP2's word before MIPTBP1's (their stores, 0x00353ED4).
 * The palette position's TRXPOS x and y are worked out before the test of its row (0x00354150), so the position dies
 * in the test's block and the x's shift takes its register. The tags a level or the palette joins are read
 * as words masked to their count, as _rwSkyRasterSwapUploadFormat's: the int reads may alias the level count's store, so they follow
 * it (0x00354C98), where halfword reads would move ahead.
 * The camera texture's and Z buffer's size checks put the raster's pages on the left (the game shifts and multiplies
 * them first, 0x0035370C). The camera case reads the video mode through the global each time, the raster's sizes on
 * the left: gcse keeps the first load in $v0 for the width test and copies it to $a1 for the rest (0x00355034), and the
 * height test loads the raster's height first (0x00355038).
 * The palette position's mip level is a variable of its own, last, in each PSMT8/PSMT4 arm (the game keeps it in
 * $a3/$a2, 0x00354088, not in the loops' $t6), and the base's block offsets are taken off in its initializer, before
 * the palette's block is worked out (0x0035410C). Each upload's quadword count goes in numPackets, done with once
 * the count is stored ($s0 for both, 0x003547C0, 0x00354D10).
 * The plain texture's page rows are counted before its palette's size is stored: the game reads the height ahead of
 * that store (0x00353F40), which may alias it; the offset's zero goes after the buffer width.
 * The plain texture's buffer width is worked out whole, as calcOffsets's tbw[0], and its page columns again after
 * it: cse drops the second division but not its trap_if, and sched (haifa-sched.c) makes a trap_if wait for every
 * store before it and every memory reference after it wait for the trap. So the height's load and the page rows'
 * divide follow the buffer width's store (0x00353F40-0x00353F50), and that trap and the page rows' one, each
 * anti-dependent on the trap before it, print nothing (div_trap_normal), leaving the one zero check (0x00353F10).
 * The plain texture's MIPTBP words are stored one field at a time in the structure's order: chained (`a = b = c`),
 * sched1 issues the palette size's multiply beside the system memory size's, their HI/LO scratches overlap, local-alloc
 * gives the second's GPRs and the t registers after them come one lower (the game has the multiplies six insns apart,
 * 0x00353EC4 and 0x00353EDC).
 * The page rows are a variable of the texture case's, which the mip loop's new-page test also counts: first mentioned
 * there, it is the canonical register of its quotient's equivalence when cse reaches the plain texture (cse.c's
 * make_regs_eqv), so the quotient is copied into it (`daddu`, 0x00353F58) instead of replacing it.
 * The PSMT4 BITBLTBUF's fields go in register order (its PSMCT16 source format before the base, 0x00354A7C), and the
 * level data's pointer is read before the tags' is worked out (0x00354830).
 * The palette's upload tag is either the last level's, moved, or its own BITBLTBUF, one store for both: the arm that
 * folds the palette into the last level's upload is apart, so gcse's PRE puts the next test's numPackets + 5 at that
 * store's join (0x00354D10), where a store in each arm leaves one in each of them.
 * The palette's SyncDCache end is integer arithmetic, the size first, as the other arm's end is (0x00354D84: the
 * game adds the palette to the size; `palette + size` as pointers, cast or not, keeps the palette first).
 * The mip loop's level size is one variable for both sizes, the level's bytes and its rows' (height times the row
 * size, shifted to words at its use): set in two places it is a global pseudo, so the system memory size's product
 * doesn't tie to the shift and local-alloc gives the level's tbw offset $v0 and the product $v1 (0x00353B30), and
 * global-alloc the tbw address, the row size and the height $a2, $a2 and $a3 (0x00353A8C, 0x00353CF8).
 * The plain texture's page count is one variable for the texture's pages and the palette's CLUT pages: a pseudo
 * set in two blocks, the CLUT product doesn't take the width quotient's register (`mult $v0, $a0, $v1`, 0x00353FD8).
 * The palette position reads the last level's offset into a variable first, in each arm: the PSMCT16 arm's address
 * of it then lives long enough in the sched1 order to get $t3 (0x003541F4).
 * The palette's system memory size is stored after the MIPTBP words: its multiply then follows tbp[6]'s shift in
 * the sched1 order, which sched2's luid tie-break keeps (0x00353E38).
 * The palette sizes are set in the order that gives the game's stack stores (0x00353878, 0x00353930), and the camera's
 * stride before its original (0x003550B4). */
RwBool SkyRasterCreate(void *out, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);
    RwInt32 i;

    if (!SkyGetRasterFormat(out, raster, flags))
        return FALSE;

    if (!(raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8)))
        raster->cFlags &= ~0x40;

    raster->cpPixels = NULL;
    raster->palette = NULL;
    ext->cacheLocked = 0;
    ext->cpPixelsLocked = 0;
    ext->flags = 0;
    ext->palette = NULL;
    ext->mipPixels[0] = NULL;
    ext->mipPixels[1] = NULL;
    ext->mipPixels[2] = NULL;
    ext->mipPixels[3] = NULL;
    ext->mipPixels[4] = NULL;
    ext->mipPixels[5] = NULL;
    ext->mipPixels[6] = NULL;
    ext->cacheEntry = NULL;

    raster->originalWidth = raster->width;
    raster->originalHeight = raster->height;
    raster->originalPixels = raster->cpPixels;

    if (raster->width && raster->height)
    {
        switch (raster->cType)
        {
        case rwRASTERTYPECAMERATEXTURE:
            if (raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8))
            {
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
            if (((raster->width + 63) >> 6) * raster->height >
                ((skyCurrentVideoMode->width + 63) >> 6) * skyCurrentVideoMode->height)
            {
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }
            /* fall through */
        case rwRASTERTYPETEXTURE:
        {
            u_long tbp[7];
            u_long tbw[7];
            RwUInt32 offsets[7];
            RwUInt32 texSize, palOffset;
            RwUInt32 pageWidth = skyPageWidths[raster->depth - 1];
            RwUInt32 pageHeight = skyPageHeights[raster->depth - 1];
            RwInt32 tw, th;
            RwInt32 palBytes, palHeight, palWidth;
            RwUInt32 clutPageWidth, clutPageHeight;
            RwInt32 minWidth, minHeight;
            RwInt32 packetSize;
            RwInt32 numPackets;
            RwUInt32 pagesHigh;

            tw = SkyFindMSB(raster->width);
            tw += ((1 << tw) < raster->width);
            th = SkyFindMSB(raster->height);
            th += ((1 << th) < raster->height);
            ext->lsb = ((pageWidth < (RwUInt32)raster->width) ? (RwUInt32)raster->width >> 6 : pageWidth >> 6) << 14 |
                       ((tw & 0xF) << 26) | (th << 30);
            ext->msb = (th & 0xF) >> 2;
            ext->mipmapKL = (RwUInt16)skyDefaultMipmapKL;
            ext->cpPixelsLocked = 1;

            switch (raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8))
            {
            case 0:
                palHeight = 0;
                palWidth = 0;
                palBytes = 0;
                clutPageHeight = 0;
                clutPageWidth = 0;
                switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
                {
                case rwRASTERFORMAT1555 >> 8:
                    ext->msb |= 4;
                    ext->lsb |= SCE_GS_PSMCT16S << 20;
                    break;
                case rwRASTERFORMAT888 >> 8:
                    ext->lsb |= SCE_GS_PSMCT24 << 20;
                    break;
                case rwRASTERFORMAT8888 >> 8:
                    ext->msb |= 4;
                    break;
                default:
                    SKYRWERROR(E_RW_INVRASTERFORMAT);
                    return FALSE;
                }
                break;
            case rwRASTERFORMATPAL4 >> 8:
                ext->lsb |= SCE_GS_PSMT4 << 20;
                ext->msb |= 0x20000004;
                palWidth = 8;
                palHeight = 2;
                switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
                {
                case rwRASTERFORMAT1555 >> 8:
                    palBytes = 2;
                    ext->msb |= SCE_GS_PSMCT16S << 19;
                    clutPageWidth = 64;
                    clutPageHeight = 64;
                    break;
                case rwRASTERFORMAT8888 >> 8:
                    palBytes = 4;
                    clutPageWidth = 64;
                    clutPageHeight = 32;
                    break;
                default:
                    SKYRWERROR(E_RW_INVRASTERFORMAT);
                    return FALSE;
                }
                break;
            case rwRASTERFORMATPAL8 >> 8:
                ext->lsb |= SCE_GS_PSMT8 << 20;
                ext->msb |= 0x20000004;
                palWidth = 16;
                palHeight = 16;
                switch (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8))
                {
                case rwRASTERFORMAT1555 >> 8:
                    palBytes = 2;
                    ext->msb |= SCE_GS_PSMCT16S << 19;
                    clutPageWidth = 64;
                    clutPageHeight = 64;
                    break;
                case rwRASTERFORMAT8888 >> 8:
                    palBytes = 4;
                    clutPageWidth = 64;
                    clutPageHeight = 32;
                    break;
                default:
                    SKYRWERROR(E_RW_INVRASTERFORMAT);
                    return FALSE;
                }
                break;
            default:
                SKYRWERROR(E_RW_INVRASTERFORMAT);
                return FALSE;
            }

            raster->stride = (raster->depth * raster->width) >> 3;

            if (raster->cFormat & (rwRASTERFORMATMIPMAP >> 8))
            {
                RwUInt32 level = 0;
                RwUInt32 width = raster->width;
                RwUInt32 height = raster->height;
                RwUInt32 sysMemSize = 0;
                RwUInt32 levelStart = 0;
                u_long lastTbw;

                texSize = 0;
                tbp[0] = tbp[1] = tbp[2] = 0;
                tbp[3] = tbp[4] = tbp[5] = 0;
                tbp[6] = 0;
                tbw[0] = tbw[1] = tbw[2] = 1;
                tbw[3] = tbw[4] = tbw[5] = 1;
                tbw[6] = 1;
                lastTbw = (pageWidth < width) ? width >> 6 : pageWidth >> 6;

                while (width && height && level < (RwUInt32)skyMaxMipLevels &&
                       (raster->width < 8 || raster->height < 8 || (width >= 8 && height >= 8)))
                {
                    RwUInt32 rowBytes;
                    RwUInt32 block;
                    RwUInt32 levelSize;

                    levelSize = (raster->depth * width * height) >> 3;
                    sysMemSize += (levelSize + 15) & ~15;
                    tbw[level] = (pageWidth < width) ? width >> 6 : pageWidth >> 6;
                    rowBytes = (RwUInt32)((raster->depth * (tbw[level] << 6)) >> 3);
                    if (tbw[level] != lastTbw)
                    {
                        /* a new buffer width starts a new page */
                        RwUInt32 pagesWide = ((raster->width >> (level - 1)) + (pageWidth - 1)) / pageWidth;

                        pagesHigh = ((raster->height >> (level - 1)) + (pageHeight - 1)) / pageHeight;
                        texSize = (levelStart + (pagesWide * pagesHigh << 11)) & ~0x7FF;
                    }
                    texSize = (texSize + 63) & ~63;
                    lastTbw = tbw[level];
                    block = (texSize & 0x7FF) >> 8;
                    switch ((ext->lsb >> 20) & 0x3F)
                    {
                    case SCE_GS_PSMCT32:
                    case SCE_GS_PSMCT24:
                        tbp[level] = (texSize >> 11) * 32 + skyBlockOffsetsPSMCT32[block];
                        break;
                    case SCE_GS_PSMCT16:
                        tbp[level] = (texSize >> 11) * 32 + skyBlockOffsetsPSMCT16[block];
                        break;
                    case SCE_GS_PSMCT16S:
                        tbp[level] = (texSize >> 11) * 32 + skyBlockOffsetsPSMCT16S[block];
                        break;
                    case SCE_GS_PSMT8:
                        tbp[level] = (texSize >> 11) * 32 + skyBlockOffsetsPSMT8[block];
                        break;
                    case SCE_GS_PSMT4:
                        tbp[level] = (texSize >> 11) * 32 + skyBlockOffsetsPSMT4[block];
                        break;
                    }
                    levelStart = texSize;
                    levelSize = height * rowBytes;
                    texSize = (texSize + (levelSize >> 2) + 63) & ~63;
                    level++;
                    width >>= 1;
                    height >>= 1;
                }

                calcOffsets(raster->width, raster->height, (ext->lsb >> 20) & 0x3F, tbp, tbw, offsets,
                                            &texSize, &palOffset);

                {
                    u_long miptbp;

                    ext->sysMemSize = sysMemSize;
                    ext->maxMipLevel = (level - 1) << 2;
                    miptbp = (tbp[1] & 0x3FFF) | (tbw[1] << 14) | ((tbp[2] & 0x3FFF) << 20) |
                             (tbw[2] << 34) | ((tbp[3] & 0x3FFF) << 40) | (tbw[3] << 54);
                    ext->miptbp1Lsb = (RwUInt32)miptbp;
                    ext->miptbp1Msb = (RwUInt32)(miptbp >> 32);
                    miptbp = (tbp[4] & 0x3FFF) | (tbw[4] << 14) | ((tbp[5] & 0x3FFF) << 20) |
                             (tbw[5] << 34) | ((tbp[6] & 0x3FFF) << 40) | (tbw[6] << 54);
                    ext->miptbp2Lsb = (RwUInt32)miptbp;
                    ext->miptbp2Msb = (RwUInt32)(miptbp >> 32);
                }
                ext->sysMemPalSize = palWidth * palHeight * palBytes;
                ext->nTexCacheSize = texSize;
                if (ext->sysMemPalSize)
                {
                    ext->palOffset = palOffset;
                    /* the palette right behind the texture needs another page */
                    if ((palOffset << 6) == texSize)
                        ext->nTexCacheSize = (palOffset << 6) + 0x800;
                }
                else
                    ext->palOffset = 0;
            }
            else
            {
                RwUInt32 pagesWide;
                RwUInt32 size;
                RwUInt32 pages;

                ext->sysMemSize = (raster->height * raster->stride + 15) & ~15U;
                ext->miptbp1Lsb = 0x4000;
                ext->miptbp1Msb = 0x400004;
                ext->miptbp2Lsb = 0x4000;
                ext->miptbp2Msb = 0x400004;
                ext->maxMipLevel = 0;
                tbp[0] = 0;
                tbw[0] = ((raster->width + pageWidth - 1) / pageWidth) * (pageWidth >> 6);
                offsets[0] = 0;
                pagesWide = (raster->width + pageWidth - 1) / pageWidth;
                pagesHigh = (raster->height + (pageHeight - 1)) / pageHeight;
                ext->sysMemPalSize = palWidth * palHeight * palBytes;
                /* rounded to pages as the palette arm's size is: combine drops this mask (the low bits are known
                 * zero), but cse has given its constant a register by then, which the palette arm's mask reuses
                 * (0x00353ED8) */
                pages = pagesWide * pagesHigh;
                size = (pages << 11) & ~0x7FF;
                ext->nTexCacheSize = size;
                if (ext->sysMemPalSize)
                {
                    if (raster->width < (RwInt32)(pagesWide * pageWidth) ||
                        raster->height < (RwInt32)(pagesHigh * pageHeight))
                    {
                        /* the palette fits in the last page's unused corner */
                        ext->palOffset = (size >> 6) - 4;
                    }
                    else
                    {
                        ext->palOffset = size >> 6;
                        pages = ((palWidth + (clutPageWidth - 1)) / clutPageWidth) *
                                ((palHeight + (clutPageHeight - 1)) / clutPageHeight);
                        ext->nTexCacheSize = (size + pages * 0x800) & ~0x7FF;
                    }
                }
                else
                    ext->palOffset = 0;
            }

            ext->sysMemSize = (ext->sysMemSize + 15) & ~15;

            if (!skyReadingOldNativeTexture && !(raster->cFlags & rwRASTERDONTALLOCATE) &&
                ((raster->height * raster->width * raster->depth) >> 7) < 0x7FFF)
            {
                u_long clutPos;
                RwUInt128 *data, *tags;
                RwUInt128 gifTag3, gifTag1, ltmp;
                RwInt32 width, height;
                u_long tmp, tmp1;

                ext->flags |= 1;
                clutPos = 0;
                if (((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                {
                    ext->flags |= 2;
                    if (((ext->msb >> 19) & 0xF) == SCE_GS_PSMCT32)
                    {
                        RwInt32 last = ext->maxMipLevel >> 2;

                        if (tbw[last] == 2)
                        {
                            /* the palette's place in the texture's buffer seen as PSMCT32 */
                            RwUInt32 lastOffset = offsets[last];
                            RwInt32 base = (RwInt32)((tbp[last] & ~0x1E) | ((tbp[last] & 2) << 2) |
                                                     ((tbp[last] & 4) >> 1) | ((tbp[last] & 8) << 1) |
                                                     ((tbp[last] & 0x10) >> 2)) -
                                         ((lastOffset & 0x7FF) >> 4) - ((lastOffset >> 17) & 0x3F8);
                            RwUInt32 cbp = (ext->palOffset & ~0x1E) | ((ext->palOffset & 2) << 2) |
                                           ((ext->palOffset & 4) >> 1) | ((ext->palOffset & 8) << 1) |
                                           ((ext->palOffset & 0x10) >> 2);
                            RwUInt32 offset, cx, cy; /* the TRXPOS's DSAX, and its DSAY in rows of 8 */

                            offset = cbp - base;
                            cy = offset >> 3;
                            cx = (offset << 3) & 0x3F;
                            if ((cy << 3) < 0x800)
                                clutPos = (u_long)((cy << 19) | cx) << 32;
                        }
                    }
                }
                if (((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                {
                    ext->flags |= 4;
                    if (((ext->msb >> 19) & 0xF) == SCE_GS_PSMCT16)
                    {
                        RwInt32 last = ext->maxMipLevel >> 2;

                        if (tbw[last] == 2)
                        {
                            /* the palette's place in the texture's buffer seen as PSMCT16 */
                            RwUInt32 lastOffset = offsets[last];
                            RwInt32 base = (RwInt32)((tbp[last] & ~0x1F) | ((tbp[last] & 1) << 2) |
                                                     ((tbp[last] & 2) >> 1) | ((tbp[last] & 4) << 1) |
                                                     ((tbp[last] & 8) >> 2) | (tbp[last] & 0x10)) -
                                         ((lastOffset & 0x7FF) >> 5) - ((lastOffset >> 18) & 0x1FC);
                            RwUInt32 cbp = (ext->palOffset & ~0x1F) | ((ext->palOffset & 1) << 2) |
                                           ((ext->palOffset & 2) >> 1) | ((ext->palOffset & 4) << 1) |
                                           ((ext->palOffset & 8) >> 2) | (ext->palOffset & 0x10);
                            RwUInt32 offset, cx, cy; /* the TRXPOS's DSAX, and its DSAY in rows of 8 */

                            offset = cbp - base;
                            cy = offset >> 2;
                            cx = (offset << 4) & 0x3F;
                            if ((cy << 3) < 0x800)
                                clutPos = (u_long)((cy << 19) | cx) << 32;
                            else
                                clutPos = 0;
                        }
                        else
                            clutPos = 0;
                    }
                }

                /* each level's pixels behind a five quadword header */
                ext->sysMemSize = (((ext->maxMipLevel >> 2) + 1) * 5) << 4;
                SkyRasterMinMipSize(ext->flags, (ext->lsb >> 20) & 0x3F, &minWidth, &minHeight);
                width = raster->width;
                height = raster->height;
                for (i = 0; i <= (ext->maxMipLevel >> 2); i++)
                {
                    RwInt32 levelWidth = (width < minWidth) ? minWidth : width;
                    RwInt32 levelHeight = (height < minHeight) ? minWidth : height;

                    ext->sysMemSize += (((levelWidth * levelHeight * raster->depth) >> 3) + 15) & ~15;
                    width >>= 1;
                    height >>= 1;
                }
                if (ext->sysMemPalSize)
                {
                    if (palHeight == 2)
                        palHeight = 3;
                    ext->sysMemPalSize = palWidth * palHeight * palBytes + 0x50;
                }

                /* a packet for each level that starts a new upload, and the palette's */
                packetSize = 16;
                numPackets = 0;
                for (i = 0; i <= (ext->maxMipLevel >> 2); i++)
                {
                    if (!offsets[i])
                    {
                        packetSize += 64;
                        numPackets++;
                    }
                }
                if (ext->sysMemPalSize)
                {
                    packetSize += 64;
                    numPackets++;
                }
                if (ext->sysMemPalSize && !clutPos)
                    raster->cpPixels = RwMalloc(packetSize + 0x70 + ((ext->sysMemSize + 127) & ~127) +
                                                    ((ext->sysMemPalSize + 63) & ~63),
                                                0x30411);
                else
                    raster->cpPixels =
                        RwMalloc(packetSize + 0x70 + ((ext->sysMemSize + ext->sysMemPalSize + 63) & ~63), 0x30411);
                if (!raster->cpPixels)
                {
                    SKYRWERRORARG(E_RW_NOMEM, packetSize + 0x70 + ((ext->sysMemSize + 127) & ~127) +
                                                  ((ext->sysMemPalSize + 63) & ~63));
                    return FALSE;
                }

                ((SkyRasterPacket *)raster->cpPixels)->numLevels = numPackets;
                ((SkyRasterPacket *)raster->cpPixels)->pixels =
                    (RwUInt8 *)(((RwUInt32)(raster->cpPixels + (numPackets * 64 + 16)) + 127) & ~127);
                ((SkyRasterPacket *)raster->cpPixels)->numPackets = numPackets;
                if (ext->sysMemPalSize && !clutPos)
                    raster->palette = (RwUInt8 *)((((RwInt32)raster->cpPixels + packetSize + 0x70) & ~127) +
                                                  ((ext->sysMemSize + 127) & ~127) + 0x50);

                tmp = SCE_GIF_SET_TAG(3, 0, 0, 0, 0, 1);
                tmp1 = SCE_GIF_PACKED_AD;
                MAKE128(gifTag3, tmp1, tmp);
                tmp = SCE_GIF_SET_TAG(1, 0, 0, 0, 0, 1);
                MAKE128(gifTag1, tmp1, tmp);
                data = (RwUInt128 *)((SkyRasterPacket *)raster->cpPixels)->pixels;
                tags = (RwUInt128 *)raster->cpPixels + 1;
                width = raster->width;
                height = raster->height;
                for (i = 0; i <= (ext->maxMipLevel >> 2); i++)
                {
                    RwInt32 levelWidth, levelHeight;

                    *data++ = gifTag3;
                    levelWidth = (width < minWidth) ? minWidth : width;
                    levelHeight = (height < minHeight) ? minHeight : height;
                    if (((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8) ||
                        ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4))
                        tmp = (u_long)(offsets[i] & 0xFFFEFFFE) << 31;
                    else
                        tmp = (u_long)offsets[i] << 32;
                    tmp1 = SCE_GS_TRXPOS;
                    MAKE128(ltmp, tmp1, tmp);
                    *data++ = ltmp;
                    if (((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8) ||
                        ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4))
                        tmp = (levelWidth >> 1) | ((u_long)(levelHeight >> 1) << 32);
                    else
                        tmp = levelWidth | ((u_long)levelHeight << 32);
                    tmp1 = SCE_GS_TRXREG;
                    MAKE128(ltmp, tmp1, tmp);
                    *data++ = ltmp;
                    tmp = 0;
                    tmp1 = SCE_GS_TRXDIR;
                    MAKE128(ltmp, tmp1, tmp);
                    *data++ = ltmp;
                    tmp = ((((levelWidth * levelHeight * raster->depth) >> 3) + 15) >> 4) | ((u_long)2 << 58);
                    MAKE128(ltmp, 0L, tmp);
                    *data++ = ltmp;
                    numPackets = (RwInt32)(tmp & 0x7FFF);

                    if (!offsets[i])
                    {
                        tmp = 0x10000002;
                        tmp1 = (u_long)0x50000002 << 32;
                        MAKE128(ltmp, tmp1, tmp);
                        *tags++ = ltmp;
                        *tags++ = gifTag1;
                        if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                            tmp = ((tbw[i] & 0x3E) << 15) | (tbp[i] << 32) | ((tbw[i] & 0x3E) << 47);
                        else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                            tmp = ((tbw[i] & 0x3E) << 15) | (SCE_GS_PSMCT16 << 24) | (tbp[i] << 32) |
                                  ((tbw[i] & 0x3E) << 47) | ((u_long)SCE_GS_PSMCT16 << 56);
                        else
                            tmp = (tbw[i] << 16) | (((ext->lsb >> 20) & 0x3F) << 24) | (tbp[i] << 32) |
                                  (tbw[i] << 48) | ((u_long)((ext->lsb >> 20) & 0x3F) << 56);
                        MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
                        *tags++ = ltmp;
                        tmp = (u_long)((numPackets + 5) | 0x30000000) | ((u_long)(RwUInt32)(data - 5) << 32);
                        tmp1 = (u_long)((numPackets + 5) | 0x50000000) << 32;
                        MAKE128(ltmp, tmp1, tmp);
                        *tags++ = ltmp;
                    }
                    else
                    {
                        /* the level goes in the previous upload */
                        tmp = ((u_long)(*((RwUInt32 *)tags - 4) & 0xFFFF) + (numPackets + 5)) | (3L << 28);
                        *((RwUInt32 *)tags - 4) = tmp;
                        tmp = ((u_long)(*((RwUInt32 *)tags - 1) & 0xFFFF) + (numPackets + 5)) | (5L << 28);
                        *((RwUInt32 *)tags - 1) = tmp;
                    }
                    data += numPackets;
                    width >>= 1;
                    height >>= 1;
                }

                if (ext->sysMemPalSize)
                {
                    RwUInt8 *pal;

                    if (clutPos)
                        raster->palette = (RwUInt8 *)(data + 5);
                    pal = raster->palette;
                    *(RwUInt128 *)(pal - 0x50) = gifTag3;
                    tmp1 = SCE_GS_TRXPOS;
                    MAKE128(ltmp, tmp1, clutPos);
                    *(RwUInt128 *)(pal - 0x40) = ltmp;
                    tmp = palWidth | ((u_long)palHeight << 32);
                    tmp1 = SCE_GS_TRXREG;
                    MAKE128(ltmp, tmp1, tmp);
                    *(RwUInt128 *)(pal - 0x30) = ltmp;
                    tmp = 0;
                    tmp1 = SCE_GS_TRXDIR;
                    MAKE128(ltmp, tmp1, tmp);
                    *(RwUInt128 *)(pal - 0x20) = ltmp;
                    tmp = ((palWidth * palHeight * palBytes) >> 4) | ((u_long)2 << 58);
                    MAKE128(ltmp, 0L, tmp);
                    *(RwUInt128 *)(pal - 0x10) = ltmp;
                    numPackets = (RwInt32)(tmp & 0x7FFF);

                    tmp = 0x10000002;
                    tmp1 = (u_long)0x50000002 << 32;
                    MAKE128(ltmp, tmp1, tmp);
                    *tags++ = ltmp;
                    *tags++ = gifTag1;
                    if (clutPos && !(raster->cFlags & 0x40))
                    {
                        /* the palette goes in the last level's upload */
                        ((SkyRasterPacket *)raster->cpPixels)->numLevels--;
                        *tags = tags[-4];
                        tags++;
                        tmp = ((u_long)(*((RwUInt32 *)tags - 16) & 0xFFFF) + (numPackets + 5)) | (3L << 28);
                        *((RwUInt32 *)tags - 16) = tmp;
                        tmp = ((u_long)(*((RwUInt32 *)tags - 13) & 0xFFFF) + (numPackets + 5)) | (5L << 28);
                        *((RwUInt32 *)tags - 13) = tmp;
                    }
                    else
                    {
                        if (clutPos)
                            ltmp = tags[-4];
                        else
                        {
                            tmp = ((u_long)((ext->msb >> 19) & 0xF) << 24) | 0x10000 | ((u_long)ext->palOffset << 32) |
                                  ((u_long)1 << 48) | ((u_long)((ext->msb >> 19) & 0xF) << 56);
                            MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
                        }
                        *tags++ = ltmp;
                    }
                    if (raster->cFlags & 0x40)
                    {
                        tmp = (u_long)((numPackets + 5) | 0x10000000) | ((u_long)(RwUInt32)(pal - 0x50) << 32);
                        tmp1 = (u_long)((numPackets + 5) | 0x50000000) << 32;
                        MAKE128(ltmp, tmp1, tmp);
                        *tags = ltmp;
                    }
                    else
                    {
                        tmp = (u_long)((numPackets + 5) | 0x30000000) | ((u_long)(RwUInt32)(pal - 0x50) << 32);
                        tmp1 = (u_long)((numPackets + 5) | 0x50000000) << 32;
                        MAKE128(ltmp, tmp1, tmp);
                        *tags = ltmp;
                    }
                }

                if (raster->palette)
                    SyncDCache(raster->cpPixels, (RwUInt8 *)(ext->sysMemPalSize + (RwInt32)raster->palette + 0x2F));
                else
                    SyncDCache(raster->cpPixels, (RwUInt8 *)((((RwInt32)raster->cpPixels + packetSize + 0x70) & ~127) +
                                                             ((ext->sysMemSize + 127) & ~127)));
            }
            else
            {
                raster->cFlags &= ~0x40;
                if (!(raster->cFlags & rwRASTERDONTALLOCATE))
                {
                    raster->cpPixels = RwMalloc(ext->sysMemSize + ext->sysMemPalSize, 0x30411);
                    if (!raster->cpPixels)
                    {
                        SKYRWERRORARG(E_RW_NOMEM, ext->sysMemSize + ext->sysMemPalSize);
                        return FALSE;
                    }
                    if (ext->sysMemPalSize)
                        raster->palette = raster->cpPixels + ext->sysMemSize;
                    if (raster->depth == 8)
                        ext->flags |= 2;
                    skyPrepareUploadRaster(raster);
                }
                else
                {
                    raster->cpPixels = NULL;
                    raster->palette = NULL;
                    raster->stride = 0;
                }
            }
            raster->originalPixels = raster->cpPixels;
            raster->originalStride = raster->stride;
            if ((ext->flags & 1) && !(raster->cFlags & rwRASTERDONTALLOCATE))
                raster->cpPixels = ((SkyRasterPacket *)raster->cpPixels)->pixels + 0x50;
            break;
        }
        case rwRASTERTYPENORMAL:
        {
            RwUInt32 pageWidth = skyPageWidths[raster->depth - 1];
            RwUInt32 pageHeight = skyPageHeights[raster->depth - 1];

            raster->stride = (raster->depth * raster->width) >> 3;
            ext->sysMemSize = raster->height * raster->stride;
            ext->nTexCacheSize = (((raster->width + (pageWidth - 1)) / pageWidth) *
                                  ((raster->height + (pageHeight - 1)) / pageHeight))
                                 << 11;
            if (!(raster->cFlags & rwRASTERDONTALLOCATE))
            {
                raster->cpPixels = RwMalloc(ext->sysMemSize, 0x30411);
                if (!raster->cpPixels)
                {
                    SKYRWERRORARG(E_RW_NOMEM, ext->sysMemSize);
                    return FALSE;
                }
            }
            else
                raster->cpPixels = NULL;
            raster->originalPixels = raster->cpPixels;
            raster->originalStride = raster->stride;
            break;
        }
        case rwRASTERTYPEZBUFFER:
            if (((raster->width + 63) >> 6) * raster->height >
                ((skyCurrentVideoMode->width + 63) >> 6) * skyCurrentVideoMode->height)
            {
                SKYRWERROR(E_RW_INVRASTERSIZE);
                return FALSE;
            }
            raster->stride = 0;
            raster->cFlags = rwRASTERDONTALLOCATE;
            raster->cpPixels = NULL;
            raster->originalPixels = NULL;
            raster->originalStride = 0;
            break;
        case rwRASTERTYPECAMERA:
        {
            RwInt32 stride;

            if ((raster->width > skyCurrentVideoMode->width || raster->height > skyCurrentVideoMode->height) &&
                !skyAllowLargeCameraRasters)
            {
                SKYRWERROR(E_RW_INVRASTERSIZE);
                return FALSE;
            }
            stride = ((skyCurrentVideoMode->depth + 7) >> 3) * ((skyCurrentVideoMode->width + 63) >> 6) << 6;
            raster->cFlags = rwRASTERDONTALLOCATE;
            raster->cpPixels = NULL;
            raster->originalPixels = NULL;
            raster->stride = stride;
            raster->originalStride = stride;
            break;
        }
        default:
            return FALSE;
        }
    }
    else
    {
        raster->stride = 0;
        raster->cFlags = rwRASTERDONTALLOCATE;
        raster->originalStride = 0;
    }

    RASTEREXTFROMRASTER(raster)->dmaRefCount = 0;
    RASTEREXTFROMRASTER(raster)->dmaClrCount = 0;
    return TRUE;
}

/* Switches a texture uploaded through the PSMT8 and PSMT4 swizzles between those and its own format (name invented):
 * each level's transfer sizes and BITBLTBUF are halved for the swizzled 32 and 16 bit uploads, doubled back
 * otherwise, and the palette's upload follows.
 * The PSMT4 BITBLTBUF's fields go in register order, its PSMCT16 source format after the source width, as the
 * restoring arm's do (the constant is or'd with the destination's base and width first, 0x003553F0).
 * One u_long, tmp, holds the upload format, each BITBLTBUF and the palette's tags, as the game keeps all three in $t0
 * (0x00355170, 0x00355384, 0x003554CC); one quadword count, size, each level's pixels and then the palette's (both
 * $a2, 0x00355320, 0x003554A4), so combine can't bound the palette's and the restoring arm keeps its zero extension
 * (0x00355514); and height, done with after the first loop, the BITBLTBUF loop's count ($a3, 0x00355338).
 * The first palette arm adds the tags' five quadwords to size itself: a temporary count (5 references with its sign
 * extension) would outrank the packet pointer in local-alloc and take its $a0, and the arm's last stores would then
 * match the restoring arm's, which jump2 cross-jumps four more instructions into (0x003554D0-0x003554DC).
 * The tags are read as words masked to their count (the game reads them after storing the level count, 0x003554BC,
 * which a halfword type would let move ahead). */
void _rwSkyRasterSwapUploadFormat(RwRaster *raster)
{
    SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);
    RwUInt32 psm;
    RwInt32 minWidth, minHeight;
    RwInt32 width, height;
    RwUInt128 *qw;
    RwInt32 i;
    u_long tmp;
    RwInt32 size;

    if (!(ext->flags & 1))
        return;
    psm = (ext->lsb >> 20) & 0x3F;
    if (psm != SCE_GS_PSMT8 && psm != SCE_GS_PSMT4)
        return;

    tmp = (((SkyRasterPacket *)raster->originalPixels)->bitBltBuf[0] >> 24) & 0x3F;
    if ((ext->flags & 2) && tmp == SCE_GS_PSMCT32)
        return;
    if ((ext->flags & 4) && tmp == SCE_GS_PSMCT16)
        return;
    if (!(ext->flags & 6) && psm == tmp)
        return;

    if (ext->dmaRefCount > 0)
    {
        _rwDMAForceBufferSwap();
        _rwDMAForceBufferSwap();
    }

    SkyRasterMinMipSize(ext->flags, (ext->lsb >> 20) & 0x3F, &minWidth, &minHeight);

    /* each level's TRXREG and its copy */
    width = raster->width;
    height = raster->height;
    qw = (RwUInt128 *)((SkyRasterPacket *)raster->originalPixels)->pixels;
    for (i = 0; i <= (ext->maxMipLevel >> 2); i++)
    {
        RwInt32 levelWidth = (width < minWidth) ? minWidth : width;
        RwInt32 levelHeight = (height < minHeight) ? minHeight : height;

        qw++;
        if (ext->flags & 6)
            *(u_long *)qw >>= 1;
        else
            *(u_long *)qw <<= 1;
        qw++;
        if (ext->flags & 6)
            *(u_long *)qw >>= 1;
        else
            *(u_long *)qw <<= 1;
        qw += 3;
        size = (((levelWidth * levelHeight * raster->depth) >> 3) + 15) >> 4;
        qw += size;
        width >>= 1;
        height >>= 1;
    }

    /* each level's BITBLTBUF */
    qw = (RwUInt128 *)raster->originalPixels + 1;
    height = (RwInt32)((SkyRasterPacket *)raster->originalPixels)->numPackets - 1;
    for (i = 0; i < height; i++)
    {
        qw += 2;
        tmp = *(u_long *)qw;
        if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
            tmp = ((tmp & 0x3F0000) >> 1) | (tmp & 0x3FFF00000000L) | ((tmp & 0x3F000000000000L) >> 1);
        else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
            tmp = ((tmp & 0x3F0000) >> 1) | 0x2000000 | (tmp & 0x3FFF00000000L) |
                  ((tmp & 0x3F000000000000L) >> 1) | 0x200000000000000L;
        else
            tmp = ((tmp & 0x3F0000) << 1) | (((ext->lsb >> 20) & 0x3F) << 24) | (tmp & 0x3FFF00000000L) |
                  ((tmp & 0x3F000000000000L) << 1) | ((u_long)((ext->lsb >> 20) & 0x3F) << 56);
        *(u_long *)qw = tmp;
        qw += 2;
    }

    /* the palette's upload, the last packet's: its DMA tag's and VIF DIRECT's quadword counts */
    if (*(u_long *)(raster->palette - 64))
    {
        RwUInt32 palWidth = (raster->depth == 8) ? 16 : 8;
        RwUInt32 palHeight = (raster->depth == 8) ? 16 : 2;
        RwUInt32 cpsm = (ext->msb >> 19) & 0xF;
        RwUInt32 palBytes = cpsm ? 2 : 4;
        size = (palWidth * palHeight * palBytes) >> 4;

        if (!(ext->flags & 6))
        {
            ((SkyRasterPacket *)raster->originalPixels)->numLevels =
                ((SkyRasterPacket *)raster->originalPixels)->numPackets;
            size += 5;
            tmp = ((u_long)(*((RwUInt32 *)qw - 4) & 0xFFFF) - size) | (3L << 28);
            *((RwUInt32 *)qw - 4) = tmp;
            tmp = ((u_long)(*((RwUInt32 *)qw - 1) & 0xFFFF) - size) | (5L << 28);
            *((RwUInt32 *)qw - 1) = tmp;
        }
        else if (((ext->flags & 2) && cpsm == SCE_GS_PSMCT32) || ((ext->flags & 4) && cpsm == SCE_GS_PSMCT16))
        {
            ((SkyRasterPacket *)raster->originalPixels)->numLevels =
                ((SkyRasterPacket *)raster->originalPixels)->numPackets - 1;
            tmp = ((u_long)(*((RwUInt32 *)qw - 4) & 0xFFFF) + (RwUInt32)(size + 5)) | (3L << 28);
            *((RwUInt32 *)qw - 4) = tmp;
            tmp = ((u_long)(*((RwUInt32 *)qw - 1) & 0xFFFF) + (RwUInt32)(size + 5)) | (5L << 28);
            *((RwUInt32 *)qw - 1) = tmp;
        }
    }

    SyncDCache(raster->originalPixels, raster->palette - 80 + ext->sysMemPalSize + 127);
}

/* rwSTANDARDRASTERSUBRASTER (GTA III's name): a texture subraster shares its parent's swizzle, a camera texture
 * subraster of the frame buffer is grown to whole GS pages and powers of two and gets its own TEX0; then the pixels
 * are found in the parent's */
RwBool SkyRasterSubRaster(void *out, void *rasterIn, RwInt32 flags)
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
                      ((RwInt32)((skyFrame_1 >> GS_FRAME_FBW_O) & 0x3F) << GS_TEX0_TBW_O) |
                      ((RwInt32)((skyFrame_1 >> GS_FRAME_PSM_O) & 0x3F) << GS_TEX0_PSM_O);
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
        skyTexCacheRasterLock(raster, FALSE);
    RpSkyTexCacheReleaseRaster(raster);

    if (!(raster->cFlags & rwRASTERDONTALLOCATE))
    {
        ext = RASTEREXTFROMRASTER(raster);
        while (ext->dmaRefCount > 0)
        {
            _rwDMAForceBufferSwap();
            _rwDMAForceBufferSwap();
        }
        ext->dmaRefCount = 0;

        if (raster->originalPixels)
            RwFree(raster->originalPixels);

        if (!ext->dmaRefCount)
        {
            if (ext->palette)
            {
                RwFree(ext->palette);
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


/* Untwiddles a locked 8 bit texture's pixels out of the GS's PSMT8 order, four rows at a time (SkyRasterLock's,
 * 0x003569B4; name invented): _rwSkyRasterTwiddle8's inverse.
 * As in _rwSkyRasterTwiddle8 the byte loop writes i + j out in both arms of the odd-row test (0x00355C5C, 0x00355CAC), which
 * keeps it counting j up as the game's does, and the copy and the block pointer are written as there. */
void _rwSkyRasterUntwiddle8(RwRaster *raster)
{
    RwUInt8 rows[4][1024];
    RwUInt8 block[64];
    RwInt32 y, x, row, i, j;

    for (y = 0; y < raster->height; y += 4)
    {
        RwUInt8 *bytes = block;

        for (x = 0; x < raster->width; x += 16)
        {
            ((RwUInt128 *)block)[0] = ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[0];
            ((RwUInt128 *)block)[1] = ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[1];
            ((RwUInt128 *)block)[2] = ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[0];
            ((RwUInt128 *)block)[3] = ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[1];

            for (i = 0; i < 64; i += 16)
            {
                for (j = 0; j < 16; j++)
                {
                    RwInt32 index;

                    if (y & 4)
                        index = SKYTWIDDLE8ROWS(i + j) ^ ((((i + j) & 1) << 5) | ((~(i + j) & 1) << 2));
                    else
                        index = SKYTWIDDLE8ROWS(i + j) ^ ((((i + j) & 1) << 5) | (((i + j) & 1) << 2));
                    rows[index >> 4][x + (index & 0xF)] = bytes[i + j];
                }
            }
        }

        for (row = 0; row < 4; row++)
        {
            for (x = 0; x < raster->width; x += 16)
                *(RwUInt128 *)(raster->cpPixels + (y + row) * raster->stride + x) = *(RwUInt128 *)&rows[row][x];
        }
    }
}

/* Untwiddles a locked 4 bit texture's pixels out of the GS's PSMT4 order, four rows at a time, a nibble at a time
 * (SkyRasterLock's; name invented): _rwSkyRasterTwiddle4's inverse. The rows are cleared a block at a time and each nibble
 * ored in. */
void _rwSkyRasterUntwiddle4(RwRaster *raster)
{
    RwUInt8 rows[4][512];
    RwUInt8 block[64];
    RwInt32 y, x, row, i, j;

    for (y = 0; y < raster->height; y += 4)
    {
        RwUInt8 *bytes = block;

        for (x = 0; x < raster->width; x += 32)
        {
            *(u_long *)&rows[0][x >> 1] = 0;
            *(u_long *)&rows[0][(x >> 1) + 8] = 0;
            *(u_long *)&rows[1][x >> 1] = 0;
            *(u_long *)&rows[1][(x >> 1) + 8] = 0;
            *(u_long *)&rows[2][x >> 1] = 0;
            *(u_long *)&rows[2][(x >> 1) + 8] = 0;
            *(u_long *)&rows[3][x >> 1] = 0;
            *(u_long *)&rows[3][(x >> 1) + 8] = 0;
            ((RwUInt128 *)block)[0] = ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x))[0];
            ((RwUInt128 *)block)[1] = ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x))[1];
            ((RwUInt128 *)block)[2] = ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x))[0];
            ((RwUInt128 *)block)[3] = ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x))[1];

            for (i = 0; i < 128; i += 32)
            {
                for (j = 0; j < 32; j++)
                {
                    RwInt32 index;

                    if (y & 4)
                        index = SKYTWIDDLE4ROWS(i + j) ^ ((((i + j) & 1) << 6) | ((~(i + j) & 1) << 2));
                    else
                        index = SKYTWIDDLE4ROWS(i + j) ^ ((((i + j) & 1) << 6) | (((i + j) & 1) << 2));
                    if (index & 1)
                        SKYTWIDDLE4PIXEL(rows, x, index) |= SKYNIBBLE(bytes[(i + j) >> 1], j & 1) << 4;
                    else
                        SKYTWIDDLE4PIXEL(rows, x, index) |= SKYNIBBLE(bytes[(i + j) >> 1], j & 1);
                }
            }
        }

        for (row = 0; row < 4; row++)
        {
            for (x = 0; x < raster->width >> 1; x += 16)
                *(RwUInt128 *)(raster->cpPixels + (y + row) * raster->stride + x) = *(RwUInt128 *)&rows[row][x];
        }
    }
}

/* Twiddles a locked 8 bit texture's pixels back into the GS's PSMT8 order, four rows at a time (name invented).
 * The byte loop writes i + j out in both arms of the odd-row test, as the game adds it in each (0x00356360-0x00356438):
 * with one k = i + j before the test gcc reverses the loop and steps a pointer.
 * The rows are copied out with the raster's pixels indexed in the copy loop: the stride and pixels are loaded after
 * its entry test (0x00356240), where loop.c can't take a load that may trap any further out of the row loop. The
 * block is written through a pointer set at the top of each row of blocks, which loop.c takes out of the loop
 * (0x00356224); written as block[i + j], gcse hoists the address to the start of the rows of blocks, after a jump, and
 * it stays in the loop. The height and width are hoisted as the game's only with -fmove-all-movables (this unit's
 * flags, as the other sky2 units with loops have them): without it loop.c finds the outer loop too big to move them. */
void _rwSkyRasterTwiddle8(RwRaster *raster)
{
    RwUInt8 rows[4][1024];
    RwUInt8 block[64];
    RwInt32 y, x, row, i, j;

    for (y = 0; y < raster->height; y += 4)
    {
        RwUInt8 *bytes = block;

        for (row = 0; row < 4; row++)
        {
            for (x = 0; x < raster->width; x += 16)
                *(RwUInt128 *)&rows[row][x] = *(RwUInt128 *)(raster->cpPixels + (y + row) * raster->stride + x);
        }

        for (x = 0; x < raster->width; x += 16)
        {
            for (i = 0; i < 64; i += 16)
            {
                for (j = 0; j < 16; j++)
                {
                    RwInt32 index;

                    if (y & 4)
                        index = SKYTWIDDLE8ROWS(i + j) ^ ((((i + j) & 1) << 5) | ((~(i + j) & 1) << 2));
                    else
                        index = SKYTWIDDLE8ROWS(i + j) ^ ((((i + j) & 1) << 5) | (((i + j) & 1) << 2));
                    bytes[i + j] = rows[index >> 4][x + (index & 0xF)];
                }
            }

            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[0] = ((RwUInt128 *)block)[0];
            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x * 2))[1] = ((RwUInt128 *)block)[1];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[0] = ((RwUInt128 *)block)[2];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x * 2))[1] = ((RwUInt128 *)block)[3];
        }
    }
}

/* Twiddles a locked 4 bit texture's pixels back into the GS's PSMT4 order, four rows at a time, a nibble at a time
 * (name invented). The copy and the block pointer as in _rwSkyRasterTwiddle8. Each nibble is picked with one conditional
 * expression, so the byte's address (and, for the high nibble, its old value) comes before the test (0x00356714). */
void _rwSkyRasterTwiddle4(RwRaster *raster)
{
    RwUInt8 rows[4][512];
    RwUInt8 block[64];
    RwInt32 y, x, row, i, j;

    for (y = 0; y < raster->height; y += 4)
    {
        RwUInt8 *bytes = block;

        for (row = 0; row < 4; row++)
        {
            for (x = 0; x < raster->width >> 1; x += 16)
                *(RwUInt128 *)&rows[row][x] = *(RwUInt128 *)(raster->cpPixels + (y + row) * raster->stride + x);
        }

        for (x = 0; x < raster->width; x += 32)
        {
            for (i = 0; i < 128; i += 32)
            {
                for (j = 0; j < 32; j++)
                {
                    RwInt32 index;

                    if (y & 4)
                        index = SKYTWIDDLE4ROWS(i + j) ^ ((((i + j) & 1) << 6) | ((~(i + j) & 1) << 2));
                    else
                        index = SKYTWIDDLE4ROWS(i + j) ^ ((((i + j) & 1) << 6) | (((i + j) & 1) << 2));
                    if (j & 1)
                        bytes[(i + j) >> 1] |= SKYNIBBLE(SKYTWIDDLE4PIXEL(rows, x, index), index & 1) << 4;
                    else
                        bytes[(i + j) >> 1] = SKYNIBBLE(SKYTWIDDLE4PIXEL(rows, x, index), index & 1);
                }
            }

            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x))[0] = ((RwUInt128 *)block)[0];
            ((RwUInt128 *)(raster->cpPixels + y * raster->stride + x))[1] = ((RwUInt128 *)block)[1];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x))[0] = ((RwUInt128 *)block)[2];
            ((RwUInt128 *)(raster->cpPixels + (y + 2) * raster->stride + x))[1] = ((RwUInt128 *)block)[3];
        }
    }
}

/* rwSTANDARDRASTERLOCK (name inferred): a camera raster or camera texture is read back from GS memory; a texture's
 * pixels are those of the mip level asked for, untwiddled from the GS's 8 and 4 bit order unless locked raw.
 * The inferred mip traversal snapshots both dimensions before the access flags, then guards the do-while loop
 * with mipLevel. This keeps the level counter's initialization before the width load (0x00356F80-0x00356F90).
 * Compute the stride before publishing the level's dimensions (0x00356FF8-0x00357014). */
RwBool SkyRasterLock(void *pixelsIn, void *rasterIn, RwInt32 accessMode)
{
    RwUInt8 **pixels = (RwUInt8 **)pixelsIn;
    RwRaster *raster = (RwRaster *)rasterIn;
    RwUInt8 mipLevel = (RwUInt8)((accessMode & 0xFF00) >> 8);

    accessMode &= 0xFF & ~rwRASTERLOCKNOFETCH;

    switch (raster->cType & rwRASTERTYPEMASK)
    {
    case rwRASTERTYPECAMERA:
        if (accessMode & ~rwRASTERLOCKREAD)
        {
            SKYRWERROR(E_RW_INVRASTERLOCKREQ);
            return FALSE;
        }
        if (mipLevel)
        {
            SKYRWERROR(E_RW_INVRASTERMIPLEVEL);
            return FALSE;
        }
        SkyRasterReadBack(raster, (RwUInt16)(skyFrame_1 & 0x1FF) << 5, (RwUInt16)((skyFrame_1 & 0x3F0000) >> 16),
                          (RwUInt16)((skyFrame_1 & 0x3F000000) >> 24));

    case rwRASTERTYPECAMERATEXTURE:
    {
        SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);

        if (raster->cFlags & rwRASTERDONTALLOCATE)
            return FALSE;
        if (accessMode & ~rwRASTERLOCKREAD)
        {
            SKYRWERROR(E_RW_INVRASTERLOCKREQ);
            return FALSE;
        }
        if (!ext->cacheEntry)
        {
            SKYRWERROR(E_RW_INVRASTERLOCKREQ);
            return FALSE;
        }
        if (mipLevel)
        {
            SKYRWERROR(E_RW_INVRASTERMIPLEVEL);
            return FALSE;
        }
        SkyRasterReadBack(raster, ext->lsb & 0x3FFF, (ext->lsb >> 14) & 0x3F, (ext->lsb >> 20) & 0x3F);
    }

    case rwRASTERTYPEZBUFFER:
        SKYRWERROR(E_RW_INVRASTERLOCKREQ);
        return FALSE;

    default:
    {
        SkyRasterExt *ext = RASTEREXTFROMRASTER(raster);
        RwInt32 rawMode, readMode, writeMode;
        RwUInt8 i;

        if ((RwUInt32)(ext->maxMipLevel >> 2) < mipLevel)
        {
            SKYRWERROR(E_RW_INVRASTERMIPLEVEL);
            return FALSE;
        }

        writeMode = accessMode & rwRASTERLOCKWRITE;
        if (writeMode)
            RpSkyTexCacheReleaseRaster(raster);

        if (!(ext->flags & 1))
        {
            readMode = accessMode & rwRASTERLOCKREAD;
            rawMode = accessMode & rwRASTERLOCKRAW;
            for (i = 0; i < mipLevel; i++)
            {
                raster->stride = (raster->depth * raster->width) >> 3;
                raster->cpPixels = (RwUInt8 *)(((RwUInt32)raster->cpPixels + 15) & ~15);
                raster->width >>= 1;
                raster->cpPixels += raster->stride * raster->height;
                raster->height >>= 1;
            }
            raster->cpPixels = (RwUInt8 *)(((RwUInt32)raster->cpPixels + 15) & ~15);
            raster->stride = (raster->depth * raster->width) >> 3;
        }
        else
        {
            RwInt32 minWidth, minHeight;
            RwInt32 width, height;

            SkyRasterMinMipSize(ext->flags, (ext->lsb >> 20) & 0x3F, &minWidth, &minHeight);
            width = raster->width;
            height = raster->height;
            i = 0;
            readMode = accessMode & rwRASTERLOCKREAD;
            rawMode = accessMode & rwRASTERLOCKRAW;
            if (mipLevel)
            {
                do
                {
                    /* sic: a level narrower than the minimum is as high as the minimum width too */
                    RwInt32 levelWidth = (width < minWidth) ? minWidth : width;
                    RwInt32 levelHeight = (height < minHeight) ? minWidth : height;

                    raster->cpPixels += (((levelWidth * levelHeight * raster->depth) >> 3) + 15) & ~15;
                    raster->cpPixels += 0x50;
                    width >>= 1;
                    height >>= 1;
                    i++;
                } while (i < mipLevel);
            }
            raster->stride = (raster->depth * ((width < minWidth) ? minWidth : width)) >> 3;
            raster->width = width;
            raster->height = height;
        }

        if (readMode)
        {
            if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8 && raster->stride >= 16 && !rawMode)
                _rwSkyRasterUntwiddle8(raster);
            else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4 && raster->stride >= 16 &&
                     !rawMode)
                _rwSkyRasterUntwiddle4(raster);
        }

        *pixels = raster->cpPixels;
        ext->lockedMipLevel = mipLevel;
        if (readMode)
            raster->privateFlags |= skyRASTERPIXELLOCKEDREAD;
        if (writeMode)
            raster->privateFlags |= skyRASTERPIXELLOCKEDWRITE;
        if (rawMode)
            raster->privateFlags |= skyRASTERPIXELLOCKEDRAW;
        return TRUE;
    }
    }
}

/* rwSTANDARDRASTERUNLOCK (GTA III's name): twiddles a texture's 8 and 4 bit pixels back for the GS, writes the
 * pixels back from the data cache, gives the raster its whole size again and rebuilds automatic mipmaps after a write */
RwBool SkyRasterUnlock(void *out, void *rasterIn, RwInt32 flags)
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
                _rwSkyRasterTwiddle8(raster);
            else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4 && raster->stride >= 16 &&
                     !(raster->privateFlags & skyRASTERPIXELLOCKEDRAW))
                _rwSkyRasterTwiddle4(raster);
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

/* Writes a native raster: readTEXFromStream's header, then the pixels and palette chunk (name invented after it).
 * SkyNativeTextureWrite calls it (0x00357A34). Its palette copy is unrolled by four (0x003575A8): the unit is built with
 * -funroll-loops -freduce-all-givs */
RwRaster *writeTEXToStream(RwStream *stream, RwRaster *raster, RwUInt32 size)
{
    SkyNativeRasterHeader header;
    SkyRasterExt *ext;
    RwUInt32 dataSize;

    if (raster->privateFlags & 0x1E)
        return NULL;

    ext = RASTEREXTFROMRASTER(raster);
    dataSize = ext->sysMemSize + ext->sysMemPalSize;
    header.width = raster->width;
    header.height = raster->height;
    header.depth = raster->depth;
    header.rasterFormat = raster->cType | (raster->cFormat << 8);
    header.version = 0;
    if (ext->flags == 2 && raster->depth == 8)
        header.version = 1;
    if (ext->flags & 1)
        header.version = 2;
    header.lsb = ext->lsb;
    header.msb = ext->msb;
    header.palOffset = ext->palOffset;
    header.maxMipLevel = ext->maxMipLevel;
    header.miptbp1Lsb = ext->miptbp1Lsb;
    header.miptbp1Msb = ext->miptbp1Msb;
    header.miptbp2Lsb = ext->miptbp2Lsb;
    header.miptbp2Msb = ext->miptbp2Msb;
    header.sysMemSize = ext->sysMemSize;
    header.sysMemPalSize = ext->sysMemPalSize;
    header.nTexCacheSize = ext->nTexCacheSize;
    header.mipmapKL = ext->mipmapKL;

    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(header), rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&header, sizeof(header)))
        return NULL;
    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, dataSize, rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;

    if (header.version < 2)
    {
        if (!RwStreamWrite(stream, raster->cpPixels, dataSize))
            return NULL;
    }
    else if (header.version == 2)
    {
        if (!RwStreamWrite(stream, ((SkyRasterPacket *)raster->originalPixels)->pixels, ext->sysMemSize))
            return NULL;
        if (raster->cFlags & 0x40)
        {
            SkyRasterPacket *packets = (SkyRasterPacket *)raster->originalPixels;
            RwUInt128 *src = (RwUInt128 *)raster->palette;
            RwUInt128 *dst = (RwUInt128 *)packets[packets->numLevels].pixels;

            if (dst != src)
            {
                RwInt32 n;

                for (n = ext->sysMemPalSize - 80; n; n -= sizeof(RwUInt128))
                    *dst++ = *src++;
            }
        }
        if (ext->sysMemPalSize && !RwStreamWrite(stream, raster->palette - 80, ext->sysMemPalSize))
            return NULL;
    }
    else
        return NULL;

    return raster;
}

/* Reads a native raster: its header, then its pixels (and palette) chunk. Defined after SkyNativeTextureRead, its only
 * caller, which calls it out of line (0x00357B54); the unit's frame layout (each error's RwError in its own slot,
 * 0x003578F8 and 0x00357928) needs -fstrict-aliasing */
RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 unused)
{
    SkyNativeRasterHeader header;
    RwUInt32 length, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;

    if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
    {
        RwRaster *raster;
        SkyRasterExt *ext;
        RwInt32 mipLevels;

        memset(&header, 0, sizeof(header));
        if (!RwStreamReadInt32(stream, (RwInt32 *)&header, length))
            return NULL;

        if (header.version < 2)
            skyReadingOldNativeTexture = 1;
        mipLevels = skyMaxMipLevels;
        skyMaxMipLevels = (header.maxMipLevel >> 2) + 1;
        raster = RwRasterCreate(header.width, header.height, header.depth, header.rasterFormat);
        skyMaxMipLevels = mipLevels;
        skyReadingOldNativeTexture = 0;
        if (!raster)
            return NULL;

        ext = RASTEREXTFROMRASTER(raster);
        ext->lsb = header.lsb;
        ext->msb = header.msb;
        ext->palOffset = header.palOffset;
        ext->maxMipLevel = (RwUInt8)header.maxMipLevel;
        ext->miptbp1Lsb = header.miptbp1Lsb;
        ext->miptbp1Msb = header.miptbp1Msb;
        ext->miptbp2Lsb = header.miptbp2Lsb;
        ext->miptbp2Msb = header.miptbp2Msb;
        ext->sysMemSize = header.sysMemSize;
        ext->sysMemPalSize = header.sysMemPalSize;
        ext->nTexCacheSize = header.nTexCacheSize;
        ext->mipmapKL = header.mipmapKL;

        if (header.version < 2)
        {
            raster->palette = raster->cpPixels + ext->sysMemSize;
            if (header.version == 1)
            {
                if (ext->flags & 1)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                ext->flags |= 2;
            }
            else
            {
                if (ext->flags & 1)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                ext->flags &= ~2;
            }
        }

        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        {
            RwRasterDestroy(raster);
            return NULL;
        }

        if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
        {
            if (header.version < 2)
            {
                RwUInt32 size = RwStreamRead(stream, raster->cpPixels, length);

                if (size != length)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                SyncDCache(raster->cpPixels, raster->cpPixels + size + 127);
            }
            else if (header.version == 2)
            {
                if (RwStreamRead(stream, ((RwUInt8 **)raster->originalPixels)[1], ext->sysMemSize) != ext->sysMemSize)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                if (ext->sysMemPalSize &&
                    RwStreamRead(stream, raster->palette - 80, ext->sysMemPalSize) != ext->sysMemPalSize)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                SyncDCache(((RwUInt8 **)raster->originalPixels)[1], raster->palette - 80 + ext->sysMemPalSize + 127);
            }
            else
            {
                RwRasterDestroy(raster);
                return NULL;
            }
        }
        else
        {
            RWERRORCORE((E_RW_BADVERSION));
            return NULL;
        }

        return raster;
    }
    else
    {
        RWERRORCORE((E_RW_BADVERSION));
        return NULL;
    }
}

RwBool SkyNativeTextureRead(void *streamIn, void *textureOut, RwInt32 unused)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture **texture = (RwTexture **)textureOut;
    RwUInt32 length, version;
    RwBool success;

    *texture = NULL;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return FALSE;

    success = version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION;
    if (success)
    {
        struct SkyNativeTextureReadHeader header;
        RwChar name[rwTEXTURESTREAMNAMELENGTH];
        RwChar mask[rwTEXTURESTREAMNAMELENGTH];
        RwRaster *raster;
        RwTexture *result;
        RwInt32 u, v;

        memset(&header, 0, sizeof(header));
        if (RwStreamRead(stream, &header, length) != length)
            return FALSE;
        if (header.platform != skyNativeTexturePlatform)
            return FALSE;
        if (!_rwStringStreamFindAndRead(name, stream))
            return FALSE;
        if (!_rwStringStreamFindAndRead(mask, stream))
            return FALSE;
        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
            return FALSE;

        if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
        {
            raster = readTEXFromStream(stream, length);
            if (!raster)
                return FALSE;
        }
        else
        {
            RwError error;
            error.pluginID = rwID_COREPLUGIN;
            error.errorCode = _rwerror(E_RW_BADVERSION);
            RwErrorSet(&error);
            return FALSE;
        }

        *texture = RwTextureCreate(raster);
        if (!*texture)
        {
            RwRasterDestroy(raster);
            return FALSE;
        }

        RwTextureSetName(*texture, name);
        RwTextureSetMaskName(*texture, mask);
        result = *texture;
        RwTextureSetFilterMode(result, header.filterAddressing & rwTEXTUREFILTERMODEMASK);
        u = (header.filterAddressing >> 8) & 0xF;
        v = (header.filterAddressing >> 12) & 0xF;
        if (v == 0)
            v = u;
        RwTextureSetAddressingU(result, u);
        RwTextureSetAddressingV(result, v);
    }
    else
    {
        RWERRORCORE((E_RW_BADVERSION));
    }

    return success;
}

/* Resets the render state shadows and sends the GS their defaults (RpSkyResume calls it too).
 * The inferred initialization order builds CLAMP before PABE, reuses one temporary for the wide GIF/TEXA/DIMX
 * values and sets the dither shadow with DIMX (0x00357C94-0x00357D38). */
void _rwSkyInitRenderState(void)
{
    RwUInt128 gifTag, alpha, clamp, pabe, texa, dimx, colclamp;
    u_long tmp;

    skyDestBlend = 3;
    skyTex1_1 = 0x60;
    skySrcBlend = 2;
    skyCullMode = 2;
    skyAlpha_1 = skyAlphaBlendTableDefault[0];
    skyPrim_State = 8;
    skyVertexAlpha = FALSE;
    skyAlphaTex = FALSE;
    skyTextureRaster = NULL;
    skyClamp_1 = 0;

    tmp = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    MAKE128(gifTag, SCE_GIF_PACKED_AD, tmp);
    MAKE128(alpha, SCE_GS_ALPHA_1, skyAlpha_1);
    MAKE128(clamp, SCE_GS_CLAMP_1, skyClamp_1);
    MAKE128(pabe, SCE_GS_PABE, 0);
    tmp = (u_long)0x80 << 32;
    MAKE128(texa, SCE_GS_TEXA, tmp);
    tmp = 0x6071243571603524L;
    MAKE128(dimx, SCE_GS_DIMX, tmp);
    skyDither = 1;
    MAKE128(colclamp, SCE_GS_COLCLAMP, 1);

    _rwDMAOpenVIFPkt(0x80000000, 7);
    ADD_TO_PKT(gifTag);
    ADD_TO_PKT(alpha);
    ADD_TO_PKT(clamp);
    ADD_TO_PKT(pabe);
    ADD_TO_PKT(texa);
    ADD_TO_PKT(dimx);
    ADD_TO_PKT(colclamp);

    SkyRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    SkyRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

/* The device's open (rwDEVICESYSTEMOPEN; name invented): makes COP2 usable, builds the fog tables' packets (linear,
 * exponential and exponential squared, and one with no fog) and selects the default video mode (88) and the linear
 * fog.
 * Identical packet headers use chained assignments (inferred from 0x00357E7C-0x00357F3C); the final header's
 * low half is a direct zero, while the other wide constants share the packet temporaries. */
RwBool SkyOpen(void)
{
    RwUInt128 ltmp;
    u_long tmp, tmp1;
    RwUInt32 status, statusMask;
    RwInt32 i, j;

    /* Enable COP2 (VU0 macro mode) through Status.CU2 (0x00357E4C-0x00357E58).
     * TODO(#1537): replace this inferred assembly block with a verified SDK helper or intrinsic. ee-gcc 2.95 has
     * no COP0 builtins; separate read/write blocks with a C OR exchange the status and mask registers. */
    __asm__ volatile("mfc0 %0, $12\n\t"
                     "lui %1, 0x4000\n\t"
                     "or %0, %1, %0\n\t"
                     "mtc0 %0, $12"
                     : "=&r"(status), "=&r"(statusMask));

    tmp = 0xF000000DL;
    tmp1 = 0x0500000001000102L;
    MAKE128(ltmp, tmp1, tmp);
    ((RwUInt128 *)&skyFogTableLinear)[0] = ((RwUInt128 *)&skyFogTableExp)[0] =
        ((RwUInt128 *)&skyFogTableExp2)[0] = ((RwUInt128 *)&skyFogTableNone)[0] = ltmp;

    tmp = 0x3F3F3F3F20000000L;
    tmp1 = 0x71304001L;
    MAKE128(ltmp, tmp1, tmp);
    ((RwUInt128 *)&skyFogTableLinear)[1] = ((RwUInt128 *)&skyFogTableExp)[1] =
        ((RwUInt128 *)&skyFogTableExp2)[1] = ((RwUInt128 *)&skyFogTableNone)[1] = ltmp;

    tmp1 = 0x7130420200000000L;
    MAKE128(ltmp, tmp1, 0);
    ((RwUInt128 *)&skyFogTableLinear)[7] = ((RwUInt128 *)&skyFogTableExp)[7] =
        ((RwUInt128 *)&skyFogTableExp2)[7] = ((RwUInt128 *)&skyFogTableNone)[7] = ltmp;

    /* The linear slope is rounded to four decimals (0x00663250); the squared exponential uses the
     * product of two single-precision reciprocals (0x00663258). */
    for (i = 0, j = 95; i < 96; i++, j--)
    {
        if (!(j & 1))
        {
            skyFogTableLinear.even[j >> 1] = (RwInt32)(255.0f - (RwReal)i * 2.6842f) << 4;
            skyFogTableExp.even[j >> 1] = (RwInt32)(255.0f / powf(256.0f, (RwReal)i * (1.0f / 95.0f))) << 4;
            skyFogTableExp2.even[j >> 1] =
                (RwInt32)(255.0f / powf(256.0f, (RwReal)i * ((RwReal)i * ((1.0f / 95.0f) * (1.0f / 95.0f))))) << 4;
        }
        else
        {
            skyFogTableLinear.odd[j >> 1] = (RwInt32)(255.0f - (RwReal)i * 2.6842f) << 4;
            skyFogTableExp.odd[j >> 1] = (RwInt32)(255.0f / powf(256.0f, (RwReal)i * (1.0f / 95.0f))) << 4;
            skyFogTableExp2.odd[j >> 1] =
                (RwInt32)(255.0f / powf(256.0f, (RwReal)i * ((RwReal)i * ((1.0f / 95.0f) * (1.0f / 95.0f))))) << 4;
        }
    }

    SyncDCache(&skyFogTableLinear, (RwUInt8 *)&skyFogTableLinear + 0x15F);
    SyncDCache(&skyFogTableExp, (RwUInt8 *)&skyFogTableExp + 0x15F);
    SyncDCache(&skyFogTableExp2, (RwUInt8 *)&skyFogTableExp2 + 0x15F);
    SyncDCache(&skyFogTableNone, (RwUInt8 *)&skyFogTableNone + 0x15F);

    skyFogTable = &skyFogTableLinear;
    skyVideoModeIndex = 88;
    skyDeviceStarted = FALSE;
    if (skyVideoModes[88].depth == 32)
    {
        skyCameraRasterFormat = 0x500;
    }
    else
    {
        skyCameraRasterFormat = 0x100;
    }

    return TRUE;
}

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
        _rwMatrixSetMultFn(matrixASMMult);
        _rwVectorSetMultFn(_rwSkyV3dTransformPoint, _rwSkyV3dTransformPoints, _rwSkyV3dTransformVector,
                           _rwSkyV3dTransformVectors);
    }

    RwMatrixSetIdentity(&skyCameraViewMatrix);
    skyCameraUpdateCount = 0xDEADDEAD;

    return result;
}

/* Builds the four packets that copy a frame buffer to the display buffers (name invented; the device's start calls
 * it, 0x0035992C): FRAME, XYOFFSET, SCISSOR, TEST, ZBUF, DTHE and CLAMP, the frame buffer as the texture and a
 * sprite scaled from the frame to the display size, per frame and field.
 * field is set with the shift and again with the mask (sra $t4 then andi $t4, 0x00358358): the game keeps it in
 * $t4 across the three __floatdisf calls, saved around them in caller-save's slot (sq/lq at 0x60, the GPRs' save
 * mode being TImode, so the frame is 0x130), which global.c's CALLER_SAVE_PROFITABLE only allows above 4 refs per
 * call crossed (13 loop-weighted refs; one statement gives 10 and a call-saved register).
 * Every register but the clip-mode test's goes through tmp, the constant zeros and the draw environment's loads too
 * (the game's ld straight into $t2, 0x0035883C; daddu $t2, $zero, $zero, 0x00358440), the clamp's maxima are long
 * arithmetic (daddiu, 0x003584B0) and the loop's bound is unsigned (sltiu, 0x00358890) while i stays signed for
 * field's shift (sra, 0x00358358).
 * The computed registers (ZBUF, CLAMP, TEX0, TEX1, ST, XYZ2) are written out field by field from the highest down,
 * not with the SCE_GS_SET_* macros: fold moves a constant field out of the way differently for each order, and the
 * high-first order gives the game's (zbp | ZMSK) before the PSM's or (0x003584DC), the clamp's maxima or'd before
 * its modes (0x003584E8), TEX0's PSM or'd last into the arms' value and FBP's shift after the arms' tail
 * (0x003585F8), and t's bits shifted first in each ST (0x003586F8). With the macros' order the register block's
 * values were built in a different order and its store addresses (index copy + buf) were scheduled early, which
 * put ltmp, tmp1 and tmp one register up.
 * TEX1's filters are a variable set after field's test (li $v0, 1 then sll 5 and sll 6, 0x00358604): set once in
 * the loop past a branch, loop.c leaves it and its shifts in the loop, cse doesn't see it at TEX1 and gcse can't put
 * a constant in a shift, so local-alloc's REG_EQUIV has reload load the 1 where it is used. Set at the top of the
 * loop it is hoisted with the shifts (one constant, 0x61).
 * Each ST pair's s is taken as bits before t's conversion: the first's crosses the second __floatdisf (the game's
 * mfc1 into $s0, 0x003586A0) and outranks buf in global allocation, so buf is in $s1 and buffers in $s2; the
 * second's is a value of its own in $a0 across t's branches (0x00358780). The first t tests field the other way
 * round from the second (beqz, 0x003586B0). */
void SkyBuildDisplayChains(SkyDisplayBuffers *buffers)
{
    RwInt32 i;
    RwUInt32 xScale, yScale, yScaleField;
    u_long lxScale, lyScaleField, lyScale;

    xScale = (RwUInt32)((RwReal)skyDisplayMode.frameWidth * 8.0f / (RwReal)skyDisplayMode.displayWidth + 0.5f);
    yScale = (RwUInt32)((RwReal)skyDisplayMode.frameHeight * 8.0f / (RwReal)skyDisplayMode.displayHeight + 0.5f);
    yScaleField = (RwUInt32)((RwReal)skyDisplayMode.frameHeight * 16.0f / (RwReal)skyDisplayMode.displayHeight + 0.5f);

    lxScale = xScale;
    lyScaleField = yScaleField;
    lyScale = yScale;

    for (i = 0; i < 4U; i++)
    {
        u_long128 *buf;
        u_long128 ltmp;
        u_long tmp, tmp1;
        RwInt32 n = 0;
        RwInt32 field;
        RwReal s, t;
        RwUInt32 sBits;
        RwUInt32 sBits2;
        RwUInt32 filter;

        if (i == 0)
        {
            buf = skyDisplayChain0;
        }
        else if (i == 1)
        {
            buf = skyDisplayChain1;
        }
        else if (i == 2)
        {
            buf = skyDisplayChain2;
        }
        else
        {
            buf = skyDisplayChain3;
        }

        field = 0;
        if (!(skyDisplayMode.flags & 2))
        {
            field = i >> 1;
            field &= 1;
        }

        filter = SCE_GS_LINEAR;

        /* the DMA tag and the GIF tag for 18 registers */
        tmp = 0x70000013;
        tmp1 = 0;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;
        tmp = SCE_GIF_SET_TAG(18, 1, 0, 0, 0, 1);
        tmp1 = SCE_GIF_PACKED_AD;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        if (field)
        {
            tmp = SKYDISPLAYFRAME(buffers->shadow.disp[0].dispfb);
        }
        else
        {
            tmp = SKYDISPLAYFRAME(buffers->dBuff.disp[0].dispfb);
        }
        tmp1 = SCE_GS_FRAME_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = 0;
        tmp1 = SCE_GS_XYOFFSET_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = SCE_GS_SET_SCISSOR(0, 0x7FFF, 0, 0x7FFF);
        tmp1 = SCE_GS_SCISSOR_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
        tmp1 = SCE_GS_TEST_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = ((u_long)1 << 32) | (buffers->dBuff.draw11.zbuf1.PSM << 24) | buffers->dBuff.draw11.zbuf1.ZBP;
        tmp1 = SCE_GS_ZBUF_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp1 = SCE_GS_DTHE;
        MAKE128(ltmp, tmp1, (RwUInt32)skyDisplayMode.displayDepth < 24);
        buf[n++] = ltmp;

        tmp = ((u_long)(skyDisplayMode.frameHeight - 1L) << 34) | ((u_long)(skyDisplayMode.frameWidth - 1L) << 14) |
              (2 << 2) | 2;
        tmp1 = SCE_GS_CLAMP_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        /* the frame buffer as the texture */
        if (i & 1)
        {
            tmp = ((u_long)1 << 35) | ((u_long)10 << 30) | ((u_long)10 << 26) | (buffers->dBuff.draw11.frame1.PSM << 20) |
                  ((RwUInt32)skyDisplayMode.frameWidth >> 6 << 14) | ((RwUInt32)buffers->dBuff.draw11.frame1.FBP << 5);
        }
        else
        {
            tmp = ((u_long)1 << 35) | ((u_long)10 << 30) | ((u_long)10 << 26) | (buffers->dBuff.draw01.frame1.PSM << 20) |
                  ((RwUInt32)skyDisplayMode.frameWidth >> 6 << 14) | ((RwUInt32)buffers->dBuff.draw01.frame1.FBP << 5);
        }
        tmp1 = SCE_GS_TEX0_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = (filter << 6) | (filter << 5) | 1; /* MMIN, MMAG, LCM */
        tmp1 = SCE_GS_TEX1_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 0, 0, 0);
        tmp1 = SCE_GS_PRIM;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        tmp = (u_long)0x3F800000 << 32; /* Q 1.0f */
        tmp1 = SCE_GS_RGBAQ;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        /* the sprite: texel coordinates in 1/16384ths, the corners in 1/16ths */
        s = (RwReal)(long)lxScale * (1.0f / 16384.0f);
        sBits = *(RwUInt32 *)&s;
        t = (RwReal)(long)(!field ? lyScale : lyScaleField) * (1.0f / 16384.0f);
        tmp = ((u_long)*(RwUInt32 *)&t << 32) | sBits;
        tmp1 = SCE_GS_ST;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;
        tmp = 0;
        tmp1 = SCE_GS_XYZ2;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        s = (RwReal)(RwUInt32)((skyDisplayMode.frameWidth << 4) + xScale) * (1.0f / 16384.0f);
        sBits2 = *(RwUInt32 *)&s;
        t = (RwReal)(RwUInt32)((skyDisplayMode.frameHeight << 4) + (field ? yScaleField : yScale)) * (1.0f / 16384.0f);
        tmp = ((u_long)*(RwUInt32 *)&t << 32) | sBits2;
        tmp1 = SCE_GS_ST;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;
        tmp = (skyDisplayMode.displayHeight << 20) | (skyDisplayMode.displayWidth << 4);
        tmp1 = SCE_GS_XYZ2;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        /* the draw environment back */
        tmp = skyXyoffset_1;
        tmp1 = SCE_GS_XYOFFSET_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;
        tmp = *(u_long *)&buffers->dBuff.draw01.frame1;
        tmp1 = SCE_GS_FRAME_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;
        tmp = *(u_long *)&buffers->dBuff.draw01.zbuf1;
        tmp1 = SCE_GS_ZBUF_1;
        MAKE128(ltmp, tmp1, tmp);
        buf[n++] = ltmp;

        SyncDCache(buf, (RwUInt8 *)&buf[n] + 0x7F);
    }

    buffers->chain[0] = skyDisplayChain0;
    buffers->chain[1] = skyDisplayChain1;
    buffers->chain[2] = skyDisplayChain2;
    buffers->chain[3] = skyDisplayChain3;
}

/* Checks the display mode the device is to start with and fills in its GS mode and raster formats (the device's
 * start, 0x0035904C; name invented). Every `return FALSE` shares the first one's code (0x00358950): cross-jumping
 * (jump2) merges each into the first only while each later one starts with a label or a branch around it, so the
 * raster format and memory checks are one condition each */
RwBool SkyCheckDisplayMode(void)
{
    RwUInt32 frameSize, displaySize, zBufferSize, memory;
    RwInt32 format, depth;

    if (!skyDisplayMode.gsMode)
    {
        if (skyDisplayMode.displayHeight != 224 && skyDisplayMode.displayHeight != 448 &&
            skyDisplayMode.displayHeight != 256 && skyDisplayMode.displayHeight != 480 &&
            skyDisplayMode.displayHeight != 512)
        {
            return FALSE;
        }

        if (skyDisplayMode.displayHeight == 480)
        {
            skyDisplayMode.gsMode = SCE_GS_DTV480P;
        }
        else if (skyDisplayMode.displayHeight == 256 || skyDisplayMode.displayHeight == 512)
        {
            skyDisplayMode.gsMode = SCE_GS_PAL;
        }
        else
        {
            skyDisplayMode.gsMode = SCE_GS_NTSC;
        }
    }

    if (skyDisplayMode.gsMode != SCE_GS_NTSC && skyDisplayMode.gsMode != SCE_GS_DTV480P &&
        skyDisplayMode.gsMode != SCE_GS_PAL)
    {
        return FALSE;
    }

    /* both buffer counts at once (0x003589C8) */
    if (skyDisplayMode.sharedDisplay && *(RwUInt16 *)skyDisplayMode.fieldData != 0x202)
    {
        return FALSE;
    }

    if ((skyDisplayMode.fieldData[0] < 1 || skyDisplayMode.fieldData[0] > 2) ||
        (skyDisplayMode.fieldData[1] < 1 || skyDisplayMode.fieldData[1] > 2) ||
        (skyDisplayMode.frameDepth != 16 && skyDisplayMode.frameDepth != 32) ||
        (skyDisplayMode.displayDepth != 16 && skyDisplayMode.displayDepth != 32))
    {
        return FALSE;
    }

    SKYBUFFERSIZE(frameSize, skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyDisplayMode.frameDepth);
    SKYBUFFERSIZE(displaySize, skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, skyDisplayMode.displayDepth);
    SKYBUFFERSIZE(zBufferSize, skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyZBufferDepth);

    if (skyDisplayMode.sharedDisplay && frameSize < displaySize)
    {
        return FALSE;
    }

    format = skyDisplayMode.frameRasterFormat;
    if (format)
    {
        depth = skyDisplayMode.frameDepth;
        if ((depth == 16 && format != rwRASTERFORMAT1555) || (depth == 32 && format != rwRASTERFORMAT8888))
        {
            return FALSE;
        }
    }
    else
    {
        skyDisplayMode.frameRasterFormat = (skyDisplayMode.frameDepth == 16) ? rwRASTERFORMAT1555 : rwRASTERFORMAT8888;
    }

    format = skyDisplayMode.displayRasterFormat;
    if (format)
    {
        depth = skyDisplayMode.displayDepth;
        if ((depth == 16 && format != rwRASTERFORMAT1555) || (depth == 32 && format != rwRASTERFORMAT8888))
        {
            return FALSE;
        }
    }
    else
    {
        skyDisplayMode.displayRasterFormat =
            (skyDisplayMode.displayDepth == 16) ? rwRASTERFORMAT1555 : rwRASTERFORMAT8888;
    }

    /* the GS's 4MB */
    memory = frameSize * skyDisplayMode.fieldData[0];
    if ((!skyDisplayMode.sharedDisplay && displaySize * skyDisplayMode.fieldData[1] + memory + zBufferSize > 0x400000) ||
        (skyDisplayMode.sharedDisplay && memory + zBufferSize > 0x400000))
    {
        return FALSE;
    }

    return TRUE;
}

/* The device's start (rwDEVICESYSTEMSTART, 0x00359B68): clears the GS, sets the video mode up, lays the frame,
 * display and Z buffers out in the GS's memory, gives the rest to the texture cache and starts the DMA.
 * It calls _rwDMAResetPaths (badma.c's) where gcc would inline a definition from this file (0x00358F48). skyDBuffDc is
 * used directly, not through a pointer (each block works its addresses out from the symbol again, 0x00359344), the
 * page counts are a plain-braces macro (scheduled into the stores around them, 0x00359350), the XYOFFSET split is
 * signed (dsra, 0x003598D4) and the failed hook falls through to the one `return result`.
 * The second field's display settings are made a display at a time (its masks' registers, 0x003595C0), and the
 * XYOFFSET copy comes first, as a u_long: its destination is the base cse makes for the block's addresses
 * (draw11.xyoffset1, 0x00359718; a struct copy takes the symbol's own address).
 * The D_STAT clear after the first sync comes before the XYOFFSET copy and the TEST bits: that gives the block's
 * schedule and registers (the TEST bits in $a1, the D_STAT address in $a0, 0x0035971C) and the sync loop's bnel.
 * The register shadows are copied before the XYOFFSET split, and the offset is stored before its x and y parts: that
 * gives the shifts' registers (the x offset's in $v0, 0x003598D4) and the loads' (FRAME, ZBUF then TEST). */
RwBool SkyDeviceSystemStart(void)
{
    RwUInt32 base, pages;
    RwBool result;
    long xyOffset;
    u_long128 ltmp;

    skyClearPacket.tag.NLOOP = 1;
    skyClearPacket.tag.EOP = 1;
    skyClearPacket.tag.pad16 = 0;
    skyClearPacket.tag.id = 0;
    skyClearPacket.tag.PRE = 0;
    skyClearPacket.tag.PRIM = 0;
    skyClearPacket.tag.FLG = 0;
    skyClearPacket.tag.NREG = 12;
    skyClearPacket.tag.REGS0 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS1 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS2 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS3 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS4 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS5 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS6 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS7 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS8 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS9 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS10 = SCE_GIF_PACKED_AD;
    skyClearPacket.tag.REGS11 = SCE_GIF_PACKED_AD;

    /* a 1024x1024 sprite over the whole of the GS's memory */
    skyClearPacket.ad[0][0] = 0;
    skyClearPacket.ad[0][1] = SCE_GS_ALPHA_1;
    skyClearPacket.ad[1][0] = SCE_GS_SET_FRAME(0, 16, 0, 0);
    skyClearPacket.ad[1][1] = SCE_GS_FRAME_1;
    skyClearPacket.ad[2][0] = 1;
    skyClearPacket.ad[2][1] = SCE_GS_PRMODECONT;
    skyClearPacket.ad[3][0] = SCE_GS_SET_SCISSOR(0, 1023, 0, 1023);
    skyClearPacket.ad[3][1] = SCE_GS_SCISSOR_1;
    skyClearPacket.ad[4][0] = SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1);
    skyClearPacket.ad[4][1] = SCE_GS_TEST_1;
    skyClearPacket.ad[5][0] = 0;
    skyClearPacket.ad[5][1] = SCE_GS_XYOFFSET_1;
    skyClearPacket.ad[6][0] = SCE_GS_SET_ZBUF(0x100, 10, 1);
    skyClearPacket.ad[6][1] = SCE_GS_ZBUF_1;
    skyClearPacket.ad[7][0] = SCE_GS_PRIM_SPRITE;
    skyClearPacket.ad[7][1] = SCE_GS_PRIM;
    skyClearPacket.ad[8][0] = 0;
    skyClearPacket.ad[8][1] = SCE_GS_RGBAQ;
    skyClearPacket.ad[9][0] = 0;
    skyClearPacket.ad[9][1] = SCE_GS_XYZ2;
    skyClearPacket.ad[10][0] = 0;
    skyClearPacket.ad[10][1] = SCE_GS_RGBAQ;
    skyClearPacket.ad[11][0] = SCE_GS_SET_XYZ(0x3FFF, 0x3FFF, 0);
    skyClearPacket.ad[11][1] = SCE_GS_XYZ2;
    SyncDCache(&skyClearPacket, (RwUInt8 *)(&skyClearPacket + 1) + 0x7F);

    _rwDMAResetPaths();
    sceGsSyncV(0);

    if (skyVideoModeIndex != -1)
    {
        *(RwVideoMode *)&skyDisplayMode.frameWidth = skyVideoModes[skyVideoModeIndex];
        *(RwVideoMode *)&skyDisplayMode.displayWidth = skyVideoModes[skyVideoModeIndex];

        if (skyDisplayMode.flags & 0x100)
        {
            /* interlaced: one field's lines, one buffer of each */
            skyDisplayMode.displayHeight >>= 1;
            skyDisplayMode.fieldData[0] = 1;
            skyDisplayMode.fieldData[1] = 1;
            if (skyFrameBufferWidth)
            {
                skyDisplayMode.displayWidth = skyFrameBufferWidth;
            }
            else
            {
                skyFrameBufferWidth = skyDisplayMode.displayWidth;
            }
            skyDisplayMode.sharedDisplay = FALSE;
        }
        else
        {
            skyDisplayMode.fieldData[0] = 2;
            skyDisplayMode.fieldData[1] = 2;
            skyDisplayMode.sharedDisplay = TRUE;
        }
        skyDisplayMode.gsMode = 0;
    }

    if (!SkyCheckDisplayMode())
    {
        return FALSE;
    }

    skyCurrentVideoMode = (const RwVideoMode *)&skyDisplayMode;

    if (skyDisplayMode.gsMode == SCE_GS_DTV480P)
    {
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, SCE_GS_DTV480P, SCE_GS_FRAME);
    }
    else if (skyDisplayMode.flags & 4)
    {
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);
    }
    else if (skyDisplayMode.flags & 2)
    {
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FIELD);
    }
    else if (skyDisplayMode.flags & 0x100)
    {
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);
    }
    else
    {
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);
    }

    sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), &skyClearPacket, sizeof(skyClearPacket) / 16);
    while (sceGsSyncPath(1, 0))
    {
    }
    DPUT_D_STAT(1 << SCE_DMA_GIF);

    sceGsSetDefDispEnv(&skyDBuffDc.dBuff.disp[0],
                       (skyDisplayMode.displayDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                       skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, 0, 0);
    sceGsSetDefDispEnv(&skyDBuffDc.dBuff.disp[1],
                       (skyDisplayMode.displayDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                       skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, 0, 0);
    sceGsSetDefDrawEnv(&skyDBuffDc.dBuff.draw01, (skyDisplayMode.frameDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                       skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, SCE_GS_ZGEQUAL,
                       (skyZBufferDepth == 16) ? SCE_GS_PSMZ16S : SCE_GS_PSMZ24);
    sceGsSetDefDrawEnv2(&skyDBuffDc.dBuff.draw02, (skyDisplayMode.frameDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                        skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, SCE_GS_ZGEQUAL,
                        (skyZBufferDepth == 16) ? SCE_GS_PSMZ16S : SCE_GS_PSMZ24);
    sceGsSetDefDrawEnv(&skyDBuffDc.dBuff.draw11, (skyDisplayMode.frameDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                       skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, SCE_GS_ZGEQUAL,
                       (skyZBufferDepth == 16) ? SCE_GS_PSMZ16S : SCE_GS_PSMZ24);
    sceGsSetDefDrawEnv2(&skyDBuffDc.dBuff.draw12, (skyDisplayMode.frameDepth == 16) ? SCE_GS_PSMCT16S : SCE_GS_PSMCT32,
                        skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, SCE_GS_ZGEQUAL,
                        (skyZBufferDepth == 16) ? SCE_GS_PSMZ16S : SCE_GS_PSMZ24);

    /* as sceGsSetDefDBuffDc has them */
    MAKE128(ltmp, 0, 0);
    *(u_long128 *)&skyDBuffDc.dBuff.giftag0 = ltmp;
    *(u_long128 *)&skyDBuffDc.dBuff.giftag1 = ltmp;
    skyDBuffDc.dBuff.giftag0.NLOOP = 16;
    skyDBuffDc.dBuff.giftag0.EOP = 1;
    skyDBuffDc.dBuff.giftag0.NREG = 1;
    skyDBuffDc.dBuff.giftag0.REGS0 = SCE_GIF_PACKED_AD;
    skyDBuffDc.dBuff.giftag1.NLOOP = 16;
    skyDBuffDc.dBuff.giftag1.EOP = 1;
    skyDBuffDc.dBuff.giftag1.NREG = 1;
    skyDBuffDc.dBuff.giftag1.REGS0 = SCE_GIF_PACKED_AD;

    /* the buffers in the GS's memory: the display buffers, then the frame buffers, then the Z buffer */
    if (skyDisplayMode.sharedDisplay)
    {
        SKYBUFFERPAGES(base, skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyDisplayMode.frameDepth);
        skyDBuffDc.dBuff.disp[1].dispfb.FBP = base;
        skyDBuffDc.dBuff.draw01.frame1.FBP = base;
        skyDBuffDc.dBuff.draw02.frame2.FBP = base;
        base <<= 1;
    }
    else
    {
        SKYBUFFERPAGES(base, skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, skyDisplayMode.displayDepth);
        if (skyDisplayMode.fieldData[1] == 2)
        {
            skyDBuffDc.dBuff.disp[1].dispfb.FBP = base;
            base <<= 1;
        }
        skyDBuffDc.dBuff.draw11.frame1.FBP = base;
        skyDBuffDc.dBuff.draw12.frame2.FBP = base;

        SKYBUFFERPAGES(pages, skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyDisplayMode.frameDepth);
        if (skyDisplayMode.fieldData[0] == 2)
        {
            base += pages;
        }
        skyDBuffDc.dBuff.draw01.frame1.FBP = base;
        skyDBuffDc.dBuff.draw02.frame2.FBP = base;
        base += pages;
    }

    skyDBuffDc.dBuff.draw01.zbuf1.ZBP = base;
    skyDBuffDc.dBuff.draw02.zbuf2.ZBP = base;
    skyDBuffDc.dBuff.draw11.zbuf1.ZBP = base;
    skyDBuffDc.dBuff.draw12.zbuf2.ZBP = base;
    SKYBUFFERPAGES(pages, skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyZBufferDepth);
    skyTexCacheBase = (base + pages) << 11;

    if (skyDisplayMode.flags & 2)
    {
        if (skyDisplayMode.flags & 0x200)
        {
            /* the second field's: a line down, blended over the first */
            skyDBuffDc.shadow.field.display0 = skyDBuffDc.dBuff.disp[0].display;
            skyDBuffDc.shadow.field.dispfb0 = skyDBuffDc.dBuff.disp[0].dispfb;
            skyDBuffDc.shadow.field.display1 = skyDBuffDc.dBuff.disp[1].display;
            skyDBuffDc.shadow.field.dispfb1 = skyDBuffDc.dBuff.disp[1].dispfb;
            skyDBuffDc.dBuff.disp[0].pmode.ALP = 0x80;
            skyDBuffDc.dBuff.disp[0].dispfb.DBY = 1;
            skyDBuffDc.dBuff.disp[0].display.DH = skyDBuffDc.dBuff.disp[0].display.DH - 1;
            skyDBuffDc.dBuff.disp[0].pmode.EN1 = 1;
            skyDBuffDc.dBuff.disp[0].pmode.EN2 = 1;
            skyDBuffDc.dBuff.disp[1].pmode.ALP = 0x80;
            skyDBuffDc.dBuff.disp[1].dispfb.DBY = 1;
            skyDBuffDc.dBuff.disp[1].display.DH = skyDBuffDc.dBuff.disp[1].display.DH - 1;
            skyDBuffDc.dBuff.disp[1].pmode.EN1 = 1;
            skyDBuffDc.dBuff.disp[1].pmode.EN2 = 1;
        }
        SyncDCache(&skyDBuffDc, (RwUInt8 *)&skyDBuffDc + 0x44F);
    }

    skyTexCacheOpenCache(skyTexCacheBase, 0x100000 - skyTexCacheBase);
    skyTexCacheOpened = 1;
    skyTexCacheRestoreRequired = FALSE;
    skyGraphicsSuspended = 0;
    sceDmaSend(sceDmaGetChan(SCE_DMA_VIF1), skyStartVif1Chain);
    while (sceGsSyncPath(1, 0))
    {
    }

    DPUT_D_STAT(1 << SCE_DMA_VIF1);
    *(u_long *)&skyDBuffDc.dBuff.draw11.xyoffset1 = *(u_long *)&skyDBuffDc.dBuff.draw01.xyoffset1;
    *(u_long *)&skyDBuffDc.dBuff.draw01.test1 |= 0x140B;
    *(u_long *)&skyDBuffDc.dBuff.draw11.test1 |= 0x140B;
    skyDBuffDc.shadow.disp[0] = skyDBuffDc.dBuff.disp[0];
    skyDBuffDc.shadow.disp[1] = skyDBuffDc.dBuff.disp[1];
    skyDBuffDc.shadow.fieldCopy = skyDBuffDc.shadow.field;
    SyncDCache(&skyDBuffDc, (RwUInt8 *)&skyDBuffDc + 0x44F);

    skyFrameBit = TRUE;
    sceGsSwapDBuffDc(&skyDBuffDc.dBuff, 0);
    while (sceGsSyncPath(1, 0))
    {
    }
    DPUT_D_STAT(1 << SCE_DMA_GIF);

    skyDBuffDc.chain[3] = NULL;
    skyDBuffDc.chain[2] = NULL;
    skyDBuffDc.chain[1] = NULL;
    skyDBuffDc.chain[0] = NULL;

    result = _rwDMAHook();
    if (!result)
    {
        skyTexCacheCloseCache();
    }
    else
    {
        skyFrame_1 = *(u_long *)&skyDBuffDc.dBuff.draw01.frame1;
        skyZbuf_1 = *(u_long *)&skyDBuffDc.dBuff.draw01.zbuf1;
        skyTest_1 = *(u_long *)&skyDBuffDc.dBuff.draw01.test1;
        xyOffset = *(long *)&skyDBuffDc.dBuff.draw01.xyoffset1 & ~((long)1 << 35);
        skyXyoffset_1 = xyOffset;
        skyXOffset = (xyOffset >> 4) & 0xFFF;
        skyYOffset = (xyOffset >> 36) & 0xFFF;
        skyFogDistanceIsFarPlane = TRUE;
        _rwSkyInitRenderState();

        if (((RwVideoMode *)&skyDisplayMode)->flags & 4)
            _rwDMAFieldMode = TRUE;
        else
            _rwDMAFieldMode = FALSE;

        if (skyDisplayMode.flags & 0x100)
        {
            SkyBuildDisplayChains(&skyDBuffDc);
        }

        skyDeviceStarted = TRUE;
    }
    return result;
}

/* The device's system function (RwDevice's fpSystem, 0x00600E7C; named after the slot).
 * Cases share their result in $v1, moved to $v0 at the common return. Registration joins the same success exit
 * as CLOSE, FOCUS and INITPIPELINE; their jump-table entries retain 0x00359BD8. */
RwBool SkySystem(RwInt32 request, void *out, void *inOut, RwInt32 in)
{
    RwBool result;

    switch (request)
    {
        case rwDEVICESYSTEMUSEMODE:
        {
            RwBool valid = !skyDeviceStarted && (in < SKYNUMVIDEOMODES) && (in >= -1);

            if (valid)
            {
                skyVideoModeIndex = in;
                if (in >= 0)
                {
                    if (skyVideoModes[in].depth == 32)
                    {
                        skyCameraRasterFormat = 0x500;
                    }
                    else
                    {
                        skyCameraRasterFormat = 0x100;
                    }
                }
                else
                {
                    if (skyDisplayMode.frameDepth == 32)
                    {
                        skyCameraRasterFormat = 0x500;
                    }
                    else
                    {
                        skyCameraRasterFormat = 0x100;
                    }
                }
            }

            result = valid;
            break;
        }

        case rwDEVICESYSTEMGETNUMMODES:
            *(RwInt32 *)out = SKYNUMVIDEOMODES;
            result = TRUE;
            break;

        case rwDEVICESYSTEMGETMODEINFO:
        {
            RwBool valid = (in >= -1) && (in < SKYNUMVIDEOMODES);

            if (valid)
            {
                if (in >= 0)
                {
                    *(RwVideoMode *)out = skyVideoModes[in];
                }
                else
                {
                    *(RwVideoMode *)out = *(RwVideoMode *)&skyDisplayMode;
                }
            }

            result = valid;
            break;
        }

        case rwDEVICESYSTEMGETMODE:
            *(RwInt32 *)out = skyVideoModeIndex;
            result = TRUE;
            break;

        case rwDEVICESYSTEMREGISTER:
            *(RwDevice *)out = *_rwDeviceGetHandle();
            /* TODO(#1561): this matching workaround prevents reorg from moving the publication into the delay
             * slot. It copies TRUE from the shared success exit instead (0x00359B50). The original qualifier or
             * publication helper is unproven; this does not establish interrupt or hardware semantics. */
            *(void * volatile *)&skyMemoryFunctions = inOut;
            goto success;

        case rwDEVICESYSTEMOPEN:
            result = SkyOpen();
            break;

        case rwDEVICESYSTEMSTART:
            result = SkyDeviceSystemStart();
            break;

        case rwDEVICESYSTEMSTOP:
            _rwDMADmaClose();
            skyDBuffDc.chain[3] = NULL;
            skyDBuffDc.chain[2] = NULL;
            skyDBuffDc.chain[1] = NULL;
            skyDBuffDc.chain[0] = NULL;
            skyTexCacheCloseCache();
            skyDeviceStarted = FALSE;
            skyDeviceStopped = TRUE;
            skyTexCacheOpened = 0;
            result = TRUE;
            break;

        case rwDEVICESYSTEMFINALIZESTART:
            result = SkyStart();
            break;

        case rwDEVICESYSTEMINITIATESTOP:
            _rwSkyRasterInitiateStop();
            DestroyGalleryRasters();
            _rwSkyUnOverloadPipelines();
            result = TRUE;
            break;

        case rwDEVICESYSTEMCLOSE:
        case rwDEVICESYSTEMFOCUS:
        case rwDEVICESYSTEMINITPIPELINE:
        success:
            result = TRUE;
            break;

        case rwDEVICESYSTEMGETMAXTEXTURESIZE:
            *(RwInt32 *)out = 1024;
            result = TRUE;
            break;

        case rwDEVICESYSTEMGETTEXMEMSIZE:
        {
            RwBool started = skyDeviceStarted;

            if (started)
            {
                *(RwUInt32 *)out = (0x100000 - skyTexCacheBase) * 4;
            }

            result = started;
            break;
        }

        case rwDEVICESYSTEMSTANDARDS:
        {
            RwStandardFunc *standardFunctions = (RwStandardFunc *)out;
            SkyStandard *standards = saGStandards;
            RwInt32 numDriverFunctions;
            RwInt32 i;

            for (i = 0; i < in; i++)
            {
                standardFunctions[i] = SkyNoStandard;
            }

            numDriverFunctions = sizeof(saGStandards) / sizeof(SkyStandard);
            while (numDriverFunctions--)
            {
                if ((standards->nStandard < in) && (standards->nStandard >= 0))
                {
                    standardFunctions[standards->nStandard] = standards->fpStandard;
                }
                standards++;
            }

            result = TRUE;
            break;
        }

        case rwDEVICESYSTEMGETID:
            *(RwUInt16 *)out = rwDEVICE_SKY2;
            result = TRUE;
            break;

        default:
            result = FALSE;
            break;
    }

    return result;
}

RwBool RpSkyResume(void)
{
    if (!skyGraphicsSuspended)
        return FALSE;

    sceGsSyncV(0);
    if (skyDisplayMode.gsMode == SCE_GS_DTV480P)
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, SCE_GS_DTV480P, SCE_GS_FRAME);
    else if (skyDisplayMode.flags & rwVIDEOMODEFFINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);
    else if (skyDisplayMode.flags & rwVIDEOMODEINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FIELD);
    else if (skyDisplayMode.flags & 0x100)
        sceGsResetGraph(0, SCE_GS_INTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);
    else
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, skyDisplayMode.gsMode, SCE_GS_FRAME);

    sceGsSwapDBuffDc(&skyDBuffDc.dBuff, skyFrameBit++);
    sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), &skyClearPacket, 13);
    while (sceGsSyncPath(1, 0))
    {
    }

    DPUT_D_STAT((1u << SCE_DMA_VIF1) | (1u << SCE_DMA_GIF));
    skyTexCacheFlush();
    _rwSkyInitRenderState();
    skyGraphicsSuspended = !SkyDMAAddHandlers();
    return skyGraphicsSuspended;
}

void _rpSkyFrameBufferRastersUpdate(void)
{
    SkyFrameBufferCacheEntry *frameBuffer;
    SkyFrameBufferCacheEntry *displayBuffer;
    if (skyFrameBit & 1)
    {
        frameBuffer = &skyDispBuffer0Entry;
        displayBuffer = &skyDrawBuffer0Entry;
    }
    else
    {
        frameBuffer = &skyDispBuffer1Entry;
        displayBuffer = &skyDrawBuffer1Entry;
    }

    if (skyDisplayBufferRaster)
        SkyFrameBufferRasterUpdateMacro(skyDisplayBufferRaster, frameBuffer);
    if (skyGalleryRaster)
        SkyFrameBufferRasterUpdateMacro(skyGalleryRaster, displayBuffer);
}

RwRaster *SkyCreateFBRaster(void)
{
    SkyFrameBufferRasterState *ext;
    RwInt32 bufferWidth;
    RwInt32 psm;

    RwRaster *raster = RwRasterCreate(skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyDisplayMode.frameDepth,
                                      skyDisplayMode.frameRasterFormat | rwRASTERTYPECAMERA);
    InitialiseFrameBufferRaster(raster);

    ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    bufferWidth = (skyFrame_1 >> GS_FRAME_FBW_O) & (GS_FRAME_FBW_M >> GS_FRAME_FBW_O);
    psm = (skyFrame_1 >> GS_FRAME_PSM_O) & (GS_FRAME_PSM_M >> GS_FRAME_PSM_O);
    SetFrameBufferRasterRegisters(raster, ext, bufferWidth, psm);
    return raster;
}

RwRaster *SkyCreateDBRaster(void)
{
    RwRaster *raster;
    SkyFrameBufferRasterState *ext;
    long displayFrame;
    RwInt32 bufferWidth;
    RwInt32 psm;

    skyAllowLargeCameraRasters = TRUE;
    raster =
        RwRasterCreate(skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, skyDisplayMode.displayDepth,
                       skyDisplayMode.displayRasterFormat | rwRASTERTYPECAMERA);
    skyAllowLargeCameraRasters = FALSE;
    InitialiseFrameBufferRaster(raster);

    ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    memcpy(&displayFrame, &skyDBuffDc.dBuff.disp[0].dispfb, sizeof(displayFrame));
    bufferWidth = (displayFrame >> GS_DISPFB2_FBW_O) & (GS_DISPFB2_FBW_M >> GS_DISPFB2_FBW_O);
    psm = (displayFrame >> GS_DISPFB2_PSM_O) & (GS_DISPFB2_PSM_M >> GS_DISPFB2_PSM_O);
    SetFrameBufferRasterRegisters(raster, ext, bufferWidth, psm);
    return raster;
}

// Name invented. Gives the four frame buffer cache entries the GS addresses of the buffers sceGsSetDefDBuffDc set up
// (FBP counts 2048-word pages), then creates the frame and display buffer rasters on them; the device start calls it.
RwBool SkyCreateFrameBufferRasters(void)
{
    if (!skyDeviceStarted)
        return FALSE;

    skyDrawBuffer0Entry.entry.base = (*(long *)&skyDBuffDc.dBuff.draw01.frame1 & GS_FRAME_FBP_M) << 11;
    skyDrawBuffer1Entry.entry.base = (*(long *)&skyDBuffDc.dBuff.draw11.frame1 & GS_FRAME_FBP_M) << 11;
    skyDispBuffer0Entry.entry.base = (*(long *)&skyDBuffDc.dBuff.disp[0].dispfb & GS_DISPFB2_FBP_M) << 11;
    skyDispBuffer1Entry.entry.base = (*(long *)&skyDBuffDc.dBuff.disp[1].dispfb & GS_DISPFB2_FBP_M) << 11;
    skyDrawBuffer0Entry.entry.raster = NULL;
    skyDrawBuffer1Entry.entry.raster = NULL;
    skyDispBuffer0Entry.entry.raster = NULL;
    skyDispBuffer1Entry.entry.raster = NULL;

    skyGalleryRaster = SkyCreateFBRaster();
    skyDisplayBufferRaster = SkyCreateDBRaster();
    _rpSkyFrameBufferRastersUpdate();
    return TRUE;
}

/* Builds a camera texture's mip levels on the GS (SkyCameraEndUpdate, 0x0035B270): each level is drawn into the next
 * as sprites at most 64 texels wide, sampled bilinearly, with the next level's MIPTBP address as the frame buffer at
 * its place in the GS's block arrangement. Name invented. The sizes add the levels' quadwords to the constant and
 * extra sprites' (i + 9, 0x0035A4B0).
 * The sprite count's loop tests the level count first (the outer test makes the first one go, 0x0035A4A0), the
 * extra sprites are signed (no zero extension in the GIF tag, 0x0035A4D0), the first switch has a case 0 (its jump
 * table starts at 0, 0x0035A5B8) and the block's place is a switch on the PSM (0x0035A84C).
 * The GIF tag's count adds the extra sprites and 8 first, then the levels' (addiu $a0, $s2, 8, 0x0035A4CC).
 * Both switches work the level's MIPTBP base pointer out in one tbp, the loop's, set from the register's field and
 * then given TBP0 as a statement of its own: tbp holds the field from its load on, so it is live across the old tex0's
 * mask and tex0 can't share its $a3 (the field straight in $a3, tex0 in $t0 and the copy into tmp gone, 0x0035A5E8;
 * `tbp = field + base` makes the field a temporary of its own and gave 103 lines, this 36). The new tex0 is the merged
 * fields, then the smaller TW and TH taken off (the or straight into $t0, 0x0035A6A0), and the register's two halves
 * are the low word or'd with the high one (or $a3, $a0, $v0, 0x0035A638). One counter, i, for the extra sprites and
 * then the level (both the game's $s2, 0x0035A468 and 0x0035A590): a variable of its own for the sprites is coloured
 * before base, swapping their saved registers (0x0035A464). The block's number in its page is x's before x is its
 * column (the game's $t2 for both, 0x0035A89C; a variable of its own took $a0, preferred by the or's operands). The
 * texture flush's zero is a pcpyld operand of its own, not tmp (daddu $v0, $zero, $zero, 0x0035AA6C). SKYADDREGISTER
 * is a plain block, no do-while: a do-while's loop note makes its first insn a scheduling barrier, and the game
 * schedules across them (the GIF tag's i + 8 before the call's sprite count is shifted, 0x0035A4CC; the texture cache
 * flag stored after skyTest_1 is loaded, 0x0035AAC4). One counter, j, for the levels left in the sprite count's loop
 * and then the strip (the game's $t3 for both, 0x0035A460 and 0x0035A964): the strip's refs then colour it before
 * y + height / 2 (0x0035A924), and the level count leaves $a1 to the settings' byte (0x0035A454). The level's width
 * and height are halved before the texture flush (their copies ahead of its store, 0x0035AA74).
 * The strip loop is a do-while behind its own width test, its strip width (the cmove) worked out between the two:
 * loop.c then reduces both UVs' givs in its first pass, the second's increment first (addiu $t4, $t4, 0x400,
 * 0x0035AA50), and the cmove stays after the entry test (0x0035A974). In the for loop with the width inline the
 * cmove only becomes invariant in loop.c's rerun, which reduces the second UV's giv after the first's (4 lines); the
 * width worked out ahead of a for loop lands before its entry test (17), and inside an `if (width)` around a for
 * loop the for's own test stays (9); j cleared inside the if, 12.
 * The jump tables (0x0064EEB0, 0x0064EED0) are the two switches'. The second XYZ2's strip left and bottom are
 * variables of their own: fold then distributes the sum, shift and or into the half-width arms without SAVE_EXPRs,
 * the COND_EXPR is expanded straight into tmp and the zero extension's dsll32 and dsrl32 go with the arms (merged by
 * cross-jumping), so the register number's li issues after them (0x0035AA38). Written inline, the arms share the
 * SAVE_EXPRs of x + (j >> 1) and the bottom and the zero extension follows the join (the li a cycle early); with an
 * explicit (u_long) cast the extension goes into the arms but the COND_EXPR into a temporary ($v0 for tmp's $t0). */
void _rwSkyRasterBuildCameraMipmaps(RwRaster *raster)
{
    SkyFrameBufferRasterState *ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    u_long tmp, tmp1;
    RwUInt128 ltmp;

    if (ext->mipmapSettings >> 2)
    {
        RwUInt32 j = ext->mipmapSettings >> 2; /* the levels left, then the strip */
        RwUInt32 width = raster->width;
        RwUInt32 height;
        RwInt32 i = 0; /* the extra sprites, then the level */
        u_long base = ext->tex0Low & 0x3FFF;

        /* TBP0 added to each of a MIPTBP register's three base pointers */
        base = base | (base << 20) | (base << 40);

        /* the sprites past the first of each level */
        while (j && width > 64)
        {
            j--;
            i += ((width >> 6) - 1) * 4;
            width >>= 1;
        }

        _rwDMAOpenVIFPkt(0x80000000, (ext->mipmapSettings >> 2) * 9 + 9 + i);
        SKYADDREGISTER(SCE_GIF_PACKED_AD,
                       SCE_GIF_SET_TAG((ext->mipmapSettings >> 2) * 9 + (i + 8), 1, 1,
                                       SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0), 0, 1));
        SKYADDREGISTER(SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 1, 1, 0, 0, 0));
        SKYADDREGISTER(SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
        SKYADDREGISTER(SCE_GS_ZBUF_1, skyZbuf_1 | ((u_long)1 << 32));
        SKYADDREGISTER(SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0));
        SKYADDREGISTER(SCE_GS_XYOFFSET_1, 0);

        width = raster->width;
        height = raster->height;
        for (i = 0; i < ext->mipmapSettings >> 2; i++)
        {
            u_long tex0 = (u_long)ext->tex0Low | ((u_long)((ext->tex0High & ~0x18) | 8) << 32);
            u_long frame;
            RwInt32 block;
            RwInt32 x, y;
            u_long tbp;

            /* the level drawn from: its base pointer and width from MIPTBP, its size halved level times */
            switch (i)
            {
                case 0:
                    break;
                case 1:
                    tbp = (u_long)ext->miptbp1Low;
                    tbp += base;
                    tex0 = (tex0 & ~0xFFFFFL) | (tbp & 0xFFFFF);
                    tex0 -= 0x44000000L;
                    break;
                case 2:
                    tbp = ext->miptbp1Low | ((u_long)ext->miptbp1High << 32);
                    tbp += base;
                    tex0 = (tex0 & ~0xFFFFFL) | (tbp >> 20 & 0xFFFFF);
                    tex0 -= 0x88000000L;
                    break;
                case 3:
                    tbp = (u_long)ext->miptbp1High << 32;
                    tbp += base;
                    tex0 = (tex0 & ~0xFFFFFL) | (tbp >> 40 & 0xFFFFF);
                    tex0 -= 0xCC000000L;
                    break;
                case 4:
                    tbp = (u_long)ext->miptbp2Low;
                    tbp += base;
                    tex0 = (tex0 & ~0xFFFFFL) | (tbp & 0xFFFFF);
                    tex0 -= 0x110000000L;
                    break;
                case 5:
                    tbp = ext->miptbp2Low | ((u_long)ext->miptbp2High << 32);
                    tbp += base;
                    tex0 = (tex0 & ~0xFFFFFL) | (tbp >> 20 & 0xFFFFF);
                    tex0 -= 0x154000000L;
                    break;
            }
            SKYADDREGISTER(SCE_GS_TEX0_1, tex0);

            /* the level drawn into: FBP and FBW from its TBP and TBW, and where in its page its block starts */
            frame = (tex0 & 0x3F00000) << 4;
            switch (i)
            {
                case 0:
                {
                    tbp = (u_long)ext->miptbp1Low;
                    tbp += base;

                    frame |= ((tbp << 2) & 0x3F000) | ((tbp >> 5) & 0x1FF);
                    block = tbp & 0x1F;
                    break;
                }
                case 1:
                {
                    tbp = ext->miptbp1Low | ((u_long)ext->miptbp1High << 32);
                    tbp += base;

                    frame |= ((tbp >> 18) & 0x3F000) | ((tbp >> 25) & 0x1FF);
                    block = (tbp >> 20) & 0x1F;
                    break;
                }
                case 2:
                {
                    tbp = (u_long)ext->miptbp1High << 32;
                    tbp += base;

                    frame |= ((tbp >> 38) & 0x3F000) | ((tbp >> 45) & 0x1FF);
                    block = (tbp >> 40) & 0x1F;
                    break;
                }
                case 3:
                {
                    tbp = (u_long)ext->miptbp2Low;
                    tbp += base;

                    frame |= ((tbp << 2) & 0x3F000) | ((tbp >> 5) & 0x1FF);
                    block = tbp & 0x1F;
                    break;
                }
                case 4:
                {
                    tbp = ext->miptbp2Low | ((u_long)ext->miptbp2High << 32);
                    tbp += base;

                    frame |= ((tbp >> 18) & 0x3F000) | ((tbp >> 25) & 0x1FF);
                    block = (tbp >> 20) & 0x1F;
                    break;
                }
                case 5:
                {
                    tbp = (u_long)ext->miptbp2High << 32;
                    tbp += base;

                    frame |= ((tbp >> 38) & 0x3F000) | ((tbp >> 45) & 0x1FF);
                    block = (tbp >> 40) & 0x1F;
                    break;
                }
                default:
                    block = 0;
                    break;
            }
            SKYADDREGISTER(SCE_GS_FRAME_1, frame);

            /* the block's place in its page: 8x8 pixel blocks in a 64x32 page for PSMCT32/24, 16x8 ones in a 64x64
             * page for PSMCT16S */
            switch ((frame >> 24) & 0x3F)
            {
                case SCE_GS_PSMCT32:
                case SCE_GS_PSMCT24:
                    x = (block & 1) | ((block & 2) << 2) | ((block & 4) >> 1) | ((block & 8) << 1) |
                        ((block & 0x10) >> 2);
                    y = (x / 8) * 8;
                    x = (x - y) << 3;
                    break;
                case SCE_GS_PSMCT16S:
                    x = ((block & 1) << 2) | ((block & 2) >> 1) | ((block & 4) << 2) | (block & 8) |
                        ((block & 0x10) >> 3);
                    y = (x / 4) * 8;
                    x = (x - (x / 4) * 4) << 4;
                    break;
                default:
                    y = 0;
                    x = 0;
                    break;
            }

            SKYADDREGISTER(SCE_GS_SCISSOR_1,
                           SCE_GS_SET_SCISSOR(x, x + (width >> 1) - 1, y, y + (height >> 1) - 1));

            /* the strips, at most 64 texels wide */
            j = 0;
            if (width)
            {
                RwUInt32 stripWidth = (width <= 64) ? width : 64;

                do
                {
                    SKYADDREGISTER(SCE_GS_UV, (RwUInt32)(((j + 1) << 4) | (16 << 16)));
                    SKYADDREGISTER(SCE_GS_XYZ2, (RwUInt32)(((x + (j >> 1)) << 4) | (y << 20)));
                    SKYADDREGISTER(SCE_GS_UV, (RwUInt32)((((j + stripWidth) << 4) + 16) | ((height + 1) << 20)));
                    {
                        /* the strip's bottom right corner */
                        RwInt32 left = x + (j >> 1);
                        RwUInt32 bottom = (y + (height >> 1)) << 20;

                        SKYADDREGISTER(SCE_GS_XYZ2,
                                       (RwUInt32)(((left + ((width >> 1) < 64 ? (width >> 1) : 32)) << 4) | bottom));
                    }
                    j += 64;
                } while (j < width);
            }

            width >>= 1;
            height >>= 1;
            tmp1 = SCE_GS_TEXFLUSH;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            SKYADDREGISTER(SCE_GS_FRAME_1, SCE_GS_SET_FRAME(0, 1, 0, 0));
        }

        skyTexCacheRestoreRequired = TRUE;
        SKYADDREGISTER(SCE_GS_TEST_1, skyTest_1);
        SKYADDREGISTER(SCE_GS_ZBUF_1, skyZbuf_1);
        SKYADDREGISTER(SCE_GS_CLAMP_1, skyClamp_1);
    }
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

RwDevice *_rwDeviceGetHandle(void)
{
    return &dGSkyDevice;
}

// Inferred name. This releases both Sky gallery rasters. C linkage: basky.c's SkySystem calls it
RwBool DestroyGalleryRasters(void)
{
    const RwBool deviceOpen = skyDeviceStarted;
    if (deviceOpen)
    {
        if (skyGalleryRaster)
        {
            RwRasterDestroy(skyGalleryRaster);
            skyGalleryRaster = NULL;
        }
        if (skyDisplayBufferRaster)
        {
            RwRasterDestroy(skyDisplayBufferRaster);
            skyDisplayBufferRaster = NULL;
        }
    }

    return deviceOpen;
}

// Returns the current Sky display mode (name invented, as RpSkySelectDeepZBuffer's neighbour).
const SkyDisplayMode *RpSkyGetDisplayMode(void)
{
    return &skyDisplayMode;
}

RwInt32 _rwSkyFindMSB(RwUInt32 value)
{
    return FindRasterDimensionMSB(value);
}

RwBool _rwSkyFSAAMode0SetVisibleWidth(RwInt32 width)
{
    RwBool valid = FALSE;
    if (!skyDeviceStarted)
        valid = width == 256 || width == 320 || width == 384 || width == 512 || width == 640;

    if (valid)
        skyFrameBufferWidth = width;
    return valid;
}

RwBool RpSkySuspend(void)
{
    if (skyGraphicsSuspended)
        return FALSE;

    _rwDMAUnhook();
    skyGraphicsSuspended = TRUE;
    return TRUE;
}

RwBool _skyRasterGetTwiddling(const RwRaster *raster)
{
    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    return (ext->twiddlingFlags & (skyRASTERTWIDDLED8 | skyRASTERTWIDDLED4)) != 0;
}

// The driver sets the palette format bit before applying the disable request (0x0035AC98, 0x0035ACC0).
RwRaster *_skyRasterSetTwiddling(RwRaster *raster, RwBool enabled)
{
    SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, raster, skyRasterExt);
    const RwUInt32 format = RwRasterGetFormat(raster);
    if (format & rwRASTERFORMATPAL8)
    {
        ext->twiddlingFlags |= skyRASTERTWIDDLED8;
        if (!enabled)
            ext->twiddlingFlags &= ~skyRASTERTWIDDLED8;
        return raster;
    }
    else if (format & rwRASTERFORMATPAL4)
    {
        ext->twiddlingFlags |= skyRASTERTWIDDLED4;
        if (!enabled)
            ext->twiddlingFlags &= ~skyRASTERTWIDDLED4;
        return raster;
    }
    return NULL;
}

// Selects 32-bit or 16-bit depth storage before the graphics device opens.
RwBool RpSkySelectDeepZBuffer(RwBool enabled)
{
    if (!skyDeviceStarted)
    {
        if (enabled)
        {
            skyZBufferDepth = 32;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 16777215.0f;
        }
        else
        {
            skyZBufferDepth = 16;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 65535.0f;
        }
        return TRUE;
    }
    return FALSE;
}

RwReal RpSkyTextureSetDefaultMipmapK(RwReal bias)
{
    const RwInt32 k = ClampTextureMipmapK(bias);
    skyDefaultMipmapKL = (skyDefaultMipmapKL & ~0xFFFu) | (k & 0xFFF);
    return k * (1.0f / 16.0f);
}

RwUInt32 RpSkyTextureSetDefaultMipmapL(RwUInt32 l)
{
    if (l > 3)
        l = 3;
    skyDefaultMipmapKL = (skyDefaultMipmapKL & ~0x3000u) | (l << 12);
    return l;
}

RwReal RpSkyTextureGetDefaultMipmapK(void)
{
    RwInt32 k = skyDefaultMipmapKL & 0xFFF;
    if (skyDefaultMipmapKL & 0x800)
        k |= ~0xFFF;
    return k * (1.0f / 16.0f);
}

RwUInt32 RpSkyTextureGetDefaultMipmapL(void)
{
    return (skyDefaultMipmapKL & 0x3000) >> 12;
}

RwTexture *RpSkyTextureSetMipmapK(RwTexture *texture, RwReal bias)
{
    if (texture && texture->raster)
    {
        const RwInt32 k = ClampTextureMipmapK(bias);
        SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (ext->mipmapParameters & ~0xFFFu) | (k & 0xFFF);
        return texture;
    }

    return NULL;
}

RwTexture *RpSkyTextureSetMipmapL(RwTexture *texture, RwUInt32 l)
{
    if (texture && texture->raster)
    {
        SkyRasterStreamState *ext;

        if (l > 3)
            l = 3;
        ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (ext->mipmapParameters & ~0x3000u) | (l << 12);
        return texture;
    }

    return NULL;
}

RwReal RpSkyTextureGetMipmapK(const RwTexture *texture)
{
    if (texture && texture->raster)
    {
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
        RwInt32 k = ext->mipmapParameters & 0xFFF;
        if (k & 0x800)
            k |= ~0xFFF;
        return k * (1.0f / 16.0f);
    }

    return 0.0f;
}

RwInt32 RpSkyTextureGetMipmapL(const RwTexture *texture)
{
    if (texture && texture->raster)
    {
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
        return (ext->mipmapParameters & 0x3000) >> 12;
    }

    return 0;
}

RwBool RpSkySelectTrueTSClipper(RwBool enabled)
{
    skyTSClipperMode = enabled;
    return TRUE;
}

RwBool RpSkyGetTrueTSClipper(void)
{
    return skyTSClipperMode;
}

RwBool RpSkySelectTrueTLClipper(RwBool enabled)
{
    skyTLClipperMode = enabled;
    return TRUE;
}

// Returns the flag set by RpSkySelectTrueTLClipper (named as RpSkyGetTrueTSClipper).
RwBool RpSkyGetTrueTLClipper(void)
{
    return skyTLClipperMode;
}

RwBool GetSkyRenderState(RwInt32 state, void *value)
{
    switch (state)
    {
    case skyRENDERSTATEDITHER:
        if (skyCurrentVideoMode->depth == 32 || !skyDeviceStarted)
            return FALSE;
        *(RwUInt32 *)value = skyDither;
        break;
    case skyRENDERSTATEALPHABLEND:
        *(RwInt32 *)value = (skyAlpha_1 & 0xFF) | ((skyAlpha_1 >> 8) & 0xFF000000);
        break;
    case skyRENDERSTATEALPHATEST:
        *(RwInt32 *)value = skyTest_1;
        break;
    case skyRENDERSTATEFOGDISTANCE:
        if (skyFogDistanceIsFarPlane)
            *(RwReal *)value = 0.0f;
        else
            *(RwReal *)value = skyFogDistance;
        break;
    case skyRENDERSTATEMIPMAPLEVELS:
        *(RwInt32 *)value = skyMaxMipLevels;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

// The Sky SDK's display-buffer getter is just before the draw-buffer getter at 0x0035B020.
RwRaster *RpSkyGetDisplayBufferRaster(void)
{
    return skyDisplayBufferRaster;
}

RwRaster *GetGalleryRaster(void)
{
    return skyGalleryRaster;
}

RwBool _rwDeviceRegisterPlugin(void)
{
    RwBool success = FALSE;
    skyRasterExt = RwRasterRegisterPlugin(skyRasterPluginSize, rwID_SKY, NULL, NULL, NULL);
    if ((success = (skyRasterExt >= 0)))
    {
        skyCameraExt = RwCameraRegisterPlugin(skyCameraPluginSize, rwID_SKY, NULL, NULL, NULL);
        if ((success = (skyCameraExt >= 0)))
        {
            skyTextureExt = RwTextureRegisterPlugin(0, rwID_SKYMIPMAP, NULL, NULL, NULL);
            if ((success = (skyTextureExt >= 0)))
            {
                skyTextureExt = RwTextureRegisterPluginStream(rwID_SKYMIPMAP, SkyMipmapStreamRead, SkyMipmapStreamWrite,
                                                              SkyMipmapStreamGetSize);
                success = skyTextureExt >= 0;
            }
        }
    }
    return success;
}

static RwStream *SkyMipmapStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size)
{
    RwTexture *texture = (RwTexture *)object;
    RwInt32 mipmapParameters;
    if (binaryLength == sizeof(mipmapParameters) && texture && texture->raster &&
        RwStreamReadInt32(stream, &mipmapParameters, sizeof(mipmapParameters)))
    {
        SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (RwUInt16)mipmapParameters;
        return stream;
    }
    return NULL;
}

static RwStream *SkyMipmapStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size)
{
    const RwTexture *texture = (const RwTexture *)object;
    if (texture && texture->raster)
    {
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
        RwInt32 mipmapParameters = ext->mipmapParameters;
        if (!RwStreamWriteInt32(stream, &mipmapParameters, sizeof(mipmapParameters)))
            stream = NULL;

        return stream;
    }
    return NULL;
}

static RwInt32 SkyMipmapStreamGetSize(const void *object, RwInt32 offset, RwInt32 size)
{
    const RwTexture *texture = (const RwTexture *)object;
    return texture && texture->raster ? sizeof(RwInt32) : 0;
}

/* rwSTANDARDCAMERAENDUPDATE (name inferred): flushes the texture cache after a camera raster's frame, rebuilds its
 * mipmaps when it asks for automatic ones, and ends the frame's render timing */
RwBool SkyCameraEndUpdate(void *out, void *cameraIn, RwInt32 flags)
{
    RwCamera *camera = (RwCamera *)cameraIn;

    if ((camera->frameBuffer->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERATEXTURE)
    {
        _rwDMAOpenVIFPkt(0x80000000, 2);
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
            _rwSkyRasterBuildCameraMipmaps(camera->frameBuffer);
    }

    if (skyRenderTimeInProgress)
        skyRenderTimeInProgress = FALSE;

    return TRUE;
}

RwBool SkyRasterShowRaster(void *unused, void *unused2, RwInt32 unused3)
{
    if (skyRenderTime)
    {
        skyRenderTime = 0;
        skyRenderTimeInProgress = FALSE;
    }

    skyTexCacheEndFrame();
    _rwDMAReqFlip(&skyDBuffDc, (RwUInt8)(skyFrameBit++));
    _rpSkyFrameBufferRastersUpdate();

    if (skyDBuffDc.chain[0] || skyDBuffDc.chain[1] ||
        skyDBuffDc.chain[2] || skyDBuffDc.chain[3])
        skyTexCacheRestoreRequired = TRUE;

    return TRUE;
}

// Sky SDK standard callbacks. The texture setter and the render-order hint are registered at 0x00600DFC and 0x00600E54.
RwBool SkyTextureSetRaster(void *out, void *inOut, RwInt32 unused)
{
    RwTexture *texture = (RwTexture *)out;
    texture->raster = (RwRaster *)inOut;
    return TRUE;
}

RwBool SkyRasterLockPalette(void *paletteOut, void *rasterIn, RwInt32 lockMode)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwUInt8 **palette = (RwUInt8 **)paletteOut;
    if (raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8))
    {
        RwInt32 writing;

        if (raster->cFlags & rwRASTERDONTALLOCATE)
            return FALSE;

        writing = lockMode & rwRASTERLOCKWRITE;
        if (writing && !(raster->cFlags & skyRASTER_RETAIN_PALETTE_CACHE))
            RpSkyTexCacheReleaseRaster(raster);

        *palette = raster->palette;
        if (writing)
            raster->privateFlags |= rwRASTERPALETTELOCKEDWRITE;
        if (lockMode & rwRASTERLOCKREAD)
            raster->privateFlags |= rwRASTERPALETTELOCKEDREAD;
        return TRUE;
    }
    return FALSE;
}

RwBool SkyRasterUnlockPalette(void *unused, void *rasterIn, RwInt32 unused2)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    const RwUInt32 format = RwRasterGetFormat(raster);
    if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        RwUInt8 *palette = raster->palette;
        if (palette)
        {
            RwInt32 numColors;
            RwInt32 bytes;

            if (format & rwRASTERFORMATPAL4)
                numColors = 16;
            else
                numColors = 256;

            switch (format & rwRASTERFORMATPIXELFORMATMASK)
            {
            case rwRASTERFORMAT1555:
                bytes = numColors * 2;
                break;
            case rwRASTERFORMAT8888:
                bytes = numColors * 4;
                break;
            default:
                RWERRORCORE((E_RW_INVRASTERFORMAT));
                return FALSE;
            }

            if (raster->cFlags & skyRASTER_RETAIN_PALETTE_CACHE)
            {
                if ((raster->privateFlags & rwRASTERGAMMACORRECTED) != 0 &&
                    RWPLUGINOFFSET(SkyRasterStreamState, raster, skyRasterExt)->cacheEntry)
                    skyTexCacheReuploadPalette(raster);
            }
            else
                SyncDCache(palette, palette + bytes + skyCACHE_LINE_SIZE - 1);

            raster->privateFlags &= ~(rwRASTERPALETTELOCKEDREAD | rwRASTERPALETTELOCKEDWRITE);
        }
        return TRUE;
    }
    return FALSE;
}

// Name inferred: the device's rwSTANDARDRASTERGETMIPLEVELS query. Each case stores its own count and the return of
// TRUE comes after the else's return of FALSE (0x0035B52C), as an if-else with the TRUE return after it compiles.
RwBool SkyRasterGetMipLevels(void *out, void *rasterIn, RwInt32 unused)
{
    RwInt32 *numMipLevels = (RwInt32 *)out;
    RwRaster *raster = (RwRaster *)rasterIn;
    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);

    if (raster->cpPixels)
    {
        if (raster->cFormat & (rwRASTERFORMATMIPMAP >> 8))
        {
            if (ext)
                *numMipLevels = (ext->maxMipLevel >> 2) + 1;
            else
                *numMipLevels = 1;
        }
        else
            *numMipLevels = 1;
    }
    else
        return FALSE;

    return TRUE;
}

// The texture and raster chunks are written at 0x003579A0, 0x00357A20, 0x00357464 and 0x00357498.
RwBool SkyNativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32 unused)
{
    const RwTexture *texture = (RwTexture *)textureIn;
    RwUInt32 *size = (RwUInt32 *)sizeOut;
    RwUInt32 maskSize;
    const RwRaster *raster;
    const SkyRasterStreamState *ext;

    *size = rwCHUNKHEADERSIZE + skyNATIVE_TEXTURE_HEADER_SIZE;
    *size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->name);
    maskSize = _rwStringStreamGetSize(texture->mask);
    raster = texture->raster;
    *size += rwCHUNKHEADERSIZE + maskSize;

    ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    *size = ext->pixelDataSize + ext->paletteDataSize + *size + 3 * rwCHUNKHEADERSIZE + skyNATIVE_RASTER_HEADER_SIZE;
    return TRUE;
}

// The native texture chunk starts with the four-byte platform tag (0x003579B4).
RwBool SkyNativeTextureWrite(void *streamIn, void *textureIn, RwInt32 unused)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture *texture = (RwTexture *)textureIn;
    RwRaster *raster = texture->raster;
    SkyNativeTextureHeader header;
    const SkyRasterStreamState *ext;
    RwUInt32 rasterSize;

    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(SkyNativeTextureHeader), rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD))
        return FALSE;

    memcpy(header.platform, "PS2", sizeof(header.platform));
    header.filterAddressing = texture->filterAddressing & 0xFFFF;
    if (!RwStreamWrite(stream, &header, sizeof(header)))
        return FALSE;
    if (!_rwStringStreamWrite(texture->name, stream))
        return FALSE;
    if (!_rwStringStreamWrite(texture->mask, stream))
        return FALSE;

    ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    rasterSize = ext->pixelDataSize + ext->paletteDataSize + 2 * rwCHUNKHEADERSIZE + skyNATIVE_RASTER_HEADER_SIZE;
    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, rasterSize, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD))
        return FALSE;

    return writeTEXToStream(stream, raster, rasterSize) != NULL;
}

RwBool SkyHintRenderFront2Back(void *unused, void *unused2, RwInt32 unused3)
{
    return TRUE;
}

RwBool SkyNoStandard(void *unused, void *unused2, RwInt32 unused3)
{
    return FALSE;
}

/* The VU0 matrix and vector functions the device installs with _rwMatrixSetMultFn and _rwVectorSetMultFn (0x00358140,
 * 0x00358164); matrixASMMult is GTA III's name, the vector ones' are invented. The bodies are VU0 macro-mode code (lqc2, vmulax/vmadday/vmaddz, qmtc2/qmfc2), which
 * ee-gcc never emits from C, and the vector ones use $at (0x0035B670, 0x0035B75C), which ee-gcc never allocates. */
void matrixASMMult(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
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
