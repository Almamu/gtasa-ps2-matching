typedef struct MpegSequenceState
{
    char decoder[0x154];
    int matrixCoefficients;
    int displayHorizontalSize;
    int displayVerticalSize;
} MpegSequenceState;

unsigned int _sceMpegNextBit(MpegSequenceState *state, int bits);

void _sequenceDisplayExtension(MpegSequenceState *state)
{
    _sceMpegNextBit(state, 3); /* video_format */
    if (_sceMpegNextBit(state, 1)) /* colour_description */
    {
        _sceMpegNextBit(state, 8); /* colour_primaries */
        _sceMpegNextBit(state, 8); /* transfer_characteristics */
        state->matrixCoefficients = _sceMpegNextBit(state, 8);
    }

    state->displayHorizontalSize = _sceMpegNextBit(state, 14);
    _sceMpegNextBit(state, 1); /* marker_bit */
    state->displayVerticalSize = _sceMpegNextBit(state, 14);
}
