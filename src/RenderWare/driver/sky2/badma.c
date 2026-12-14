#include <rwcore.h>
#include <eetypes.h>
#include <eekernel.h>
#include <libdma.h>

enum { dmaBufferAlignment = 128 };

typedef void (*rwDMAYieldCallback)(RwBool blocked, RwUInt32 freeSpace);

extern void _rwDMAUnhook(void);
extern RwUInt128 *rwDMAVIFGate;
extern rwDMAYieldCallback rwDMAHYieldFunc;
extern RwUInt8 rwDMAMinVsyncCnt;
extern RwUInt16 rwDMAPURefSize;
extern RwUInt128 *rwDMAbuf;
extern RwUInt32 rwDMAbufSize;

extern RwUInt8 rwDMAOwnVSYNC;
extern RwUInt8 rwDMAOwnVIF1;
extern RwUInt8 rwDMAOwnGIF;
extern RwInt32 rwVSYNCHandlerHid;
extern RwInt32 rwDMAHandlerVIF1Hid;
extern RwInt32 rwDMAHandlerGIFHid;

extern RwUInt8 rwDMAWaited;
extern volatile RwUInt8 rwDMADispatching;
extern volatile RwUInt8 _rwDMAFlipPending;
extern RwUInt128 *rwDMADispatchPtr;
extern RwUInt128 *rwDMADispatchEnd;
extern RwUInt8 rwDMACurrentBuf;
extern RwUInt128 *rwDMADmaBufs[2];
extern RwUInt128 *rwDMABufCtrlPtr;
// The SDK names this queue allocator hook _rwDMAForceBufferSwap (0x0034FB64).
extern void func_0034DD70(void);
extern RwInt32 rwDMAHandler(RwInt32);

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

// Inferred name. _rwDMAUnhook calls this after draining the queue (0x0034F6C4).
void SkyDMARemoveHandlers(void)
{
    if (rwDMAOwnGIF)
    {
        DisableDmac(SCE_DMA_GIF);
        rwDMAOwnGIF = FALSE;
    }
    if (rwDMAOwnVIF1)
    {
        DisableDmac(SCE_DMA_VIF1);
        rwDMAOwnVIF1 = FALSE;
    }
    if (rwDMAOwnVSYNC)
    {
        DisableIntc(INTC_VBLANK_S);
        rwDMAOwnVSYNC = FALSE;
    }

    RemoveDmacHandler(SCE_DMA_GIF, rwDMAHandlerGIFHid);
    rwDMAHandlerGIFHid = -1;
    RemoveDmacHandler(SCE_DMA_VIF1, rwDMAHandlerVIF1Hid);
    rwDMAHandlerVIF1Hid = -1;
    RemoveIntcHandler(INTC_VBLANK_S, rwVSYNCHandlerHid);
    rwVSYNCHandlerHid = -1;
}

// Sample the interrupt-driven dispatch and flip state together.
#define DMA_CAN_DISPATCH() (!rwDMADispatching && !_rwDMAFlipPending)

void _rwDMAWaitQueue(void)
{
    if (!rwDMAWaited)
        return;

    rwDMAWaited = FALSE;
    // The interrupt handler can change dispatching during the flip-pending check (0x0034FB18–0x0034FB34).
    if (DMA_CAN_DISPATCH() && !rwDMADispatching && rwDMADispatchPtr == rwDMADispatchEnd)
    {
        if (rwDMADmaBufs[rwDMACurrentBuf] != rwDMABufCtrlPtr)
            func_0034DD70();
        return;
    }

    if (rwDMADispatchPtr != rwDMADispatchEnd && DMA_CAN_DISPATCH() && !rwDMADispatching)
        rwDMAHandler(-1);
    if (rwDMADmaBufs[rwDMACurrentBuf] != rwDMABufCtrlPtr)
        func_0034DD70();
}
