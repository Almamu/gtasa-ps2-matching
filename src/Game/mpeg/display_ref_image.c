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
    int unknown44[6];
    int unknown5C;
    int unknown60;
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
    int unknownC8[6];
    int unknownE0;
    int unknownE4;
    char unknownE8[0x8];
    int outputWidth;
    int outputHeight;
    int outputMacroblocks;
    char unknownFC[0x4];
    long nextPts;
    int nextPtsState;
    char unknown10C[0x1C];
    int unknown128;
    char unknown12C[0x708];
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
    return (u_long)image->progressiveSequence << 8 | (u_long)image->pictureCodingType
        | (u_long)image->repeatFirstField << 5 | (u_long)image->topFieldFirst << 6
        | (u_long)image->progressiveFrame << 7 | (u_long)image->pictureStructure << 3;
}

/* a decoded frame into the caller's buffer (RAW8 or RGB32), its PTS from the stream, or counted on from the last by
   the default gap */
void _dispRefImage(MpegDisplayState *state, MpegImage *image, int frame)
{
    char message[256];
    long *pts = &state->mpeg->pts;
    long *dts = &state->mpeg->dts;
    u_long *flags = &state->mpeg->flags;
    int fits;

    if (state->ptsGapSet)
    {
        if (image->pts >= 0 || state->lastPts < 0)
            *pts = image->pts;
        else
        {
            int showCount = state->showCount;
            int odd = showCount & 1;
            int round = odd & state->fieldCount & 1 & state->ptsGap;
            state->mpeg->pts = state->lastPts + ((int)((state->ptsGap * showCount) >> 1) + round);
            if (odd & state->ptsGap)
                state->fieldCount++;
        }
    }
    else
        *pts = image->pts;
    if (state->nextPtsState == 2 && state->nextPts >= 0)
    {
        *pts = state->nextPts;
        state->nextPtsState = 0;
        state->nextPts = -1;
    }
    *dts = image->dts;
    *flags = pictureFlags(image);
    state->lastPts = state->mpeg->pts;
    state->showCount = _showCount[(state->mpeg->flags >> 5) & 15];
    state->unknownE0 = image->unknown60;
    state->unknownE4 = image->unknown64;
    state->unknownC8[0] = image->unknown44[0];
    state->unknownC8[1] = image->unknown44[1];
    state->unknownC8[2] = image->unknown44[2];
    state->unknownC8[3] = image->unknown44[3];
    state->unknownC8[4] = image->unknown44[4];
    state->unknownC8[5] = image->unknown44[5];

    if (state->outputHeight)
        fits = state->outputWidth >= image->width && state->outputHeight >= image->height;
    else
        fits = state->outputMacroblocks >= image->macroblockWidth * image->macroblockHeight;
    if (!fits)
    {
        sceSnprintf(message, sizeof(message), bufferTooSmall, image->width, image->height);
        _sceMpegError(state, message);
    }
    if (fits && image->complete == 1)
    {
        if (state->outputRgb)
            _sceMpegCscStoreRefImage(state, image);
        else
            _cpr8(state, image);
        if (state->outputState != 2)
        {
            state->outputState = 2;
            state->outputFlags = state->unknown128;
        }
        state->pictureOutput = 1;
    }
}
