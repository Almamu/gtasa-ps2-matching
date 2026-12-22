#include <sifrpc.h>
#include <eekernel.h>
#include <sdrcmd.h>
#include <stdarg.h>

typedef struct SoundSifDma
{
    void *data;
    unsigned int address;
    unsigned int size;
    unsigned int mode;
} SoundSifDma;

/* TODO(#1464): libsdr's sdr_main.o has these as statics (sceSdTransToIOP's transData, sbuff and sceSd_gCd), which
   gcc gives no symbol of their own in .bss: globals here, as reference_image.c's _sprtagdata */
SoundSifDma D_0089D900 __attribute__((aligned(64)));

unsigned int sceSifSetDma(SoundSifDma *transfer, int count);
int sceSifDmaStat(unsigned int transfer);

int sceSdTransToIOP(void *source, unsigned int address, unsigned int size, unsigned int blocking)
{
    unsigned int transfer;

    if (blocking == 0)
        return -1;

    D_0089D900.data = source;
    D_0089D900.address = address;
    D_0089D900.size = size;
    D_0089D900.mode = 0;
    transfer = sceSifSetDma(&D_0089D900, 1);
    if (transfer == 0)
        return -1;

    if (blocking == 1)
    {
        while (sceSifDmaStat(transfer) >= 0)
        {
        }
    }

    return 0;
}

sceSifClientData D_0089D980 __attribute__((aligned(64)));
static sceSifEndFunc sceSdEndFunc = 0;
static void *sceSdEndGp = 0;
static char __ps2_libinfo__[16] = "PsIIlibsdr  3000";
int func_0053E588(const char *format, ...);

static const char soundBindError[] = "sceSdRemoteInit() RPC bind error!\n";

int sceSdRemoteInit(void)
{
    const unsigned int soundServer = 0x80000701;
    int delay;

    sceSifInitRpc(0);
    for (;;)
    {
        if (sceSifBindRpc(&D_0089D980, soundServer, 0) < 0)
        {
            func_0053E588(soundBindError);
            return -1;
        }

        delay = 10000;
        while (delay--)
        {
        }

        if (D_0089D980.serve)
            break;
    }

    sceSdEndFunc = 0;
    sceSdEndGp = 0;
    FlushCache(0);
    return 0;
}

sceSifEndFunc sceSdCallBack(sceSifEndFunc callback)
{
    sceSifEndFunc previous = sceSdEndFunc;

    sceSdEndFunc = callback;
    sceSdEndGp = GetGp(); /* TODO(#945): Replace the SDK inline-assembly GP read. */
    return previous;
}

typedef struct SoundBatchEntry
{
    unsigned short command;
    unsigned short entry;
    unsigned int value;
} SoundBatchEntry;

unsigned int D_0089D940[16] __attribute__((aligned(64)));

/* the IOP's interrupt callbacks (libsdr's sdr_cb.o) */
unsigned int _sce_sdr_transIntr0Hdr = 0, _sce_sdr_transIntr1Hdr = 0, _sce_sdr_spu2IntrHdr = 0;
unsigned int _sce_sdr_transIntr0Arg = 0, _sce_sdr_transIntr1Arg = 0, _sce_sdr_spu2IntrArg = 0;
void *_sce_sdr_transIntr0Gp = 0, *_sce_sdr_transIntr1Gp = 0, *_sce_sdr_spu2IntrGp = 0;
/* a word after them that nothing refers to, -1 (name unknown) */
int D_0089CCBC = -1;

/* TODO(#945): Replace the SDK inline-assembly GP reads and switches used by the RPC callbacks. */
int sceSdRemote(int blocking, ...)
{
    int result;
    int previous;
    int mode;
    int i;
    unsigned int command;
    va_list arguments;
    sceSifEndFunc completion = 0;
    void *callerGp = 0;

    va_start(arguments, blocking);
    command = va_arg(arguments, int);
    D_0089D940[0] = (unsigned int)D_0089D940;
    for (i = 1; i <= 6; ++i)
        D_0089D940[i] = va_arg(arguments, int);

    mode = 0;
    if (!blocking)
    {
        mode = SIF_RPCM_NOWAIT;
        completion = sceSdEndFunc;
    }

    previous = 0;
    if (command == rSdSetTransIntrHandler)
    {
        if (D_0089D940[1] == 0)
        {
            previous = _sce_sdr_transIntr0Hdr;
            _sce_sdr_transIntr0Hdr = D_0089D940[2];
            _sce_sdr_transIntr0Arg = D_0089D940[3];
            _sce_sdr_transIntr0Gp = GetGp();
        }
        else
        {
            previous = _sce_sdr_transIntr1Hdr;
            _sce_sdr_transIntr1Hdr = D_0089D940[2];
            _sce_sdr_transIntr1Arg = D_0089D940[3];
            _sce_sdr_transIntr1Gp = GetGp();
        }
    }
    else if (command == rSdSetSpu2IntrHandler)
    {
        previous = _sce_sdr_spu2IntrHdr;
        _sce_sdr_spu2IntrHdr = D_0089D940[1];
        _sce_sdr_spu2IntrArg = D_0089D940[2];
        _sce_sdr_spu2IntrGp = GetGp();
    }

    result = 0;
    if (command == rSdSetEffectAttr || command == rSdSetEffectMode || command == rSdSetEffectModeParams)
    {
        if (completion)
            callerGp = SetGp(sceSdEndGp);
        sceSifCallRpc(&D_0089D980, command | D_0089D940[1], mode,
                      (void *)D_0089D940[2], 64, D_0089D940, 64, completion, (void *)D_0089D940[0]);
        if (completion)
            SetGp(callerGp);
        result = D_0089D940[0];
    }
    else if (command == rSdGetEffectAttr)
    {
        if (completion)
            callerGp = SetGp(sceSdEndGp);
        sceSifCallRpc(&D_0089D980, command | D_0089D940[1], mode,
                      D_0089D940, 64, (void *)D_0089D940[2], 64, completion, (void *)D_0089D940[2]);
        if (completion)
            SetGp(callerGp);
    }
    else if (command == rSdProcBatch2 || command == rSdProcBatchEx2)
    {
        SoundBatchEntry *batch = (SoundBatchEntry *)D_0089D940[1];
        void *reply;
        int replySize;

        batch[0].entry = D_0089D940[2];
        if (command == rSdProcBatchEx2)
            batch[0].value = D_0089D940[5];

        reply = (void *)D_0089D940[3];
        replySize = D_0089D940[4];
        if (!reply)
        {
            reply = &result;
            replySize = sizeof(result);
        }
        if (completion)
            callerGp = SetGp(sceSdEndGp);
        sceSifCallRpc(&D_0089D980, command, mode, (void *)D_0089D940[1],
                      sizeof(*batch) * (D_0089D940[2] + 1), reply, replySize, completion, D_0089D940);
        if (completion)
            SetGp(callerGp);
        if (D_0089D940[3])
            result = *(int *)D_0089D940[3];
    }
    else if (command >= rSdUserCommandMin && command <= rSdUserCommandMax)
    {
        if (completion)
            callerGp = SetGp(sceSdEndGp);
        sceSifCallRpc(&D_0089D980, command, mode, (void *)D_0089D940[1], D_0089D940[2],
                      D_0089D940, 16, completion, D_0089D940);
        if (completion)
            SetGp(callerGp);
        result = D_0089D940[0];
    }
    else
    {
        if (completion)
            callerGp = SetGp(sceSdEndGp);
        sceSifCallRpc(&D_0089D980, command, mode, D_0089D940, 64,
                      D_0089D940, 16, completion, D_0089D940);
        if (completion)
            SetGp(callerGp);
        result = D_0089D940[0];
    }

    va_end(arguments);
    if (command == rSdSetTransIntrHandler || command == rSdSetSpu2IntrHandler)
        result = previous;
    return result;
}
