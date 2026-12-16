#include <libmpeg.h>

typedef struct MpegMotionState MpegMotionState;

extern unsigned int _sceMpegNextBit(MpegMotionState *, int);
static void _motionVector(MpegMotionState *, int predictor[2], int differential[2],
                         int horizontalRange, int verticalRange, int dualPrime,
                         int scaleVertical, int fullPel);

void _motionVectors(MpegMotionState *state, int predictors[2][2][2], int differential[2],
                    int fieldSelect[2][2], int direction, int vectorCount,
                    int vectorFormat, int horizontalRange, int verticalRange,
                    int dualPrime, int scaleVertical)
{
    enum { FieldVectors = 0 };

    if (vectorCount == 1)
    {
        if (vectorFormat == FieldVectors && !dualPrime)
            fieldSelect[1][direction] = fieldSelect[0][direction] = _sceMpegNextBit(state, 1);
        _motionVector(state, predictors[0][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
        predictors[1][direction][0] = predictors[0][direction][0];
        predictors[1][direction][1] = predictors[0][direction][1];
    }
    else
    {
        fieldSelect[0][direction] = _sceMpegNextBit(state, 1);
        _motionVector(state, predictors[0][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
        fieldSelect[1][direction] = _sceMpegNextBit(state, 1);
        _motionVector(state, predictors[1][direction], differential, horizontalRange,
                      verticalRange, dualPrime, scaleVertical, 0);
    }
}

struct MpegMotionState
{
    char decoder[0x12C];
    int macroblockError;
    char unknown130[0x6F8];
    int ipuNeedsInput;
    unsigned int ipuCommand;
    char unknown830[0x18];
    unsigned int top;
    int topAvailable;
};

extern void _waitIpuIdle(MpegMotionState *);
extern long _sceMpegWaitIpuIdle64(MpegMotionState *);

static inline int decodeMotionCode(MpegMotionState *state, unsigned int table)
{
    long result;
    unsigned int bitPosition;
    long top;

    sceIpuVDEC(table, 0);
    state->ipuNeedsInput = 0;
    state->ipuCommand = SCE_IPU_VDEC;
    result = _sceMpegWaitIpuIdle64(state);
    bitPosition = *IPU_BP;
    /* The 64-bit TOP register carries the busy flag above the cached bits. */
    top = *(const volatile long *)IPU_TOP;
    state->top = top;
    if (top < 0)
        state->topAvailable = -(bitPosition & 31) & 31;
    else
        state->topAvailable = 32;
    state->macroblockError = (int)result == 0;
    return (short)result;
}

static inline void updatePredictor(int *predictor, int range, int code, int residual, int fullPel)
{
    int limit = 16 << range;
    int value = fullPel ? *predictor >> 1 : *predictor;

    if (code > 0)
    {
        ++value;
        value += ((code - 1) << range) + residual;
        if (value >= limit)
            value -= 2 * limit;
    }
    else if (code < 0)
    {
        --value;
        value -= ((-code - 1) << range) + residual;
        if (value < -limit)
            value += 2 * limit;
    }
    *predictor = fullPel ? value * 2 : value;
}

static void _motionVector(MpegMotionState *state, int predictor[2], int differential[2],
                    int horizontalRange, int verticalRange, int dualPrime,
                    int scaleVertical, int fullPel)
{
    int code;
    int residual;
    _waitIpuIdle(state);
    code = decodeMotionCode(state, SCE_IPU_VDEC_MOTIONCODE);
    residual = horizontalRange && code ? _sceMpegNextBit(state, horizontalRange) : 0;
    updatePredictor(&predictor[0], horizontalRange, code, residual, fullPel);
    if (dualPrime)
    {
        _waitIpuIdle(state);
        differential[0] = decodeMotionCode(state, SCE_IPU_VDEC_DMVECTOR);
    }

    _waitIpuIdle(state);
    code = decodeMotionCode(state, SCE_IPU_VDEC_MOTIONCODE);
    residual = verticalRange && code ? _sceMpegNextBit(state, verticalRange) : 0;
    if (scaleVertical)
        predictor[1] >>= 1;
    updatePredictor(&predictor[1], verticalRange, code, residual, fullPel);
    if (scaleVertical)
        predictor[1] *= 2;
    if (dualPrime)
    {
        _waitIpuIdle(state);
        differential[1] = decodeMotionCode(state, SCE_IPU_VDEC_DMVECTOR);
    }
}
