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

// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver disables interrupts inline. Its loop
// is one asm block, not the header's C do-while: the loop head isn't aligned (0x0034F9FC), a nop sits between the
// and and the bnez (0x0034FA0C) and the branch's delay slot is an explicit nop, none of which ee-gcc emits, and only
// the Status mask (0x00010000) is a compiler operand, loaded ahead of it (0x0034F9F4)
#undef DI
#undef EI
#define EI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile("ei");                                                                                        \
    } while (0)
#define DI()                                                                                                           \
    {                                                                                                                  \
        u_int stat;                                                                                                    \
        __asm__ volatile(".set push\n\t.set noreorder\n"                                                               \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 %0, $12\n\tand %0, %0, %1\n\tnop\n\tbnez %0, 1b\n\tnop\n"          \
                         ".set pop"                                                                                    \
                         : "=&r"(stat)                                                                                 \
                         : "r"(0x00010000));                                                                           \
    }

// A dispatch still running whose last packet ends with a 0x4F tag byte is restarted from here.
// Near-miss: everything but the loop's register, which is $v1 in the game and $a0 here
RwBool func_0034F9F0(void)
{
    DI();
    if (rwDMADispatching && ((RwUInt8 *)rwDMADispatchPtr)[-8] == 0x4F)
    {
        rwDMADispatching = FALSE;
        rwDMAHandler(-1);
        EI();
        return TRUE;
    }
    EI();
    return FALSE;
}

extern void **D_0066C2F4;
extern RwUInt16 D_0066C2F8;
extern RwUInt16 D_0066C2FA;
extern void func_0034D8F8(void);

// The SDK's packet reference queue: rwDMAPURefSize slots; when it fills up, half of it is flushed by func_0034D8F8.
// Near-miss: the game reads rwDMAPURefSize once and keeps it (and a zero-extended copy) across the stores to the
// queue's head (0x0034FA8C-0x0034FADC); here it's read again after them
void func_0034FA68(void *ref)
{
    D_0066C2F4[D_0066C2FA++] = ref;
    if (D_0066C2FA == rwDMAPURefSize)
        D_0066C2FA = 0;

    if (D_0066C2F8 == D_0066C2FA)
    {
        RwUInt16 saved = D_0066C2FA;
        RwUInt16 newest;

        D_0066C2FA = D_0066C2F8 + rwDMAPURefSize / 2;
        if (D_0066C2FA >= rwDMAPURefSize)
            D_0066C2FA -= rwDMAPURefSize;
        newest = D_0066C2FA;
        func_0034D8F8();
        D_0066C2F8 = newest;
        D_0066C2FA = saved;
    }
}

extern RwUInt32 D_0066C2B0;
extern RwUInt32 D_0066C2B8;
extern RwUInt32 D_0066C2C0;
extern RwUInt32 D_0066C2C4;

#define D1_CHCR ((volatile RwUInt32 *)0x1000D000)
#define D_PCR ((volatile RwUInt32 *)0x1000E020)

// Takes size bytes off the top of the DMA buffer, swapping buffers while it's too full. Before each try it can stop
// a running VIF1 transfer: CPCOND0 is pointed at VIF1 and the wait spins on bc0f (0x0034FC28-0x0034FC4C), which ee-gcc
// has no way to emit, so that part is an asm block (spimdisasm flags the function as handwritten). The retry is a
// goto: nothing is hoisted out of it, as a loop would have (0x0034FC00)
RwUInt32 func_0034FBE8(RwUInt32 size, RwBool waitVIF1)
{
    RwUInt32 align;
    RwUInt32 top;

retry:
    if (waitVIF1 && (*D1_CHCR & 0x100))
    {
        *D_PCR = 0x100;
        __asm__ volatile(".set push\n\t.set noreorder\n"
                         "sync\n\tsync.p\n"
                         "1:\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tbc0f 1b\n\tnop\n\tnop\n"
                         ".set pop");
    }

    align = 0x7F;
    if (size <= align)
        align = 0x3F;
    size = (size + align) & ~align;
    top = (D_0066C2C0 & ~align) - size;
    if (top > D_0066C2C4)
    {
        D_0066C2B8 = D_0066C2C0;
        D_0066C2C0 = top;
        return top;
    }
    if (D_0066C2B0 < size + 0xC0)
        return 0;
    func_0034DD70();
    goto retry;
}
