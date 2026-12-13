#include <sifrpc.h>
#include <eekernel.h>

typedef struct SoundSifDma
{
    void *data;
    unsigned int address;
    unsigned int size;
    unsigned int mode;
} SoundSifDma;

extern SoundSifDma D_0089D900;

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

extern sceSifClientData D_0089D980;
extern sceSifEndFunc D_0089CC80;
extern void *D_0089CC84;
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

    D_0089CC80 = 0;
    D_0089CC84 = 0;
    FlushCache(0);
    return 0;
}

sceSifEndFunc sceSdCallBack(sceSifEndFunc callback)
{
    sceSifEndFunc previous = D_0089CC80;

    D_0089CC80 = callback;
    D_0089CC84 = GetGp(); /* TODO(#945): Replace the SDK inline-assembly GP read. */
    return previous;
}
