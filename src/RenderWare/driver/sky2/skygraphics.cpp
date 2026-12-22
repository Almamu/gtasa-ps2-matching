#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libdma.h>
#include <libgraph.h>
#include <string.h>

extern RwBool skyGraphicsSuspended;
extern RwBool skyDeviceStarted;
extern RwRaster *skyGalleryRaster;
extern RwRaster *skyDisplayBufferRaster;
extern "C" void _rwDMAUnhook();
extern RwInt32 skyFrameBit;
struct SkyDisplayRegisters
{
    tGS_DISPFB2 frameBuffer;
    tGS_DISPLAY2 display;
};

struct GallerySpritePacket;

// The gallery setup backs up the display registers and stores its four packet pointers (0x00511CD0 and 0x00511D08).
struct SkyFlipData
{
    sceGsDBuffDc buffers;
    SkyDisplayRegisters previousDisplay[2];
    sceGsDispEnv galleryDisplay[2];
    SkyDisplayRegisters savedDisplay[2];
    const GallerySpritePacket *galleryPackets[4];
};

extern SkyFlipData skyDBuffDc;
extern RwUInt128 skyClearPacket[];
extern "C" void _rwSkyInitRenderState();
extern "C" RwBool SkyDMAAddHandlers();
void FlushTextureCache();

struct SkyDisplayMode
{
    RwInt32 frameWidth, frameHeight, frameDepth;
    RwUInt8 frameModeData[8];
    RwInt32 frameRasterFormat;
    RwInt32 displayWidth, displayHeight, displayDepth;
    RwUInt32 flags;
    RwUInt8 displayModeData[4];
    RwInt32 displayRasterFormat;
    RwUInt8 fieldData[2];
    RwUInt8 gsMode;
};

extern SkyDisplayMode skyDisplayMode;

RwBool ResumeGameGraphics()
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

    sceGsSwapDBuffDc(&skyDBuffDc.buffers, skyFrameBit++);
    sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), skyClearPacket, 13);
    while (sceGsSyncPath(1, 0))
    {
    }

    DPUT_D_STAT((1u << SCE_DMA_VIF1) | (1u << SCE_DMA_GIF));
    FlushTextureCache();
    _rwSkyInitRenderState();
    skyGraphicsSuspended = !SkyDMAAddHandlers();
    return skyGraphicsSuspended;
}

RwBool SuspendGameGraphics()
{
    if (skyGraphicsSuspended)
        return FALSE;

    _rwDMAUnhook();
    skyGraphicsSuspended = TRUE;
    return TRUE;
}

// Inferred name. This releases both Sky gallery rasters. C linkage: basky.c's SkySystem calls it
extern "C" RwBool DestroyGalleryRasters()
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

extern RwInt32 skyRasterExt;
extern long skyFrame_1; // GS FRAME_1 register shadow.
extern RwBool8 skyAllowLargeCameraRasters;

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

extern "C" RwInt32 _rwSkyFindMSB(RwUInt32 value)
{
    return FindRasterDimensionMSB(value);
}

static inline void InitialiseFrameBufferRaster(RwRaster *raster)
{
    raster->cType = rwRASTERTYPECAMERATEXTURE | rwRASTERDONTALLOCATE;
    // The active video mode supplies positive dimensions, rounded up to powers of two at 0x00359FDC and 0x0035A1CC.
    const RwUInt32 widthRemainder = raster->width & ((1u << FindRasterDimensionMSB(raster->width)) - 1);
    if (widthRemainder)
        raster->width = (raster->width - widthRemainder) * 2;
    const RwUInt32 heightRemainder = raster->height & ((1u << FindRasterDimensionMSB(raster->height)) - 1);
    if (heightRemainder)
        raster->height = (raster->height - heightRemainder) * 2;
}

static inline void SetFrameBufferRasterRegisters(RwRaster *raster, SkyFrameBufferRasterState *ext,
                                                  RwInt32 bufferWidth, RwInt32 psm)
{
    ext->tex0Low = (bufferWidth << GS_TEX0_TBW_O) | (psm << GS_TEX0_PSM_O);
    const RwInt32 textureWidth = FindRasterDimensionMSB(raster->width) & 0xF;
    ext->tex0High = 0;
    ext->tex0Low |= textureWidth << GS_TEX0_TW_O;
    ext->tex0Low |= static_cast<RwUInt32>(FindRasterDimensionMSB(raster->height)) << GS_TEX0_TH_O;
    ext->tex0High |= (FindRasterDimensionMSB(raster->height) & 0xF) >> (32 - GS_TEX0_TH_O);
    ext->cacheLocked = TRUE;
    ext->mipmapSettings = 0;
}

extern "C" RwRaster *SkyCreateFBRaster()
{
    RwRaster *raster = RwRasterCreate(skyDisplayMode.frameWidth, skyDisplayMode.frameHeight, skyDisplayMode.frameDepth,
                                      skyDisplayMode.frameRasterFormat | rwRASTERTYPECAMERA);
    InitialiseFrameBufferRaster(raster);

    SkyFrameBufferRasterState *ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    const RwInt32 bufferWidth = (skyFrame_1 >> GS_FRAME_FBW_O) & (GS_FRAME_FBW_M >> GS_FRAME_FBW_O);
    const RwInt32 psm = (skyFrame_1 >> GS_FRAME_PSM_O) & (GS_FRAME_PSM_M >> GS_FRAME_PSM_O);
    SetFrameBufferRasterRegisters(raster, ext, bufferWidth, psm);
    return raster;
}

extern "C" RwRaster *SkyCreateDBRaster()
{
    skyAllowLargeCameraRasters = TRUE;
    RwRaster *raster =
        RwRasterCreate(skyDisplayMode.displayWidth, skyDisplayMode.displayHeight, skyDisplayMode.displayDepth,
                       skyDisplayMode.displayRasterFormat | rwRASTERTYPECAMERA);
    skyAllowLargeCameraRasters = FALSE;
    InitialiseFrameBufferRaster(raster);

    SkyFrameBufferRasterState *ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    long displayFrame;
    memcpy(&displayFrame, &skyDBuffDc.buffers.disp[0].dispfb, sizeof(displayFrame));
    const RwInt32 bufferWidth = (displayFrame >> GS_DISPFB2_FBW_O) & (GS_DISPFB2_FBW_M >> GS_DISPFB2_FBW_O);
    const RwInt32 psm = (displayFrame >> GS_DISPFB2_PSM_O) & (GS_DISPFB2_PSM_M >> GS_DISPFB2_PSM_O);
    SetFrameBufferRasterRegisters(raster, ext, bufferWidth, psm);
    return raster;
}

extern long skyRenderTime;
extern RwBool skyRenderTimeInProgress;
extern RwBool skyTexCacheRestoreRequired;

extern "C" void skyTexCacheEndFrame();
extern "C" void _rwDMAReqFlip(SkyFlipData *buffers, RwInt32 frame);

// The texture cache's entry (texturecache.cpp): the raster that owns a span of GS memory.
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

SkyFrameBufferCacheEntry skyDrawBuffer0Entry;
SkyFrameBufferCacheEntry skyDrawBuffer1Entry;
SkyFrameBufferCacheEntry skyDispBuffer0Entry;
SkyFrameBufferCacheEntry skyDispBuffer1Entry;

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
        _basePointer = static_cast<RwUInt32>((_buffer)->entry.base) >> 6;                                         \
        _ext->tex0Low = (_ext->tex0Low & ~GS_TEX0_TBP0_M) | (_basePointer & 0x3FFF);                              \
        _basePointer += _ext->clutOffset;                                                                         \
        _ext->tex0High = (_ext->tex0High & ~static_cast<RwUInt32>(GS_TEX0_CBP_M >> 32)) |                         \
                         ((_basePointer & 0x3FFF) << (GS_TEX0_CBP_O - 32));                                       \
    }

extern "C" void _rpSkyFrameBufferRastersUpdate()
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

extern "C" RwBool SkyRasterShowRaster(void *, void *, RwInt32)
{
    if (skyRenderTime)
    {
        skyRenderTime = 0;
        skyRenderTimeInProgress = FALSE;
    }

    skyTexCacheEndFrame();
    _rwDMAReqFlip(&skyDBuffDc, static_cast<RwUInt8>(skyFrameBit++));
    _rpSkyFrameBufferRastersUpdate();

    if (skyDBuffDc.galleryPackets[0] || skyDBuffDc.galleryPackets[1] ||
        skyDBuffDc.galleryPackets[2] || skyDBuffDc.galleryPackets[3])
        skyTexCacheRestoreRequired = TRUE;

    return TRUE;
}

// Name invented. Gives the four frame buffer cache entries the GS addresses of the buffers sceGsSetDefDBuffDc set up
// (FBP counts 2048-word pages), then creates the frame and display buffer rasters on them; the device start calls it.
extern "C" RwBool SkyCreateFrameBufferRasters()
{
    if (!skyDeviceStarted)
        return FALSE;

    skyDrawBuffer0Entry.entry.base = (*(long *)&skyDBuffDc.buffers.draw01.frame1 & GS_FRAME_FBP_M) << 11;
    skyDrawBuffer1Entry.entry.base = (*(long *)&skyDBuffDc.buffers.draw11.frame1 & GS_FRAME_FBP_M) << 11;
    skyDispBuffer0Entry.entry.base = (*(long *)&skyDBuffDc.buffers.disp[0].dispfb & GS_DISPFB2_FBP_M) << 11;
    skyDispBuffer1Entry.entry.base = (*(long *)&skyDBuffDc.buffers.disp[1].dispfb & GS_DISPFB2_FBP_M) << 11;
    skyDrawBuffer0Entry.entry.raster = NULL;
    skyDrawBuffer1Entry.entry.raster = NULL;
    skyDispBuffer0Entry.entry.raster = NULL;
    skyDispBuffer1Entry.entry.raster = NULL;

    skyGalleryRaster = SkyCreateFBRaster();
    skyDisplayBufferRaster = SkyCreateDBRaster();
    _rpSkyFrameBufferRastersUpdate();
    return TRUE;
}

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
extern RwUInt128 *_rwDMAPktPtr; /* the open packet's write position in the scratchpad (badma.c) */
extern u_long skyTest_1;      /* the GS TEST_1, ZBUF_1 and CLAMP_1 shadows (basky.c) */
extern u_long skyZbuf_1;
extern u_long skyClamp_1;

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP
#define SKYADDREGISTER(_reg, _value)                                                                                   \
    {                                                                                                                  \
        tmp = (_value);                                                                                                \
        tmp1 = (_reg);                                                                                                 \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_PKT(ltmp);                                                                                              \
    }

/* Builds a camera texture's mip levels on the GS (SkyCameraEndUpdate, 0x0035B270): each level is drawn into the next
 * as sprites at most 64 texels wide, sampled bilinearly, with the next level's MIPTBP address as the frame buffer at
 * its place in the GS's block arrangement. Name invented. Here and not in basky.c: it lies between this file's
 * SkyCreateFrameBufferRasters and skydisplay.cpp's first function, and its strip loop isn't unrolled, as basky.c's
 * -funroll-loops would. The sizes add the levels' quadwords to the constant and extra sprites' (i + 9, 0x0035A4B0).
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
extern "C" void _rwSkyRasterBuildCameraMipmaps(RwRaster *raster)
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
