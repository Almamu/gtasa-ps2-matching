typedef struct MpegSliceState
{
    char decoder[0x12C];
    int macroblockError;
    char unknown130[0xC];
    int macroblockWidth;
    char unknown140[0x80];
    int macroblockAddressIncrement;
    int quantiserScaleCode;
    char unknown1C8[0x6B0];
    int abortPicture;
} MpegSliceState;

void flushByteBoundary(MpegSliceState *state);
void flushBuf32(MpegSliceState *state);
void _flushBuf(MpegSliceState *state, unsigned int count);
unsigned int _sceMpegPeepBit(MpegSliceState *state, unsigned int count);
unsigned int _sceMpegNextBit(MpegSliceState *state, int count);
int _sceMpegMbAddressIncrement(MpegSliceState *state);
void _sceMpegError(MpegSliceState *state, const char *description);
void _sceMpegError1(MpegSliceState *state, const char *format, ...);

static const char sliceStartCodeError[] = "slice_start_code(0x%08x) out of range";
static const char sliceMacroblockError[] = "_sceMpegSliceA0(): error happens";

int _sceMpegSliceA0(MpegSliceState *state, int total, int *index, int *increment, int predictors[2][2][2])
{
    unsigned int startCode;
    int firstIncrement;

    state->macroblockError = 0;
    flushByteBoundary(state);
    while (_sceMpegPeepBit(state, 24) != 1 && !state->abortPicture)
        _flushBuf(state, 8);

    startCode = _sceMpegPeepBit(state, 32);
    if (startCode < 0x101 || startCode > 0x1AF)
    {
        _sceMpegError1(state, sliceStartCodeError, startCode);
        return 2;
    }

    flushBuf32(state);
    state->quantiserScaleCode = _sceMpegNextBit(state, 5);
    if (_sceMpegNextBit(state, 1))
    {
        _sceMpegNextBit(state, 1);
        _flushBuf(state, 7);
        while (_sceMpegNextBit(state, 1))
            _flushBuf(state, 8);
    }

    firstIncrement = _sceMpegMbAddressIncrement(state);
    *increment = firstIncrement;
    if (state->macroblockError)
    {
        _sceMpegError(state, sliceMacroblockError);
        return 1;
    }

    *index = ((startCode & 0xFF) - 1) * state->macroblockWidth + firstIncrement - 1;
    *increment = 1;
    state->macroblockAddressIncrement = 1;
    predictors[0][0][0] = predictors[0][0][1] = predictors[1][0][0] = predictors[1][0][1] = 0;
    predictors[0][1][0] = predictors[0][1][1] = predictors[1][1][0] = predictors[1][1][1] = 0;
    return 0;
}
