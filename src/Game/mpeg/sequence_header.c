/* libmpeg.a's ext.o: the sequence header and its extension */
#include <libmpeg.h>

typedef struct MpegWorkArea
{
    unsigned char *base;
    unsigned int capacity;
    unsigned char *next;
    unsigned char *dynamicStart;
} MpegWorkArea;

/* a reference picture, or one of its fields */
typedef struct MpegImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
    char unknown14[0x54];
} MpegImage;

typedef struct MpegSequenceHeaderState
{
    char decoder[0xE8];
    int firstPictureStructure;
    char unknownEC[0x20];
    unsigned char *imageBuffers[3];
    MpegWorkArea workArea;
    char unknown128[0xC];
    int horizontalSize;
    int verticalSize;
    int macroblockWidth;
    int macroblockHeight;
    int bitRate;
    int vbvBufferSize;
    int progressiveSequence;
    int chromaFormat;
    int videoFormat; /* sequence_display_extension's: 5 (unspecified) for MPEG-1 */
    char unknown158[0x2C];
    int pictureStructure;
    int topFieldFirst;
    int framePredFrameDct;
    char unknown190[0x8];
    int progressiveFrame;
    char unknown19C[0x5C];
    MpegImage frames[3]; /* the forward, backward and current pictures */
    MpegImage topFields[3];
    MpegImage bottomFields[3];
    char unknown5A0[0x288];
    int refreshBits;
    unsigned int ipuCommand;
    char unknown830[0x20];
    int loadIntraQuantiserMatrix;
    int loadNonIntraQuantiserMatrix;
    int mpeg2;
    char unknown85C[0xC];
    sceMpeg *mpeg;
    char unknown86C[0x10];
    int bufferType; /* SCE_MPEG_BUFF_TYPE_SPR or _DRAM */
} MpegSequenceHeaderState;

unsigned int _sceMpegNextBit(MpegSequenceHeaderState *state, int count);
void _sceMpegError(MpegSequenceHeaderState *state, const char *message);
void waitIpuIdleForExtension(MpegSequenceHeaderState *state);
void _extensionAndUserData(MpegSequenceHeaderState *state);
int _sceMpegDispatchMpegCallback(sceMpeg *mpeg, sceMpegCbData *payload);
int DIntr(void);
int EIntr(void);
void _sceMpegAlalcFree(MpegWorkArea *area);
void *_sceMpegAlalcAlloc(MpegSequenceHeaderState *state, MpegWorkArea *area, unsigned int size, unsigned int alignment);

/* ISO/IEC 13818-2's default quantiser matrices, loaded into the IPU when a sequence header has none */
static u_char _defIQM[64] __attribute__((aligned(64))) =
{
    0x08, 0x10, 0x10, 0x13, 0x10, 0x13, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x1A, 0x18, 0x1A, 0x1B,
    0x1B, 0x1B, 0x1A, 0x1A, 0x1A, 0x1A, 0x1B, 0x1B, 0x1B, 0x1D, 0x1D, 0x1D, 0x22, 0x22, 0x22, 0x1D,
    0x1D, 0x1D, 0x1B, 0x1B, 0x1D, 0x1D, 0x20, 0x20, 0x22, 0x22, 0x25, 0x26, 0x25, 0x23, 0x23, 0x22,
    0x23, 0x26, 0x26, 0x28, 0x28, 0x28, 0x30, 0x30, 0x2E, 0x2E, 0x38, 0x38, 0x3A, 0x45, 0x45, 0x53,
};
static u_char _defNIQM[64] __attribute__((aligned(64))) =
{
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
};

static const char verticalSizeError[] = "vertical size > 2800";

static const char chromaFormatError[] = "_chroma_format needs to be 1: 420";
static const char profileLevelError[] = "Unsupported profile/level";

#define UNCACHED(address) ((unsigned char *)(((unsigned int)(address) & 0x0FFFFFFF) | 0x20000000))

static inline void setImageSize(MpegImage *image, int width, int height)
{
    image->width = width;
    image->height = height;
    image->macroblockWidth = width >> 4;
    image->macroblockHeight = height >> 4;
}

/* the decoder set up for the sequence's picture size: the three reference pictures (and their fields) allocated
   anew when it changes */
void _initSeq(sceMpeg *mpeg)
{
    MpegSequenceHeaderState *state = mpeg->sys;
    int width, height;
    unsigned int size;

    if (!state->mpeg2)
    {
        /* MPEG-1: progressive frames only */
        state->pictureStructure = SCE_MPEG_FRAME;
        state->progressiveSequence = 1;
        state->chromaFormat = 1;
        state->progressiveFrame = 1;
        state->framePredFrameDct = 1;
        state->videoFormat = 5;
    }
    state->macroblockWidth = (state->horizontalSize + 15) >> 4;
    state->macroblockHeight = state->mpeg2 && !state->progressiveSequence
        ? ((state->verticalSize + 31) >> 5) << 1 : (state->verticalSize + 15) >> 4;
    height = state->macroblockHeight << 4;
    width = state->macroblockWidth << 4;
    if (width == mpeg->width && height == mpeg->height)
        return;

    mpeg->width = width;
    mpeg->height = height;
    size = width * sizeof(sceIpuRAW8) * height / 256;
    _sceMpegAlalcFree(&state->workArea);
    state->imageBuffers[0] = _sceMpegAlalcAlloc(state, &state->workArea, size, 64);
    state->imageBuffers[1] = _sceMpegAlalcAlloc(state, &state->workArea, size, 64);
    state->imageBuffers[2] = _sceMpegAlalcAlloc(state, &state->workArea, size, 64);
    if (state->bufferType == SCE_MPEG_BUFF_TYPE_SPR)
    {
        unsigned char *forward = UNCACHED(state->imageBuffers[0]);
        unsigned char *backward = UNCACHED(state->imageBuffers[1]);
        unsigned char *current = UNCACHED(state->imageBuffers[2]);
        int field = mpeg->width * mpeg->height / 512 * sizeof(sceIpuRAW8);
        state->frames[0].pixels = forward;
        state->frames[1].pixels = backward;
        state->frames[2].pixels = current;
        state->topFields[0].pixels = forward;
        state->topFields[1].pixels = backward;
        state->topFields[2].pixels = current;
        state->bottomFields[0].pixels = forward + field;
        state->bottomFields[1].pixels = backward + field;
        state->bottomFields[2].pixels = current + field;
    }
    else if (state->bufferType == SCE_MPEG_BUFF_TYPE_DRAM)
    {
        unsigned char *forward = state->imageBuffers[0];
        unsigned char *backward = state->imageBuffers[1];
        unsigned char *current = state->imageBuffers[2];
        int field = mpeg->width * mpeg->height / 512 * sizeof(sceIpuRAW8);
        state->frames[0].pixels = forward;
        state->frames[1].pixels = backward;
        state->frames[2].pixels = current;
        state->topFields[0].pixels = forward;
        state->topFields[1].pixels = backward;
        state->topFields[2].pixels = current;
        state->bottomFields[0].pixels = forward + field;
        state->bottomFields[1].pixels = backward + field;
        state->bottomFields[2].pixels = current + field;
    }
    setImageSize(&state->frames[0], width, height);
    setImageSize(&state->frames[1], width, height);
    setImageSize(&state->frames[2], width, height);
    setImageSize(&state->topFields[0], width, height / 2);
    setImageSize(&state->topFields[1], width, height / 2);
    setImageSize(&state->topFields[2], width, height / 2);
    setImageSize(&state->bottomFields[0], width, height / 2);
    setImageSize(&state->bottomFields[1], width, height / 2);
    setImageSize(&state->bottomFields[2], width, height / 2);
}

/* a default matrix sent to the IPU by toIPU and loaded by SETIQ (the decoder's DMA stopped around it) */
static inline void loadDefaultMatrix(MpegSequenceHeaderState *state, u_char *matrix, unsigned int command)
{
    sceMpegCbData payload;
    int interruptsWereEnabled;

    payload.type = sceMpegCbStopDMA;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
    waitIpuIdleForExtension(state);
    *IPU_CMD = SCE_IPU_BCLR;
    waitIpuIdleForExtension(state);
    interruptsWereEnabled = DIntr();
    *D4_MADR = (u_int)matrix & 0x0FFFFFFF;
    *D4_QWC = sizeof(_defIQM) / 16;
    *D4_CHCR = D_CHCR_STR_M | 1;
    if (interruptsWereEnabled)
        EIntr();
    *IPU_CMD = command;
    state->ipuCommand = SCE_IPU_SETIQ;
    state->refreshBits = 1;
    waitIpuIdleForExtension(state);
    payload.type = sceMpegCbRestartDMA;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
}

/* sequence_header(): the picture's size and the quantiser matrices, then the decoder set up for them */
void _sequenceHeader(MpegSequenceHeaderState *state)
{
    unsigned int bits;

    state->firstPictureStructure = 0;
    bits = _sceMpegNextBit(state, 32);
    state->horizontalSize = bits >> 20;
    state->verticalSize = (bits >> 8) & 0xFFF;
    if (state->verticalSize > 2800)
        _sceMpegError(state, verticalSizeError);
    bits = _sceMpegNextBit(state, 30);
    state->bitRate = bits >> 12;
    state->vbvBufferSize = (bits >> 1) & 0x3FF;

    if ((state->loadIntraQuantiserMatrix = _sceMpegNextBit(state, 1)))
    {
        waitIpuIdleForExtension(state);
        *IPU_CMD = SCE_IPU_SETIQ;
        state->ipuCommand = SCE_IPU_SETIQ;
        state->refreshBits = 1;
        waitIpuIdleForExtension(state);
    }
    else
        loadDefaultMatrix(state, _defIQM, SCE_IPU_SETIQ);
    if ((state->loadNonIntraQuantiserMatrix = _sceMpegNextBit(state, 1)))
    {
        waitIpuIdleForExtension(state);
        *IPU_CMD = SCE_IPU_SETIQ | (SCE_IPU_SETIQ_NONINTRA << 27);
        state->ipuCommand = SCE_IPU_SETIQ;
        state->refreshBits = 1;
        waitIpuIdleForExtension(state);
    }
    else
        loadDefaultMatrix(state, _defNIQM, SCE_IPU_SETIQ | (SCE_IPU_SETIQ_NONINTRA << 27));
    _extensionAndUserData(state);
    _initSeq(state->mpeg);
}

/* sequence_extension(): MPEG-2, only 4:2:0 and main profile at main or high level, or simple at main */
void _sequenceExtension(MpegSequenceHeaderState *state)
{
    unsigned int bits;
    int profileAndLevel;
    int horizontalSizeExtension;
    int verticalSizeExtension;
    int bitRateExtension;
    int vbvBufferSizeExtension;

    state->mpeg2 = 1;
    *IPU_CTRL &= ~IPU_CTRL_MP1_M;
    bits = _sceMpegNextBit(state, 28);
    bitRateExtension = (bits >> 1) & 0xFFF;
    verticalSizeExtension = (bits >> 13) & 3;
    horizontalSizeExtension = (bits >> 15) & 3;
    state->chromaFormat = (bits >> 17) & 3;
    if (state->chromaFormat != 1)
        _sceMpegError(state, chromaFormatError);
    state->progressiveSequence = (bits >> 19) & 1;
    profileAndLevel = bits >> 20;
    /* vbv_buffer_size_extension, low_delay and frame_rate_extension_n/d */
    bits = _sceMpegNextBit(state, 16);
    vbvBufferSizeExtension = bits >> 8;
    if (profileAndLevel != 0x48 && profileAndLevel != 0x58 && profileAndLevel != 0x44)
        _sceMpegError(state, profileLevelError);

    state->horizontalSize = horizontalSizeExtension << 12 | (state->horizontalSize & 0xFFF);
    state->verticalSize = verticalSizeExtension << 12 | (state->verticalSize & 0xFFF);
    state->bitRate += bitRateExtension << 18;
    state->vbvBufferSize += vbvBufferSizeExtension << 10;
}
