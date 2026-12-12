// EE-width aliases used by the SDK register definitions.
typedef unsigned int u_int;
typedef unsigned long long u_long;
typedef unsigned __int128 u_long128;
typedef unsigned short u_short;
typedef unsigned char u_char;
#include "../../../deps/sdk-3.0.3/rtlibs/ee/include/eestruct.h"

typedef unsigned __int128 GifQuadword;

struct GifPacket
{
    unsigned int *current;
    GifQuadword *base;
    GifQuadword *dmaTag;
    unsigned long long *gifTag;
};

extern "C" void sceGifPkInit(GifPacket *, GifQuadword *);
extern "C" void sceGifPkReset(GifPacket *);
extern "C" GifQuadword *sceGifPkTerminate(GifPacket *);
extern "C" void sceGifPkCnt(GifPacket *, unsigned int, unsigned int, unsigned int);
extern "C" void sceGifPkEnd(GifPacket *, unsigned int, unsigned int, unsigned int);
extern "C" void sceGifPkRef(GifPacket *, GifQuadword *, unsigned int, unsigned int, unsigned int, unsigned int);
extern "C" unsigned int *sceGifPkReserve(GifPacket *, unsigned int);
extern "C" void sceGifPkOpenGifTag(GifPacket *, GifQuadword);
extern "C" void sceGifPkCloseGifTag(GifPacket *);
extern "C" void sceGifPkAddGsAD(GifPacket *, unsigned int, unsigned long long);

extern "C" void setImageTag(unsigned int *tags, void *image, int field, int width, int height)
{
    const int displayWidth = 640;
    const int displayHeight = 480;
    const int macroblockSide = 16;
    const int macroblockBytes = 16 * 16 * 4;
    const int maximumFrameWidth = 720;
    const int maximumFrameHeight = 576;
    const unsigned int alignedWidth = (maximumFrameWidth + 63) & ~63;
    const unsigned int alignedFieldHeight = (maximumFrameHeight / 2 + 31) & ~31;
    const unsigned int textureBase = (alignedWidth * alignedFieldHeight * 2) / 64;
    const unsigned int textureWidth = alignedWidth / 64;
    const unsigned int textureFormat = 0;
    const int columns = width >> 4;
    const int rows = height >> 4;

    GifPacket packet;
    const unsigned long long gifTag[2] = { SCE_GIF_SET_TAG(0, 0, 0, 0, 0, 1), 0xE };
    const unsigned long long finalGifTag[2] = { SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 1), 0xE };
    unsigned int uncached = (reinterpret_cast<unsigned int>(tags) & 0x0FFFFFFF) | 0x20000000;
    sceGifPkInit(&packet, reinterpret_cast<GifQuadword *>(uncached));
    sceGifPkReset(&packet);

    if (field == 0)
    {
        sceGifPkCnt(&packet, 0, 0, 0);
        sceGifPkOpenGifTag(&packet, *reinterpret_cast<const GifQuadword *>(gifTag));
        sceGifPkAddGsAD(&packet, SCE_GS_BITBLTBUF,
            SCE_GS_SET_BITBLTBUF(0, 0, 0, textureBase, textureWidth, textureFormat));
        sceGifPkAddGsAD(&packet, SCE_GS_TRXREG, SCE_GS_SET_TRXREG(macroblockSide, macroblockSide));
        sceGifPkCloseGifTag(&packet);

        for (int column = 0; column < columns; ++column)
        {
            for (int row = 0; row < rows; ++row)
            {
                sceGifPkCnt(&packet, 0, 0, 0);
                sceGifPkOpenGifTag(&packet, *reinterpret_cast<const GifQuadword *>(gifTag));
                sceGifPkAddGsAD(&packet, SCE_GS_TRXPOS,
                    SCE_GS_SET_TRXPOS(0, 0, static_cast<unsigned int>(macroblockSide * column),
                        static_cast<unsigned int>(macroblockSide * row), 0));
                sceGifPkAddGsAD(&packet, SCE_GS_TRXDIR, 0);
                sceGifPkCloseGifTag(&packet);

                unsigned long long *tag = reinterpret_cast<unsigned long long *>(sceGifPkReserve(&packet, 4));
                tag[0] = SCE_GIF_SET_TAG(macroblockBytes / 16, 0, 0, 0, 2, 0);
                tag[1] = 0;
                sceGifPkRef(&packet, reinterpret_cast<GifQuadword *>(reinterpret_cast<unsigned int>(image) & 0x0FFFFFFF),
                    macroblockBytes / 16, 0, 0, 0);
                image = static_cast<unsigned char *>(image) + macroblockBytes;
            }
        }
    }

    const int textureS = 8;
    const int textureT = 8;
    const int left = (2048 - displayWidth / 2) << 4;
    const int top = (2048 - displayHeight / 4) << 4;
    const int right = left + (displayWidth << 4);
    const int bottom = top + (displayHeight / 2 << 4);
    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *reinterpret_cast<const GifQuadword *>(finalGifTag));
    sceGifPkAddGsAD(&packet, SCE_GS_TEXFLUSH, 0);
    sceGifPkAddGsAD(&packet, SCE_GS_TEX1_1, SCE_GS_SET_TEX1_1(0, 0, 1, 1, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_TEX0_1,
        SCE_GS_SET_TEX0_1(textureBase, textureWidth, textureFormat, 10, 10, 0, 1, 0, 0, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(textureS, textureT));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ2(left, top, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_UV, SCE_GS_SET_UV(textureS + (width << 4), textureT + (height << 4)));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ2(right, bottom, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);
}
