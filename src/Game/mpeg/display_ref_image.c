/* libmpeg.a's output.o: a decoded picture handed out, its time stamps and flags with it */
#include <eekernel.h>
#include <libmpeg.h>

/* a reference picture, or one of its fields, and what was decoded into it (as update_ref_image.c's) */
typedef struct MpegImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
    int unknown14;
    long pts;
    long dts;
    int complete; /* invented name: decoded whole */
    int pictureCodingType;
    int pictureStructure;
    int progressiveSequence;
    int progressiveFrame;
    int topFieldFirst;
    int repeatFirstField;
    int displayCenterOffsets[6];
    int displayWidth;
    int displayHeight;
    int unknown64;
} MpegImage;

typedef struct MpegDisplayState
{
    char decoder[0x8];
    int outputState;
    char unknownC[0x80];
    int ptsGapSet; /* sceMpegSetDefaultPtsGap's */
    long ptsGap;
    int lastPts;
    int fieldCount;
    long showCount;
    char unknownA8[0x18];
    int outputFlags;
    int outputRgb;
    int displayCenterOffsets[6];
    int displayWidth;
    int displayHeight;
    char unknownE8[0x8];
    int outputWidth;
    int outputHeight;
    int outputMacroblocks;
    char unknownFC[0x4];
    long nextPts;
    int nextPtsState;
    char unknown10C[0x1C];
    int frame; /* the decoded frame count (decode_or_skip_frame.c's), copied into outputFlags */
    char unknown12C[0x58];
    int pictureStructure;
    char unknown188[0x6AC];
    int pictureOutput;
    char unknown838[0x30];
    sceMpeg *mpeg;
} MpegDisplayState;

extern const unsigned int _showCount[16];

void _cpr8(MpegDisplayState *state, MpegImage *image);
void _sceMpegCscStoreRefImage(MpegDisplayState *state, MpegImage *image);
void _sceMpegError(MpegDisplayState *state, const char *message);

static const char bufferTooSmall[] = "Too small buffer size for %dx%d picture\n";

/* the picture's flags, as libmpeg.h lays them out */
static inline u_long pictureFlags(MpegImage *image)
{
    return (u_long)image->progressiveSequence << 8 | (u_long)image->progressiveFrame << 7
        | (u_long)image->topFieldFirst << 6 | (u_long)image->repeatFirstField << 5
        | (u_long)image->pictureStructure << 3 | (u_long)image->pictureCodingType;
}

/* Interpolate a missing stream PTS from the previous picture's display duration. Odd field counts carry the
   half-tick rounding across pictures (0x00894CA8-0x00894D14). These helpers are reconstructed names. */
static inline void assignPts(MpegDisplayState *state, MpegImage *image, long *pts)
{
    if (state->ptsGapSet && image->pts < 0 && state->lastPts >= 0)
    {
        int showCount = state->showCount;
        int odd = showCount & 1;
        long fieldOdd = state->fieldCount & 1;
        long gapOdd = state->ptsGap & 1;
        int round = odd & fieldOdd & gapOdd;
        *pts = state->lastPts + ((int)((state->ptsGap * showCount) >> 1) + round);
        if (odd & state->ptsGap)
            state->fieldCount++;
    }
    else
        *pts = image->pts;
}

static inline void setPictureState(MpegDisplayState *state, MpegImage *image)
{
    state->lastPts = state->mpeg->pts;
    state->showCount = _showCount[((int)(state->mpeg->flags >> 5)) & 15];
    state->displayWidth = image->displayWidth;
    state->displayHeight = image->displayHeight;
    state->displayCenterOffsets[0] = image->displayCenterOffsets[0];
    state->displayCenterOffsets[1] = image->displayCenterOffsets[1];
    state->displayCenterOffsets[2] = image->displayCenterOffsets[2];
    state->displayCenterOffsets[3] = image->displayCenterOffsets[3];
    state->displayCenterOffsets[4] = image->displayCenterOffsets[4];
    state->displayCenterOffsets[5] = image->displayCenterOffsets[5];
}

static inline int validateBuffer(MpegDisplayState *state, MpegImage *image)
{
    char message[256];
    int fits;

    if (state->outputHeight)
        fits = state->outputWidth >= image->width && state->outputHeight >= image->height;
    else
        fits = state->outputMacroblocks >= image->macroblockWidth * image->macroblockHeight;
    if (!fits)
    {
        sceSnprintf(message, sizeof(message), bufferTooSmall, image->width, image->height);
        _sceMpegError(state, message);
    }
    return fits;
}

/* Copy a decoded frame to the caller's RAW8 or RGB32 buffer. */
void _dispRefImage(MpegDisplayState *state, MpegImage *image, int frame)
{
    sceMpeg *mpeg = state->mpeg;
    long *pts = &mpeg->pts;
    long *dts = &mpeg->dts;
    u_long *flags = &mpeg->flags;
    int fits;

    assignPts(state, image, pts);
    if (state->nextPtsState == 2 && state->nextPts >= 0)
    {
        *pts = state->nextPts;
        state->nextPtsState = 0;
        state->nextPts = -1;
    }
    *dts = image->dts;
    *flags = pictureFlags(image);
    setPictureState(state, image);

    fits = validateBuffer(state, image);
    if (fits && image->complete == 1)
    {
        if (state->outputRgb)
            _sceMpegCscStoreRefImage(state, image);
        else
            _cpr8(state, image);
        if (state->outputState != 2)
        {
            state->outputState = 2;
            state->outputFlags = state->frame;
        }
        state->pictureOutput = 1;
    }
}

static inline void setFieldTimeStamp(MpegDisplayState *state, MpegImage *image, int second)
{
    long *pts;
    long *dts;
    u_long *flags;

    pts = second ? &state->mpeg->pts2nd : &state->mpeg->pts;
    dts = second ? &state->mpeg->dts2nd : &state->mpeg->dts;
    flags = second ? &state->mpeg->flags2nd : &state->mpeg->flags;
    assignPts(state, image, pts);
    if (state->nextPtsState == 2 && state->nextPts >= 0)
    {
        *pts = state->nextPts;
        state->nextPtsState = 0;
        state->nextPts = -1;
    }
    *dts = image->dts;
    *flags = pictureFlags(image);
    if (second)
        state->lastPts = state->mpeg->pts2nd;
    else
        state->lastPts = state->mpeg->pts;
    state->showCount = 1;
}

/* Present fields in decoding order, with separate timestamps for the two interleaved fields. */
void _dispRefImageField(MpegDisplayState *state, MpegImage *image, MpegImage *other, int frame)
{
    int topFirst = 0;
    MpegImage *first;
    MpegImage *second;
    int fits;

    if (state->pictureStructure == SCE_MPEG_BOT_FIELD)
    {
        first = image;
        second = other;
        topFirst = 64;
    }
    else
    {
        first = other;
        second = image;
    }

    setFieldTimeStamp(state, first, 0);
    setFieldTimeStamp(state, second, 1);

    state->mpeg->flags |= topFirst;
    state->mpeg->flags2nd |= topFirst;
    state->displayWidth = first->displayWidth;
    state->displayHeight = first->displayHeight;
    state->displayCenterOffsets[0] = first->displayCenterOffsets[0];
    state->displayCenterOffsets[1] = second->displayCenterOffsets[1];
    state->displayCenterOffsets[3] = first->displayCenterOffsets[3];
    state->displayCenterOffsets[4] = second->displayCenterOffsets[4];

    fits = validateBuffer(state, image);
    if (fits && image->complete == 1 && other->complete == 1)
    {
        /* the two fields interleaved in the frame's buffer */
        image->macroblockHeight *= 2;
        if (state->outputRgb)
            _sceMpegCscStoreRefImage(state, image);
        else
            _cpr8(state, image);
        image->macroblockHeight >>= 1;
        if (state->outputState != 2)
        {
            state->outputState = 2;
            state->outputFlags = state->frame;
        }
        state->pictureOutput = 1;
    }
}
