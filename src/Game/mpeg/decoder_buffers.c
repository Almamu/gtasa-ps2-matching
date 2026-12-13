#include <libmpeg.h>

typedef struct MpegBufferState
{
    char decoder[0x5A0];
    void *firstReferenceBase;
    void *firstReferenceDma;
    char unknown5A8[0x138];
    void *secondReferenceBase;
    void *secondReferenceDma;
    char unknown6E8[0x138];
    int currentBuffer;
    char unknown824[0xC];
    void *workBuffer;
    char unknown834[0x48];
    int bufferType;
    char referenceData[0x600];
    char workData[1];
} MpegBufferState;

void _sceMpegError(MpegBufferState *state, const char *message);
extern const char D_0089D680[];

static inline void *uncachedDmaAddress(void *address)
{
    return (void *)(((unsigned int)address & 0x0FFFFFFF) | 0x30000000);
}

void func_008935E8(MpegBufferState *state)
{
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_MP1_M) | IPU_CTRL_MP1_M;
    if (state->bufferType == 0)
    {
        char *const scratchpad = (char *)0x70000000;
        state->workBuffer = (void *)(scratchpad + 0x3600);
        state->firstReferenceBase = (void *)scratchpad;
        state->firstReferenceDma = (void *)(scratchpad + 0x1800);
        state->secondReferenceBase = (void *)(scratchpad + 0x1b00);
        state->secondReferenceDma = (void *)(scratchpad + 0x3300);
        state->currentBuffer = 0;
    }
    else if (state->bufferType == 1)
    {
        state->workBuffer = state->workData;
        state->firstReferenceDma = uncachedDmaAddress(state->referenceData);
        state->secondReferenceDma = uncachedDmaAddress(state->referenceData + 0x300);
        state->firstReferenceBase = 0;
        state->secondReferenceBase = 0;
        state->currentBuffer = 0;
    }
    else
        _sceMpegError(state, D_0089D680);
}
