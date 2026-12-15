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

unsigned int func_00890E98(MpegExtensionState *state, int count);

/* Not matched yet: ee-gcc 2.9-991111's assembler leaves the delay slots after the IPU_CTRL stores empty, where the
   original's swapped each store into its call's slot (the 991111-01-dtls13010 toolchain's assembler does, and
   matches this function byte for byte). */
void _pictureCodingExtension(MpegExtensionState *state)
{
    unsigned char vAxis, fieldSequence, subCarrier, burstAmplitude, subCarrierPhase;

    state->fCode[0][0] = func_00890E98(state, 4);
    state->fCode[0][1] = func_00890E98(state, 4);
    state->fCode[1][0] = func_00890E98(state, 4);
    state->fCode[1][1] = func_00890E98(state, 4);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_IDP_M) | (func_00890E98(state, 2) << IPU_CTRL_IDP_O);
    state->pictureStructure = func_00890E98(state, 2);
    if (!state->firstPictureStructure)
        state->firstPictureStructure = state->pictureStructure;
    state->topFieldFirst = func_00890E98(state, 1);
    state->framePredFrameDct = func_00890E98(state, 1);
    state->concealmentMotionVectors = func_00890E98(state, 1);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_QST_M) | (func_00890E98(state, 1) << IPU_CTRL_QST_O);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_IVF_M) | (func_00890E98(state, 1) << IPU_CTRL_IVF_O);
    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_AS_M) | (func_00890E98(state, 1) << IPU_CTRL_AS_O);
    state->repeatFirstField = func_00890E98(state, 1);
    func_00890E98(state, 1);
    state->progressiveFrame = func_00890E98(state, 1);
    if (func_00890E98(state, 1))
    {
        vAxis = func_00890E98(state, 1);
        fieldSequence = func_00890E98(state, 3);
        subCarrier = func_00890E98(state, 1);
        burstAmplitude = func_00890E98(state, 7);
        subCarrierPhase = func_00890E98(state, 8);
    }
}
