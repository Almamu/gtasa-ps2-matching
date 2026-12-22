#include "PS2GSState.h"
#include "../Renderer/PostEffects.h"

#include <sys/types.h>
#include <eestruct.h>

#include <libgraph.h>

// RenderWare's PS2 driver keeps its double buffer (an sceGsDBuffDc, 0x008299A0) and, after it, the display registers it
// puts to the GS on each flip; the game reaches into both. Type and member names invented.
struct GsDisplayBuffer
{
    tGS_DISPFB2 dispfb;
    tGS_DISPLAY2 display;
};

struct GsDisplayState
{
    GsDisplayBuffer field[2];      // each field's DISPFB and DISPLAY
    sceGsDispEnv savedDisp[2];     // copies of the double buffer's display environments
    GsDisplayBuffer savedField[2]; // and of field
    void *chain[4];                // the DMA chains each flip sends
};

extern "C" sceGsDBuffDc skyDBuffDc;
extern "C" GsDisplayState gGsDisplayState;

struct GallerySpritePacket;
void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32);
extern "C" GallerySpritePacket gGallerySpritePacket;
extern "C" void SyncDCache(void *start, void *end);

struct Ps2VideoMode
{
    RwVideoMode raster;
    RwInt32 displayWidth;
};
extern "C" Ps2VideoMode *RpSkyGetDisplayMode();

// Called by RsRwInitialize once the engine has started (0x0039B770): points the flip's four DMA chains at the gallery
// packet, keeps each field's DISPFB and DISPLAY, then sets each read circuit up (the second field's buffer a line
// down, half alpha, both circuits on), widens the display for the 640 and 832 wide modes and keeps copies of it all.
// The chains are set last to first, as basky.c's device start clears them (0x00511D08), and before the copies; each
// circuit's ALP is set with its other PMODE bits: the game reloads m_pDmaPkt before the copies' second loads and
// stores the ALP bytes after the first copies (0x00511CA8, 0x00511CD8). With the ALP stores and the chains between
// the two fields' copies 109 instructions differ; with only the ALP stores moved, 4 (2026-12-22). Name invented
extern "C" void InitialiseDisplayBuffers()
{
    BuildGalleryDisplayPacket(&gGallerySpritePacket, 21);

    CPostEffects::m_pDmaPkt = reinterpret_cast<RwUInt128 *>(&gGallerySpritePacket);
    gGsDisplayState.chain[3] = CPostEffects::m_pDmaPkt;
    gGsDisplayState.chain[2] = CPostEffects::m_pDmaPkt;
    gGsDisplayState.chain[1] = CPostEffects::m_pDmaPkt;
    gGsDisplayState.chain[0] = CPostEffects::m_pDmaPkt;
    gGsDisplayState.field[0].display = skyDBuffDc.disp[0].display;
    gGsDisplayState.field[0].dispfb = skyDBuffDc.disp[0].dispfb;
    gGsDisplayState.field[1].display = skyDBuffDc.disp[1].display;
    gGsDisplayState.field[1].dispfb = skyDBuffDc.disp[1].dispfb;

    skyDBuffDc.disp[0].dispfb.DBY = 1;
    skyDBuffDc.disp[0].display.DH = skyDBuffDc.disp[0].display.DH - 1;
    skyDBuffDc.disp[0].pmode.ALP = 0x80;
    skyDBuffDc.disp[0].pmode.EN1 = 1;
    skyDBuffDc.disp[0].pmode.EN2 = 1;
    skyDBuffDc.disp[1].dispfb.DBY = 1;
    skyDBuffDc.disp[1].display.DH = skyDBuffDc.disp[1].display.DH - 1;
    skyDBuffDc.disp[1].pmode.ALP = 0x80;
    skyDBuffDc.disp[1].pmode.EN1 = 1;
    skyDBuffDc.disp[1].pmode.EN2 = 1;

    Ps2VideoMode *mode = RpSkyGetDisplayMode();
    if (mode->displayWidth == 832)
    {
        RwInt32 width = mode->displayWidth * 3 - 1;
        RwInt32 x = 3196 - (width + 1);
        skyDBuffDc.disp[0].display.MAGH = 2;
        skyDBuffDc.disp[0].display.DW = width;
        skyDBuffDc.disp[0].display.DX = x;
        skyDBuffDc.disp[1].display.MAGH = 2;
        skyDBuffDc.disp[1].display.DW = width;
        skyDBuffDc.disp[1].display.DX = x;
        gGsDisplayState.field[0].display.MAGH = 2;
        gGsDisplayState.field[0].display.DW = width;
        gGsDisplayState.field[0].display.DX = x;
        gGsDisplayState.field[1].display.MAGH = 2;
        gGsDisplayState.field[1].display.DW = width;
        gGsDisplayState.field[1].display.DX = x;
    }
    if (mode->displayWidth == 640)
    {
        RwInt32 width = mode->displayWidth * 4 - 1;
        RwInt32 x = 3196 - (width + 1);
        skyDBuffDc.disp[0].display.MAGH = 3;
        skyDBuffDc.disp[0].display.DW = width;
        skyDBuffDc.disp[0].display.DX = x;
        skyDBuffDc.disp[1].display.MAGH = 3;
        skyDBuffDc.disp[1].display.DW = width;
        skyDBuffDc.disp[1].display.DX = x;
        gGsDisplayState.field[0].display.MAGH = 3;
        gGsDisplayState.field[0].display.DW = width;
        gGsDisplayState.field[0].display.DX = x;
        gGsDisplayState.field[1].display.MAGH = 3;
        gGsDisplayState.field[1].display.DW = width;
        gGsDisplayState.field[1].display.DX = x;
    }

    gGsDisplayState.savedDisp[0] = skyDBuffDc.disp[0];
    gGsDisplayState.savedDisp[1] = skyDBuffDc.disp[1];
    gGsDisplayState.savedField[0] = gGsDisplayState.field[0];
    gGsDisplayState.savedField[1] = gGsDisplayState.field[1];
    // flushed through the next 128-byte cache line, as BuildGalleryDisplayPacket does
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(&gGsDisplayState + 1);
    SyncDCache(&skyDBuffDc, reinterpret_cast<void *>(endAddress + 127));

    CPostEffects::m_defScreenXPosn = skyDBuffDc.disp[0].display.DX;
    CPostEffects::m_defScreenYPosn = skyDBuffDc.disp[0].display.DY;
}

void SetDisplayOffset(RwInt32 x, RwInt32 y)
{
    const RwInt32 adjustedX = x + CPostEffects::m_defScreenXPosn;
    RwInt32 adjustedY;
    if (adjustedX < 0 || (adjustedY = y + CPostEffects::m_defScreenYPosn) < 0)
        return;

    skyDBuffDc.disp[1].display.DX = adjustedX;
    skyDBuffDc.disp[0].display.DX = adjustedX;
    gGsDisplayState.savedDisp[1].display.DX = adjustedX;
    gGsDisplayState.savedDisp[0].display.DX = adjustedX;
    gGsDisplayState.field[0].display.DX = adjustedX;
    gGsDisplayState.field[1].display.DX = adjustedX;
    gGsDisplayState.savedField[0].display.DX = adjustedX;
    gGsDisplayState.savedField[1].display.DX = adjustedX;

    skyDBuffDc.disp[1].display.DY = adjustedY;
    skyDBuffDc.disp[0].display.DY = adjustedY;
    gGsDisplayState.savedDisp[1].display.DY = adjustedY;
    gGsDisplayState.savedDisp[0].display.DY = adjustedY;
    gGsDisplayState.field[0].display.DY = adjustedY;
    gGsDisplayState.field[1].display.DY = adjustedY;
    gGsDisplayState.savedField[0].display.DY = adjustedY;
    gGsDisplayState.savedField[1].display.DY = adjustedY;
}

extern "C" RwRaster *RpSkyGetDisplayBufferRaster();
extern "C" RwInt32 GetRasterGsBufferInfo(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat);
extern "C" void SyncDCache(void *start, void *end);
extern "C" RwInt64 skyZbuf_1; // GS ZBUF_1 shadow.
extern long skyXyoffset_1;         // GS XYOFFSET_1 shadow.
RwRaster *GetGalleryRaster();

struct GallerySpritePacket
{
    RwUInt128 dmaTag;
    RwUInt128 gifTag;
    RwUInt128 frame;
    RwUInt128 xyOffset;
    RwUInt128 scissor;
    RwUInt128 test;
    RwUInt128 zWriteDisable;
    RwUInt128 ditherEnable;
    RwUInt128 clamp;
    RwUInt128 tex0;
    RwUInt128 tex1;
    RwUInt128 prim;
    RwUInt128 rgbaq;
    RwUInt128 uv0;
    RwUInt128 xyz0;
    RwUInt128 uv1;
    RwUInt128 xyz1;
    RwUInt128 restoreXYOffset;
    RwUInt128 restoreFrame;
    RwUInt128 zWriteEnable;
    RwUInt128 ditherDisable;
};

static inline RwUInt128 PackGalleryRegister(RwUInt64 address, RwUInt64 value)
{
    RwUInt128 packed;
    // TODO(#964) Uses the shared MAKE128 quadword packing primitive.
    MAKE128(packed, address, value);
    return packed;
}

// Inferred name. The display setup at 0x00511C74 passes the fixed packet capacity, 21 quadwords.
void BuildGalleryDisplayPacket(GallerySpritePacket *packet, RwInt32)
{
    RwRaster *galleryRaster = GetGalleryRaster();
    RwRaster *displayRaster = RpSkyGetDisplayBufferRaster();
    RwInt32 galleryWidth, galleryFormat, displayWidth, displayFormat;
    const RwUInt32 galleryBasePointer = GetRasterGsBufferInfo(galleryRaster, &galleryWidth, &galleryFormat);
    const RwUInt32 displayBasePointer = GetRasterGsBufferInfo(displayRaster, &displayWidth, &displayFormat);

    const RwInt32 numRegisters = 19;
    const RwInt64 zWriteMask = RwInt64(1) << 32;
    const RwUInt32 dmaEnd = 7u << 28;
    packet->dmaTag = PackGalleryRegister(0, dmaEnd | (numRegisters + 1));
    packet->gifTag = PackGalleryRegister(SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegisters, 1, 0, 0, SCE_GIF_PACKED, 1));
    packet->frame = PackGalleryRegister(SCE_GS_FRAME_1, SCE_GS_SET_FRAME(displayBasePointer, displayWidth >> 6, displayFormat, 0));
    packet->xyOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    packet->scissor = PackGalleryRegister(SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, 0x7FFF, 0, 0x7FFF));
    packet->test = PackGalleryRegister(SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    packet->zWriteDisable = PackGalleryRegister(SCE_GS_ZBUF_1, skyZbuf_1 | zWriteMask);
    packet->ditherEnable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(1));
    packet->clamp = PackGalleryRegister(SCE_GS_CLAMP_1, SCE_GS_SET_CLAMP(2, 2, 0, 639, 0, 447));
    packet->tex0 = PackGalleryRegister(
        SCE_GS_TEX0_1, SCE_GS_SET_TEX0(galleryBasePointer, galleryWidth >> 6, galleryFormat, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    packet->tex1 = PackGalleryRegister(SCE_GS_TEX1_1, SCE_GS_SET_TEX1(0, 0, 0, 0, 0, 0, 0));
    packet->prim = PackGalleryRegister(SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    packet->rgbaq = PackGalleryRegister(SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(128, 128, 128, 128, 0));
    packet->uv0 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(0, 0));
    packet->xyz0 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(0, 0, 0));
    packet->uv1 = PackGalleryRegister(SCE_GS_UV, SCE_GS_SET_UV(640 * 16, 447 * 16));
    packet->xyz1 = PackGalleryRegister(SCE_GS_XYZ2, SCE_GS_SET_XYZ(640 * 16, 512 * 16, 0));
    packet->restoreXYOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, skyXyoffset_1);
    const RwUInt32 galleryFrame = galleryBasePointer | ((galleryFormat << 24) | ((galleryWidth >> 6) << 16));
    packet->restoreFrame = PackGalleryRegister(SCE_GS_FRAME_1, galleryFrame);
    packet->zWriteEnable = PackGalleryRegister(SCE_GS_ZBUF_1, skyZbuf_1 & ~zWriteMask);
    packet->ditherDisable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(0));

    // The retail flush extends through the next 128-byte cache line (0x00512748).
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(packet + 1);
    SyncDCache(packet, reinterpret_cast<void *>(endAddress + 127));
}
