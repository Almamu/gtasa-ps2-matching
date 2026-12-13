#include "PS2GSState.h"

#include <sys/types.h>
#include <eestruct.h>

// GS DISPLAY register and the adjacent scanout registers.
struct GsDisplayRegister
{
    RwUInt32 horizontalOffset : 12;
    RwUInt32 verticalOffset : 11;
    RwUInt32 horizontalMagnification : 4;
    RwUInt32 verticalMagnification : 2;
    RwUInt32 : 3;
    RwUInt32 width : 12;
    RwUInt32 height : 11;
    RwUInt32 : 9;
};

struct GsDisplayBuffer
{
    RwUInt64 frameBuffer;
    GsDisplayRegister display;
};

struct GsDisplayEnvironment
{
    RwUInt64 mergeMode;
    RwUInt64 scanMode;
    GsDisplayBuffer buffer;
    RwUInt64 backgroundColor;
};

extern "C" GsDisplayEnvironment D_008299A0;
extern "C" GsDisplayEnvironment D_008299C8;
extern "C" GsDisplayEnvironment D_00829CF0;
extern "C" GsDisplayEnvironment D_00829D18;
extern "C" GsDisplayBuffer D_00829CD0[2];
extern "C" GsDisplayBuffer D_00829D40[2];
extern "C" RwInt32 D_0066C86C;
extern "C" RwInt32 D_0066C870;

void SetDisplayOffset(RwInt32 x, RwInt32 y)
{
    const RwInt32 adjustedX = x + D_0066C86C;
    RwInt32 adjustedY;
    if (adjustedX < 0 || (adjustedY = y + D_0066C870) < 0)
        return;

    D_008299C8.buffer.display.horizontalOffset = adjustedX;
    D_008299A0.buffer.display.horizontalOffset = adjustedX;
    D_00829D18.buffer.display.horizontalOffset = adjustedX;
    D_00829CF0.buffer.display.horizontalOffset = adjustedX;
    D_00829CD0[0].display.horizontalOffset = adjustedX;
    D_00829CD0[1].display.horizontalOffset = adjustedX;
    D_00829D40[0].display.horizontalOffset = adjustedX;
    D_00829D40[1].display.horizontalOffset = adjustedX;

    D_008299C8.buffer.display.verticalOffset = adjustedY;
    D_008299A0.buffer.display.verticalOffset = adjustedY;
    D_00829D18.buffer.display.verticalOffset = adjustedY;
    D_00829CF0.buffer.display.verticalOffset = adjustedY;
    D_00829CD0[0].display.verticalOffset = adjustedY;
    D_00829CD0[1].display.verticalOffset = adjustedY;
    D_00829D40[0].display.verticalOffset = adjustedY;
    D_00829D40[1].display.verticalOffset = adjustedY;
}

extern "C" RwRaster *RpSkyGetDisplayBufferRaster();
extern "C" RwInt32 func_0051C3C0(RwRaster *pRaster, RwInt32 *pBufferWidth, RwInt32 *pPixelFormat);
extern "C" void SyncDCache(void *start, void *end);
extern "C" RwInt64 D_00667A20; // GS ZBUF_1 shadow.
extern long D_00667A38;         // GS XYOFFSET_1 shadow.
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
    const RwUInt32 galleryBasePointer = func_0051C3C0(galleryRaster, &galleryWidth, &galleryFormat);
    const RwUInt32 displayBasePointer = func_0051C3C0(displayRaster, &displayWidth, &displayFormat);

    const RwInt32 numRegisters = 19;
    const RwInt64 zWriteMask = RwInt64(1) << 32;
    const RwUInt32 dmaEnd = 7u << 28;
    packet->dmaTag = PackGalleryRegister(0, dmaEnd | (numRegisters + 1));
    packet->gifTag = PackGalleryRegister(SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(numRegisters, 1, 0, 0, SCE_GIF_PACKED, 1));
    packet->frame = PackGalleryRegister(SCE_GS_FRAME_1, SCE_GS_SET_FRAME(displayBasePointer, displayWidth >> 6, displayFormat, 0));
    packet->xyOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, SCE_GS_SET_XYOFFSET(0, 0));
    packet->scissor = PackGalleryRegister(SCE_GS_SCISSOR_1, SCE_GS_SET_SCISSOR(0, 0x7FFF, 0, 0x7FFF));
    packet->test = PackGalleryRegister(SCE_GS_TEST_1, SCE_GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    packet->zWriteDisable = PackGalleryRegister(SCE_GS_ZBUF_1, D_00667A20 | zWriteMask);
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
    packet->restoreXYOffset = PackGalleryRegister(SCE_GS_XYOFFSET_1, D_00667A38);
    const RwUInt32 galleryFrame = galleryBasePointer | ((galleryFormat << 24) | ((galleryWidth >> 6) << 16));
    packet->restoreFrame = PackGalleryRegister(SCE_GS_FRAME_1, galleryFrame);
    packet->zWriteEnable = PackGalleryRegister(SCE_GS_ZBUF_1, D_00667A20 & ~zWriteMask);
    packet->ditherDisable = PackGalleryRegister(SCE_GS_DTHE, SCE_GS_SET_DTHE(0));

    // The retail flush extends through the next 128-byte cache line (0x00512748).
    const RwUInt32 endAddress = reinterpret_cast<RwUInt32>(packet + 1);
    SyncDCache(packet, reinterpret_cast<void *>(endAddress + 127));
}
