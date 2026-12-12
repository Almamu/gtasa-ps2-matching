/* Private offsets come from the MPEG overlay. Field names describe the observed uses. */
typedef struct MpegReference
{
    char unknown0[0x28];
    int valid;
} MpegReference;

/* The IPU DMA environment holds the register state needed to resume decoding. */
typedef struct MpegDmaEnvironment
{
    unsigned int inputAddress;
    unsigned int inputTagAddress;
    unsigned int inputQwords;
    unsigned int inputControl;
    unsigned int outputAddress;
    unsigned int outputQwords;
    unsigned int outputControl;
    unsigned int bitPosition;
    unsigned int ipuControl;
} MpegDmaEnvironment;

typedef struct MpegDecoderState
{
    int endOfStream;
    int referenceCount;
    char unknown08[0x60];
    MpegDmaEnvironment dmaEnvironment;
    int hasDefaultPtsGap;
    long defaultPtsGap;
    char unknown98[0x10];
    int decodeI;
    int decodeP;
    int decodeB;
    char unknownB4[0x10];
    int outputMode;
    char unknownC8[0x18];
    int displayWidth;
    int displayHeight;
    char unknownE8[4];
    void *imageBuffer;
    int outputWidth;
    int outputHeight;
    int outputMacroblocks;
    int brokenLink;
    long presentationTime;
    int hasPresentationTime;
    char unknown10C[0x78];
    int pictureStructure;
    char unknown188[0x40];
    MpegReference *reference[3][4];
    char unknown1F8[0x680];
    int abortPicture;
    int bufferType;
} MpegDecoderState;

/* Public decoder handle layout from the PS2 SDK. */
typedef struct sceMpeg
{
    int width;
    int height;
    int frameCount;
    long pts;
    long dts;
    unsigned long flags;
    long pts2nd;
    long dts2nd;
    unsigned long flags2nd;
    MpegDecoderState *sys;
} sceMpeg;

void sceMpegGetPictureAbort(sceMpeg *mpeg)
{
    mpeg->sys->abortPicture = 1;
}

int sceMpegIsRefBuffEmpty(sceMpeg *mpeg)
{
    return mpeg->sys->referenceCount == 0;
}

void sceMpegSetDecodeMode(sceMpeg *mpeg, int decodeI, int decodeP, int decodeB)
{
    MpegDecoderState *state = mpeg->sys;
    state->decodeI = decodeI;
    state->decodeP = decodeP;
    state->decodeB = decodeB;
}

void sceMpegGetDecodeMode(sceMpeg *mpeg, int *decodeI, int *decodeP, int *decodeB)
{
    MpegDecoderState *state = mpeg->sys;
    *decodeI = state->decodeI;
    *decodeP = state->decodeP;
    *decodeB = state->decodeB;
}

int sceMpegSetDefaultPtsGap(sceMpeg *mpeg, long gap)
{
    MpegDecoderState *state = mpeg->sys;
    state->hasDefaultPtsGap = 1;
    state->defaultPtsGap = gap;
    return 1;
}

int sceMpegResetDefaultPtsGap(sceMpeg *mpeg)
{
    MpegDecoderState *state = mpeg->sys;
    state->hasDefaultPtsGap = 0;
    state->defaultPtsGap = 0;
    return 1;
}

int sceMpegSetImageBuff(sceMpeg *mpeg, void *buffer)
{
    mpeg->sys->imageBuffer = buffer;
    return 1;
}

int _sceMpegSetBrokenLink(sceMpeg *mpeg, int brokenLink)
{
    MpegDecoderState *state = mpeg->sys;
    int previous = state->brokenLink;
    state->brokenLink = brokenLink;
    return previous;
}

int _sceMpegSetPtm(sceMpeg *mpeg, long time)
{
    MpegDecoderState *state = mpeg->sys;
    state->presentationTime = time;
    state->hasPresentationTime = 1;
    return 1;
}

extern void func_008935E8(MpegDecoderState *state);

int sceMpegSetBuffType(sceMpeg *mpeg, int type)
{
    MpegDecoderState *state = mpeg->sys;
    if ((unsigned int)type <= 1)
    {
        state->bufferType = type;
        func_008935E8(state);
        return 1;
    }
    return -1;
}

static inline void clearReference(MpegReference *reference)
{
    if (reference != 0)
        reference->valid = 0;
}

int sceMpegClearRefBuff(sceMpeg *mpeg)
{
    MpegDecoderState *state = mpeg->sys;
    clearReference(state->reference[0][0]);
    clearReference(state->reference[1][0]);
    clearReference(state->reference[2][0]);
    clearReference(state->reference[0][1]);
    clearReference(state->reference[1][1]);
    clearReference(state->reference[2][1]);
    return 1;
}

extern int func_00893AB8(sceMpeg *mpeg);

enum MpegPictureOutput
{
    MPEG_OUTPUT_RAW8 = 0,
    MPEG_OUTPUT_RGBA32 = 1
};

/* The IPU writes through the uncached output alias (MPEG.PM 0x00894368). */
#define MPEG_UNCACHED_BUFFER(buffer) ((void *)(((unsigned int)(buffer) & 0x0FFFFFFF) | 0x20000000))

int sceMpegGetPictureRAW8xy(sceMpeg *mpeg, void *buffer, int mbWidth, int mbHeight)
{
    MpegDecoderState *state = mpeg->sys;
    state->imageBuffer = MPEG_UNCACHED_BUFFER(buffer);
    state->outputHeight = mbHeight * 16;
    state->outputMacroblocks = mbWidth * mbHeight;
    state->outputWidth = mbWidth * 16;
    state->outputMode = MPEG_OUTPUT_RAW8;
    return func_00893AB8(mpeg);
}

int sceMpegGetPicture(sceMpeg *mpeg, void *buffer, int mbCount)
{
    MpegDecoderState *state = mpeg->sys;
    state->outputMode = MPEG_OUTPUT_RGBA32;
    state->imageBuffer = MPEG_UNCACHED_BUFFER(buffer);
    state->outputMacroblocks = mbCount;
    state->outputHeight = 0;
    state->outputWidth = 0;
    return func_00893AB8(mpeg);
}

extern void sceIpuStopDMA(MpegDmaEnvironment *environment);
extern void sceIpuRestartDMA(MpegDmaEnvironment *environment);

int _sceMpegDefaultStopDMA(sceMpeg *mpeg, void *callbackData, void *context)
{
    sceIpuStopDMA(&mpeg->sys->dmaEnvironment);
    return 1;
}

int _sceMpegDefaultRestartDMA(sceMpeg *mpeg, void *callbackData, void *context)
{
    sceIpuRestartDMA(&mpeg->sys->dmaEnvironment);
    return 1;
}

int sceMpegIsEnd(sceMpeg *mpeg)
{
    return mpeg->sys->endOfStream;
}

int sceMpegDelete(sceMpeg *mpeg)
{
    return 1;
}


int sceMpegGetBuffType(sceMpeg *mpeg)
{
    return mpeg->sys->bufferType;
}

int sceMpegDispWidth(sceMpeg *mpeg)
{
    return mpeg->sys->displayWidth;
}

int sceMpegDispHeight(sceMpeg *mpeg)
{
    return mpeg->sys->displayHeight;
}

typedef unsigned int MpegQuadword __attribute__((mode(TI)));

void func_008938F0(MpegDecoderState *state, MpegQuadword *data, int bytes);

int sceMpegAddBs(sceMpeg *mpeg, MpegQuadword *data, int size)
{
    const int endCodeSize = 4;
    const int alignment = sizeof(MpegQuadword);
    int dmaSize = (size + endCodeSize + alignment - 1) / alignment * alignment;
    func_008938F0(mpeg->sys, data, dmaSize);
    return 1;
}

int func_00893F28(sceMpeg *mpeg, int decodeIndex, int decodeLimit);
int func_00894098(sceMpeg *mpeg, int decodeIndex, int decodeLimit);

int _decodeOrSkip(sceMpeg *mpeg, int decodeIndex, int decodeLimit)
{
    const int framePicture = 3;
    if (mpeg->sys->pictureStructure == framePicture)
        return func_00893F28(mpeg, decodeIndex, decodeLimit);
    return func_00894098(mpeg, decodeIndex, decodeLimit);
}
