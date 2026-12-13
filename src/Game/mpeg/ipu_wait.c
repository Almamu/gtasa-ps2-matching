#include "decoder_callbacks.h"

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

void _sceMpegStopIpuDma(void);

void _sceMpegWaitIpuIdle(MpegIpuWaitState *state)
{
    const unsigned int busy = 1U << 31;
    const unsigned int busyOrError = busy | IPU_CTRL_ECD_M;
    int polls = 0;
    while ((*IPU_CTRL & busyOrError) == busy)
    {
        unsigned int position = *IPU_BP;
        unsigned int availableBits =
            ((position & 0xFF00) >> 1) + ((position & IPU_BP_FP_M) >> 9) - (position & IPU_BP_BP_M);
        unsigned int command = state->ipuCommand;
        if ((command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
            && availableBits < 32 && !*D4_QWC)
        {
            _sceMpegDispatchMpegCbNodata(state->mpeg);
            polls = 0;
            if (state->abortPicture)
            {
                _sceMpegStopIpuDma();
                break;
            }
        }

        if (polls++ > 5000)
        {
            _sceMpegDispatchMpegCbNodata(state->mpeg);
            polls = 0;
            if (state->abortPicture)
            {
                _sceMpegStopIpuDma();
                break;
            }
        }
    }

    state->ipuCommand = 0;
}

long _sceMpegWaitIpuIdle64(MpegIpuWaitState *state)
{
    volatile long *const commandRegister = (volatile long *)IPU_CMD;
    long result;
    int polls = 0;
    while ((result = *commandRegister) < 0 && !(*IPU_CTRL & IPU_CTRL_ECD_M))
    {
        unsigned int position = *IPU_BP;
        unsigned int availableBits =
            ((position & 0xFF00) >> 1) + ((position & IPU_BP_FP_M) >> 9) - (position & IPU_BP_BP_M);
        unsigned int command = state->ipuCommand;
        if ((command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
            && availableBits < 32 && !*D4_QWC)
        {
            _sceMpegDispatchMpegCbNodata(state->mpeg);
            polls = 0;
            if (state->abortPicture)
            {
                _sceMpegStopIpuDma();
                break;
            }
        }

        if (polls++ > 500)
        {
            _sceMpegDispatchMpegCbNodata(state->mpeg);
            polls = 0;
            if (state->abortPicture)
            {
                _sceMpegStopIpuDma();
                break;
            }
        }
    }

    state->ipuCommand = 0;
    return result;
}

void _waitIpuIdle(MpegIpuWaitState *state)
{
    const unsigned int busy = 1U << 31;
    if ((*IPU_CTRL & (busy | IPU_CTRL_ECD_M)) == busy)
        _sceMpegWaitIpuIdle(state);
}

unsigned int _sceMpegPeepBit(MpegIpuWaitState *state, int count)
{
    if (state->refreshBits || state->bitCount < count)
    {
        _waitIpuIdle(state);
        *IPU_CMD = SCE_IPU_FDEC;
        state->refreshBits = 0;
        state->ipuCommand = SCE_IPU_FDEC;
        state->bits = _sceMpegWaitIpuIdle64(state);
        state->bitCount = 32;
    }
    return state->bits >> (32 - count);
}

void _sceMpegFlushBuf(MpegIpuWaitState *state, unsigned int count)
{
    unsigned int command;
    unsigned int bits;
    _waitIpuIdle(state);
    command = SCE_IPU_FDEC | count;
    *IPU_CMD = command;
    command &= IPU_CMD_CODE_M;
    state->ipuCommand = command;
    if (command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
        state->refreshBits = 0;
    else
        state->refreshBits = 1;
    bits = _sceMpegWaitIpuIdle64(state);
    state->bits = bits;
    state->bitCount = 32;
}

/* The macroblock decoder has its own copy of the SDK's _flushBuf. */
void flushMacroblockBits(MpegIpuWaitState *state, unsigned int count)
{
    _sceMpegFlushBuf(state, count);
}
