#include "decoder_callbacks.h"

typedef struct MpegPictureBuffer
{
    char unknown0[0x13C];
    int skipMacroblock;
} MpegPictureBuffer;

typedef struct MpegPictureDataState
{
    char decoder[0x12C];
    int macroblockError;
    char unknown130[0xC];
    int macroblockWidth;
    int macroblockHeight;
    char unknown144[0x40];
    int pictureStructure;
    char unknown188[0x418];
    MpegPictureBuffer buffers[2];
    int bufferIndex;
    int sliceState;
    char unknown828[0x20];
    unsigned int bits;
    int bitCount;
    char unknown850[0x18];
    sceMpeg *mpeg;
    char unknown86C[0xC];
    int abortPicture;
} MpegPictureDataState;

static int _slice0(MpegPictureDataState *state, int macroblocks);
int _sceMpegSliceA0(MpegPictureDataState *state, int macroblocks, int *address, int *increment,
                    int vectors[2][2][2]);
unsigned int _sceMpegPeepBit(MpegPictureDataState *state, int count);
int func_00890A38(MpegPictureDataState *state);
int func_008904E0(MpegPictureDataState *state, int *flags, int *motionType, int *dctType, int vectors[2][2][2],
                  int fieldSelect[2][2], int differential[2]);
int _skipMB0(MpegPictureDataState *state, int vectors[2][2][2], int *motionType, int fieldSelect[2][2], int *flags);
int _motionComp0(MpegPictureDataState *state, int address, int increment, int flags, int motionType,
                 int vectors[2][2][2], int fieldSelect[2][2], int differential[2]);
void _waitIpuIdle(MpegPictureDataState *state);
void _sceMpegStopIpuDma(void);
void _sceMpegErrorBdec(MpegPictureDataState *state);
void func_0088F788(MpegPictureDataState *state, int firstMacroblock);
void _sceMpegError(MpegPictureDataState *state, const char *message);
extern const char D_0089D3C8[];

static inline int waitForPictureOutput(MpegPictureDataState *state)
{
    int completed;
    unsigned int bitPosition;
    long top;
    completed = 1;
    _waitIpuIdle(state);
    if (*D3_QWC && !(*IPU_CTRL & IPU_CTRL_ECD_M))
    {
        do
        {
            if (!*D4_QWC && !(*D4_CHCR & 0x100))
                _sceMpegDispatchMpegCbNodata(state->mpeg);
            if (state->abortPicture)
            {
                _sceMpegStopIpuDma();
                return 0;
            }
        } while (*D3_QWC && !(*IPU_CTRL & IPU_CTRL_ECD_M));
    }

    bitPosition = *IPU_BP;
    /* The 64-bit TOP register carries the busy flag above the cached bits. */
    top = *(const volatile long *)IPU_TOP;
    state->bits = top;
    state->bitCount = top < 0 ? (bitPosition & 31 ? 32 - (bitPosition & 31) : 0) : 32;
    if (*IPU_CTRL & IPU_CTRL_ECD_M)
    {
        _sceMpegErrorBdec(state);
        completed = 0;
    }
    return completed;
}

int func_0088F9A8(MpegPictureDataState *state)
{
    int macroblocks;
    int status;
    int completed;

    state->bufferIndex = 0;
    macroblocks = state->macroblockWidth * state->macroblockHeight;
    state->sliceState = 0;
    if (state->pictureStructure != 3)
        macroblocks >>= 1;

    do
    {
        status = _slice0(state, macroblocks);
    } while (status == 1 || status == 3);

    _waitIpuIdle(state);
    completed = waitForPictureOutput(state);

    if (!completed)
    {
        if (state->abortPicture)
            return 4;
        status = 2;
    }
    while ((*D9_CHCR >> 8) & 1)
    {
    }
    if (!status)
        func_0088F788(state, !state->bufferIndex);
    if (status == 1 || status == 2)
        _sceMpegError(state, D_0089D3C8);
    return status == 0;
}

static const char tooManyMacroblocks[] = "Too many macroblocks in picture";

/* decodes one slice's macroblocks: 0 once the picture's are all done, 1 or 3 to go on with the next slice, 2 on an
   error, 4 when the picture is aborted */
static int _slice0(MpegPictureDataState *state, int macroblocks)
{
    int vectors[2][2][2];
    int fieldSelect[2][2];
    int differential[2];
    int address = 0;
    int increment = 0;
    int flags, motionType, dctType;
    int status;

    if ((status = _sceMpegSliceA0(state, macroblocks, &address, &increment, vectors)) != 0)
        return status;
    state->macroblockError = 0;
    for (;;)
    {
        if (address >= macroblocks)
            return 0;
        state->buffers[state->bufferIndex].skipMacroblock = 0;
        if (!waitForPictureOutput(state))
        {
            if (state->abortPicture)
                return 4;
            return 2;
        }
        if (increment == 0)
        {
            if (!_sceMpegPeepBit(state, 23) || state->macroblockError)
            {
                state->macroblockError = 0;
                return 3;
            }
            increment = func_00890A38(state);
            if (state->macroblockError)
            {
                state->macroblockError = 0;
                return 1;
            }
        }
        if (address >= macroblocks)
        {
            _sceMpegError(state, tooManyMacroblocks);
            return 2;
        }
        if (increment == 1)
        {
            if (!func_008904E0(state, &flags, &motionType, &dctType, vectors, fieldSelect, differential))
            {
                state->macroblockError = 0;
                return 1;
            }
        }
        else if (!_skipMB0(state, vectors, &motionType, fieldSelect, &flags))
        {
            state->macroblockError = 0;
            return 2;
        }
        if (!_motionComp0(state, address, increment, flags, motionType, vectors, fieldSelect, differential))
        {
            state->macroblockError = 0;
            return 2;
        }
        if (address)
            func_0088F788(state, state->bufferIndex ^ 1);
        address++;
        state->bufferIndex ^= 1;
        increment--;
    }
}
