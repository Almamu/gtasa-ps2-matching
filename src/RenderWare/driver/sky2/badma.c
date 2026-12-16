#include <rwcore.h>
#include <eetypes.h>
#include <eekernel.h>
#include <eeregs.h>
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
extern RwUInt32 *rwDMADispatchPtr;
extern RwUInt32 *rwDMADispatchEnd;
extern RwUInt8 rwDMACurrentBuf;
extern RwUInt32 *rwDMADmaBufs[2];
extern RwUInt32 *rwDMABufCtrlPtr;

/* The open packet: its write position in the scratchpad (0x0066C270), the qword its GIF tag goes in (0x0066C274), the
 * last DMA tag written (0x0066C278), the scratchpad half being filled (0x0066C28C) and where in main memory it's
 * copied to (0x0066C290). */
extern RwUInt128 *D_0066C270;
extern RwUInt128 *D_0066C274;
extern RwUInt128 *D_0066C278;
extern volatile RwUInt8 D_0066C27E;
extern RwUInt128 *D_0066C28C;
extern RwUInt128 *D_0066C290;
/* The control entry of the last packet closed, written once its copy out of the scratchpad is waited for. */
extern RwUInt128 *D_0066C294;
extern RwUInt128 *D_0066C298;
extern RwUInt32 D_0066C29C;
extern RwUInt32 *D_0066C2A0;
/* The current buffer: its size (0x0066C2B0), the bottom and top of the space left in it (0x0066C2C4 and 0x0066C2C0)
 * and the end of the current block of control entries (0x0066C2C8). */
extern RwUInt32 D_0066C2B0;
extern RwUInt32 D_0066C2B8;
extern RwUInt32 D_0066C2BC;
extern RwUInt32 D_0066C2C0;
extern RwUInt32 D_0066C2C4;
extern RwUInt32 *D_0066C2C8;
/* The open packet's start, GIF part, VIF direct tag and type (0x1101 VIF, 0x102 GIF, the top bit a DIRECT open). */
extern RwUInt128 *D_0066C2D0;
extern RwUInt128 *D_0066C2D4;
extern RwUInt32 D_0066C2D8;
extern RwUInt32 D_0066C2DC;
extern RwUInt8 D_0066C2F1;
extern void **D_0066C2F4;
extern RwUInt16 D_0066C2F8;
extern RwUInt16 D_0066C2FA;
extern RwUInt32 D_0066C2FC;
extern RwUInt128 D_00829D70;
extern RwUInt128 D_00829D80;
extern RwUInt128 D_00829D90;
extern RwUInt128 D_00829DA0;

extern RwInt32 rwDMAHandler(RwInt32);
extern RwInt32 func_0034D688(RwInt32);
extern void func_0034D8F8(void);
// The SDK names this queue allocator hook _rwDMAForceBufferSwap (0x0034FB64).
extern void func_0034DD70(void);
extern void func_0034DF88(void *addr, RwUInt32 cmd);
extern void func_0034E468(RwUInt32 a, RwUInt32 b);
extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);
extern void SkyDMARemoveHandlers(void);

// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver inlines DI's loop and EI
#undef DI
#undef EI
#define EI() __asm__ volatile("ei")
// TODO(#1424, #1488) DI() as one asm loop that reads Status into $v1 without telling the compiler: only the mask is an operand.
// The game's loop is never split from the code around it (no loop alignment in func_0034F9F0, 0x0034F9FC), the mask
// is set up by the compiler outside it (0x0034F9F4), Status is always in $v1 and the first value after the loop goes
// in $v1 too (0x0034E414, 0x0034FA18), which a declared output or clobber wouldn't allow. func_0034DD70's loops read
// Status into $v0 (0x0034DE90) instead, so this isn't the whole story.
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile(".set push\n\t.set noreorder\n"                                                               \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 $3, $12\n\tand $3, $3, %0\n\tnop\n\tbnez $3, 1b\n\tnop\n"          \
                         ".set pop"                                                                                    \
                         :                                                                                             \
                         : "r"(0x00010000));                                                                           \
    } while (0)

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

/* Waits for the copy out of the scratchpad (DMA channel 8): CPCOND0 is pointed at the channel and the loop spins on
 * bc0f, which ee-gcc has no way to emit (0x0034DFE4-0x0034E004 and each copy). The nops in the loop are ee-as's own
 * padding for the EE's short loop erratum. */
#define _rwDMAWaitSPR()                                                                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if (*D8_CHCR & D_CHCR_STR_M)                                                                                   \
        {                                                                                                              \
            *D_PCR = 0x100;                                                                                            \
            __asm__ volatile("sync.l\n\tsync.p\n1:\tbc0f 1b");                                                     \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* Starts the copy of the scratchpad half filled so far to main memory, and moves to the other half. The scratchpad
 * and main memory addresses are pointers, not RwUInt32s: the game loads each one before the DMA register store ahead
 * of its own (0x0034EE94, 0x0034EEA4), which only a different alias set allows. The last tag's fixup and the move to
 * the other half are a block of their own: the join after the fixup is aligned as a loop start is (0x0034EF10). */
#define _rwDMAKickSPR()                                                                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwUInt32 size = 0;                                                                                             \
                                                                                                                       \
        if (D_0066C270)                                                                                                \
            size = (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;                                                        \
        if (size)                                                                                                      \
        {                                                                                                              \
            _rwDMAWaitSPR();                                                                                           \
            *(volatile u_int *)0x1000E100 = 0x100;                                                                     \
            *D8_SADR = (u_int)D_0066C28C;                                                                              \
            *D8_MADR = (u_int)D_0066C290;                                                                              \
            *D8_QWC = size >> 4;                                                                                       \
            *D8_CHCR = 0x100;                                                                                          \
            __asm__ volatile("sync.l\n\tsync.p");                                                                      \
            MACRO_START                                                                                                \
            {                                                                                                          \
                if (D_0066C278 && ((RwUInt32)D_0066C278 & 0xFFFFC000) == 0x70000000)                                   \
                    D_0066C278 = (RwUInt128 *)(((RwUInt32)D_0066C290 +                                                 \
                                                ((RwUInt32)D_0066C278 - (RwUInt32)D_0066C28C)) |                       \
                                               0x20000000);                                                            \
                D_0066C290 = (RwUInt128 *)((RwUInt32)D_0066C290 + size);                                               \
                D_0066C270 = D_0066C28C = (RwUInt128 *)((RwUInt32)D_0066C28C ^ 0x2000);                                \
            }                                                                                                          \
            MACRO_STOP;                                                                                                \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* Writes the control entry of the last packet closed: its VIF part and the GIF part after it, if it has one. Plain
 * braces, no MACRO_START: the game doesn't align the else arm's label (0x0034F5BC), as a loop note would make it. */
#define _rwDMAPutLastCtrl()                                                                                            \
    {                                                                                                                  \
        if (D_0066C298)                                                                                                \
        {                                                                                                              \
            RwUInt32 *ctrl = D_0066C2A0;                                                                               \
                                                                                                                       \
            ctrl[0] = 0x1121;                                                                                          \
            ctrl[1] = (RwUInt32)D_0066C294;                                                                            \
            D_0066C2A0 = ctrl + 2;                                                                                     \
            ctrl[2] = 0x122;                                                                                           \
            ctrl[3] = (RwUInt32)D_0066C298;                                                                            \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            D_0066C2A0[0] = D_0066C29C;                                                                                \
            D_0066C2A0[1] = (RwUInt32)D_0066C294;                                                                      \
        }                                                                                                              \
    }

/* Writes it once the copy out of the scratchpad is done. */
#define _rwDMAWriteLastCtrl()                                                                                          \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if (D_0066C29C)                                                                                                \
        {                                                                                                              \
            _rwDMAWaitSPR();                                                                                           \
            _rwDMAPutLastCtrl();                                                                                       \
            D_0066C294 = NULL;                                                                                         \
            D_0066C298 = NULL;                                                                                         \
            D_0066C29C = 0;                                                                                            \
            D_0066C2A0 = NULL;                                                                                         \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* Releases the packet references queued since the last flush. Name invented. */
static void rwDMAFlushPURefs(void)
{
    RwUInt16 i = D_0066C2F8;
    RwUInt16 end = D_0066C2FA;

    if (i != end)
    {
        D_0066C2F8 = 0;
        D_0066C2FA = 0;
        do
        {
            RwInt32 *ref = (RwInt32 *)D_0066C2F4[i];
            RwInt32 count = ref[1];

            ref[1] = 0;
            while (count > 0)
            {
                func_0034DF88(D_0066C2F4[i], ((count > 0xFFFF ? 0xFFFF : count) << 12) | 0x42);
                count -= 0xFFFF;
            }
            i++;
            if (i == rwDMAPURefSize)
                i = 0;
        } while (i != end);
    }
}

/* Closes the open packet: ends its DMA chain, copies it out of the scratchpad and queues its control entry. Draft:
 * near-miss. */
void func_0034D8F8(void)
{
    if (!D_0066C2DC)
    {
        if (D_0066C2F8 != D_0066C2FA)
            rwDMAFlushPURefs();
        return;
    }

    if (D_0066C2DC & 0x80000000)
    {
        RwUInt32 qwc = (((RwUInt32)D_0066C290 - D_0066C2D8) + ((RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C)) >> 4;

        qwc -= 1;
        if (qwc)
        {
            RwUInt128 ltmp;

            MAKE128(ltmp, (u_long)(qwc | 0x50000000) << 32, (RwUInt32)(qwc | 0x10000000));
            *(RwUInt128 *)(D_0066C2D8 | 0x20000000) = ltmp;
        }
        else
            D_0066C290 -= 1;
        D_0066C2D8 = 0;
        D_0066C2DC &= 0x7FFFFFFF;
    }

    if (D_0066C274)
    {
        RwUInt128 ltmp;

        if (D_0066C2DC != 0x102)
        {
            MAKE128(ltmp, 0L, 0x70000000L);
            *D_0066C274 = ltmp;
            MAKE128(ltmp, ((u_long)0x50000002 << 32) | 0x11000000, 0x70000003L);
            ADD_TO_PKT(ltmp);
            MAKE128(ltmp, 0xEL, ((u_long)0x10000000 << 32) | 0x8001);
            ADD_TO_PKT(ltmp);
            MAKE128(ltmp, 0x7FL, 0L);
            ADD_TO_PKT(ltmp);
            MAKE128(ltmp, 0x06000000L, 0x13000000L);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            MAKE128(ltmp, 0L, 0x70000000L);
            ADD_TO_PKT(ltmp);
        }
    }
    else
    {
        RwUInt128 ltmp;

        MAKE128(ltmp, 0x06000000L, 0x70000000L);
        ADD_TO_PKT(ltmp);
    }
    D_0066C278 = NULL;

    _rwDMAKickSPR();

    if (D_0066C29C)
        _rwDMAPutLastCtrl();
    D_0066C2A0 = rwDMABufCtrlPtr;
    rwDMABufCtrlPtr += 2;
    D_0066C294 = D_0066C2D0;
    D_0066C29C = D_0066C2DC;
    D_0066C298 = D_0066C2D4;
    if (D_0066C2D4)
        rwDMABufCtrlPtr += 2;
    D_0066C274 = NULL;
    D_0066C270 = NULL;
    D_0066C2D0 = NULL;
    D_0066C2D4 = NULL;
    D_0066C2DC = 0;

    if (D_0066C2F8 != D_0066C2FA)
        rwDMAFlushPURefs();
}

/* Draft (near-miss): the game keeps DI's mask in $s0 for both loops (0x0034DE84, 0x0034DF54) and reads Status into $v0,
 * where DI() reads it into $v1 and sets the mask up again; the busy loop's start and the last control entry's stores
 * differ too. */
void func_0034DD70(void)
{
    RwUInt32 freeSpace;
    RwBool busy;

    func_0034D8F8();
    _rwDMAWriteLastCtrl();

    freeSpace = D_0066C2C0 - D_0066C2C4;
    do
    {
        busy = FALSE;
        if (rwDMADispatchPtr != rwDMADispatchEnd || rwDMADispatching)
            busy = TRUE;
        if (rwDMAHYieldFunc)
            rwDMAHYieldFunc(busy, freeSpace);
    } while (busy);

    DI();
    rwDMADispatchEnd = rwDMABufCtrlPtr;
    rwDMADispatchPtr = rwDMADmaBufs[rwDMACurrentBuf];
    EI();

    rwDMACurrentBuf ^= 1;
    rwDMABufCtrlPtr = rwDMADmaBufs[rwDMACurrentBuf];
    D_0066C2C4 = (RwUInt32)rwDMADmaBufs[rwDMACurrentBuf] + 0x80;
    D_0066C2C8 = (RwUInt32 *)((RwUInt32)rwDMADmaBufs[rwDMACurrentBuf] + 0x78);
    D_0066C2C0 = D_0066C2B8 = (RwUInt32)rwDMABufCtrlPtr + D_0066C2B0;
    D_0066C270 = NULL;
    D_0066C274 = NULL;
    InvalidDCache(rwDMADmaBufs[rwDMACurrentBuf], (RwUInt8 *)rwDMADmaBufs[rwDMACurrentBuf] + D_0066C2B0 - 1);

    DI();
    rwDMAHandler(-1);
    EI();
}

/* Queues one control entry. Near-miss: the store order of the last packet's entry (0x0034E024-0x0034E038) and one
 * instruction's schedule (0x0034E0D0). */
void func_0034DF88(void *addr, RwUInt32 cmd)
{
    if ((RwUInt32)D_0066C270 | (RwUInt32)D_0066C274)
        func_0034D8F8();
    _rwDMAWriteLastCtrl();

    if (rwDMABufCtrlPtr < D_0066C2C8)
    {
        rwDMABufCtrlPtr[0] = cmd;
        rwDMABufCtrlPtr[1] = (RwUInt32)addr;
        rwDMABufCtrlPtr += 2;
    }
    else
    {
        RwUInt32 block = (D_0066C2C4 + 0x3F) & ~0x3F;

        if (D_0066C2C0 < block + 0x80)
        {
            rwDMABufCtrlPtr[0] = cmd;
            rwDMABufCtrlPtr[1] = (RwUInt32)addr;
            rwDMABufCtrlPtr += 2;
            func_0034DD70();
        }
        else
        {
            rwDMABufCtrlPtr[0] = 0x7F;
            rwDMABufCtrlPtr[1] = block;
            D_0066C2C8 = (RwUInt32 *)(block + 0x78);
            D_0066C2C4 = block + 0x80;
            rwDMABufCtrlPtr = (RwUInt32 *)block;
            rwDMABufCtrlPtr[0] = cmd;
            rwDMABufCtrlPtr[1] = (RwUInt32)addr;
            rwDMABufCtrlPtr += 2;
        }
    }
}

/* Queues a VIF/GIF control entry pair. Draft: near-miss. */
void func_0034E100(RwUInt32 a, RwUInt32 b)
{
    if ((RwUInt32)D_0066C270 | (RwUInt32)D_0066C274)
        func_0034D8F8();
    _rwDMAWriteLastCtrl();

    if (rwDMABufCtrlPtr < D_0066C2C8 - 2)
    {
        rwDMABufCtrlPtr[0] = 0x1121;
        rwDMABufCtrlPtr[1] = a;
        rwDMABufCtrlPtr[2] = 0x122;
        rwDMABufCtrlPtr[3] = b;
        rwDMABufCtrlPtr += 4;
    }
    else
    {
        RwUInt32 block = (D_0066C2C4 + 0x3F) & ~0x3F;

        if (D_0066C2C0 < block + 0x80)
        {
            if (rwDMABufCtrlPtr < D_0066C2C8)
            {
                rwDMABufCtrlPtr[0] = 0x1121;
                rwDMABufCtrlPtr[1] = a;
                rwDMABufCtrlPtr[2] = 0x122;
                rwDMABufCtrlPtr[3] = b;
                rwDMABufCtrlPtr += 4;
                func_0034DD70();
                return;
            }
            func_0034DD70();
        }
        else
        {
            D_0066C2C8 = (RwUInt32 *)(block + 0x78);
            D_0066C2C4 = block + 0x80;
            rwDMABufCtrlPtr[0] = 0x7F;
            rwDMABufCtrlPtr[1] = block;
            rwDMABufCtrlPtr = (RwUInt32 *)block;
        }
        rwDMABufCtrlPtr[0] = 0x1121;
        rwDMABufCtrlPtr[1] = a;
        rwDMABufCtrlPtr[2] = 0x122;
        rwDMABufCtrlPtr[3] = b;
        rwDMABufCtrlPtr += 4;
    }
}

void _rwDMAReqFlip(void *buffers, RwUInt8 frame)
{
    func_0034E968(0, 24);
    MACRO_START
    {
        RwUInt128 *pkt = D_0066C270;
        RwUInt128 ltmp;
        RwUInt32 i;

        MACRO_START
        {
            MAKE128(ltmp, ((u_long)0x50000002 << 32) | 0x11000000, 0x10000017L);
            *pkt++ = ltmp;
        }
        MACRO_STOP;
        MACRO_START
        {
            MAKE128(ltmp, 0xEL, ((u_long)0x10000000 << 32) | 0x8001);
            *pkt++ = ltmp;
        }
        MACRO_STOP;
        MACRO_START
        {
            MAKE128(ltmp, 0x7FL, 0L);
            *pkt++ = ltmp;
        }
        MACRO_STOP;
        MACRO_START
        {
            MAKE128(ltmp, 0x13000000L, 0L);
            *pkt++ = ltmp;
        }
        MACRO_STOP;
        MAKE128(ltmp, 0L, 0L);
        for (i = 0; i < 20; i++)
        {
            MACRO_START
            {
                *pkt++ = ltmp;
            }
            MACRO_STOP;
        }
        D_0066C270 = pkt;
    }
    MACRO_STOP;

    if (rwDMAWaited)
        func_0034DD70();
    rwDMAWaited = TRUE;

    if (frame & 1)
        func_0034DF88(buffers, 0x41);
    else
        func_0034DF88(buffers, 0x40);

    DI();
    D_0066C27E++;
    if (!rwDMADispatching && !_rwDMAFlipPending && !rwDMADispatching)
        rwDMAHandler(-1);
    EI();
}

/* Copies the packet filled so far out of the scratchpad and waits for it. */
void func_0034EE20(void)
{
    _rwDMAKickSPR();
    _rwDMAWaitSPR();
}

/* Installs the VSYNC and DMA end handlers; the handlers find the driver's $gp where this saves it. Name invented. */
RwBool func_0034F3E0(void)
{
    __asm__ volatile("sw $gp, 0(%0)" : : "r"(&D_0066C2FC));

    rwVSYNCHandlerHid = AddIntcHandler(INTC_VBLANK_S, func_0034D688, 0);
    if (rwVSYNCHandlerHid == -1)
        return FALSE;

    rwDMAHandlerVIF1Hid = AddDmacHandler(DMAC_VIF1, rwDMAHandler, 0);
    if (rwDMAHandlerVIF1Hid == -1)
    {
        RemoveIntcHandler(INTC_VBLANK_S, rwVSYNCHandlerHid);
        rwVSYNCHandlerHid = -1;
        return FALSE;
    }

    rwDMAHandlerGIFHid = AddDmacHandler(DMAC_GIF, rwDMAHandler, 0);
    if (rwDMAHandlerGIFHid == -1)
    {
        RemoveDmacHandler(DMAC_VIF1, rwDMAHandlerVIF1Hid);
        rwDMAHandlerVIF1Hid = -1;
        RemoveIntcHandler(INTC_VBLANK_S, rwVSYNCHandlerHid);
        rwVSYNCHandlerHid = -1;
        return FALSE;
    }

    D_0066C2F1 = 1;
    rwDMAOwnVSYNC = EnableIntc(INTC_VBLANK_S);
    rwDMAOwnVIF1 = EnableDmac(DMAC_VIF1);
    rwDMAOwnGIF = EnableDmac(DMAC_GIF);

    /* plain (not volatile) accesses: VIF0_ERR is read once (0x0034F4A0) */
    *(u_int *)VIF0_ERR |= VIF0_ERR_ME0_M;
    *(u_int *)VIF1_ERR = *(u_int *)VIF0_ERR;
    *D_CTRL &= ~0x702;
    return TRUE;
}

/* Near-miss: the store order of the last packet's control entry (0x0034F594-0x0034F5B8). */
void _rwDMAUnhook(void)
{
    func_0034D8F8();
    _rwDMAWriteLastCtrl();
    rwDMAFlushPURefs();
    if (rwDMADmaBufs[rwDMACurrentBuf] != rwDMABufCtrlPtr)
        func_0034DD70();
    while (rwDMADispatching || _rwDMAFlipPending || rwDMADispatching)
        ;
    SkyDMARemoveHandlers();
}

/* Sets the DMA buffers up in rwDMAbuf (the driver's own 1MB, unless _rwDMAPreAlloc gave a size or a buffer): the VIF
   gate's 0x800 bytes, then the two packet buffers sharing what the PU references leave (0x0034F6F0, named as
   _rwDMAUnhook's counterpart). Not matched yet (133 of 188 instructions in place): the allocation, the handlers'
   test and the gate's packets are the game's; between them the game keeps the stores in this order with the gate's
   clearing value and address made just ahead of the first loop (0x0034F7F0), where gcc moves them up among the
   stores here */
RwBool _rwDMAHook(void)
{
    RwUInt32 bufSize;
    RwUInt128 *buf;
    RwUInt32 half;
    RwInt32 i;
    RwUInt128 ltmp;

    bufSize = 0x100000;
    if (rwDMAbufSize)
        bufSize = rwDMAbufSize;
    if (!rwDMAbuf)
    {
        rwDMAbuf = (RwUInt128 *)RwMalloc(bufSize + dmaBufferAlignment, 0x40411);
        if (!rwDMAbuf)
            return FALSE;
        rwDMAbufSize = 0;
    }

    buf = (RwUInt128 *)(((RwUInt32)rwDMAbuf + (dmaBufferAlignment - 1)) & ~(dmaBufferAlignment - 1));
    if (!func_0034F3E0())
    {
        if (!rwDMAbufSize)
            RwFree(rwDMAbuf);
        return FALSE;
    }

    rwDMAVIFGate = buf;
    bufSize -= 0x800;
    bufSize -= rwDMAPURefSize * 4;
    buf += 0x80;
    rwDMADmaBufs[0] = (RwUInt32 *)buf;
    rwDMACurrentBuf = 0;
    half = (bufSize >> 1) & ~(dmaBufferAlignment - 1);
    D_0066C2F8 = 0;
    D_0066C2B0 = half;
    rwDMADmaBufs[1] = (RwUInt32 *)((RwUInt32)buf + half);
    D_0066C2F4 = (void **)((RwUInt32)rwDMADmaBufs[1] + half);
    D_0066C2FA = 0;
    rwDMABufCtrlPtr = (RwUInt32 *)buf;
    D_0066C270 = NULL;
    D_0066C2C8 = (RwUInt32 *)buf + 30;
    D_0066C2C4 = (RwUInt32)(buf + 8);
    D_0066C2B8 = (RwUInt32)rwDMADmaBufs[1];
    D_0066C2C0 = (RwUInt32)rwDMADmaBufs[1];
    D_0066C274 = NULL;
    D_0066C2D0 = NULL;
    D_0066C2D8 = 0;
    D_0066C2DC = 0;

    for (i = 127; i >= 0; i--)
    {
        MAKE128(ltmp, 0L, 0L);
        rwDMAVIFGate[i] = ltmp;
    }

    MAKE128(ltmp, 0x6000000000000000L, 0x11000000L);
    rwDMAVIFGate[7] = ltmp;
    MAKE128(ltmp, 0L, 0x06008000L);
    rwDMAVIFGate[32] = ltmp;
    MAKE128(ltmp, 0x1300000011000000L, 0x1300000011000000L);
    rwDMAVIFGate[33] = ltmp;
    MAKE128(ltmp, 0L, 0x60000040L);
    rwDMAVIFGate[63] = ltmp;
    MAKE128(ltmp, 0x7FL, 0L);
    for (i = 64; i < 128; i++)
        rwDMAVIFGate[i] = ltmp;

    MAKE128(ltmp, 0x1300000011000000L, ((u_long)(RwUInt32)rwDMAVIFGate << 32) | 0x30000021L);
    D_00829D70 = ltmp;
    MAKE128(ltmp, 0x1300000011000000L, ((u_long)(RwUInt32)rwDMAVIFGate << 32) | 0x30000022L);
    D_00829D90 = ltmp;
    MAKE128(ltmp, 0x1300000011000000L, 0x10000000L);
    D_00829D80 = ltmp;
    MAKE128(ltmp, 0L, 0x10000000L);
    D_00829DA0 = ltmp;

    SyncDCache(rwDMAVIFGate, (void *)((RwUInt32)rwDMAVIFGate + D_0066C2B0 * 2 + 0x800 - 1));

    rwDMADispatching = FALSE;
    D_0066C28C = (RwUInt128 *)0x70000000;
    D_0066C290 = NULL;
    D_0066C294 = NULL;
    D_0066C298 = NULL;
    D_0066C29C = 0;
    _rwDMAFlipPending = FALSE;
    D_0066C278 = NULL;
    rwDMAWaited = FALSE;
    return TRUE;
}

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

// A dispatch still running whose last packet ends with a 0x4F tag byte is restarted from here.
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


// The SDK's packet reference queue: rwDMAPURefSize slots; when it fills up, half of it is flushed by func_0034D8F8.
// Half the size is a shift: the game reuses the zero-extended size read for the first test (0x0034FAB0), which a
// division by 2, signed after the promotion, doesn't
void func_0034FA68(void *ref)
{
    D_0066C2F4[D_0066C2FA++] = ref;
    if (D_0066C2FA == rwDMAPURefSize)
        D_0066C2FA = 0;

    if (D_0066C2F8 == D_0066C2FA)
    {
        RwUInt16 saved = D_0066C2FA;
        RwUInt16 newest;

        D_0066C2FA = D_0066C2F8 + (rwDMAPURefSize >> 1);
        if (D_0066C2FA >= rwDMAPURefSize)
            D_0066C2FA -= rwDMAPURefSize;
        newest = D_0066C2FA;
        func_0034D8F8();
        D_0066C2F8 = newest;
        D_0066C2FA = saved;
    }
}

// Takes size bytes off the top of the DMA buffer, swapping buffers while it's too full, first waiting for the copy out
// of the scratchpad if asked to. The retry is a goto: nothing is hoisted out of it, as a loop would have (0x0034FC00)
RwUInt32 func_0034FBE8(RwUInt32 size, RwBool waitVIF1)
{
    RwUInt32 align;
    RwUInt32 top;

retry:
    if (waitVIF1)
        _rwDMAWaitSPR();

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
