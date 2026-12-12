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
extern unsigned int func_00890E98(MpegGopState *state, int count);

void _groupOfPicturesHeader(MpegGopState *state)
{
    state->gopReset = 0;
    state->foundGop = 1;
    state->firstGopFrame = state->decodedFrames + 1;
    func_00890E98(state, 1);
    func_00890E98(state, 5);
    func_00890E98(state, 6);
    func_00890E98(state, 1);
    func_00890E98(state, 6);
    func_00890E98(state, 6);
    state->closedGop = func_00890E98(state, 1);
    state->brokenLink = func_00890E98(state, 1);
    _extensionAndUserData(state);
}
