#include <libmpeg.h>
#include <string.h>

typedef struct MpegWorkArea
{
    unsigned char *base;
    unsigned int capacity;
    unsigned char *next;
    unsigned char *dynamicStart;
} MpegWorkArea;

typedef struct MpegCallbackEntry
{
    sceMpegCallback function;
    void *data;
    void *moduleGp;
} MpegCallbackEntry;

typedef struct MpegImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
    char unknown14[0x54];
} MpegImage;

typedef struct MpegBufferState
{
    int endOfStream;
    int referenceCount;
    int pictureCount;
    MpegCallbackEntry callbacks[sceMpegCbStr + 1];
    void *streamCallbacks;
    int streamCallbackCount;
    char unknown68[0x24];
    int hasDefaultPtsGap;
    long defaultPtsGap;
    int streamId;
    int fieldCount;
    long showCount;
    int decodeModes[3];
    char unknownB4[0xC];
    int outputFlags;
    int outputMode;
    int outputSettings[14];
    long nextPts;
    int nextPtsState;
    unsigned char *imageBuffers[3];
    MpegWorkArea workArea;
    char unknown128[0xA0];
    MpegImage *images[3][4]; /* per frame, top and bottom field: forward, backward, current, the third buffer */
    MpegImage frames[3];
    MpegImage topFields[3];
    MpegImage bottomFields[3];
    void *firstReferenceBase;
    void *firstReferenceDma;
    char unknown5A8[0x138];
    void *secondReferenceBase;
    void *secondReferenceDma;
    char unknown6E8[0x138];
    int currentBuffer;
    char unknown824[0xC];
    void *workBuffer;
    char unknown834[0x28];
    int temporalBase;
    int maxTemporalReference;
    int temporalReset;
    sceMpeg *mpeg;
    char unknown86C[0x10];
    int bufferType;
    char referenceData[0x600]; /* the IPU's output (libmpeg's _idct) */
    char workData[0x300];
    u_long128 bstag[0x82]; /* toIPU's source chain tags */
} MpegBufferState;

void _sceMpegError(MpegBufferState *state, const char *message);
void _sceMpegError1(MpegBufferState *state, const char *format, int value);
void _sceMpegAlalcInit(MpegWorkArea *area, unsigned char *base, unsigned int capacity);
void _sceMpegAlalcSetDynamic(MpegWorkArea *area);
void *_sceMpegAlalcAlloc(MpegBufferState *state, MpegWorkArea *area, unsigned int size, unsigned int alignment);
int _sceMpegDefaultStopDMA(sceMpeg *mpeg, sceMpegCbData *data, void *context);
int _sceMpegDefaultRestartDMA(sceMpeg *mpeg, sceMpegCbData *data, void *context);


static inline void *uncachedDmaAddress(void *address)
{
    return (void *)(((unsigned int)address & 0x0FFFFFFF) | 0x30000000);
}

void _clearOnce(MpegBufferState *state)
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
        _sceMpegError(state, "Unknown buff type.");
}

static const char bstagAlignmentError[] = "internal alignment error. _bstag:%d";
static const char idctAlignmentError[] = "internal alignment error. _idct:%d";
static const char workAreaTooSmall[] = "The size of work area is too small";

/* the decoder made in work_area: its state, then the work area allocator's (the stream callbacks, the reference
   pictures) */
int sceMpegCreate(sceMpeg *mp, u_char *work_area, int work_area_size)
{
    MpegBufferState *state;
    int size;
    int misalignment;

    memset(work_area, 0, work_area_size);
    state = (MpegBufferState *)(((u_int)work_area + 3) / 4 * 4);
    size = work_area_size - ((u_char *)state - work_area);
    if (size < (int)sizeof(MpegBufferState))
    {
        _sceMpegError(state, workAreaTooSmall);
        return 0;
    }
    mp->sys = state;
    _sceMpegAlalcInit(&state->workArea, (u_char *)state + sizeof(MpegBufferState), size - sizeof(MpegBufferState));

    mp->width = 0;
    mp->height = 0;
    mp->frameCount = 0;
    mp->pts = -1;
    mp->dts = -1;
    mp->flags = 0;
    mp->pts2nd = -1;
    mp->dts2nd = -1;
    mp->flags2nd = 0;

    state->outputSettings[0] = 0;
    state->outputSettings[1] = 0;
    state->outputSettings[2] = 0;
    state->outputSettings[3] = 0;
    state->outputSettings[4] = 0;
    state->outputSettings[5] = 0;
    state->outputSettings[6] = 0;
    state->outputSettings[7] = 0;
    state->outputSettings[8] = 0;
    state->outputSettings[9] = 0;
    state->outputSettings[10] = 0;
    state->outputSettings[11] = 0;
    state->outputSettings[12] = 0;
    state->outputSettings[13] = 0;
    state->nextPtsState = 0;
    state->nextPts = -1;
    state->callbacks[sceMpegCbError].function = 0;
    state->callbacks[sceMpegCbNodata].function = 0;
    state->callbacks[sceMpegCbStopDMA].function = (sceMpegCallback)_sceMpegDefaultStopDMA;
    state->callbacks[sceMpegCbRestartDMA].function = (sceMpegCallback)_sceMpegDefaultRestartDMA;
    state->callbacks[sceMpegCbBackground].function = 0;
    state->callbacks[sceMpegCbTimeStamp].function = 0;
    state->callbacks[sceMpegCbStr].function = 0;
    state->streamCallbacks = _sceMpegAlalcAlloc(state, &state->workArea, 64 * 32, 8);
    state->streamCallbackCount = 0;
    state->imageBuffers[0] = 0;
    state->imageBuffers[1] = 0;
    state->imageBuffers[2] = 0;
    state->hasDefaultPtsGap = 0;
    state->defaultPtsGap = 0;
    state->streamId = -1;
    state->showCount = 0;
    state->fieldCount = 0;
    state->outputFlags = 0;
    state->decodeModes[0] = -1;
    state->decodeModes[1] = -1;
    state->decodeModes[2] = -1;
    state->mpeg = mp;
    state->outputMode = 1;
    _clearOnce(state);
    sceMpegReset(mp);
    sceMpegClearRefBuff(mp);

    state->images[0][0] = &state->frames[0];
    state->images[0][1] = &state->frames[1];
    state->images[0][3] = &state->frames[2];
    state->images[1][0] = &state->topFields[0];
    state->images[1][1] = &state->topFields[1];
    state->images[1][3] = &state->topFields[2];
    state->images[2][0] = &state->bottomFields[0];
    state->images[2][1] = &state->bottomFields[1];
    state->images[2][3] = &state->bottomFields[2];
    _sceMpegAlalcSetDynamic(&state->workArea);
    state->maxTemporalReference = -1;
    state->temporalBase = 0;
    state->temporalReset = 0;

    misalignment = (u_int)state->bstag & 63;
    if (misalignment)
    {
        _sceMpegError1(state, bstagAlignmentError, misalignment);
        return 0;
    }
    misalignment = (u_int)state->referenceData & 63;
    if (misalignment)
    {
        _sceMpegError1(state, idctAlignmentError, misalignment);
        return 0;
    }
    return 1;
}
