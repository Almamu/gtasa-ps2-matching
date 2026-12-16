#include <libmpeg.h>

/* Display duration in fields, indexed by picture flags at bits 5–8. */
const unsigned int _showCount[16] = {
    2, 0, 2, 0,
    2, 3, 2, 3,
    0, 0, 0, 0,
    2, 4, 0, 6,
};

typedef struct MpegFrameOutputState {
    char decoder[4];
    int referenceCount;
    int decodedPicture;
    char unknown0C[0xB4];
    int firstFrame;
    char unknownC4[0x44];
    int referenceStatus;
    char unknown10C[0x1C];
    int lastReferenceFrame;
    int unknown12C;
    int missingSecondField;
    char unknown134[0x2C];
    int pictureType;
    char unknown164[0x20];
    int pictureStructure;
    char unknown188[0x40];
    void *forwardFrame;
    void *pendingFrame;
    char unknown1D0[4];
    void *bidirectionalFrame;
    void *forwardField;
    void *pendingTopField;
    char unknown1E0[4];
    void *bidirectionalField;
    void *oppositeForwardField;
    void *pendingBottomField;
    char unknown1F0[4];
    void *oppositeBidirectionalField;
} MpegFrameOutputState;

extern void _dispRefImage(MpegFrameOutputState *, void *, int);
extern void _dispRefImageField(MpegFrameOutputState *, void *, void *, int);

void _sceMpegOutputFrame(MpegFrameOutputState *state, int frame, int display)
{
    if (display)
    {
        if (state->pictureStructure == 3)
        {
            void *image = state->pictureType == 3 ? state->bidirectionalFrame : state->forwardFrame;
            _dispRefImage(state, image, frame - 1);
        }
        else
        {
            void *first;
            void *second;

            if (state->pictureType == 3)
            {
                first = state->bidirectionalField;
                second = state->oppositeBidirectionalField;
            }
            else
            {
                first = state->forwardField;
                second = state->oppositeForwardField;
            }
            _dispRefImageField(state, first, second, frame - 1);
        }
    }
    if (state->referenceStatus == 1)
        state->referenceStatus = 2;
}

extern void _sceMpegError(MpegFrameOutputState *, const char *);
extern const char D_0089D858[];

int _sceMpegFlush(sceMpeg *mpeg)
{
    MpegFrameOutputState *state = mpeg->sys;
    int result = 0;
    if (state->referenceCount)
    {
        if (state->decodedPicture)
        {
            int frame = state->lastReferenceFrame;
            if (state->missingSecondField)
                _sceMpegError(state, D_0089D858);
            else if (state->pictureStructure == 3)
                _dispRefImage(state, state->pendingFrame, frame - 1);
            else
                _dispRefImageField(state, state->pendingTopField, state->pendingBottomField, frame - 1);
            state->missingSecondField = 0;
            mpeg->frameCount = state->lastReferenceFrame - state->firstFrame;
            state->referenceCount = 0;
            result = 1;
        }
    }
    return result;
}
