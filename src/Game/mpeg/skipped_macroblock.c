typedef struct {
    char data[0x13C];
    int skipped;
} MpegMacroblock;

typedef struct {
    char decoder[0x160];
    int pictureType;
    char unknown164[0x20];
    int pictureStructure;
    char unknown188[0x38];
    int skippedMacroblock;
    char unknown1C4[0x3DC];
    MpegMacroblock blocks[2];
    int currentMacroblock;
} MpegMacroblockState;

extern void _sceMpegError(MpegMacroblockState *, const char *);

int _skipMB0(MpegMacroblockState *state, int motion[2][2][2], int *motionType,
             int fieldSelect[2], int *flags)
{
    int accepted = 1;

    state->blocks[state->currentMacroblock].skipped = 1;
    state->skippedMacroblock = 1;
    if (state->pictureType == 2)
    {
        motion[0][0][0] = motion[0][0][1] = motion[1][0][0] = motion[1][0][1] = 0;
    }
    if (state->pictureStructure == 3)
    {
        *motionType = 2;
    }
    else
    {
        *motionType = 1;
        fieldSelect[0] = fieldSelect[1] = state->pictureStructure == 2;
    }
    if (state->pictureType == 1)
    {
        _sceMpegError(state, "skiped macroblock in I picure is not allowed");
        accepted = 0;
    }
    *flags &= ~1;
    return accepted;
}
