typedef struct MotionCompensationArgs
{
    unsigned char data[28];
} MotionCompensationArgs;

typedef void (*MotionCompensationCallback)(MotionCompensationArgs *);

typedef struct MotionCompensationBuffer
{
    void *base;
    void *dmaAddress;
    unsigned char unknown08[0x20];
    MotionCompensationCallback luma[4];
    MotionCompensationCallback chroma[4];
    MotionCompensationArgs lumaArgs[4];
    MotionCompensationArgs chromaArgs[4];
    void *destination;
    int predictionCount;
    int intraMacroblock;
    unsigned char unknown134[4];
    int hasPrediction;
    int skipMacroblock;
} MotionCompensationBuffer;

typedef struct MotionCompensationState
{
    unsigned char decoder[0x5A0];
    MotionCompensationBuffer buffers[2];
    unsigned char unknown820[0x10];
    void *workBuffer;
} MotionCompensationState;

void _sceMpegError(MotionCompensationState *state, const char *message);
void func_00891298(void *destination, void *source);
void func_008911A8(void *destination, void *source, void *prediction);
extern const char D_0089D3B0[];

void func_0088F788(MotionCompensationState *state, int index)
{
    int prediction;
    if (state->buffers[index].hasPrediction)
    {
        for (prediction = 0; prediction < state->buffers[index].predictionCount; ++prediction)
        {
            state->buffers[index].luma[prediction](&state->buffers[index].lumaArgs[prediction]);
            state->buffers[index].chroma[prediction](&state->buffers[index].chromaArgs[prediction]);
        }
    }

    if (state->buffers[index].intraMacroblock && state->buffers[index].skipMacroblock)
        _sceMpegError(state, D_0089D3B0);

    if (state->buffers[index].intraMacroblock)
        func_00891298(state->buffers[index].destination, state->buffers[index].dmaAddress);
    else if (state->buffers[index].skipMacroblock)
        func_00891298(state->buffers[index].destination, state->workBuffer);
    else
        func_008911A8(state->buffers[index].destination, state->workBuffer, state->buffers[index].dmaAddress);
}
