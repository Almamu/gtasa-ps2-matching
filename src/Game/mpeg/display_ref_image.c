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
    return (u_long)image->progressiveSequence << 8 | (u_long)image->pictureCodingType
        | (u_long)image->repeatFirstField << 5 | (u_long)image->topFieldFirst << 6
        | (u_long)image->progressiveFrame << 7 | (u_long)image->pictureStructure << 3;
}

/* a decoded frame into the caller's buffer (RAW8 or RGB32), its PTS from the stream, or counted on from the last by
   the default gap. The three ways of taking the stream's PTS are one `else`: the game stores it once (0x00894D18,
   the other two tests' branch-likely slots are copies of it) and through pts's register, which cse only keeps when
   the store's block is reached by several jumps (a copy of it in each branch gets &mpeg->pts folded in).
   The rounding's masks are the game's with the odd field and gap bits as long variables: in one expression fold
   moves a & (x & 1)'s literal onto a (its associate: split_tree looks only through conversions that keep the mode)
   and combine then drops it, as it knows a is 0 or 1 (0x00894CBC-0x00894CD4).
   Not matched yet (#828): libmpeg.a's output.o (the same code) rereads lastPts after __muldi3 (a const libcall,
   which cse keeps memory across, so the counted block seems to be off the test's cse path in the original) and,
   after the counted PTS's store, state->mpeg and the field count. Compiled with
   -fno-strict-aliasing (output_frame.c's and raw8_output.c's matched functions, output.o's too, match with it as
   well) the fieldCount and state->mpeg rereads after the counted PTS's store appear, but the game also keeps
   state->mpeg in one register through the merge ($s4, reloaded only on the counted path) and rereads lastPts after
   __muldi3, which that doesn't give. That $s4 isn't gcse's: gcse.c has no alias analysis (any store or non-const
   call in a block kills every memory load there: compute_transp, oprs_unchanged_p), so it only reuses a load at the
   merge if each path loads it after its last store, and the stream PTS's path stores without reloading it. cse
   (whose invalidate does use alias analysis) doesn't carry values into a block with several predecessors either. */
void _dispRefImage(MpegDisplayState *state, MpegImage *image, int frame)
{
    char message[256];
    sceMpeg *mpeg = state->mpeg;
    long *pts = &mpeg->pts;
    long *dts = &mpeg->dts;
    u_long *flags = &mpeg->flags;
    int fits;

    if (state->ptsGapSet && image->pts < 0 && state->lastPts >= 0)
    {
        int showCount = state->showCount;
        int odd = showCount & 1;
        long fieldOdd = state->fieldCount & 1;
        long gapOdd = state->ptsGap & 1;
        int round = odd & fieldOdd & gapOdd;
        state->mpeg->pts = state->lastPts + ((int)((state->ptsGap * showCount) >> 1) + round);
        if (odd & state->ptsGap)
            state->fieldCount++;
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
    state->unknownE0 = image->unknown5C;
    state->unknownE4 = image->unknown60;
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

/* a decoded field pair into the caller's buffer, the first field's time stamps and flags in the decoder's, the second
   field's in its 2nd ones; the field decoded first shown first.
   Not matched yet (#828; a draft from libmpeg.a's output.o): as _dispRefImage, and its pointers to the time stamps
   differ */
void _dispRefImageField(MpegDisplayState *state, MpegImage *image, MpegImage *other, int frame)
{
    char message[256];
    int topFirst = 0;
    MpegImage *first;
    MpegImage *second;
    long *pts;
    long *dts;
    u_long *flags;
    int fits;

    if (state->pictureStructure == SCE_MPEG_BOT_FIELD)
    {
        topFirst = 64;
        first = image;
        second = other;
    }
    else
    {
        first = other;
        second = image;
    }

    pts = &state->mpeg->pts;
    dts = &state->mpeg->dts;
    flags = &state->mpeg->flags;
    if (state->ptsGapSet && first->pts < 0 && state->lastPts >= 0)
    {
        int showCount = state->showCount;
        int odd = showCount & 1;
        long fieldOdd = state->fieldCount & 1;
        long gapOdd = state->ptsGap & 1;
        int round = odd & fieldOdd & gapOdd;
        state->mpeg->pts = state->lastPts + ((int)((state->ptsGap * showCount) >> 1) + round);
        if (odd & state->ptsGap)
            state->fieldCount++;
    }
    else
        *pts = first->pts;
    if (state->nextPtsState == 2 && state->nextPts >= 0)
    {
        *pts = state->nextPts;
        state->nextPtsState = 0;
        state->nextPts = -1;
    }
    *dts = first->dts;
    *flags = pictureFlags(first);
    state->lastPts = state->mpeg->pts;
    state->showCount = 1;

    pts = &state->mpeg->pts2nd;
    dts = &state->mpeg->dts2nd;
    flags = &state->mpeg->flags2nd;
    if (state->ptsGapSet && second->pts < 0 && state->lastPts >= 0)
    {
        int showCount = state->showCount;
        int odd = showCount & 1;
        long fieldOdd = state->fieldCount & 1;
        long gapOdd = state->ptsGap & 1;
        int round = odd & fieldOdd & gapOdd;
        state->mpeg->pts2nd = state->lastPts + ((int)((state->ptsGap * showCount) >> 1) + round);
        if (odd & state->ptsGap)
            state->fieldCount++;
    }
    else
        *pts = second->pts;
    if (state->nextPtsState == 2 && state->nextPts >= 0)
    {
        *pts = state->nextPts;
        state->nextPtsState = 0;
        state->nextPts = -1;
    }
    *dts = second->dts;
    *flags = pictureFlags(second);
    state->lastPts = state->mpeg->pts2nd;
    state->showCount = 1;

    state->mpeg->flags |= topFirst;
    state->mpeg->flags2nd |= topFirst;
    state->unknownE0 = first->unknown5C;
    state->unknownE4 = first->unknown60;
    state->unknownC8[0] = first->unknown44[0];
    state->unknownC8[1] = second->unknown44[1];
    state->unknownC8[3] = first->unknown44[3];
    state->unknownC8[4] = second->unknown44[4];

    if (state->outputHeight)
        fits = state->outputWidth >= image->width && state->outputHeight >= image->height;
    else
        fits = state->outputMacroblocks >= image->macroblockWidth * image->macroblockHeight;
    if (!fits)
    {
        sceSnprintf(message, sizeof(message), bufferTooSmall, image->width, image->height);
        _sceMpegError(state, message);
    }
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
            state->outputFlags = state->unknown128;
        }
        state->pictureOutput = 1;
    }
}
