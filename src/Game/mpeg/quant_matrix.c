#include <libmpeg.h>

typedef struct MpegQuantMatrixState {
    char decoder[0x828];
    int ipuNeedsInput;
    unsigned int ipuCommand;
    char unknown830[0x20];
    int loadIntra;
    int loadNonIntra;
} MpegQuantMatrixState;

extern void waitIpuIdleForExtension(MpegQuantMatrixState *);
extern unsigned int _sceMpegNextBit(MpegQuantMatrixState *, int);
extern void _sceMpegError(MpegQuantMatrixState *, const char *);
extern const char D_0089D540[];
extern const char D_0089D568[];

void _quantMatrixExtension(MpegQuantMatrixState *state)
{
    if ((state->loadIntra = _sceMpegNextBit(state, 1)))
    {
        waitIpuIdleForExtension(state);
        *IPU_CMD = SCE_IPU_SETIQ;
        state->ipuCommand = SCE_IPU_SETIQ;
        state->ipuNeedsInput = 1;
        waitIpuIdleForExtension(state);
    }
    if ((state->loadNonIntra = _sceMpegNextBit(state, 1)))
    {
        waitIpuIdleForExtension(state);
        *IPU_CMD = SCE_IPU_SETIQ | (SCE_IPU_SETIQ_NONINTRA << 27);
        state->ipuCommand = SCE_IPU_SETIQ;
        state->ipuNeedsInput = 1;
        waitIpuIdleForExtension(state);
    }
    if (_sceMpegNextBit(state, 1))
        _sceMpegError(state, D_0089D540);
    if (_sceMpegNextBit(state, 1))
        _sceMpegError(state, D_0089D568);
}
