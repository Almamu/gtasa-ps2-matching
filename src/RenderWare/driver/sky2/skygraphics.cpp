#include <rwcore.h>
#include <eetypes.h>
#include <eeregs.h>
#include <libdma.h>
#include <libgraph.h>
#include <string.h>

extern RwBool D_00667A1C;
extern RwBool D_0066C330;
extern RwRaster *D_00667A64;
extern RwRaster *D_00667A60;
extern "C" void _rwDMAUnhook();
extern RwInt32 D_00667A7C;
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

extern SkyFlipData D_008299A0;
extern RwUInt128 D_0082A300[];
extern "C" void func_00357C90();
extern "C" RwBool func_0034F3E0();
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

extern SkyDisplayMode D_0082A3D0;

RwBool ResumeGameGraphics()
{
    if (!D_00667A1C)
        return FALSE;

    sceGsSyncV(0);
    if (D_0082A3D0.gsMode == SCE_GS_DTV480P)
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, SCE_GS_DTV480P, SCE_GS_FRAME);
    else if (D_0082A3D0.flags & rwVIDEOMODEFFINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);
    else if (D_0082A3D0.flags & rwVIDEOMODEINTERLACE)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FIELD);
    else if (D_0082A3D0.flags & 0x100)
        sceGsResetGraph(0, SCE_GS_INTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);
    else
        sceGsResetGraph(0, SCE_GS_NOINTERLACE, D_0082A3D0.gsMode, SCE_GS_FRAME);

    sceGsSwapDBuffDc(&D_008299A0.buffers, D_00667A7C++);
    sceDmaSendN(sceDmaGetChan(SCE_DMA_GIF), D_0082A300, 13);
    while (sceGsSyncPath(1, 0))
    {
    }

    DPUT_D_STAT((1u << SCE_DMA_VIF1) | (1u << SCE_DMA_GIF));
    FlushTextureCache();
    func_00357C90();
    D_00667A1C = !func_0034F3E0();
    return D_00667A1C;
}

RwBool SuspendGameGraphics()
{
    if (D_00667A1C)
        return FALSE;

    _rwDMAUnhook();
    D_00667A1C = TRUE;
    return TRUE;
}

// Inferred name. This releases both Sky gallery rasters.
RwBool DestroyGalleryRasters()
{
    const RwBool deviceOpen = D_0066C330;
    if (deviceOpen)
    {
        if (D_00667A64)
        {
            RwRasterDestroy(D_00667A64);
            D_00667A64 = NULL;
        }
        if (D_00667A60)
        {
            RwRasterDestroy(D_00667A60);
            D_00667A60 = NULL;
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
    RwUInt8 rasterRegistersAndState[0x40];
    struct SkyTextureCacheEntry *cacheEntry;
};

extern RwInt32 skyRasterExt;
extern long D_00667A28; // GS FRAME_1 register shadow.
extern RwBool8 D_00667A04;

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
    RwRaster *raster = RwRasterCreate(D_0082A3D0.frameWidth, D_0082A3D0.frameHeight, D_0082A3D0.frameDepth,
                                      D_0082A3D0.frameRasterFormat | rwRASTERTYPECAMERA);
    InitialiseFrameBufferRaster(raster);

    SkyFrameBufferRasterState *ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    const RwInt32 bufferWidth = (D_00667A28 >> GS_FRAME_FBW_O) & (GS_FRAME_FBW_M >> GS_FRAME_FBW_O);
    const RwInt32 psm = (D_00667A28 >> GS_FRAME_PSM_O) & (GS_FRAME_PSM_M >> GS_FRAME_PSM_O);
    SetFrameBufferRasterRegisters(raster, ext, bufferWidth, psm);
    return raster;
}

extern "C" RwRaster *SkyCreateDBRaster()
{
    D_00667A04 = TRUE;
    RwRaster *raster = RwRasterCreate(D_0082A3D0.displayWidth, D_0082A3D0.displayHeight, D_0082A3D0.displayDepth,
                                      D_0082A3D0.displayRasterFormat | rwRASTERTYPECAMERA);
    D_00667A04 = FALSE;
    InitialiseFrameBufferRaster(raster);

    SkyFrameBufferRasterState *ext = RWPLUGINOFFSET(SkyFrameBufferRasterState, raster, skyRasterExt);
    long displayFrame;
    memcpy(&displayFrame, &D_008299A0.buffers.disp[0].dispfb, sizeof(displayFrame));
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

extern SkyFrameBufferCacheEntry D_0082A408;
extern SkyFrameBufferCacheEntry D_0082A418;
extern SkyFrameBufferCacheEntry D_0082A428;
extern SkyFrameBufferCacheEntry D_0082A438;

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
    if (D_00667A7C & 1)
    {
        frameBuffer = &D_0082A428;
        displayBuffer = &D_0082A408;
    }
    else
    {
        frameBuffer = &D_0082A438;
        displayBuffer = &D_0082A418;
    }

    if (D_00667A60)
        SkyFrameBufferRasterUpdateMacro(D_00667A60, frameBuffer);
    if (D_00667A64)
        SkyFrameBufferRasterUpdateMacro(D_00667A64, displayBuffer);
}

extern "C" RwBool SkyRasterShowRaster(void *, void *, RwInt32)
{
    if (skyRenderTime)
    {
        skyRenderTime = 0;
        skyRenderTimeInProgress = FALSE;
    }

    skyTexCacheEndFrame();
    _rwDMAReqFlip(&D_008299A0, static_cast<RwUInt8>(D_00667A7C++));
    _rpSkyFrameBufferRastersUpdate();

    if (D_008299A0.galleryPackets[0] || D_008299A0.galleryPackets[1] ||
        D_008299A0.galleryPackets[2] || D_008299A0.galleryPackets[3])
        skyTexCacheRestoreRequired = TRUE;

    return TRUE;
}

// Name invented. Gives the four frame buffer cache entries the GS addresses of the buffers sceGsSetDefDBuffDc set up
// (FBP counts 2048-word pages), then creates the frame and display buffer rasters on them; the device start calls it.
extern "C" RwBool SkyCreateFrameBufferRasters()
{
    if (!D_0066C330)
        return FALSE;

    D_0082A408.entry.base = (*(long *)&D_008299A0.buffers.draw01.frame1 & GS_FRAME_FBP_M) << 11;
    D_0082A418.entry.base = (*(long *)&D_008299A0.buffers.draw11.frame1 & GS_FRAME_FBP_M) << 11;
    D_0082A428.entry.base = (*(long *)&D_008299A0.buffers.disp[0].dispfb & GS_DISPFB2_FBP_M) << 11;
    D_0082A438.entry.base = (*(long *)&D_008299A0.buffers.disp[1].dispfb & GS_DISPFB2_FBP_M) << 11;
    D_0082A408.entry.raster = NULL;
    D_0082A418.entry.raster = NULL;
    D_0082A428.entry.raster = NULL;
    D_0082A438.entry.raster = NULL;

    D_00667A64 = SkyCreateFBRaster();
    D_00667A60 = SkyCreateDBRaster();
    _rpSkyFrameBufferRastersUpdate();
    return TRUE;
}
