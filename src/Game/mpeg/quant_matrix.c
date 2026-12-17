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
        _sceMpegError(state, "load_chroma_intra_quantizer_matrix == 1");
    if (_sceMpegNextBit(state, 1))
        _sceMpegError(state, "load_chroma_non_intra_quantizer_matrix == 1");
}
