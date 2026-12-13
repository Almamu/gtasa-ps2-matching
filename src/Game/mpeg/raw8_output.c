#include <libmpeg.h>

typedef struct MpegRaw8Image
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
} MpegRaw8Image;

typedef struct MpegRaw8State
{
    char decoder[0xEC];
    unsigned char *output;
    int outputWidth;
    int outputHeight;
    int outputMacroblocks;
    char unknown0FC[0x88];
    int pictureStructure;
} MpegRaw8State;

int func_005459B0(void);

void _cpr8(MpegRaw8State *state, MpegRaw8Image *image)
{
    enum { MB_BYTES = 384, FIELD_MB_BYTES = 192, DMA_START = 0x100, DMA_TO_SPR = 1 };
    const unsigned int dmaAddressMask = 0x0FFFFFFF;
    int passes;
    unsigned int source = (unsigned int)image->pixels & dmaAddressMask;
    unsigned int output = (unsigned int)state->output & dmaAddressMask;
    int rowsPerTransfer;
    int outputStride;
    int quadwords;
    int pass;
    int row;

    if (state->pictureStructure == SCE_MPEG_FRAME || state->outputHeight == 0)
    {
        rowsPerTransfer = image->macroblockHeight * MB_BYTES;
        quadwords = rowsPerTransfer >> 4;
        if (state->outputHeight)
            outputStride = (state->outputHeight >> 4) * MB_BYTES;
        else
            outputStride = rowsPerTransfer;
        passes = 1;
    }
    else
    {
        outputStride = (state->outputHeight >> 4) * FIELD_MB_BYTES;
        rowsPerTransfer = (image->macroblockHeight >> 1) * MB_BYTES;
        passes = 2;
        quadwords = rowsPerTransfer >> 4;
    }

    for (pass = 0; pass < passes; ++pass)
    {
        unsigned int destination = output;
        for (row = 0; row < image->macroblockWidth; ++row)
        {
            unsigned int nextSource;
            unsigned int nextDestination;
            int interruptsWereEnabled = DIntr();
            *D9_SADR = 0;
            *D9_MADR = source;
            *D9_QWC = quadwords;
            *D9_CHCR = DMA_START | DMA_TO_SPR;
            if (interruptsWereEnabled)
                func_005459B0();

            nextSource = source + rowsPerTransfer;
            nextDestination = destination + outputStride;
            while (*D9_CHCR & DMA_START)
                ;

            interruptsWereEnabled = DIntr();
            *D8_SADR = 0;
            *D8_MADR = destination;
            *D8_QWC = quadwords;
            *D8_CHCR = DMA_START;
            if (interruptsWereEnabled)
                func_005459B0();

            while (*D8_CHCR & DMA_START)
                ;
            while (*D8_QWC)
                ;
            destination = nextDestination;
            source = nextSource;
        }
        output += state->outputMacroblocks * FIELD_MB_BYTES;
    }
}
