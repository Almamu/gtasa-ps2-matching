#include <eekernel.h>
#include "video_output_buffer.h"
#include "Game/RwStuff/MemoryMgr.h"

// The SDK register setters expect a 64-bit u_long on the EE.
#define u_long unsigned long long
typedef unsigned __int128 u_long128;
#include "../../../deps/sdk-3.0.3/rtlibs/ee/include/eestruct.h"
#include <eeregs.h>

typedef unsigned __int128 GifQuadword;

struct GifPacket
{
    unsigned int *current;
    GifQuadword *base;
    GifQuadword *dmaTag;
    unsigned long long *gifTag;
};
extern "C" void sceGifPkCnt(GifPacket *, unsigned int, unsigned int, unsigned int);
extern "C" void sceGifPkRef(GifPacket *, GifQuadword *, unsigned int, unsigned int, unsigned int, unsigned int);
extern "C" unsigned int *sceGifPkReserve(GifPacket *, unsigned int);

struct MoviePlaybackWork;

struct MovieDrawEnvironment
{
    unsigned long long frame[2];
    unsigned long long depth[2];
    unsigned long long xyOffset;
};

struct MovieDoubleBuffer
{
    unsigned char display[0x50];
    sceGifTag gifTag;
    MovieDrawEnvironment draw0;
    unsigned char nextDraw[0xF0 - sizeof(MovieDrawEnvironment)];
    MovieDrawEnvironment draw1;
};

struct MovieDisplayWork
{
    unsigned char displayBuffers[0x800];
    int countVblanks;
    int vblankCount;
    int imageTransferPending;
    int displayField;
    int pathStatus;
    unsigned char playbackBuffers[0x673094 - 0x814];
    VideoOutputBuffer output;
    int droppedFrames;
    unsigned char displayState[0x6730C0 - 0x6730AC];
    MovieDoubleBuffer buffers;
};

extern MoviePlaybackWork *gMoviePlaybackWork;

struct sceDmaChan;
extern "C" sceDmaChan *sceDmaGetChan(int);
extern "C" int sceDmaSend(sceDmaChan *, GifQuadword *);
extern "C" int sceGsSetDefDrawEnv(MovieDrawEnvironment *, short, short, short, short, short);
extern "C" int sceGsPutDrawEnv(sceGifTag *);
extern "C" int sceGsSyncPath(int, int);
extern "C" void FlushCache(int);

#define MOVIE_DISPLAY_WORK (reinterpret_cast<MovieDisplayWork *>(gMoviePlaybackWork))

extern "C" void sceGifPkInit(GifPacket *, GifQuadword *);

extern "C" void sceGifPkReset(GifPacket *);

extern "C" void sceGifPkEnd(GifPacket *, unsigned int, unsigned int, unsigned int);

extern "C" void sceGifPkOpenGifTag(GifPacket *, GifQuadword);

extern "C" void sceGifPkAddGsAD(GifPacket *, unsigned int, unsigned long long);

extern "C" void sceGifPkCloseGifTag(GifPacket *);

extern "C" GifQuadword *sceGifPkTerminate(GifPacket *);
extern "C" void clearGsMem(int red, int green, int blue, int width, int height)
{
    const unsigned long long clearGifTag[2] = {SCE_GIF_SET_TAG(0, 1, 0, 0, 0, 1), 0xE};
    GifPacket packet;
    GifQuadword *packetBase = static_cast<GifQuadword *>(CMemoryMgr::Malloc(sizeof(GifQuadword) * 6, 0));

    sceDmaChan *dmaGif = sceDmaGetChan(2);
    SCE_GIF_CLEAR_TAG(&MOVIE_DISPLAY_WORK->buffers.gifTag);
    MOVIE_DISPLAY_WORK->buffers.gifTag.NLOOP = 8;
    MOVIE_DISPLAY_WORK->buffers.gifTag.EOP = 1;
    MOVIE_DISPLAY_WORK->buffers.gifTag.NREG = 1;
    MOVIE_DISPLAY_WORK->buffers.gifTag.REGS0 = 0xE;

    int heightPages = (height / 2 + 31) / 32 + (height + 31) / 32;
    sceGsSetDefDrawEnv(&MOVIE_DISPLAY_WORK->buffers.draw0, 0, width, heightPages * 64, 0, 0);
    MOVIE_DISPLAY_WORK->buffers.draw0.xyOffset = SCE_GS_SET_XYOFFSET_1(0, 0);
    FlushCache(0);
    sceGsSyncPath(0, 0);
    sceGsPutDrawEnv(&MOVIE_DISPLAY_WORK->buffers.gifTag);

    sceGifPkInit(&packet, packetBase);
    sceGifPkReset(&packet);
    sceGifPkEnd(&packet, 0, 0, 0);
    sceGifPkOpenGifTag(&packet, *reinterpret_cast<const GifQuadword *>(clearGifTag));
    sceGifPkAddGsAD(&packet, SCE_GS_PRIM, SCE_GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_RGBAQ, SCE_GS_SET_RGBAQ(red, green, blue, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ2(0, 0, 0));
    sceGifPkAddGsAD(&packet, SCE_GS_XYZ2, SCE_GS_SET_XYZ2(720 << 4, (576 * 5) << 4, 0));
    sceGifPkCloseGifTag(&packet);
    sceGifPkTerminate(&packet);

    FlushCache(0);
    sceGsSyncPath(0, 0);
    sceDmaSend(dmaGif, packet.base);
    sceGsSyncPath(0, 0);
    CMemoryMgr::Free(packetBase);
}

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

extern "C" VideoOutputTag *voBufGetTag(VideoOutputBuffer *);
extern "C" int sceGsSwapDBuff(MovieDoubleBuffer *, int);
extern "C" void sceGsSetHalfOffset(MovieDrawEnvironment *, short, short, short);

enum { VIDEO_OUTPUT_FIRST_FIELD_SENT = 1 };

// 0x00899C80, name invented.
extern "C" int onMovieVBlank(int)
{
    const int gifChannel = 2;
    sceDmaChan *dmaGif = sceDmaGetChan(gifChannel);
    const unsigned long long csr = DGET_GS_CSR();
    MOVIE_DISPLAY_WORK->displayField = (csr >> GS_CSR_FIELD_O) & 1;
    if (MOVIE_DISPLAY_WORK->countVblanks)
    {
        ++MOVIE_DISPLAY_WORK->vblankCount;
        const int pathStatus = sceGsSyncPath(1, 0);
        MOVIE_DISPLAY_WORK->pathStatus = pathStatus;
        if (!MOVIE_DISPLAY_WORK->pathStatus)
        {
            VideoOutputTag *tag = voBufGetTag(&MOVIE_DISPLAY_WORK->output);
            if (!tag)
            {
                ++MOVIE_DISPLAY_WORK->droppedFrames;
                ExitHandler();
                return 0;
            }

            MovieDrawEnvironment *draw;
            if (MOVIE_DISPLAY_WORK->displayField & 1)
                draw = reinterpret_cast<MovieDrawEnvironment *>(
                    (reinterpret_cast<unsigned int>(&MOVIE_DISPLAY_WORK->buffers.draw1) & 0x0FFFFFFF) | 0x20000000);
            else
                draw = reinterpret_cast<MovieDrawEnvironment *>(
                    (reinterpret_cast<unsigned int>(&MOVIE_DISPLAY_WORK->buffers.draw0) & 0x0FFFFFFF) | 0x20000000);
            const short center = 2048;
            sceGsSetHalfOffset(draw, center, center, MOVIE_DISPLAY_WORK->displayField ^ 1);

            if (!MOVIE_DISPLAY_WORK->displayField && tag->status == VIDEO_OUTPUT_FULL)
            {
                sceGsSwapDBuff(&MOVIE_DISPLAY_WORK->buffers, 0);
                sceGsSyncPath(0, 0);
                sceDmaSend(dmaGif, reinterpret_cast<GifQuadword *>(tag->tags[0]));
                tag->status = VIDEO_OUTPUT_FIRST_FIELD_SENT;
            }
            else if (MOVIE_DISPLAY_WORK->displayField == 1 && tag->status == VIDEO_OUTPUT_FIRST_FIELD_SENT)
            {
                sceGsSwapDBuff(&MOVIE_DISPLAY_WORK->buffers, 1);
                sceGsSyncPath(0, 0);
                sceDmaSend(dmaGif, reinterpret_cast<GifQuadword *>(tag->tags[1]));
                tag->status = VIDEO_OUTPUT_EMPTY;
                MOVIE_DISPLAY_WORK->imageTransferPending = true;
            }
        }
    }

    ExitHandler();
    return 0;
}

extern "C" void voBufDecCount(VideoOutputBuffer *);

// 0x00899EA0, name invented.
extern "C" int onMovieImageComplete(int)
{
    if (MOVIE_DISPLAY_WORK->imageTransferPending)
    {
        voBufDecCount(&MOVIE_DISPLAY_WORK->output);
        MOVIE_DISPLAY_WORK->imageTransferPending = 0;
    }
    ExitHandler();
    return 0;
}

extern "C" int sceGsSyncV(int mode);

extern "C" void startDisplay(int waitEven)
{
    while (sceGsSyncV(0) == waitEven)
    {
    }

    MOVIE_DISPLAY_WORK->droppedFrames = 0;
    MOVIE_DISPLAY_WORK->countVblanks = 1;
    MOVIE_DISPLAY_WORK->vblankCount = 0;
}

extern "C" void endDisplay()
{
    MOVIE_DISPLAY_WORK->countVblanks = 0;
    MOVIE_DISPLAY_WORK->droppedFrames = 0;
}
