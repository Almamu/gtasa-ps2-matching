#include "decoder_callbacks.h"

typedef struct MpegExtensionState
{
    char decoder[0x14C];
    int progressiveSequence;
    char unknown150[0x10];
    int pictureType;
    int fullPelForward;
    int forwardFCode;
    int fullPelBackward;
    int backwardFCode;
    char unknown174[0x10];
    int pictureStructure;
    int topFieldFirst;
    char unknown18C[8];
    int repeatFirstField;
    int unknown198;
    int horizontalOffset[3];
    int verticalOffset[3];
    char unknown1B4[8];
    int temporalReference;
    char unknown1C0[0x678];
    long pts;
    long dts;
    char unknown848[0x14];
    int temporalBase;
    int maxTemporalReference;
    int temporalReset;
    sceMpeg *mpeg;
    char unknown86C[0xC];
    int abortPicture;
} MpegExtensionState;

void _sceMpegWaitIpuIdle(MpegExtensionState *state);
void _sceMpegFlushBuf(MpegExtensionState *state, unsigned int count);

/* The extension parser contains its own copy of the SDK's _waitIpuIdle. */
void waitIpuIdleForExtension(MpegExtensionState *state)
{
    const unsigned int busy = 1U << 31;
    if ((*IPU_CTRL & (busy | IPU_CTRL_ECD_M)) == busy)
        _sceMpegWaitIpuIdle(state);
}

void _flushBuf(MpegExtensionState *state, unsigned int bits)
{
    _sceMpegFlushBuf(state, bits);
}

void flushBuf32(MpegExtensionState *state)
{
    _flushBuf(state, 32);
}

void flushByteBoundary(MpegExtensionState *state)
{
    unsigned int bits;
    waitIpuIdleForExtension(state);
    bits = -(*IPU_BP & 7) & 7;
    if (bits)
        _flushBuf(state, bits);
}

unsigned int _sceMpegPeepBit(MpegExtensionState *state, int count);
unsigned int func_00890E98(MpegExtensionState *state, int count);
void func_00892720(MpegExtensionState *state);
void _groupOfPicturesHeader(MpegExtensionState *state);
void _extensionAndUserData(MpegExtensionState *state);

void _pictureHeader(MpegExtensionState *state)
{
    int temporalReference = func_00890E98(state, 10);
    int wrap;
    int reference;

    state->pictureType = func_00890E98(state, 3);
    func_00890E98(state, 16);
    if (state->pictureType == SCE_MPEG_P_PIC || state->pictureType == SCE_MPEG_B_PIC)
    {
        state->fullPelForward = func_00890E98(state, 1);
        state->forwardFCode = func_00890E98(state, 3);
    }
    if (state->pictureType == SCE_MPEG_B_PIC)
    {
        state->fullPelBackward = func_00890E98(state, 1);
        state->backwardFCode = func_00890E98(state, 3);
    }
    while (func_00890E98(state, 1))
        _flushBuf(state, 8);

    _extensionAndUserData(state);
    wrap = 0;
    reference = 0;
    if (state->pictureType != SCE_MPEG_B_PIC && temporalReference != 0)
    {
        if (temporalReference < 0)
            wrap = !state->temporalReset;
        state->temporalReset = 0;
        reference = temporalReference;
    }

    state->temporalReference = state->temporalBase + temporalReference;
    if (wrap && reference >= temporalReference)
        state->temporalReference += 1024;
    state->maxTemporalReference = state->maxTemporalReference < state->temporalReference
        ? state->temporalReference : state->maxTemporalReference;
}

enum MpegStartCode
{
    MPEG_PICTURE_START = 0x100,
    MPEG_USER_DATA = 0x1B2,
    MPEG_SEQUENCE_HEADER = 0x1B3,
    MPEG_EXTENSION = 0x1B5,
    MPEG_SEQUENCE_END = 0x1B7,
    MPEG_GROUP_START = 0x1B8
};

int _sceMpegNextHeader(MpegExtensionState *state)
{
    for (;;)
    {
        if (state->abortPicture)
            return -1;
        flushByteBoundary(state);
        while (_sceMpegPeepBit(state, 24) != 1 && !state->abortPicture)
            _flushBuf(state, 8);

        switch (func_00890E98(state, 32))
        {
        case MPEG_SEQUENCE_HEADER:
            func_00892720(state);
            break;
        case MPEG_SEQUENCE_END:
            return 0;
        case MPEG_GROUP_START:
            _groupOfPicturesHeader(state);
            break;
        case MPEG_PICTURE_START:
        {
            sceMpegCbDataTimeStamp event;
            _pictureHeader(state);
            event.type = sceMpegCbTimeStamp;
            event.pts = -1;
            event.dts = -1;
            _sceMpegDispatchMpegCallback(state->mpeg, (sceMpegCbData *)&event);
            state->pts = event.pts;
            state->dts = event.dts;
            return state->pictureType;
        }
        }
    }
}

void _pictureDisplayExtension(MpegExtensionState *state)
{
    const int framePicture = 3;
    int offsets;
    int i;

    if (state->progressiveSequence)
    {
        if (!state->repeatFirstField)
            offsets = 1;
        else
            offsets = state->topFieldFirst ? 3 : 2;
    }
    else if (state->pictureStructure != framePicture)
    {
        offsets = 1;
    }
    else
    {
        offsets = state->repeatFirstField ? 3 : 2;
    }

    for (i = 0; i < offsets; ++i)
    {
        state->horizontalOffset[i] = func_00890E98(state, 16);
        func_00890E98(state, 1);
        state->verticalOffset[i] = func_00890E98(state, 16);
        func_00890E98(state, 1);
    }
}

void _unknown_extension(MpegExtensionState *);
void _sequenceExtension(MpegExtensionState *);
void _sequenceDisplayExtension(MpegExtensionState *);
void _quantMatrixExtension(MpegExtensionState *);
void _sequenceScalableExtension(MpegExtensionState *);
void _pictureCodingExtension(MpegExtensionState *);
void _pictureSpatialScalableExtension(MpegExtensionState *);
void _pictureTemporalScalableExtension(MpegExtensionState *);

static inline unsigned int readCopyrightNumberPart(MpegExtensionState *state, int bits)
{
    func_00890E98(state, 1);  /* marker_bit */
    return func_00890E98(state, bits);
}

static void _copyrightExtension(MpegExtensionState *state)
{
    func_00890E98(state, 1);  /* copyright_flag */
    func_00890E98(state, 8);  /* copyright_identifier */
    func_00890E98(state, 1);  /* original_or_copy */
    func_00890E98(state, 7);  /* reserved */
    readCopyrightNumberPart(state, 20);
    readCopyrightNumberPart(state, 22);
    readCopyrightNumberPart(state, 22);
}

static inline void advanceToStartCode(MpegExtensionState *state)
{
    while (_sceMpegPeepBit(state, 24) != 1 && !state->abortPicture)
        _flushBuf(state, 8);
}

typedef struct MpegExtensionHandlers
{
    void (*parse[11])(MpegExtensionState *);
} MpegExtensionHandlers;

static const MpegExtensionHandlers extensionHandlers = {
    {
        _unknown_extension,
        _sequenceExtension,
        _sequenceDisplayExtension,
        _quantMatrixExtension,
        _copyrightExtension,
        _sequenceScalableExtension,
        _unknown_extension,
        _pictureDisplayExtension,
        _pictureCodingExtension,
        _pictureSpatialScalableExtension,
        _pictureTemporalScalableExtension,
    }
};

void _extensionAndUserData(MpegExtensionState *state)
{
    MpegExtensionHandlers extensions = extensionHandlers;
    unsigned int code;

    flushByteBoundary(state);
    advanceToStartCode(state);
    while ((code = _sceMpegPeepBit(state, 32)) == MPEG_EXTENSION || code == MPEG_USER_DATA)
    {
        if (code == MPEG_EXTENSION)
        {
            unsigned int id;
            flushBuf32(state);
            id = func_00890E98(state, 4);
            id = id > 10 ? 0 : id;
            extensions.parse[id](state);
            flushByteBoundary(state);
            advanceToStartCode(state);
        }
        else
        {
            flushBuf32(state);
            flushByteBoundary(state);
            advanceToStartCode(state);
        }
    }
}
