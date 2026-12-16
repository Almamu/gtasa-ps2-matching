#include <libmpeg.h>

typedef struct MpegIpuWaitState
{
    char decoder[0x828];
    int refreshBits;
    unsigned int ipuCommand;
    char unknown830[0x18];
    unsigned int bits;
    int bitCount;
    char unknown850[0x18];
    sceMpeg *mpeg;
    char unknown86C[0xC];
    int abortPicture;
} MpegIpuWaitState;

void _waitIpuIdle(MpegIpuWaitState *state);
long _sceMpegWaitIpuIdle64(MpegIpuWaitState *state);

unsigned int _sceMpegNextBit(MpegIpuWaitState *state, int count)
{
    unsigned int bits;
    unsigned int readCommand;
    unsigned int result;
    unsigned int command;
    _waitIpuIdle(state);
    if (state->refreshBits || state->bitCount < count)
    {
        *IPU_CMD = SCE_IPU_FDEC;
        state->refreshBits = 0;
        state->ipuCommand = SCE_IPU_FDEC;
        state->bits = _sceMpegWaitIpuIdle64(state);
    }
    state->bitCount = 32;
    readCommand = SCE_IPU_FDEC | count;
    bits = state->bits;
    command = readCommand & IPU_CMD_CODE_M;
    *IPU_CMD = readCommand;
    state->ipuCommand = command;
    result = bits >> (32 - count);
    if (command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
        state->refreshBits = 0;
    else
        state->refreshBits = 1;
    state->bits = _sceMpegWaitIpuIdle64(state);
    return result;
}
