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
    char unknown12C[0x94];
    int macroblockAddressIncrement;
    char unknown1C4[0x664];
    int refreshBits;
    char unknown82C[0x2C];
    int pendingPicture;
    char unknown85C[0x1C];
    int abortPicture;
} MpegDecoderState;

enum { MPEG_OUTPUT_RAW8 = 0 };

#define MPEG_UNCACHED_BUFFER(buffer) ((void *)(((unsigned int)(buffer) & 0x0FFFFFFF) | 0x20000000))

int _getpic(sceMpeg *mpeg);

int DIntr(void);
int EIntr(void);
void FlushCache(int);

/* a source chain tag for qwc quadwords at the physical address (id 3: REF, 0: REFE) (invented name) */
static inline u_long dmaTag(u_int address, int id, int qwc)
{
    return ((u_long)address << 32) | ((u_long)id << 28) | (u_int)qwc;
}

/* bytes of bitstream sent to the IPU by toIPU's source chain (0xFFF40 bytes a tag), the tags in the decoder's work
   area */
void _sendDataToIPU(MpegDecoderState *state, unsigned char *data, int bytes)
{
    u_long *tags = (u_long *)(((u_int)state + 0x118F) / 16 * 16);
    u_long *tag = tags;
    int interruptsWereEnabled;

    while (bytes > 0)
    {
        int size = bytes > 0xFFF40 ? 0xFFF40 : bytes;
        bytes -= size;
        *tag = dmaTag((u_int)data & 0x0FFFFFFF, bytes ? 3 : 0, (size + 15) / 16);
        __asm__ volatile("sync.l"); /* no C for it: the SDK's own inline asm, as eekernel.h's ExitHandler() */
        data += size;
        tag += 2;
    }
    FlushCache(0);

    interruptsWereEnabled = DIntr();
    *D4_TADR = (u_int)tags & 0x0FFFFFFF;
    *D4_QWC = 0;
    *D4_CHCR = 0x105;
    if (interruptsWereEnabled)
        EIntr();
}

int sceMpegAddBs(sceMpeg *mpeg, u_long128 *data, int size)
{
    const int endCodeSize = 4;
    const int alignment = sizeof(u_long128);
    int dmaSize = (size + endCodeSize + alignment - 1) / alignment * alignment;
    _sendDataToIPU(mpeg->sys, (unsigned char *)data, dmaSize);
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
    return _getpic(mpeg);
}

void _clearEach(MpegDecoderState *state);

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
    _clearEach(state);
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

int EIntr(void);

void _clearEach(MpegDecoderState *state)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled;

    state->refreshBits = 1;
    state->macroblockAddressIncrement = 0;
    interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D3_CHCR = 0;
    *D4_CHCR = 0;
    *D9_CHCR = 0;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        EIntr();

    *D3_QWC = 0;
    *D4_QWC = 0;
    *D9_QWC = 0;
    sceIpuReset();
    sceIpuSync(0, 0);
}
