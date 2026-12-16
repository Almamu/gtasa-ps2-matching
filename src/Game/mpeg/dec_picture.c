typedef struct MpegDecodedImage {
    char pixels[0x28];
    int valid;
} MpegDecodedImage;

typedef struct MpegPictureDecodeState {
    char decoder[0x130];
    int pendingField;
    char unknown134[0x50];
    int pictureStructure;
    char unknown188[0x48];
    MpegDecodedImage *frame;
    char unknown1D4[0xC];
    MpegDecodedImage *top;
    char unknown1E4[0xC];
    MpegDecodedImage *bottom;
} MpegPictureDecodeState;

extern void _sceMpegError(MpegPictureDecodeState *, const char *);
extern const char D_0089D7C8[];
extern const char D_0089D7E8[];
extern int _sceMpegPictureData0(MpegPictureDecodeState *);

int _decPicture(MpegPictureDecodeState *state)
{
    MpegDecodedImage *image;
    int result;

    if (state->pictureStructure == 3 && state->pendingField)
    {
        _sceMpegError(state, D_0089D7C8);
        state->pendingField = 0;
    }
    switch (state->pictureStructure)
    {
    case 3:
        image = state->frame;
        break;
    case 1:
        image = state->top;
        break;
    case 2:
        image = state->bottom;
        break;
    default:
        image = state->frame;
        _sceMpegError(state, D_0089D7E8);
        break;
    }
    result = _sceMpegPictureData0(state);
    if (result)
        image->valid = 1;
    return result;
}
