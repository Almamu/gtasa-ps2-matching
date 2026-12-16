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
    int unknown44[6];
    int unknown5C;
    int unknown60;
    int unknown64;
} MpegImage;

typedef struct MpegUpdateState
{
    char decoder[0xB4];
    int unknownB4;
    int unknownB8;
    char unknownBC[0x40];
    int unknownFC;
    char unknown100[0x4C];
    int progressiveSequence;
    char unknown150[0x8];
    int unknown158;
    int unknown15C;
    int pictureCodingType;
    char unknown164[0x20];
    int pictureStructure;
    int topFieldFirst;
    char unknown18C[0x8];
    int repeatFirstField;
    int progressiveFrame;
    int unknown19C[6];
    int unknown1B4;
    int unknown1B8;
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
        if (state->unknownB4 + state->unknownB8 >= needed)
        {
            state->unknownFC = 0;
            state->unknown1B8 = 0;
            state->unknown1B4 = 0;
        }
        if ((state->unknownFC || state->unknown1B8) && !state->unknown1B4)
        {
            state->images[0][0]->complete = 0;
            state->images[1][0]->complete = 0;
            state->images[2][0]->complete = 0;
        }
        state->unknownFC = 0;
        state->unknown1B8 = 0;
        if (state->pictureStructure == SCE_MPEG_FRAME)
        {
            if ((state->images[0][0]->complete == 1 || state->unknown1B4)
                && state->images[0][1]->complete == 1)
                ready = 1;
        }
        else
        {
            if (((state->images[1][0]->complete == 1 && state->images[2][0]->complete == 1) || state->unknown1B4)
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
    image->unknown44[0] = state->unknown19C[0];
    image->unknown44[1] = state->unknown19C[1];
    image->unknown44[2] = state->unknown19C[2];
    image->unknown44[3] = state->unknown19C[3];
    image->unknown44[4] = state->unknown19C[4];
    image->unknown44[5] = state->unknown19C[5];
    image->unknown5C = state->unknown158;
    image->unknown60 = state->unknown15C;
    return ready;
}
