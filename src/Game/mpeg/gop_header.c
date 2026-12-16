typedef struct MpegGopState {
    char unknown0[0xFC];
    int gopReset;
    char unknown100[0xB4];
    int closedGop;
    int brokenLink;
    char unknown1BC[0x6A0];
    int firstGopFrame;
    int decodedFrames;
    int foundGop;
} MpegGopState;

extern void _extensionAndUserData(MpegGopState *state);
extern unsigned int _sceMpegNextBit(MpegGopState *state, int count);

void _groupOfPicturesHeader(MpegGopState *state)
{
    state->gopReset = 0;
    state->foundGop = 1;
    state->firstGopFrame = state->decodedFrames + 1;
    _sceMpegNextBit(state, 1);
    _sceMpegNextBit(state, 5);
    _sceMpegNextBit(state, 6);
    _sceMpegNextBit(state, 1);
    _sceMpegNextBit(state, 6);
    _sceMpegNextBit(state, 6);
    state->closedGop = _sceMpegNextBit(state, 1);
    state->brokenLink = _sceMpegNextBit(state, 1);
    _extensionAndUserData(state);
}
