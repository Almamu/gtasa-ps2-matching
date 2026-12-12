#include <libmpeg.h>

typedef struct MpegErrorState
{
    char decoder[0xC];
    sceMpegCallback errorCallback;
    char callbackState[0x858];
    sceMpeg *mpeg;
} MpegErrorState;

int func_00894550(sceMpeg *mpeg, sceMpegCbDataError *error);
void _ErrMessage(const char *message);

int func_0053E588(const char *format, ...);

static const char mpegErrorFormat[] = "[MPEG ERROR]%s\n";

void _ErrMessage(const char *message)
{
    func_0053E588(mpegErrorFormat, message);
}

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
        _ErrMessage(message);
    }
}

void _sceMpegError1(MpegErrorState *state, const char *format, int detail)
{
    char message[256];
    sceSnprintf(message, sizeof(message), format, detail);
    _sceMpegError(state, message);
}

int func_005459B0(void);

void _sceMpegStopIpuDma(void)
{
    const unsigned int dmaSuspend = 1U << 16;
    int interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D3_CHCR = 0;
    *D4_CHCR = 0;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0();

    *D3_QWC = 0;
    *D4_QWC = 0;
    sceIpuReset();
}

static const char bdecError[] = "Error code detected(BDEC)";

void _sceMpegErrorBdec(MpegErrorState *state)
{
    const unsigned int dmaSuspend = 1U << 16;
    sceMpegCbData event;
    int interruptsWereEnabled;

    _sceMpegError(state, bdecError);
    event.type = sceMpegCbStopDMA;
    func_00894550(state->mpeg, &event.error);
    sceIpuReset();
    event.type = sceMpegCbRestartDMA;
    func_00894550(state->mpeg, &event.error);

    interruptsWereEnabled = DIntr();
    *D_ENABLEW = *D_ENABLER | dmaSuspend;
    *D3_CHCR = 0;
    *D_ENABLEW = *D_ENABLER & ~dmaSuspend;
    if (interruptsWereEnabled)
        func_005459B0();

    *D3_QWC = 0;
}
