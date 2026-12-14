#include <rwcore.h>

enum { dmaBufferAlignment = 128 };

typedef void (*rwDMAYieldCallback)(RwBool blocked, RwUInt32 freeSpace);

extern void _rwDMAUnhook(void);
extern RwUInt128 *rwDMAVIFGate;
extern rwDMAYieldCallback rwDMAHYieldFunc;
extern RwUInt8 rwDMAMinVsyncCnt;
extern RwUInt16 rwDMAPURefSize;
extern RwUInt128 *rwDMAbuf;
extern RwUInt32 rwDMAbufSize;

void _rwDMAYieldCallbackSet(rwDMAYieldCallback callback)
{
    rwDMAHYieldFunc = callback;
}

void _rwDMAMinVsyncCntSet(RwUInt8 minCnt)
{
    rwDMAMinVsyncCnt = minCnt;
}

void _rwDMADmaClose(void)
{
    _rwDMAUnhook();
    rwDMAVIFGate = NULL;
    // The SDK clears the size when it allocates the buffer itself (0x0034F740).
    if (!rwDMAbufSize)
        RwFree(rwDMAbuf);

    rwDMAbuf = NULL;
    rwDMAbufSize = 0;
    rwDMAHYieldFunc = NULL;
    rwDMAMinVsyncCnt = 0;
}

RwBool _rwDMAPreAlloc(RwUInt32 size, RwUInt16 refSize, RwUInt128 *optBuf)
{
    if (!refSize)
        refSize = rwDMAPURefSize;
    if (rwDMAVIFGate)
        return FALSE;
    if (optBuf)
    {
        if ((RwUInt32)optBuf & (dmaBufferAlignment - 1))
            return FALSE;
        rwDMAbuf = optBuf;
    }
    rwDMAbufSize = size;
    rwDMAPURefSize = refSize;
    return TRUE;
}
