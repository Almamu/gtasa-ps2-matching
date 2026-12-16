/* libmpeg.a's csc.o: the decoded picture's colour space conversion into the image the decoder is given */
#include <eekernel.h>
#include <libmpeg.h>

/* the colour space conversion's DMA progress, shared with its two channel handlers */
typedef struct MpegCscTransfer
{
    volatile int slice; /* the slices sent */
    int failed;
    int lastSlice;      /* the last slice's macroblocks */
    unsigned int output; /* where fromIPU writes the next slice */
    int slices;
} MpegCscTransfer;

typedef struct MpegCscInput
{
    unsigned int quadwords; /* left for toIPU to send */
    unsigned int input;
} MpegCscInput;

typedef struct MpegCscImage
{
    unsigned char *pixels;
    int width;
    int height;
    int macroblockWidth;
    int macroblockHeight;
} MpegCscImage;

typedef struct MpegCscState
{
    char decoder[0xEC];
    unsigned int imageBuffer; /* the caller's picture buffer, RGB32 here */
    char unknownF0[0x738];
    int refreshBits;
    unsigned int ipuCommand;
    char unknown830[0x38];
    sceMpeg *mpeg;
} MpegCscState;

int DIntr(void);
int func_005459B0(void);
int func_0053B5C0(int channel, int (*handler)(int, void *, void *), int next, void *data); /* AddDmacHandler2 */
int _sceMpegDispatchMpegCallback(sceMpeg *mpeg, sceMpegCbData *payload);
void _sceMpegError(MpegCscState *state, const char *message);

int _ch3dmaCSC(int channel, void *data, void *address);
int _ch4dma(int channel, void *data, void *address);

static const char cscHandlerError[] = "CSC handler error\n";

/* the colour space conversion of more macroblocks than one CSC command takes (1023): fromIPU's handler starts each
   slice after the first, the background callback run meanwhile */
void _doCSC2(MpegCscState *state, unsigned int output, int macroblocks)
{
    sceMpegCbData payload;
    MpegCscTransfer transfer;
    int handler;
    int interruptsWereEnabled;
    int qwc = 1023 << 6; /* a slice's RGB32 */

    transfer.slices = macroblocks / 1023 + 1;
    transfer.lastSlice = macroblocks;
    transfer.output = (output + 0xFFC00) & 0x0FFFFFFF;
    transfer.failed = 0;
    transfer.slice = 0;
    while (sceIpuIsBusy())
    {
    }

    handler = func_0053B5C0(3, _ch3dmaCSC, 0, &transfer);
    *D_STAT = D_STAT_CIS3_M;
    EnableDmac(3);

    interruptsWereEnabled = DIntr();
    *D3_MADR = output & 0x0FFFFFFF;
    *D3_QWC = qwc;
    *D3_CHCR = D_CHCR_STR_M;
    if (interruptsWereEnabled)
        func_005459B0();
    *IPU_CMD = SCE_IPU_CSC | 1023;

    payload.type = sceMpegCbBackground;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
    while (transfer.slice < transfer.slices)
    {
    }
    if (transfer.failed)
        _sceMpegError(state, cscHandlerError);
    while (sceIpuIsBusy())
    {
    }

    DisableDmac(3);
    RemoveDmacHandler(3, handler);
}

/* an IPU command started, and what it leaves of the bitstream bits the decoder holds */
static inline void startIpuCommand(MpegCscState *state, unsigned int command)
{
    *IPU_CMD = command;
    command &= IPU_CMD_CODE_M;
    state->ipuCommand = command;
    if (command == SCE_IPU_BDEC || command == SCE_IPU_VDEC || command == SCE_IPU_FDEC)
        state->refreshBits = 0;
    else
        state->refreshBits = 1;
}

/* the decoded picture's colour space conversion by one CSC command (up to 1023 macroblocks), the background callback
   run meanwhile */
static inline void _doCSC(MpegCscState *state, unsigned int output, int macroblocks)
{
    sceMpegCbData payload;
    int interruptsWereEnabled;
    int qwc = macroblocks << 6; /* RGB32: 64 quadwords a macroblock */

    while (sceIpuIsBusy())
    {
    }
    interruptsWereEnabled = DIntr();
    *D3_MADR = output & 0x0FFFFFFF;
    *D3_QWC = qwc;
    *D3_CHCR = D_CHCR_STR_M;
    if (interruptsWereEnabled)
        func_005459B0();
    startIpuCommand(state, SCE_IPU_CSC | macroblocks);

    payload.type = sceMpegCbBackground;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
    while ((*D3_CHCR >> 8) & 1)
    {
    }
    while (sceIpuIsBusy())
    {
    }
}

/* a decoded reference picture (RAW8) converted by the IPU into the caller's RGB32 buffer: toIPU sends it, 0xFFFF
   quadwords at a time by its handler when it's bigger; the decoder's DMA stopped around it */
void _sceMpegCscStoreRefImage(MpegCscState *state, MpegCscImage *image)
{
    sceMpegCbData payload;
    MpegCscInput input;
    int macroblocks = image->macroblockWidth * image->macroblockHeight;
    int handler;
    int interruptsWereEnabled;

    payload.type = sceMpegCbStopDMA;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
    if (*IPU_CTRL & IPU_CTRL_ECD_M)
        sceIpuReset();
    while (sceIpuIsBusy())
    {
    }
    startIpuCommand(state, SCE_IPU_BCLR);
    while (sceIpuIsBusy())
    {
    }
    FlushCache(0);

    input.input = (unsigned int)image->pixels & 0x0FFFFFFF;
    input.quadwords = macroblocks * 24;
    if (input.quadwords > 0xFFFF)
    {
        handler = func_0053B5C0(4, _ch4dma, 0, &input);
        *D_STAT = D_STAT_CIS4_M;
        EnableDmac(4);
        interruptsWereEnabled = DIntr();
        *D4_MADR = input.input;
        *D4_QWC = 0xFFFF;
        *D4_CHCR = D_CHCR_STR_M | 1;
        if (interruptsWereEnabled)
            func_005459B0();
        input.input = (input.input + 0xFFFF0) & 0x0FFFFFFF;
        input.quadwords -= 0xFFFF;
        if (macroblocks < 1024)
            _doCSC(state, state->imageBuffer, macroblocks);
        else
            _doCSC2(state, state->imageBuffer, macroblocks);
        DisableDmac(4);
        RemoveDmacHandler(4, handler);
    }
    else
    {
        interruptsWereEnabled = DIntr();
        *D4_MADR = (unsigned int)image->pixels & 0x0FFFFFFF;
        *D4_QWC = input.quadwords;
        *D4_CHCR = D_CHCR_STR_M | 1;
        if (interruptsWereEnabled)
            func_005459B0();
        input.quadwords = 0;
        if (macroblocks < 1024)
            _doCSC(state, state->imageBuffer, macroblocks);
        else
            _doCSC2(state, state->imageBuffer, macroblocks);
    }

    payload.type = sceMpegCbRestartDMA;
    _sceMpegDispatchMpegCallback(state->mpeg, &payload);
}

/* fromIPU's handler: the next 1023-macroblock slice converted, the last its remainder */
int _ch3dmaCSC(int channel, void *data, void *address)
{
    MpegCscTransfer *transfer = data;

    *D_STAT = D_STAT_CIS3_M;
    transfer->slice++;
    if (*D3_QWC != 0 || (*D3_CHCR & D_CHCR_STR_M))
    {
        transfer->failed = 1;
        ExitHandler();
        return 0;
    }
    if (transfer->slice < transfer->slices - 1)
    {
        *D3_MADR = transfer->output;
        *D3_QWC = 0xFFC0;
        *D3_CHCR = D_CHCR_STR_M;
        *IPU_CMD = SCE_IPU_CSC | 1023;
        transfer->output = (transfer->output + 0xFFC00) & 0x0FFFFFFF;
    }
    else if (transfer->slice == transfer->slices - 1)
    {
        transfer->lastSlice -= transfer->slice * 1023;
        *D3_MADR = transfer->output;
        *D3_QWC = transfer->lastSlice << 6;
        *D3_CHCR = D_CHCR_STR_M;
        *IPU_CMD = SCE_IPU_CSC | transfer->lastSlice;
    }
    ExitHandler();
    return 0;
}

/* toIPU's handler: the picture sent on to the IPU, 0xFFFF quadwords at a time */
int _ch4dma(int channel, void *data, void *address)
{
    MpegCscInput *input = data;

    *D_STAT = D_STAT_CIS4_M;
    if (input->quadwords == 0)
    {
        ExitHandler();
        return 1;
    }
    if (input->quadwords > 0xFFFF)
    {
        *D4_MADR = input->input;
        *D4_QWC = 0xFFFF;
        *D4_CHCR = D_CHCR_STR_M | 1;
        input->input = (input->input + 0xFFFF0) & 0x0FFFFFFF;
        input->quadwords -= 0xFFFF;
    }
    else
    {
        *D4_MADR = input->input;
        *D4_QWC = input->quadwords;
        *D4_CHCR = D_CHCR_STR_M | 1;
        input->quadwords = 0;
    }
    ExitHandler();
    return 0;
}
