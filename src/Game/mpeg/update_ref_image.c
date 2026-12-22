/* libmpeg.a's mpeg.o: the reference pictures moved on for the next picture */
#include <libmpeg.h>

/* a reference picture, or one of its fields, and what was decoded into it */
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

typedef struct MpegUpdateState
{
    char decoder[0xB4];
    int countI;
    int countP;
    char unknownBC[0x40];
    int brokenLinkSet;
    char unknown100[0x4C];
    int progressiveSequence;
    char unknown150[0x8];
    int sequenceDisplayWidth;
    int sequenceDisplayHeight;
    int pictureCodingType;
    char unknown164[0x20];
    int pictureStructure;
    int topFieldFirst;
    char unknown18C[0x8];
    int repeatFirstField;
    int progressiveFrame;
    int frameCenterOffsets[6];
    int closedGop;
    int brokenLink;
    char unknown1BC[0xC];
    MpegImage *images[3][4]; /* per frame, top and bottom field: forward, backward, current, the third buffer */
    char unknown1F8[0x640];
    long pts;
    long dts;
} MpegUpdateState;

/* the images moved on before a picture is decoded into images[][2] (a B picture into the third buffer, any other
   into the older reference, which then becomes the backward one); whether the references it needs are there */
int _updateRefImage(MpegUpdateState *state, int secondField)
{
    MpegImage *image = 0;
    int ready = 0;
    int needed = state->pictureStructure == SCE_MPEG_FRAME ? 2 : 4;

    if (state->pictureCodingType == SCE_MPEG_B_PIC)
    {
        state->images[0][2] = state->images[0][3];
        state->images[1][2] = state->images[1][3];
        state->images[2][2] = state->images[2][3];
        if (state->countI + state->countP >= needed)
        {
            state->brokenLinkSet = 0;
            state->brokenLink = 0;
            state->closedGop = 0;
        }
        if ((state->brokenLinkSet || state->brokenLink) && !state->closedGop)
        {
            state->images[0][0]->complete = 0;
            state->images[1][0]->complete = 0;
            state->images[2][0]->complete = 0;
        }
        state->brokenLinkSet = 0;
        state->brokenLink = 0;
        if (state->pictureStructure == SCE_MPEG_FRAME)
        {
            if ((state->images[0][0]->complete == 1 || state->closedGop)
                && state->images[0][1]->complete == 1)
                ready = 1;
        }
        else
        {
            if (((state->images[1][0]->complete == 1 && state->images[2][0]->complete == 1) || state->closedGop)
                && state->images[1][1]->complete == 1 && state->images[2][1]->complete == 1)
                ready = 1;
        }
    }
    else
    {
        if (!secondField)
        {
            MpegImage *forward;
            forward = state->images[0][0];
            state->images[0][0] = state->images[0][1];
            state->images[0][1] = forward;
            forward = state->images[1][0];
            state->images[1][0] = state->images[1][1];
            state->images[1][1] = forward;
            forward = state->images[2][0];
            state->images[2][0] = state->images[2][1];
            state->images[2][1] = forward;
        }
        state->images[0][2] = state->images[0][1];
        state->images[1][2] = state->images[1][1];
        state->images[2][2] = state->images[2][1];
        if (state->pictureStructure == SCE_MPEG_FRAME)
        {
            if (state->pictureCodingType != SCE_MPEG_P_PIC || state->images[0][0]->complete == 1)
                ready = 1;
        }
        else
        {
            /* the frame's other field */
            MpegImage *other = state->pictureStructure == SCE_MPEG_TOP_FIELD ? state->images[2][1] : state->images[1][1];
            if (state->pictureCodingType != SCE_MPEG_P_PIC || (secondField && other->complete == 1)
                || (state->images[1][0]->complete == 1 && state->images[2][0]->complete == 1))
                ready = 1;
        }
    }

    switch (state->pictureStructure)
    {
    case SCE_MPEG_FRAME:
        image = state->images[0][2];
        break;
    case SCE_MPEG_TOP_FIELD:
        image = state->images[1][2];
        break;
    case SCE_MPEG_BOT_FIELD:
        image = state->images[2][2];
        break;
    }
    image->complete = 0;
    image->pts = state->pts;
    image->pictureCodingType = state->pictureCodingType;
    image->dts = state->dts;
    image->pictureStructure = state->pictureStructure;
    image->progressiveSequence = state->progressiveSequence;
    image->progressiveFrame = state->progressiveFrame;
    image->topFieldFirst = state->topFieldFirst;
    image->repeatFirstField = state->repeatFirstField;
    image->displayCenterOffsets[0] = state->frameCenterOffsets[0];
    image->displayCenterOffsets[1] = state->frameCenterOffsets[1];
    image->displayCenterOffsets[2] = state->frameCenterOffsets[2];
    image->displayCenterOffsets[3] = state->frameCenterOffsets[3];
    image->displayCenterOffsets[4] = state->frameCenterOffsets[4];
    image->displayCenterOffsets[5] = state->frameCenterOffsets[5];
    image->displayWidth = state->sequenceDisplayWidth;
    image->displayHeight = state->sequenceDisplayHeight;
    return ready;
}
