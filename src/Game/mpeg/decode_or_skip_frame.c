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
    char unknownC4[0x64];
    int frame;
    int unknown12C;
    int frameRepeat;
    char unknown134[0x50];
    int pictureStructure;
    char unknown188[0x6F0];
    int abortPicture;
} FrameDecodeState;

int func_00893C70(FrameDecodeState *, int);
int _decPicture(FrameDecodeState *);
void _sceMpegOutputFrame(FrameDecodeState *, int, int);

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
        result = func_00893C70(state, 0);
        result = result && _decPicture(state) != 0;
    }
    else
    {
        sceMpegCbData payload;
        result = func_00893C70(state, 0);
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
