#include <libmpeg.h>

typedef struct MpegMotionImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
} MpegMotionImage;

typedef struct MpegMotionBuffer
{
    unsigned char data[0x128];
    unsigned char *destination;
    int predictionCount;
    int intraMacroblock;
    int fieldDct;
    int hasPrediction;
    int skipMacroblock;
} MpegMotionBuffer;

typedef struct MpegMotionState
{
    unsigned char decoder[0x12C];
    int macroblockError;
    unsigned char unknown130[0xC];
    int macroblockWidth;
    unsigned char unknown140[0x44];
    int pictureStructure;
    unsigned char unknown188[0x48];
    MpegMotionImage *frame;
    unsigned char unknown1D4[0xC];
    MpegMotionImage *topField;
    unsigned char unknown1E4[0xC];
    MpegMotionImage *bottomField;
    unsigned char unknown1F4[0x3AC];
    MpegMotionBuffer buffers[2];
    int bufferIndex;
} MpegMotionState;

void func_0088E9A8(MpegMotionState *, int, int, int, int, int[2][2][2], int[2][2], int[2]);
void func_00891358(MpegMotionState *);
void _sceMpegError1(MpegMotionState *, const char *, int);

static const char invalidMotionType[] = "Invalid modion type -- ignored(%d)";

int _motionComp0(MpegMotionState *state, int address, int dctType, int flags, int motionType,
                 int vectors[2][2][2], int fieldSelect[2][2], int differential[2])
{
    enum { MacroblockBytes = 384, MacroblockIntra = 1, MacroblockPattern = 2 };
    int x = address % state->macroblockWidth;
    int y = address / state->macroblockWidth;
    int pixelX = x * 16;
    int pixelY = y * 16;
    int intra = flags & MacroblockIntra;
    if (intra)
    {
        while ((*D9_CHCR >> D_CHCR_STR_O) & 1)
            ;
        state->buffers[state->bufferIndex].hasPrediction = 0;
    }
    else
    {
        if (motionType < 1 || motionType > 3)
        {
            _sceMpegError1(state, invalidMotionType, motionType);
            state->macroblockError = 1;
            return 0;
        }
        func_0088E9A8(state, pixelX, pixelY, flags, motionType, vectors, fieldSelect, differential);
        while ((*D9_CHCR >> D_CHCR_STR_O) & 1)
            ;
        func_00891358(state);
        state->buffers[state->bufferIndex].hasPrediction = 1;
    }

    if (dctType == 1 && (flags & MacroblockPattern))
        state->buffers[state->bufferIndex].fieldDct = 1;
    else
        state->buffers[state->bufferIndex].fieldDct = 0;
    state->buffers[state->bufferIndex].intraMacroblock = intra;

    if (state->pictureStructure == SCE_MPEG_FRAME)
    {
        MpegMotionImage *image = state->frame;
        state->buffers[state->bufferIndex].destination =
            image->pixels + (x * image->macroblockHeight + y) * MacroblockBytes;
    }
    else
    {
        MpegMotionImage *image = state->pictureStructure == SCE_MPEG_BOT_FIELD ? state->bottomField : state->topField;
        state->buffers[state->bufferIndex].destination =
            image->pixels + (x * image->macroblockHeight + y) * MacroblockBytes;
    }
    return 1;
}
