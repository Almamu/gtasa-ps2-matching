#include <libmpeg.h>

typedef struct MpegMotionImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
} MpegMotionImage;

/* what one reference block function (_rix_*, _ri0_*) is given: the half of a prediction it fetches */
typedef struct MpegReferenceBlock
{
    unsigned char *destination;
    int x;
    int rows;
    int wrappedRows;
    int height;
    unsigned char *top;
    unsigned char *bottom;
} MpegReferenceBlock;

typedef void (*MpegReferenceFunc)(MpegReferenceBlock *);

typedef struct MpegMotionBuffer
{
    unsigned char *prediction;
    unsigned char *dmaAddress;
    unsigned char *left[4];
    unsigned char *right[4];
    MpegReferenceFunc lumaFunc[4];
    MpegReferenceFunc chromaFunc[4];
    MpegReferenceBlock luma[4];
    MpegReferenceBlock chroma[4];
    unsigned char *destination;
    int predictionCount;
    int intraMacroblock;
    int fieldDct;
    int hasPrediction;
    int skipMacroblock;
} MpegMotionBuffer;

typedef struct MpegMotionState
{
    unsigned char decoder[0x12C];
    int macroblockError;
    int secondField;
    unsigned char unknown134[0x8];
    int macroblockWidth;
    unsigned char unknown140[0x20];
    int pictureCodingType;
    unsigned char unknown164[0x20];
    int pictureStructure;
    int topFieldFirst;
    unsigned char unknown18C[0x3C];
    MpegMotionImage *forwardFrame;
    MpegMotionImage *backwardFrame;
    MpegMotionImage *frame;
    unsigned char unknown1D4[0x4];
    MpegMotionImage *forwardTopField;
    MpegMotionImage *backwardTopField;
    MpegMotionImage *topField;
    unsigned char unknown1E4[0x4];
    MpegMotionImage *forwardBottomField;
    MpegMotionImage *backwardBottomField;
    MpegMotionImage *bottomField;
    unsigned char unknown1F4[0x3AC];
    MpegMotionBuffer buffers[2];
    int bufferIndex;
    unsigned char unknown824[0xC];
    unsigned char *workBuffer;
    unsigned char unknown834[0x48];
    int directReference; /* invented name: the reference image is read in place, not from a copy */
} MpegMotionState;

/* the reference block functions, by average << 2 | half-pel x << 1 | half-pel y */
extern MpegReferenceFunc D_0089CD40[8];
extern MpegReferenceFunc D_0089CD60[8];

void _getRef0(MpegMotionState *state, MpegMotionImage *image, int fieldSelect, int destField, int offset,
              int rows, int pixelX, int pixelY, int mvx, int mvy, int fieldPicture, int average);
void dmaRefImage(MpegMotionState *);
void _sceMpegError1(MpegMotionState *, const char *, int);

static const char invalidFrameMotionType[] = "(a) invalid motion_type(%d)-0";
static const char invalidFieldMotionType[] = "(b) invalid motion_type(%d)-1";
static const char invalidBackwardMotionType[] = "(c) invalid motion_type(%d)-2";
static const char invalidMotionType[] = "Invalid modion type -- ignored(%d)";

/* the dual-prime vectors (ISO/IEC 13818-2 7.6.3.6) of a field vector (mvx, mvy) and its differential */
void _dualPrimeVector(MpegMotionState *state, int vectors[2][2], int differential[2], int mvx, int mvy)
{
    if (state->pictureStructure == SCE_MPEG_FRAME)
    {
        if (state->topFieldFirst)
        {
            /* the top field predicted from the bottom one, then the bottom field from the top one */
            vectors[0][0] = ((mvx + (mvx > 0)) >> 1) + differential[0];
            vectors[0][1] = ((mvy + (mvy > 0)) >> 1) + differential[1] - 1;
            vectors[1][0] = ((3 * mvx + (mvx > 0)) >> 1) + differential[0];
            vectors[1][1] = ((3 * mvy + (mvy > 0)) >> 1) + differential[1] + 1;
        }
        else
        {
            vectors[0][0] = ((3 * mvx + (mvx > 0)) >> 1) + differential[0];
            vectors[0][1] = ((3 * mvy + (mvy > 0)) >> 1) + differential[1] - 1;
            vectors[1][0] = ((mvx + (mvx > 0)) >> 1) + differential[0];
            vectors[1][1] = ((mvy + (mvy > 0)) >> 1) + differential[1] + 1;
        }
    }
    else
    {
        vectors[0][0] = ((mvx + (mvx > 0)) >> 1) + differential[0];
        vectors[0][1] = ((mvy + (mvy > 0)) >> 1) + differential[1];
        if (state->pictureStructure == SCE_MPEG_TOP_FIELD)
            vectors[0][1]--;
        else
            vectors[0][1]++;
    }
}

/* queues the macroblock's predictions (ISO/IEC 13818-2 7.6): forward, then backward averaged with it */
void _getAllRefs(MpegMotionState *state, int pixelX, int pixelY, int flags, int motionType,
                 int vectors[2][2][2], int fieldSelect[2][2], int differential[2])
{
    enum { MotionForward = 8, MotionBackward = 4 };
    enum { FieldMotion = 1, FrameMotion = 2, Field16x8Motion = 2, DualPrimeMotion = 3 };
    enum { PictureP = 2 };
    int average = 0;
    /* one variable for two things: _getRef0's field-prediction flag in a frame picture, and in a field picture
       which frame's fields a prediction comes from (1: the frame being decoded, for a P picture's second field).
       The game keeps it in one register ($s3), set to 1 on entry and again before the backward frame prediction */
    int field = 1;
    int dualPrime[2][2];

    MpegMotionBuffer *buffer = &state->buffers[state->bufferIndex];
    buffer->predictionCount = 0;
    if ((flags & MotionForward) || state->pictureCodingType == PictureP)
    {
        if (state->pictureStructure == SCE_MPEG_FRAME)
        {
            if (motionType == FrameMotion || !(flags & MotionForward))
            {
                _getRef0(state, state->forwardFrame, 0, 0, 0, 16, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1], 0, 0);
            }
            else if (motionType == FieldMotion)
            {
                _getRef0(state, state->forwardFrame, fieldSelect[0][0], 0, 0, 8, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1] >> 1, field, 0);
                _getRef0(state, state->forwardFrame, fieldSelect[1][0], 1, 0, 8, pixelX, pixelY,
                         vectors[1][0][0], vectors[1][0][1] >> 1, field, 0);
            }
            else if (motionType == DualPrimeMotion)
            {
                _dualPrimeVector(state, dualPrime, differential, vectors[0][0][0], vectors[0][0][1] >> 1);
                _getRef0(state, state->forwardFrame, 0, 0, 0, 8, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1] >> 1, field, 0);
                _getRef0(state, state->forwardFrame, 1, 0, 0, 8, pixelX, pixelY,
                         dualPrime[0][0], dualPrime[0][1], field, 1);
                _getRef0(state, state->forwardFrame, 1, 1, 0, 8, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1] >> 1, field, 0);
                _getRef0(state, state->forwardFrame, 0, 1, 0, 8, pixelX, pixelY,
                         dualPrime[1][0], dualPrime[1][1], field, 1);
            }
            else
            {
                _sceMpegError1(state, invalidFrameMotionType, motionType);
            }
        }
        else
        {
            int bottom = state->pictureStructure == SCE_MPEG_BOT_FIELD;
            MpegMotionImage *fields[2][2];

            fields[0][0] = state->forwardTopField;
            fields[0][1] = state->forwardBottomField;
            fields[1][0] = state->backwardTopField;
            fields[1][1] = state->backwardBottomField;

            if (state->pictureCodingType == PictureP && state->secondField && bottom != fieldSelect[0][0])
                field = 1;
            else
                field = 0;
            if (motionType == FieldMotion || !(flags & MotionForward))
            {
                _getRef0(state, fields[field][fieldSelect[0][0]], 0, 0, 0, 16, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1], 0, 0);
            }
            else if (motionType == Field16x8Motion)
            {
                _getRef0(state, fields[field][fieldSelect[0][0]], 0, 0, 0, 8, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1], 0, 0);
                if (state->pictureCodingType == PictureP && state->secondField && bottom != fieldSelect[1][0])
                    field = 1;
                else
                    field = 0;
                _getRef0(state, fields[field][fieldSelect[1][0]], 0, 0, 8, 8, pixelX, pixelY,
                         vectors[1][0][0], vectors[1][0][1], 0, 0);
            }
            else if (motionType == DualPrimeMotion)
            {
                if (state->secondField)
                    field = 1;
                else
                    field = 0;
                _dualPrimeVector(state, dualPrime, differential, vectors[0][0][0], vectors[0][0][1]);
                _getRef0(state, fields[0][bottom], 0, 0, 0, 16, pixelX, pixelY,
                         vectors[0][0][0], vectors[0][0][1], 0, 0);
                _getRef0(state, fields[field][!bottom], 0, 0, 0, 16, pixelX, pixelY,
                         dualPrime[0][0], dualPrime[0][1], 0, 1);
            }
            else
            {
                _sceMpegError1(state, invalidFieldMotionType, motionType);
            }
        }
        average = 1;
    }

    if (flags & MotionBackward)
    {
        if (state->pictureStructure == SCE_MPEG_FRAME)
        {
            field = 1;
            if (motionType == FrameMotion)
            {
                _getRef0(state, state->backwardFrame, 0, 0, 0, 16, pixelX, pixelY,
                         vectors[0][1][0], vectors[0][1][1], 0, average);
            }
            else
            {
                _getRef0(state, state->backwardFrame, fieldSelect[0][1], 0, 0, 8, pixelX, pixelY,
                         vectors[0][1][0], vectors[0][1][1] >> 1, field, average);
                _getRef0(state, state->backwardFrame, fieldSelect[1][1], 1, 0, 8, pixelX, pixelY,
                         vectors[1][1][0], vectors[1][1][1] >> 1, field, average);
            }
        }
        else
        {
            if (motionType == FieldMotion)
            {
                _getRef0(state, fieldSelect[0][1] ? state->backwardBottomField : state->backwardTopField,
                         0, 0, 0, 16, pixelX, pixelY, vectors[0][1][0], vectors[0][1][1], 0, average);
            }
            else if (motionType == Field16x8Motion)
            {
                _getRef0(state, fieldSelect[0][1] ? state->backwardBottomField : state->backwardTopField,
                         0, 0, 0, 8, pixelX, pixelY, vectors[0][1][0], vectors[0][1][1], 0, average);
                _getRef0(state, fieldSelect[1][1] ? state->backwardBottomField : state->backwardTopField,
                         0, 0, 8, 8, pixelX, pixelY, vectors[1][1][0], vectors[1][1][1], 0, average);
            }
            else
            {
                _sceMpegError1(state, invalidBackwardMotionType, motionType);
            }
        }
    }
}

/* fills the buffer's next prediction: where its luma and chroma come from in the reference image
   Not matched yet: the statements, their order and the branch layout line up with the game's (the wrapping tests
   written as the game's: the plain case second, so its two copies are cross-jumped into one; the chroma bottom
   computed before the top in the direct case), but its registers and scheduling don't (which arguments stay in $s
   registers, which go to the stack). */
void _getRef0(MpegMotionState *state, MpegMotionImage *image, int fieldSelect, int destField, int offset,
              int rows, int pixelX, int pixelY, int mvx, int mvy, int fieldPicture, int average)
{
    int n = state->buffers[state->bufferIndex].predictionCount;
    MpegReferenceBlock *luma = &state->buffers[state->bufferIndex].luma[n];
    MpegReferenceBlock *chroma = &state->buffers[state->bufferIndex].chroma[n];
    unsigned char *work = state->workBuffer;
    unsigned char *left, *right, *prediction;
    int x, y, mbX, mbY, cmvx, cmvy, cx, cy, cmbX, cmbY, position, halfX, halfY, lumaIndex;

    x = (mvx >> 1) + pixelX;
    if (fieldPicture)
        y = pixelY + ((mvy >> 1) << 1) + (offset + fieldSelect);
    else
        y = pixelY + (mvy >> 1) + (offset + fieldSelect);
    mbX = x >> 4;
    mbY = y >> 4;
    left = image->pixels + (mbX * image->macroblockHeight + mbY) * 384;
    right = image->pixels + (mbX * image->macroblockHeight + mbY + image->macroblockHeight) * 384;
    state->buffers[state->bufferIndex].left[n] = left;
    state->buffers[state->bufferIndex].right[n] = right;
    luma->x = x - (mbX << 4);
    luma->destination = work + (destField + offset) * 32;
    y -= mbY << 4;
    halfX = mvx & 1;
    halfY = mvy & 1;
    if (halfY)
    {
        if (y + (rows << fieldPicture) >= 16)
        {
            luma->rows = (16 >> fieldPicture) - (y >> fieldPicture) - 1;
            luma->wrappedRows = rows - luma->rows;
        }
        else
        {
            luma->rows = rows;
            luma->wrappedRows = 0;
        }
    }
    else
    {
        if (y + (rows << fieldPicture) > 16)
        {
            luma->rows = (16 >> fieldPicture) - (y >> fieldPicture);
            luma->wrappedRows = rows - luma->rows;
        }
        else
        {
            luma->rows = rows;
            luma->wrappedRows = 0;
        }
    }
    if (!state->directReference)
    {
        prediction = state->buffers[state->bufferIndex].prediction + n * 1536;
        luma->top = prediction + y * 16;
        luma->bottom = prediction + 768 + y * 16;
    }
    else
    {
        prediction = left;
        luma->top = left + y * 16;
        luma->bottom = right + y * 16;
    }
    luma->height = 16 << fieldPicture;
    lumaIndex = average << 2 | halfX << 1 | halfY;

    cmvx = mvx / 2;
    cmvy = mvy / 2;
    cx = (cmvx >> 1) + (pixelX >> 1);
    if (fieldPicture)
        cy = ((cmvy >> 1) << 1) + (pixelY >> 1) + ((offset >> 1) + fieldSelect);
    else
        cy = (cmvy >> 1) + (pixelY >> 1) + ((offset >> 1) + fieldSelect);
    cmbX = cx >> 3;
    cmbY = cy >> 3;
    chroma->destination = work + (destField + (offset >> 1)) * 16 + 512;
    chroma->x = cx - (cmbX << 3);
    cy -= cmbY << 3;
    rows >>= 1;
    halfX = cmvx & 1;
    halfY = cmvy & 1;
    if (halfY)
    {
        if (cy + (rows << fieldPicture) >= 8)
        {
            chroma->rows = (8 >> fieldPicture) - (cy >> fieldPicture) - 1;
            chroma->wrappedRows = rows - chroma->rows;
        }
        else
        {
            chroma->rows = rows;
            chroma->wrappedRows = 0;
        }
    }
    else
    {
        if (cy + (rows << fieldPicture) > 8)
        {
            chroma->rows = (8 >> fieldPicture) - (cy >> fieldPicture);
            chroma->wrappedRows = rows - chroma->rows;
        }
        else
        {
            chroma->rows = rows;
            chroma->wrappedRows = 0;
        }
    }
    position = ((cmbX - mbX) * 2 + (cmbY - mbY)) * 384;
    if (!state->directReference)
    {
        chroma->top = prediction + position + (cy * 8 + 256);
        chroma->bottom = prediction + position + (cy * 8 + 1024);
    }
    else
    {
        unsigned char *bottom = right + position + (cy * 8 + 256);
        /* compared unsigned (sltiu at 0x88F6AC) */
        if ((unsigned int)(position + (cy * 8 + 256)) <= 768)
            chroma->top = left + position + (cy * 8 + 256);
        else
            chroma->top = bottom - 768;
        chroma->bottom = bottom;
    }
    chroma->height = 8 << fieldPicture;

    state->buffers[state->bufferIndex].lumaFunc[n] = D_0089CD40[lumaIndex];
    state->buffers[state->bufferIndex].chromaFunc[n] = D_0089CD60[average << 2 | halfX << 1 | halfY];
    state->buffers[state->bufferIndex].predictionCount++;
}

int _motionComp0(MpegMotionState *state, int address, int dctType, int flags, int motionType,
                 int vectors[2][2][2], int fieldSelect[2][2], int differential[2])
{
    enum { MacroblockBytes = 384, MacroblockIntra = 1, MacroblockPattern = 2 };
    int x = address % state->macroblockWidth;
    int y = address / state->macroblockWidth;
    int pixelX = x * 16;
    int pixelY = y * 16;
    int intra = flags & MacroblockIntra;
    if (intra)
    {
        while ((*D9_CHCR >> D_CHCR_STR_O) & 1)
            ;
        state->buffers[state->bufferIndex].hasPrediction = 0;
    }
    else
    {
        if (motionType < 1 || motionType > 3)
        {
            _sceMpegError1(state, invalidMotionType, motionType);
            state->macroblockError = 1;
            return 0;
        }
        _getAllRefs(state, pixelX, pixelY, flags, motionType, vectors, fieldSelect, differential);
        while ((*D9_CHCR >> D_CHCR_STR_O) & 1)
            ;
        dmaRefImage(state);
        state->buffers[state->bufferIndex].hasPrediction = 1;
    }

    if (dctType == 1 && (flags & MacroblockPattern))
        state->buffers[state->bufferIndex].fieldDct = 1;
    else
        state->buffers[state->bufferIndex].fieldDct = 0;
    state->buffers[state->bufferIndex].intraMacroblock = intra;

    if (state->pictureStructure == SCE_MPEG_FRAME)
    {
        MpegMotionImage *image = state->frame;
        state->buffers[state->bufferIndex].destination =
            image->pixels + (x * image->macroblockHeight + y) * MacroblockBytes;
    }
    else
    {
        MpegMotionImage *image = state->pictureStructure == SCE_MPEG_BOT_FIELD ? state->bottomField : state->topField;
        state->buffers[state->bufferIndex].destination =
            image->pixels + (x * image->macroblockHeight + y) * MacroblockBytes;
    }
    return 1;
}
