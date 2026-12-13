#include "decoder_callbacks.h"
#include <eekernel.h>

typedef struct MpegCallbackEntry
{
    sceMpegCallback function;
    void *data;
    void *moduleGp;
} MpegCallbackEntry;

typedef struct MpegCallbackState
{
    char decoder[0xC];
    MpegCallbackEntry callbacks[sceMpegCbStr + 1];
} MpegCallbackState;

sceMpegCallback sceMpegAddCallback(sceMpeg *mpeg, sceMpegCbType type, sceMpegCallback function, void *data)
{
    MpegCallbackState *state = mpeg->sys;
    sceMpegCallback previous = state->callbacks[type].function;

    state->callbacks[type].function = function;
    state->callbacks[type].data = data;
    state->callbacks[type].moduleGp = GetGp(); /* TODO(#945): Replace the SDK inline-assembly GP read. */
    return previous;
}


int _sceMpegDispatchMpegCallback(sceMpeg *mpeg, sceMpegCbData *payload)
{
    int result = 0;

    if (mpeg)
    {
        MpegCallbackState *state = mpeg->sys;
        if (state)
        {
            sceMpegCallback function = state->callbacks[payload->type].function;
            if (function)
            {
                /* TODO(#945): Replace the SDK inline-assembly GP switch. */
                void *callerGp = SetGp(state->callbacks[payload->type].moduleGp);
                result = function(mpeg, payload, state->callbacks[payload->type].data);
                SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */
            }
        }
    }

    return result;
}

int _sceMpegDispatchMpegCbNodata(sceMpeg *mpeg)
{
    sceMpegCbData payload;

    payload.type = sceMpegCbNodata;
    if (mpeg)
    {
        MpegCallbackState *state = mpeg->sys;
        if (state)
        {
            sceMpegCallback function = state->callbacks[payload.type].function;
            if (function)
            {
                /* TODO(#945): Replace the SDK's inline-assembly GP switch with a matching compiler mechanism. */
                void *callerGp = SetGp(state->callbacks[payload.type].moduleGp);
                function(mpeg, &payload, state->callbacks[payload.type].data);
                SetGp(callerGp); /* TODO(#945): Restore the caller GP with the same mechanism. */
            }
        }
    }

    return 1;
}
