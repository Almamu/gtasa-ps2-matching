typedef struct MpegSequenceState
{
    char decoder[0x154];
    int matrixCoefficients;
    int displayHorizontalSize;
    int displayVerticalSize;
} MpegSequenceState;

unsigned int func_00890E98(MpegSequenceState *state, int bits);

void _sequenceDisplayExtension(MpegSequenceState *state)
{
    func_00890E98(state, 3); /* video_format */
    if (func_00890E98(state, 1)) /* colour_description */
    {
        func_00890E98(state, 8); /* colour_primaries */
        func_00890E98(state, 8); /* transfer_characteristics */
        state->matrixCoefficients = func_00890E98(state, 8);
    }

    state->displayHorizontalSize = func_00890E98(state, 14);
    func_00890E98(state, 1); /* marker_bit */
    state->displayVerticalSize = func_00890E98(state, 14);
}
