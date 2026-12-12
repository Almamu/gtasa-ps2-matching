#include <libmpeg.h>

typedef struct MpegDecoderState
{
    int endOfStream;
    int referenceCount;
    int pictureCount;
    char unknown0C[0x8C];
    int streamId;
    char unknown9C[0x24];
    int outputFlags;
    int outputMode;
    char picture[0x24];
    void *imageBuffer;
    int outputWidth;
    int outputHeight;
    int outputMacroblocks;
    char unknownFC[0x2C];
    int sequenceReady;
    char unknown12C[0x72C];
    int pendingPicture;
    char unknown85C[0x1C];
    int abortPicture;
} MpegDecoderState;

enum { MPEG_OUTPUT_RAW8 = 0 };

#define MPEG_UNCACHED_BUFFER(buffer) ((void *)(((unsigned int)(buffer) & 0x0FFFFFFF) | 0x20000000))

int func_00893AB8(sceMpeg *mpeg);

void func_008938F0(void *state, u_long128 *data, int bytes);

int sceMpegAddBs(sceMpeg *mpeg, u_long128 *data, int size)
{
    const int endCodeSize = 4;
    const int alignment = sizeof(u_long128);
    int dmaSize = (size + endCodeSize + alignment - 1) / alignment * alignment;
    func_008938F0(mpeg->sys, data, dmaSize);
    return 1;
}

int sceMpegGetPictureRAW8(sceMpeg *mpeg, sceIpuRAW8 *buffer, int mbCount)
{
    MpegDecoderState *state = mpeg->sys;
    state->imageBuffer = MPEG_UNCACHED_BUFFER(buffer);
    state->outputMacroblocks = mbCount;
    state->outputMode = MPEG_OUTPUT_RAW8;
    state->outputHeight = 0;
    state->outputWidth = 0;
    return func_00893AB8(mpeg);
}

void func_008939F0(MpegDecoderState *state);

int sceMpegReset(sceMpeg *mpeg)
{
    MpegDecoderState *state = mpeg->sys;
    state->abortPicture = 0;
    state->endOfStream = 0;
    state->referenceCount = 0;
    state->pictureCount = 0;
    mpeg->frameCount = 0;
    state->outputFlags = 0;
    state->streamId = -1;
    func_008939F0(state);
    state->sequenceReady = 0;
    state->pendingPicture = 0;
    {
        const unsigned int mpeg1Compatible = 1U << 23;
        volatile unsigned int *control = (volatile unsigned int *)0x10002010;
        unsigned int mode = *control;
        mode &= ~mpeg1Compatible;
        mode |= mpeg1Compatible;
        *control = mode;
    }
    return 1;
}
