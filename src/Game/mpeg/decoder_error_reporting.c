#include <libmpeg.h>

typedef struct MpegErrorState
{
    char decoder[0xC];
    sceMpegCallback errorCallback;
    char callbackState[0x858];
    sceMpeg *mpeg;
} MpegErrorState;

int func_00894550(sceMpeg *mpeg, sceMpegCbDataError *error);
void func_00898B28(const char *message);

void _sceMpegError(MpegErrorState *state, const char *message)
{
    sceMpeg *mpeg = state->mpeg;
    if (mpeg && state && state->errorCallback)
    {
        sceMpegCbDataError error;
        error.type = sceMpegCbError;
        error.errMessage = (char *)message;
        func_00894550(mpeg, &error);
    }
    else
    {
        func_00898B28(message);
    }
}

void _sceMpegError1(MpegErrorState *state, const char *format, int detail)
{
    char message[256];
    sceSnprintf(message, sizeof(message), format, detail);
    _sceMpegError(state, message);
}
