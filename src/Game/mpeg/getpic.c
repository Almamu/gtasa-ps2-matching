#include <libmpeg.h>

typedef struct {
    int endOfStream;
    char unknown04[0xA4];
    int decodeI, decodeP, decodeB;
    int countI, countP, countB;
    char unknownC0[0x28];
    int requestedPictureStructure;
    int outputStride;
    char unknownF0[0x94];
    int pictureStructure;
    char unknown188[0x6AC];
    int pictureReady;
    char unknown838[0x20];
    int isMpeg2;
    char unknown85C[0x1C];
    int abortPicture;
} MpegPictureState;

extern void _sceMpegError1(MpegPictureState *, const char *, int);
extern int func_0053E588(const char *, ...);
extern int _sceMpegNextHeader(MpegPictureState *);
extern int _sceMpegFlush(sceMpeg *);
extern int _decodeOrSkip(sceMpeg *, int, int);

int _getpic(sceMpeg *mpeg)
{
    MpegPictureState *state = mpeg->sys;
    int result = 0;
    int type = 1;

    state->endOfStream = 0;
    if (state->outputStride & 63)
    {
        _sceMpegError1(state, "image buffer needs to be aligned to 64byte boundary(0x%08x)", state->outputStride);
        return -1;
    }
    if (state->abortPicture)
    {
        func_0053E588("Need to re-setup libipu since sceMpegGetPicture was aborted\n");
        return -1;
    }
    state->pictureReady = 0;
    do
    {
        if (result != -1)
        {
            do {
                type = _sceMpegNextHeader(state);
                if (type < 0)
                    return -1;
            } while (type && state->pictureStructure != state->requestedPictureStructure && state->isMpeg2);
        }
        switch (type)
        {
        case 0:
            _sceMpegFlush(mpeg);
            state->endOfStream = 1;
            break;
        case 1:
            state->countI = state->countP = state->countB = 0;
            result = _decodeOrSkip(mpeg, 0, state->decodeI);
            ++state->countI;
            break;
        case 2:
            result = _decodeOrSkip(mpeg, state->countP, state->decodeP);
            ++state->countP;
            break;
        case 3:
        case 4:
            result = _decodeOrSkip(mpeg, state->countB, state->decodeB);
            ++state->countB;
            break;
        }
        if (state->abortPicture)
        {
            func_0053E588("sceMpegGetPicture is aborted\n");
            return -1;
        }
        if (state->pictureReady)
            return 1;
    } while (!state->endOfStream);
    return 1;
}
