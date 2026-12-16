#include <libmpeg.h>

typedef struct MpegMotionState MpegMotionState;

/* macroblock_type's flags, as the IPU's VDEC gives them */
enum
{
    MPEG_MB_INTRA = 1,
    MPEG_MB_PATTERN = 2,
    MPEG_MB_MOTION_BACKWARD = 4,
    MPEG_MB_MOTION_FORWARD = 8,
    MPEG_MB_QUANT = 16
};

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

/* a macroblock buffer: its prediction and its decoded blocks (libmpeg's are 0x140 bytes) */
typedef struct MpegMotionBuffer
{
    void *base;
    void *dmaAddress; /* where the IPU's BDEC output goes */
    char unknown08[0x134];
    int skipped; /* no blocks coded */
} MpegMotionBuffer;

struct MpegMotionState
{
    char decoder[0x12C];
    int macroblockError;
    char unknown130[0x30];
    int pictureCodingType;
    int fullPelForward;
    int forwardFCode;
    int fullPelBackward;
    int backwardFCode;
    int fCode[2][2];
    int pictureStructure;
    int topFieldFirst;
    int framePredFrameDct;
    int concealmentMotionVectors;
    char unknown194[0x2C];
    int dcReset; /* invented name: the next intra macroblock resets the DC predictors */
    int quantiserScaleCode;
    char unknown1C8[0x3D8];
    MpegMotionBuffer buffers[2];
    int bufferIndex;
    char unknown824[0x4];
    int ipuNeedsInput;
    unsigned int ipuCommand;
    char unknown830[0x18];
    unsigned int top;
    int topAvailable;
    char unknown850[0x8];
    int mpeg2;
};

extern void _waitIpuIdle(MpegMotionState *);
extern void _flushBuf(MpegMotionState *, unsigned int count);
extern void _sceMpegError(MpegMotionState *, const char *message);
extern void receiveDataFromIPU(void *destination, int bytes);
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

static const char invalidMacroblockType[] = "Invalid macroblock_type code: 0";

/* an IPU command started, and what it leaves of the bitstream bits the decoder holds (as color_space_conversion.c's) */
static inline void startIpuCommand(MpegMotionState *state, unsigned int command)
{
    *IPU_CMD = command;
    command &= IPU_CMD_CODE_M;
    state->ipuCommand = command;
    if (command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
        state->ipuNeedsInput = 0;
    else
        state->ipuNeedsInput = 1;
}

/* macroblock(): its modes and motion vectors read, its blocks decoded by the IPU's BDEC into the buffer's output;
   0 for a bitstream error.
   Not matched yet: libmpeg.a's mpc.o (the same code) builds the BDEC command as (dt | dcr) | mbi, then | (qsc | BDEC),
   loading dctType's pointer first; no order of these five terms gives that here, the rest lines up. */
int _decMB0(MpegMotionState *state, int *flags, int *motionType, int *dctType, int vectors[2][2][2],
            int fieldSelect[2][2], int differential[2])
{
    int vectorCount;
    int vectorFormat;
    int dualPrime;
    int scaleVertical;

    *IPU_CTRL = (*IPU_CTRL & ~IPU_CTRL_PCT_M) | state->pictureCodingType << IPU_CTRL_PCT_O;
    _waitIpuIdle(state);
    *flags = decodeMotionCode(state, SCE_IPU_VDEC_MBTYPE);
    if (*flags == 0)
    {
        _sceMpegError(state, invalidMacroblockType);
        state->macroblockError = 1;
        return 0;
    }

    if (*flags & (MPEG_MB_MOTION_FORWARD | MPEG_MB_MOTION_BACKWARD))
    {
        if (state->pictureStructure == SCE_MPEG_FRAME && state->framePredFrameDct)
            *motionType = 2;
        else
            *motionType = _sceMpegNextBit(state, 2);
    }
    else if ((*flags & MPEG_MB_INTRA) && state->concealmentMotionVectors)
        *motionType = state->pictureStructure == SCE_MPEG_FRAME ? 2 : 1;

    if (state->pictureStructure == SCE_MPEG_FRAME)
    {
        vectorCount = *motionType == 1 ? 2 : 1;
        vectorFormat = *motionType == 2;
    }
    else
    {
        vectorCount = *motionType == 2 ? 2 : 1;
        vectorFormat = 0;
    }
    dualPrime = *motionType == 3;
    scaleVertical = 0;
    if (!vectorFormat)
        scaleVertical = state->pictureStructure == SCE_MPEG_FRAME;

    *dctType = state->pictureStructure == SCE_MPEG_FRAME && !state->framePredFrameDct
        && (*flags & (MPEG_MB_INTRA | MPEG_MB_PATTERN)) ? _sceMpegNextBit(state, 1) : 0;

    if (*flags & MPEG_MB_QUANT)
        state->quantiserScaleCode = _sceMpegNextBit(state, 5);

    if ((*flags & MPEG_MB_MOTION_FORWARD) || ((*flags & MPEG_MB_INTRA) && state->concealmentMotionVectors))
    {
        if (state->mpeg2)
            _motionVectors(state, vectors, differential, fieldSelect, 0, vectorCount, vectorFormat,
                           state->fCode[0][0] - 1, state->fCode[0][1] - 1, dualPrime, scaleVertical);
        else
            _motionVector(state, vectors[0][0], differential, state->forwardFCode - 1, state->forwardFCode - 1, 0, 0,
                          state->fullPelForward);
    }
    if (state->macroblockError)
        return 0;

    if (*flags & MPEG_MB_MOTION_BACKWARD)
    {
        if (state->mpeg2)
            _motionVectors(state, vectors, differential, fieldSelect, 1, vectorCount, vectorFormat,
                           state->fCode[1][0] - 1, state->fCode[1][1] - 1, 0, scaleVertical);
        else
            _motionVector(state, vectors[0][1], differential, state->backwardFCode - 1, state->backwardFCode - 1, 0,
                          0, state->fullPelBackward);
    }
    if (state->macroblockError)
        return 0;

    if ((*flags & MPEG_MB_INTRA) && state->concealmentMotionVectors)
        _flushBuf(state, 1); /* marker_bit */

    if (*flags & (MPEG_MB_INTRA | MPEG_MB_PATTERN))
    {
        receiveDataFromIPU(state->buffers[state->bufferIndex].dmaAddress, 768);
        _waitIpuIdle(state);
        startIpuCommand(state, *dctType << 25 | state->dcReset << 26 | state->quantiserScaleCode << 16
                                   | (*flags & MPEG_MB_INTRA) << 27 | SCE_IPU_BDEC);
    }
    else
        state->buffers[state->bufferIndex].skipped = 1;
    state->dcReset = 0;
    if (state->macroblockError)
        return 0;

    if (!(*flags & MPEG_MB_INTRA))
        state->dcReset = 1;
    /* an intra macroblock without concealment vectors resets the motion vector predictors */
    if ((*flags & MPEG_MB_INTRA) && !state->concealmentMotionVectors)
    {
        vectors[0][0][0] = vectors[0][0][1] = vectors[1][0][0] = vectors[1][0][1] = 0;
        vectors[0][1][0] = vectors[0][1][1] = vectors[1][1][0] = vectors[1][1][1] = 0;
    }
    /* a P picture's macroblock without forward motion: a zero vector, and the predictors reset */
    if (state->pictureCodingType == SCE_MPEG_P_PIC && !(*flags & (MPEG_MB_MOTION_FORWARD | MPEG_MB_INTRA)))
    {
        vectors[0][0][0] = vectors[0][0][1] = vectors[1][0][0] = vectors[1][0][1] = 0;
        if (state->pictureStructure == SCE_MPEG_FRAME)
            *motionType = 2;
        else
        {
            *motionType = 1;
            fieldSelect[0][0] = state->pictureStructure == SCE_MPEG_BOT_FIELD;
        }
    }
    return 1;
}
