// The CD image streaming layer's EE side (0x3000A0-0x3002B8, between CHeli's and CGangInfo's code). On the PS2 the
// reads are the IOP's: CDSTREAM.IRX reads the disc, and each call here is one SIF RPC to it, with its arguments in a
// 16-byte send buffer and its result in the first word of a 16-byte receive buffer. PC's Win32 reader thread,
// semaphores and image handles aren't the PS2's.
#include "CdStream.h"

// libkernl's (the SDK's sifrpc.h)
struct sceSifRpcData
{
    void *paddr;
    unsigned int pid;
    int tid;
    unsigned int mode;
};

typedef void (*sceSifEndFunc)(void *);

struct sceSifClientData
{
    sceSifRpcData rpcd;
    unsigned int command;
    void *buff;
    void *cbuff;
    sceSifEndFunc func;
    void *para;
    struct _sif_serve_data *serve;
};

extern "C" void sceSifInitRpc(unsigned int mode);
extern "C" int sceSifBindRpc(sceSifClientData *bd, unsigned int request, unsigned int mode);
extern "C" int sceSifCallRpc(sceSifClientData *bd, unsigned int fno, unsigned int mode, void *send, int ssize,
                             void *receive, int rsize, sceSifEndFunc end_function, void *end_param);

// CDSTREAM.IRX's RPC server and its functions' numbers. Names invented
#define CDSTREAM_RPC_SERVER 0x65686577
#define CDSTREAM_RPC_INIT 0
#define CDSTREAM_RPC_READ 1
#define CDSTREAM_RPC_GETSTATUS 2
#define CDSTREAM_RPC_SYNC 3
#define CDSTREAM_RPC_GETLASTPOSN 4

// Names invented (0x81B2C0, 0x81B300, 0x81B340). Not static: the buffers are 64-byte aligned (the SIF DMA's), which
// leaves gaps after each that a placed static has to fill, so the asm defines them for now
sceSifClientData cdClient;
unsigned int cdSendBuffer[4] __attribute__((aligned(64)));
int cdReceiveBuffer[4] __attribute__((aligned(64)));


// 0x3000A0
void CdStreamInit(int numChannels)
{
    sceSifInitRpc(0);

    do
        sceSifBindRpc(&cdClient, CDSTREAM_RPC_SERVER, 0);
    while (cdClient.serve == NULL);

    cdSendBuffer[0] = numChannels;
    sceSifCallRpc(&cdClient, CDSTREAM_RPC_INIT, 0, cdSendBuffer, sizeof(cdSendBuffer), NULL, 0, NULL, NULL);
}

// 0x300130
void CdStreamShutdown()
{
}

// 0x300140: 1 when the read is queued, 0 when the channel is still busy
int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    cdSendBuffer[0] = cid;
    cdSendBuffer[1] = (unsigned int)pBuffer;
    cdSendBuffer[2] = posn;
    cdSendBuffer[3] = size;
    sceSifCallRpc(&cdClient, CDSTREAM_RPC_READ, 0, cdSendBuffer, sizeof(cdSendBuffer), cdReceiveBuffer,
                  sizeof(cdReceiveBuffer), NULL, NULL);
    return cdReceiveBuffer[0];
}

// 0x3001B0
int CdStreamGetStatus(int cid)
{
    cdSendBuffer[0] = cid;
    sceSifCallRpc(&cdClient, CDSTREAM_RPC_GETSTATUS, 0, cdSendBuffer, sizeof(cdSendBuffer), cdReceiveBuffer,
                  sizeof(cdReceiveBuffer), NULL, NULL);
    return cdReceiveBuffer[0];
}

// 0x300210
int CdStreamGetLastPosn()
{
    sceSifCallRpc(&cdClient, CDSTREAM_RPC_GETLASTPOSN, 0, NULL, 0, cdReceiveBuffer, sizeof(cdReceiveBuffer), NULL,
                  NULL);
    return cdReceiveBuffer[0];
}

// 0x300260
int CdStreamSync(int cid)
{
    cdSendBuffer[0] = cid;
    sceSifCallRpc(&cdClient, CDSTREAM_RPC_SYNC, 0, cdSendBuffer, sizeof(cdSendBuffer), cdReceiveBuffer,
                  sizeof(cdReceiveBuffer), NULL, NULL);
    return cdReceiveBuffer[0];
}
