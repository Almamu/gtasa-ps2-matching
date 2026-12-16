#include <libmpeg.h>
#include <eekernel.h>

typedef struct FrameDecodeCallback
{
    sceMpegCallback function;
    void *data;
    void *moduleGp;
} FrameDecodeCallback;

typedef struct FrameDecodeState
{
    int endOfStream;
    int pictureCount;
    int started;
    FrameDecodeCallback callbacks[sceMpegCbStr + 1];
    char unknown60[0x60];
    int frameBase;
    char unknownC4[0x24];
    int firstField;
    char unknownEC[0x3C];
    int frame;
    int unknown12C;
    int frameRepeat;
    char unknown134[0x50];
    int pictureStructure;
    char unknown188[0x6F0];
    int abortPicture;
} FrameDecodeState;

int _updateRefImage(FrameDecodeState *, int);
int _decPicture(FrameDecodeState *);
void _sceMpegOutputFrame(FrameDecodeState *, int, int);

static inline void dispatchNoData(sceMpeg *mpeg)
{
    sceMpegCbData payload;
    payload.type = sceMpegCbNodata;
    if (mpeg)
    {
        FrameDecodeState *callbackState = mpeg->sys;
        if (callbackState)
        {
            sceMpegCallback callback = callbackState->callbacks[payload.type].function;
            if (callback)
            {
                /* TODO(#945): Replace the SDK inline-assembly GP switch. */
                void *callerGp = SetGp(callbackState->callbacks[payload.type].moduleGp);
                callback(mpeg, &payload, callbackState->callbacks[payload.type].data);
                SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */
            }
        }
    }
}

int _decodeOrSkipFrame(sceMpeg *mpeg, int decodeIndex, int decodeLimit)
{
    FrameDecodeState *state = mpeg->sys;
    int skipped = 0;
    int result;

    if (decodeLimit == -1 || decodeIndex < decodeLimit)
    {
        if (!state->started)
        {
            mpeg->frameCount = 0;
            state->started = 1;
        }
        result = _updateRefImage(state, 0);
        result = result && _decPicture(state) != 0;
    }
    else
    {
        result = _updateRefImage(state, 0);
        dispatchNoData(mpeg);
        skipped = 1;
    }

    if (state->abortPicture)
        return 0;
    _sceMpegOutputFrame(state, state->frame, state->pictureCount);
    if (state->pictureStructure != SCE_MPEG_FRAME && !skipped)
        state->frameRepeat = !state->frameRepeat;
    mpeg->frameCount = state->frame - state->frameBase;
    if (!state->frameRepeat)
    {
        ++state->frame;
        ++state->pictureCount;
    }
    return result;
}

int _sceMpegNextHeader(FrameDecodeState *);
void _sceMpegFlush(sceMpeg *);

int _decodeOrSkipField(sceMpeg *mpeg, int decodeIndex, int decodeLimit)
{
    FrameDecodeState *state = mpeg->sys;
    int decode = 0;
    int result;

    state->frameRepeat = 0;
    if (decodeLimit == -1 || decodeIndex < decodeLimit)
        decode = 1;
    if (!state->started)
    {
        mpeg->frameCount = 0;
        state->started = 1;
    }
    if (_updateRefImage(state, 0) && decode)
        _decPicture(state);
    if (state->abortPicture)
        return 0;

    state->frameRepeat = 1;
    if (!_sceMpegNextHeader(state))
    {
        _sceMpegFlush(mpeg);
        state->endOfStream = 1;
        return 0;
    }
    {
        int expectedField = SCE_MPEG_BOT_FIELD;
        if (state->firstField != SCE_MPEG_TOP_FIELD)
            expectedField = SCE_MPEG_TOP_FIELD;
        if (state->pictureStructure != expectedField)
            return -1;
    }

    {
        int ready = 0;
        if (_updateRefImage(state, 1))
            ready = 1;
        result = 0;
        if (ready && decode && _decPicture(state))
            result = 1;
    }
    if (state->abortPicture)
        return 0;

    _sceMpegOutputFrame(state, state->frame, state->pictureCount);
    state->frameRepeat = 0;
    mpeg->frameCount = state->frame - state->frameBase;
    ++state->frame;
    ++state->pictureCount;
    if (!decode)
    {
        dispatchNoData(mpeg);
    }
    return result;
}

int func_005459B0(void);

/* stops the IPU's two DMA channels (with DMA suspended around it) and resets the IPU */
int sceMpegInit(void)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled;

    interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D3_CHCR &= ~D_CHCR_STR_M;
    *D4_CHCR &= ~D_CHCR_STR_M;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0(); /* EIntr */
    *D3_QWC = 0;
    *D4_QWC = 0;
    sceIpuInit();
    return 1;
}
