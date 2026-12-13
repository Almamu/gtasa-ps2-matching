#include <libmpeg.h>

typedef struct MpegPictureDataState
{
    char decoder[0x13C];
    int macroblockWidth;
    int macroblockHeight;
    char unknown144[0x40];
    int pictureStructure;
    char unknown188[0x698];
    int macroblockIndex;
    int sliceState;
    char unknown828[0x20];
    unsigned int bits;
    int bitCount;
    char unknown850[0x18];
    sceMpeg *mpeg;
    char unknown86C[0xC];
    int abortPicture;
} MpegPictureDataState;

int func_0088FBE8(MpegPictureDataState *state, int macroblocks);
void _waitIpuIdle(MpegPictureDataState *state);
int func_008945C8(sceMpeg *mpeg);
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
                func_008945C8(state->mpeg);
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

    state->macroblockIndex = 0;
    macroblocks = state->macroblockWidth * state->macroblockHeight;
    state->sliceState = 0;
    if (state->pictureStructure != 3)
        macroblocks >>= 1;

    do
    {
        status = func_0088FBE8(state, macroblocks);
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
        func_0088F788(state, !state->macroblockIndex);
    if (status == 1 || status == 2)
        _sceMpegError(state, D_0089D3C8);
    return status == 0;
}
