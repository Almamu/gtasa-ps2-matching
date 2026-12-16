#include <libmpeg.h>

typedef struct MpegExtensionState
{
    char decoder[0xE8];
    int firstPictureStructure;
    char unknownEC[0x88];
    int fCode[2][2];
    int pictureStructure;
    int topFieldFirst;
    int framePredFrameDct;
    int concealmentMotionVectors;
    int repeatFirstField;
    int progressiveFrame;
} MpegExtensionState;

extern void _sceMpegError(MpegExtensionState *, const char *);

static const char sequenceScalableError[] = "_sequenceScalableExtension() is not implemented";
static const char unknownExtensionError[] = "Unknown Extension";
static const char pictureSpatialScalableError[] = "_pictureSpatialScalableExtension is not supported";
static const char pictureTemporalScalableError[] = "_pictureTemporalScalableExtension is not supported";

void _sequenceScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, sequenceScalableError);
}

void _unknown_extension(MpegExtensionState *state)
{
    _sceMpegError(state, unknownExtensionError);
}

void _pictureSpatialScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, pictureSpatialScalableError);
}

void _pictureTemporalScalableExtension(MpegExtensionState *state)
{
    _sceMpegError(state, pictureTemporalScalableError);
}

unsigned int _sceMpegNextBit(MpegExtensionState *state, int count);

void _pictureCodingExtension(MpegExtensionState *state)
{
    unsigned char vAxis, fieldSequence, subCarrier, burstAmplitude, subCarrierPhase;

    state->fCode[0][0] = _sceMpegNextBit(state, 4);
    state->fCode[0][1] = _sceMpegNextBit(state, 4);
    state->fCode[1][0] = _sceMpegNextBit(state, 4);
    state->fCode[1][1] = _sceMpegNextBit(state, 4);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_IDP_M) | (_sceMpegNextBit(state, 2) << IPU_CTRL_IDP_O);
    state->pictureStructure = _sceMpegNextBit(state, 2);
    if (!state->firstPictureStructure)
        state->firstPictureStructure = state->pictureStructure;
    state->topFieldFirst = _sceMpegNextBit(state, 1);
    state->framePredFrameDct = _sceMpegNextBit(state, 1);
    state->concealmentMotionVectors = _sceMpegNextBit(state, 1);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_QST_M) | (_sceMpegNextBit(state, 1) << IPU_CTRL_QST_O);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_IVF_M) | (_sceMpegNextBit(state, 1) << IPU_CTRL_IVF_O);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_AS_M) | (_sceMpegNextBit(state, 1) << IPU_CTRL_AS_O);
    state->repeatFirstField = _sceMpegNextBit(state, 1);
    _sceMpegNextBit(state, 1);
    state->progressiveFrame = _sceMpegNextBit(state, 1);
    if (_sceMpegNextBit(state, 1))
    {
        vAxis = _sceMpegNextBit(state, 1);
        fieldSequence = _sceMpegNextBit(state, 3);
        subCarrier = _sceMpegNextBit(state, 1);
        burstAmplitude = _sceMpegNextBit(state, 7);
        subCarrierPhase = _sceMpegNextBit(state, 8);
    }
}
