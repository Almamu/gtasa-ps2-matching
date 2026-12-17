#include <rwcore.h>
#include <eetypes.h>
#include <eekernel.h>
#include <eeregs.h>
#include <libdma.h>
#include <libgraph.h>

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
extern RwUInt8 D_0066C27C;
/* The field the flip showed: written by the VSYNC handler, so volatile (the handler's odd-field arm keeps its store
 * out of the branch's delay slot, 0x0034D7F0) */
extern volatile RwUInt8 D_0066C27D;
/* The double buffer a flip shows, with the display registers and DMA chains for each frame and field (skygraphics.cpp's
 * D_008299A0; member names its) */
typedef struct SkyDisplayRegisters
{
    tGS_DISPFB2 frameBuffer;
    tGS_DISPLAY2 display;
} SkyDisplayRegisters;

typedef struct SkyFlipData
{
    sceGsDBuffDc buffers;
    SkyDisplayRegisters previousDisplay[2];
    sceGsDispEnv galleryDisplay[2];
    SkyDisplayRegisters savedDisplay[2];
    RwUInt32 *galleryPackets[4];
} SkyFlipData;

/* An XYOFFSET register's OFY word */
#define SKYXYOFFSETY(_reg) (((RwUInt32 *)&(_reg))[1])

/* The flip's frame (0x0066C280) and the buffers it shows (0x0066C2E4), set by the flip's control entry. */
extern RwUInt8 D_0066C280;
extern SkyFlipData *D_0066C2E4;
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
extern RwBool func_0034E468(RwUInt32 count);
extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);
extern void *func_0034EF80(RwUInt32 size, RwBool flush);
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
 * braces, no MACRO_START: the game doesn't align the else arm's label (0x0034F5BC), as a loop note would make it.
 * The last-entry pointer moves on to the GIF entry first and the GIF entry's address goes in through it (the game's
 * `sw a3,4(a0)`, 0x0034E02C). The closest order found: it gives the game's registers, but sched keeps that store
 * ahead of the others (stores through different base registers stay in source order), where the game makes it after
 * the VIF entry's address and the GIF command (func_0034DF88, _rwDMAUnhook and func_0034D8F8, 2 lines each). The
 * game's order would need the scheduler to tell the two bases' stores apart, or another statement order (the others
 * tried change the registers). The source order is what's left: alias.c's canon_rtx sees through a pseudo only by its
 * reg_known_value (a REG_EQUAL or REG_EQUIV note on its one set), and `ctrl + 2` has none, so the GIF entry's store
 * conflicts with each store through ctrl and sched1 keeps their source order. All 60 orders of the five statements
 * (the pointer's move before its store) were compiled: the six with the game's store order (ctrl[2] and ctrl[1],
 * then the GIF entry's address, then ctrl[0]) colour the constants and the moved pointer differently (0x122 in $a0,
 * ctrl + 2 in $v1: sched1 issues 0x122 first, by rank_for_schedule's last tie, the input order), and none gets below
 * 4 differing lines; ctrl[3] or a pointer-typed store for the GIF entry change the address or the code around it. */
#define _rwDMAPutLastCtrl()                                                                                            \
    {                                                                                                                  \
        if (D_0066C298)                                                                                                \
        {                                                                                                              \
            RwUInt32 *ctrl = D_0066C2A0;                                                                               \
                                                                                                                       \
            D_0066C2A0 = ctrl + 2;                                                                                     \
            D_0066C2A0[1] = (RwUInt32)D_0066C298;                                                                      \
            ctrl[1] = (RwUInt32)D_0066C294;                                                                            \
            ctrl[0] = 0x1121;                                                                                          \
            ctrl[2] = 0x122;                                                                                           \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            D_0066C2A0[0] = D_0066C29C;                                                                                \
            D_0066C2A0[1] = (RwUInt32)D_0066C294;                                                                      \
        }                                                                                                              \
    }

/* Ends an open DIRECT packet's VIF DIRECT tag: it gets the size of what followed it, or goes if nothing did. Name
 * invented; a statement macro of its own: the game aligns the join after the size's if as a loop start (0x0034DA28,
 * 0x0034E688), as _rwDMAKickSPR's inner block does, and func_0034E468 doesn't clear the packet type's DIRECT bit
 * after it. */
#define _rwDMAEndDirect()                                                                                              \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwUInt32 qwc =                                                                                                 \
            ((((RwUInt32)D_0066C290 - D_0066C2D8) + ((RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C)) >> 4) - 1;         \
                                                                                                                       \
        if (qwc)                                                                                                       \
        {                                                                                                              \
            RwUInt128 ltmp;                                                                                            \
                                                                                                                       \
            MAKE128(ltmp, (u_long)(qwc | 0x50000000) << 32, (RwUInt32)(qwc | 0x10000000));                            \
            *(RwUInt128 *)(D_0066C2D8 | 0x20000000) = ltmp;                                                            \
        }                                                                                                              \
        else                                                                                                           \
            D_0066C290 -= 1;                                                                                           \
        D_0066C2D8 = 0;                                                                                                \
    }                                                                                                                  \
    MACRO_STOP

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

/* The handlers run on the kernel's $gp: they switch to the driver's, saved by func_0034F3E0, and back. Copied with
 * `and`, which ee-gcc never emits for a register copy (it uses daddu), so the original's own inline assembly
 * (0x0034D158, 0x0034D6A0, 0x0034D8CC). Names invented. */
#define rwDMASwitchGP(_saved)                                                                                          \
    __asm__ volatile("and %0, $gp, $gp\n\tlw $gp, 0(%1)" : "=&r"(_saved) : "r"(&D_0066C2FC))
#define rwDMARestoreGP(_saved) __asm__ volatile("and $gp, %0, %0" : : "r"(_saved))
/* The DMA register writes are synced as _rwDMAKickSPR's are: sync, which ee-gcc never emits (0x0034D344). Name
 * invented. */
#define rwDMASyncL() __asm__ volatile("sync.l")

/* Which of VIF1's DMA (1), the GIF's DMA (2), VIF1 (4) and VU1 (8) are busy. VU1's status is read with cfc2, which
 * ee-gcc has no way to emit (0x0034D31C). Name invented. */
#define rwDMAGetPathsBusy(_busy)                                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwUInt32 _vif1Dma = ((RwInt32)*D1_CHCR >> 8) & 1;                                                              \
        RwUInt32 _gifDma = (*D2_CHCR & D_CHCR_STR_M) ? _vif1Dma | 2 : _vif1Dma;                                        \
        RwUInt32 _vif1 = (*VIF1_STAT & 0x1F000003) ? _gifDma | 4 : _gifDma;                                            \
        RwUInt32 _vu1Stat;                                                                                             \
                                                                                                                       \
        __asm__ volatile("cfc2.ni %0, $vi29" : "=r"(_vu1Stat));                                                        \
        (_busy) = (_vu1Stat & 0x100) ? _vif1 | 8 : _vif1;                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* The DMA end handler for VIF1 and the GIF (and called with -1 to start the queue): unless a transfer is still running
 * or a flip waits for its VSYNC, it dispatches the queued control entries in turn. A VIF/GIF pair (0x1121, 0x122)
 * waits for both paths to be idle and starts the two together with PATH3 masked; a VIF (0x1101) or GIF (0x102) entry
 * starts its transfer; 0x40/0x41 queue a flip, 0x42 releases packet references, 0x4F calls back and 0x7F links to
 * the next block of entries. Not matched yet (#1313): first draft (345 instructions to the game's 348). The flow,
 * the cases' order, the gate's MSKPATH3 qword, VIF1_FIFO, GIF_STAT and the DMA addresses hoisted out of the loop and
 * ~channel kept on the stack for the callback (0x0034D1C0-0x0034D200, with the unit's -fmove-all-movables) are the
 * game's, and so are the PATH3 waits written as `for (;;) { if (...) break; }`: they test once before the loop
 * (0x0034D34C, 0x0034D3B4), as a `while (...);` doesn't. Left: the paths-busy waits, which the game enters with a
 * jump into the body and whose busy test it places above it (0x0034D2E8), the register allocation (the frame is 16
 * bytes larger in the game) and the caller-saved registers saved around the callback (0x0034D5D4). Spimdisasm flags
 * the function as handwritten for the `ei` alone: the rest is ee-gcc's (the caller-saves, the movz if-conversions),
 * so it's C with inline asm. */
RwInt32 rwDMAHandler(RwInt32 channel)
{
    RwUInt32 savedGP = 0;
    RwUInt128 ltmp;

    if (channel != -1)
        rwDMASwitchGP(savedGP);
    if ((RwUInt32)(channel - DMAC_VIF1) < 2 && rwDMADispatching)
        rwDMADispatching--;

    while (!rwDMADispatching && rwDMADispatchPtr != rwDMADispatchEnd && !_rwDMAFlipPending)
    {
        RwUInt32 cmd = rwDMADispatchPtr[0];

        switch (cmd & 0xFF)
        {
            case 0x21:
            {
                RwUInt32 busy;

                do
                    rwDMAGetPathsBusy(busy);
                while (busy || (*GIF_STAT & GIF_STAT_APATH_M));

                MAKE128(ltmp, 0L, 0x06008000L);
                *VIF1_FIFO = ltmp;
                rwDMASyncL();
                for (;;)
                {
                    if (*GIF_STAT & GIF_STAT_M3P_M)
                        break;
                }
                *GIF_MODE = GIF_MODE_IMT_M;
                *D2_TADR = rwDMADispatchPtr[3];
                *D2_QWC = 0;
                *D2_CHCR = 0x104;
                *D1_TADR = rwDMADispatchPtr[1];
                *D1_QWC = 0;
                rwDMASyncL();
                for (;;)
                {
                    if (*GIF_STAT & GIF_STAT_FQC_M)
                        break;
                }
                *D1_CHCR = 0x145;
                rwDMADispatchPtr += 2;
                rwDMADispatching += 2;
                break;
            }
            case 0x02:
            {
                RwUInt32 busy;

                do
                    rwDMAGetPathsBusy(busy);
                while (busy || (*GIF_STAT & GIF_STAT_APATH_M));

                *GIF_MODE = 0;
                if (rwDMADispatchPtr[0] & 0x300)
                {
                    *D2_TADR = rwDMADispatchPtr[1];
                    *D2_QWC = 0;
                    *D2_CHCR = ((rwDMADispatchPtr[0] & 0x1300) >> 6) | 0x100;
                }
                else
                {
                    *D2_MADR = rwDMADispatchPtr[1];
                    *D2_QWC = (rwDMADispatchPtr[0] & 0x0FFFF000) >> 12;
                    *D2_CHCR = 0x100;
                }
                rwDMASyncL();
                rwDMADispatching++;
                break;
            }
            case 0x01:
                if (cmd & 0x300)
                {
                    *D1_TADR = rwDMADispatchPtr[1];
                    *D1_QWC = 0;
                    *D1_CHCR = ((rwDMADispatchPtr[0] & 0x1300) >> 6) | 0x101;
                }
                else
                {
                    *D1_MADR = rwDMADispatchPtr[1];
                    *D1_QWC = (rwDMADispatchPtr[0] & 0x0FFFF000) >> 12;
                    *D1_CHCR = 0x101;
                }
                rwDMASyncL();
                rwDMADispatching++;
                break;
            case 0x7F:
                rwDMADispatchPtr = (RwUInt32 *)rwDMADispatchPtr[1];
                continue;
            case 0x42:
            {
                RwUInt32 count = (cmd & 0x0FFFF000) >> 12;

                if (count)
                    *(RwInt32 *)rwDMADispatchPtr[1] -= count;
                else
                    (*(RwInt32 *)rwDMADispatchPtr[1])--;
                break;
            }
            case 0x40:
                _rwDMAFlipPending = TRUE;
                D_0066C2E4 = (SkyFlipData *)rwDMADispatchPtr[1];
                D_0066C280 = 0;
                D_0066C27E--;
                break;
            case 0x41:
                _rwDMAFlipPending = TRUE;
                D_0066C2E4 = (SkyFlipData *)rwDMADispatchPtr[1];
                D_0066C280 = 1;
                D_0066C27E--;
                break;
            case 0x4F:
                rwDMADispatching = !((RwBool (*)(RwBool))rwDMADispatchPtr[1])(channel != -1);
                break;
            case 0x43:
                break;
        }
        rwDMADispatchPtr += 2;
    }

    if (channel != -1)
    {
        rwDMARestoreGP(savedGP);
        ExitHandler();
    }
    return -1;
}

/* The VSYNC handler: once the minimum count of VSYNCs is reached, a pending flip shows the new buffer for the
 * coming field and starts its packet on the GIF channel, or the next packet in the queue. Flagged handwritten by
 * spimdisasm for the `ei` of ExitHandler() only; the code is ee-gcc's. The field bit is kept in a byte: the CSR read's
 * `andi` is the only narrowing (0x0034D710, no sign extension). */
RwInt32 func_0034D688(RwInt32 cause)
{
    RwUInt32 savedGP;

    rwDMASwitchGP(savedGP);
    if (D_0066C2F1 < rwDMAMinVsyncCnt)
    {
        if (rwDMAMinVsyncCnt < 0xFF)
            D_0066C2F1++;
        rwDMARestoreGP(savedGP);
        ExitHandler();
        return 0;
    }

    if (cause == INTC_VBLANK_S && _rwDMAFlipPending)
    {
        SkyFlipData *flip;
        RwUInt8 odd;
        RwUInt32 *pkt;

        _rwDMAFlipPending = FALSE;
        D_0066C2F1 = 1;
        flip = D_0066C2E4;
        odd = (*GS_CSR >> 12) & 2;
        if (odd)
            sceGsPutDispEnv(&flip->galleryDisplay[D_0066C280 & 1]);
        else
            sceGsPutDispEnv(&flip->buffers.disp[D_0066C280 & 1]);

        if (D_0066C280)
        {
            if (odd)
            {
                *GS_DISPFB1 = *(u_long *)&flip->savedDisplay[1].frameBuffer;
                *GS_DISPLAY1 = *(u_long *)&flip->savedDisplay[1].display;
            }
            else
            {
                *GS_DISPFB1 = *(u_long *)&flip->previousDisplay[1].frameBuffer;
                *GS_DISPLAY1 = *(u_long *)&flip->previousDisplay[1].display;
            }
        }
        else
        {
            if (odd)
            {
                *GS_DISPFB1 = *(u_long *)&flip->savedDisplay[0].frameBuffer;
                *GS_DISPLAY1 = *(u_long *)&flip->savedDisplay[0].display;
            }
            else
            {
                *GS_DISPFB1 = *(u_long *)&flip->previousDisplay[0].frameBuffer;
                *GS_DISPLAY1 = *(u_long *)&flip->previousDisplay[0].display;
            }
        }

        if (D_0066C27C)
        {
            if (odd)
                D_0066C27D = 0;
            else
                D_0066C27D = 1;
            if (D_0066C280)
            {
                SKYXYOFFSETY(flip->buffers.draw11.xyoffset1) =
                    (SKYXYOFFSETY(flip->buffers.draw11.xyoffset1) & ~8) | ((odd ^ 2) << 2);
                SKYXYOFFSETY(flip->buffers.draw12.xyoffset2) =
                    (SKYXYOFFSETY(flip->buffers.draw12.xyoffset2) & ~8) | ((odd ^ 2) << 2);
            }
            else
            {
                SKYXYOFFSETY(flip->buffers.draw01.xyoffset1) =
                    (SKYXYOFFSETY(flip->buffers.draw01.xyoffset1) & ~8) | ((odd ^ 2) << 2);
                SKYXYOFFSETY(flip->buffers.draw02.xyoffset2) =
                    (SKYXYOFFSETY(flip->buffers.draw02.xyoffset2) & ~8) | ((odd ^ 2) << 2);
            }
        }

        pkt = flip->galleryPackets[odd | (D_0066C280 & 1)];
        if (pkt)
        {
            *D2_TADR = (u_int)pkt;
            *D2_QWC = 0;
            *D2_CHCR = 0x104;
            rwDMASyncL();
            rwDMADispatching++;
        }
        else
            rwDMAHandler(-1);
    }
    rwDMARestoreGP(savedGP);
    ExitHandler();
    return 0;
}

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

/* Closes the open packet: ends its DMA chain, copies it out of the scratchpad and queues its control entry. The tags
 * share one ltmp (the game builds them all in $t1 and merges the arms' increments, 0x0034DB10) and are added with
 * plain statements: a do-while macro's loop notes change the arms. The new last packet is copied from the open one in
 * the globals' address order, its control entry's place taken through a local (the game loads all four before the
 * first store, 0x0034DC6C, and moves the control pointer on twice, 0x0034DC94). Not matched yet (#1313): 2
 * lines differ of 285, the last packet's control entry as in func_0034DF88 (_rwDMAPutLastCtrl). */
void func_0034D8F8(void)
{
    RwUInt128 ltmp;

    if (!D_0066C2DC)
    {
        if (D_0066C2F8 != D_0066C2FA)
            rwDMAFlushPURefs();
        return;
    }

    if (D_0066C2DC & 0x80000000)
    {
        _rwDMAEndDirect();
        D_0066C2DC &= 0x7FFFFFFF;
    }

    if (D_0066C274)
    {
        if (D_0066C2DC != 0x102)
        {
            MAKE128(ltmp, 0L, 0x70000000L);
            *D_0066C274 = ltmp;
            MAKE128(ltmp, ((u_long)0x50000002 << 32) | 0x11000000, 0x70000003L);
            *D_0066C270++ = ltmp;
            MAKE128(ltmp, 0xEL, ((u_long)0x10000000 << 32) | 0x8001);
            *D_0066C270++ = ltmp;
            MAKE128(ltmp, 0x7FL, 0L);
            *D_0066C270++ = ltmp;
            MAKE128(ltmp, 0x06000000L, 0x13000000L);
            *D_0066C270++ = ltmp;
        }
        else
        {
            MAKE128(ltmp, 0L, 0x70000000L);
            *D_0066C270++ = ltmp;
        }
    }
    else
    {
        MAKE128(ltmp, 0x06000000L, 0x70000000L);
        *D_0066C270++ = ltmp;
    }
    D_0066C278 = NULL;

    _rwDMAKickSPR();

    if (D_0066C29C)
        _rwDMAPutLastCtrl();
    {
        RwUInt32 *ctrl = rwDMABufCtrlPtr;

        D_0066C294 = D_0066C2D0;
        D_0066C298 = D_0066C2D4;
        D_0066C29C = D_0066C2DC;
        D_0066C2A0 = ctrl;
        ctrl += 2;
        rwDMABufCtrlPtr = ctrl;
        if (D_0066C2D4)
            rwDMABufCtrlPtr = ctrl + 2;
    }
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
    rwDMADispatchPtr = rwDMADmaBufs[rwDMACurrentBuf];
    rwDMADispatchEnd = rwDMABufCtrlPtr;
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

/* Queues one control entry. Near-miss (4 lines): the place of the GIF entry's address store in the last packet's
 * entry (0x0034E02C, see _rwDMAPutLastCtrl) and one instruction's schedule (0x0034E0D0). */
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

/* Queues a VIF/GIF control entry pair. Draft: near-miss (114 instructions to the game's 116, 22 lines): the last
 * packet's entry as in func_0034DF88, the new control block's stores (0x0034E284: both limits before the link entry,
 * the entries' stores ordered as func_0034E968's note works out) and the copy wait's loop: six nops
 * before the bc0f in the game (0x0034E164-0x0034E17C), five in every other copy of the wait. ee-as (2.9-ee-991111b)
 * pads a backward branch's loop to five words before the branch, counting the bytes between the label and the
 * branch; it never sees an address, and the whole unit assembled as one .text at any of 2100 offsets still gives
 * five. Six is what a loop written with six words in it gives (`1: nop x6; bc0f 1b`: then the bytes and the
 * alignment nop after the loop, 0x0034E184, match), so this function's wait was likely written out with its own
 * nops rather than with _rwDMAWaitSPR. */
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
            rwDMABufCtrlPtr[0] = 0x7F;
            rwDMABufCtrlPtr[1] = block;
            D_0066C2C4 = block + 0x80;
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

/* Opens a GIF packet of count quadwords in main memory, after a GIF tag in the scratchpad that points at it: an open
 * GIF packet is grown if the space allows, else the open VIF packet with a GIF part gets its GIF part ended and
 * pointed here. The size is counted with the tag's quadword and the retry passes it back without (0x0034E948): a
 * tail call. The space found, its aligned top and the packet's start are kept apart as the game's registers are
 * (0x0034E8D8, as func_0034E968's).
 * Not matched yet (#1313): 320 instructions as the game's, 258 in place. The arms compute count << 4 themselves and
 * copy it to the PRE register ($t2) for their later uses as the game does (see the final test). Left: the D_0066C274
 * arm's start in $t2 (the game reuses $v1, 0x0034E834) and the new control block's stores, as in func_0034E968, and
 * the final test's form. */
RwBool func_0034E468(RwUInt32 count)
{
    RwUInt32 free;
    RwUInt32 start;
    RwUInt128 ltmp;

    count++;
    if (D_0066C2DC)
    {
        if (D_0066C2DC == 0x102)
        {
            RwUInt32 used = (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;

            if ((RwUInt32)D_0066C290 + used + (count << 4) < D_0066C2C0)
            {
                if (used + (count << 4) > 0x2000)
                    _rwDMAKickSPR();
                D_0066C2C4 = (RwUInt32)D_0066C290 + (count << 4) + (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;
                return TRUE;
            }
        }
        if (D_0066C274)
        {
            RwUInt32 used = (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;

            if ((((RwUInt32)D_0066C290 + used + 0xFF) & ~0x7F) + (count << 4) <= D_0066C2C0)
            {
                if (D_0066C2DC & 0x80000000)
                    _rwDMAEndDirect();
                MAKE128(ltmp, ((u_long)0x50000002 << 32) | 0x11000000, 0x70000003L);
                *D_0066C270++ = ltmp;
                MAKE128(ltmp, 0xEL, ((u_long)0x10000000 << 32) | 0x8001);
                *D_0066C270++ = ltmp;
                MAKE128(ltmp, 0x7FL, 0L);
                *D_0066C270++ = ltmp;
                MAKE128(ltmp, 0x06000000L, 0x13000000L);
                *D_0066C270++ = ltmp;

                _rwDMAKickSPR();

                start = (((RwUInt32)D_0066C290 + 0xCF) & ~0x7F) - 0x10;
                MAKE128(ltmp, 0L, ((u_long)start << 32) | 0x20000000);
                *D_0066C274 = ltmp;
                D_0066C2C4 = start + (count << 4);
                D_0066C2DC = 0x102;
                D_0066C290 = (RwUInt128 *)start;
                D_0066C270 = D_0066C28C;
                return TRUE;
            }
        }
        func_0034D8F8();
    }

    if (rwDMABufCtrlPtr != D_0066C2C8)
        free = D_0066C2C4;
    else
    {
        RwUInt32 block = (D_0066C2C4 + 0x3F) & ~0x3F;

        if (block + 0x80 < D_0066C2C0)
        {
            RwUInt32 *ctrl = rwDMABufCtrlPtr;

            ctrl[1] = block;
            D_0066C2C8 = (RwUInt32 *)(block + 0x78);
            rwDMABufCtrlPtr = (RwUInt32 *)block;
            ctrl[0] = 0x7F;
            D_0066C2C4 = block + 0x80;
            free = D_0066C2C4;
        }
        else
            free = 0;
    }
    if (free)
    {
        free = (free + 0x8F) & ~0x7F;
        if (free + ((count - 1) << 4) <= D_0066C2C0)
        {
            start = free - 0x10;
            D_0066C2C4 = start + (count << 4);
            D_0066C270 = D_0066C28C;
            D_0066C2DC = 0x102;
            D_0066C2D0 = (RwUInt128 *)start;
            D_0066C290 = (RwUInt128 *)start;
            return TRUE;
        }
    }
    // TODO(#1520): the game computes (count << 4) + 0x130 here (0x0034E930). Written so, count << 4 is anticipated on
    // every path from the 0x102 test, and gcse's PRE inserts it at the end of the test's block and of the arm's
    // compare (`PRE/HOIST: end of bb 2` in the -dG dump), so the D_0066C274 arm reuses it instead of computing it
    // itself and copying it to $t2 as the game does (0x0034E604); this form keeps the expression off that path.
    if (D_0066C2B0 < ((count + 0x13) << 4))
        return FALSE;
    func_0034DD70();
    return func_0034E468(count - 1);
}

/* Opens a VIF packet of count quadwords (4 more for its tags, one more when flags asks for a DIRECT part): an open VIF
 * packet is grown if there's room, its DIRECT part ended or started to follow flags; else a new packet is opened in
 * the current control block. As in func_0034E468 the retry is a tail call, but with only one quadword taken off
 * the five or six added (0x0034EDFC), so each retry asks for three more.
 * The DIRECT bit tests are written so that fold keeps the game's association: flags & 0x80000000 first where the
 * game ands the flags with the bit (0x0034E98C), the not-yet-open bit first where it ands ~D_0066C2DC with it
 * (0x0034EBAC), the bit before ~flags in the close test (0x0034EB24); the DIRECT part's start is taken with a
 * post-increment, which keeps the packet pointer's step after its store (0x0034ECD8).
 * The space found is a variable of its own, aligned into start: the game keeps the two in $a1 and $a0 (0x0034ED78),
 * and the new control block's arm reads it back from D_0066C2C4, which puts the link pointer in $a3 and the block's
 * end in $a2 as the game has them (0x0034ED44).
 * Not matched yet (#1313): 9 lines of 302 differ: the link entry's 0x7F is still loaded first (the game loads it
 * after two stores, 0x0034ED4C) and the space found isn't given the block's register. All 120 orders of the arm's
 * five stores (times free = D_0066C2C4 or block + 0x80) were compiled: none gets below 9 lines. The game's order
 * (ctrl[1], rwDMABufCtrlPtr, D_0066C2C8, ctrl[0], D_0066C2C4: the source's natural one) is what sched1 makes when the
 * two entry stores conflict with the two pointer globals' stores as well as with D_0066C2C4's, i.e. when the
 * entries' stores are in alias set 0 or the globals are integers: with the entries written through a union
 * ({RwUInt32; void *}) and the block's end in a variable of its own (computed before rwDMABufCtrlPtr's store, so the
 * block dies there), sched1's output is the game's insn for insn. The allocation then isn't (the block in $v1, not
 * $a1: in the game something in $v1 overlaps it, the 0x7F's load before rwDMABufCtrlPtr's store in sched1, moved
 * after it by sched2), 17 lines; the control entries' real type isn't known (func_0034E468 and func_0034E100 have
 * the same arm and differ there the same way). */
RwBool func_0034E968(RwUInt32 flags, RwUInt32 count)
{
    RwUInt32 free;
    RwUInt32 start;

    count += 4;
    if (flags & (0x80000000 & ~D_0066C2DC))
        count++;
    if (D_0066C2DC)
    {
        if ((D_0066C2DC & 0x7FFFFFFF) == 0x1101)
        {
            RwUInt32 used = (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;

            if ((RwUInt32)D_0066C290 + used + (count << 4) < D_0066C2C0)
            {
                if (used + (count << 4) > 0x2000)
                    _rwDMAKickSPR();
                D_0066C2C4 = (RwUInt32)D_0066C290 + (count << 4) + (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;
                if ((D_0066C2DC & 0x80000000) == flags)
                    return TRUE;
                if (D_0066C2DC & 0x80000000 & ~flags)
                {
                    _rwDMAEndDirect();
                    D_0066C2DC &= 0x7FFFFFFF;
                }
                if ((0x80000000 & ~D_0066C2DC) & flags)
                {
                    _rwDMAKickSPR();
                    D_0066C2D8 = (RwUInt32)D_0066C290++;
                    D_0066C2DC |= 0x80000000;
                }
                return TRUE;
            }
        }
        if (flags & (0x80000000 & ~D_0066C2DC))
            count--;
        func_0034D8F8();
    }

    if (rwDMABufCtrlPtr < D_0066C2C8 - 2)
        free = D_0066C2C4;
    else
    {
        RwUInt32 block = (D_0066C2C4 + 0x3F) & ~0x3F;

        if (block + 0x80 < D_0066C2C0)
        {
            RwUInt32 *ctrl = rwDMABufCtrlPtr;

            ctrl[1] = block;
            D_0066C2C8 = (RwUInt32 *)(block + 0x78);
            rwDMABufCtrlPtr = (RwUInt32 *)block;
            ctrl[0] = 0x7F;
            D_0066C2C4 = block + 0x80;
            free = D_0066C2C4;
        }
        else
            free = 0;
    }
    if (flags)
        count++;
    if (free)
    {
        start = (free + 0x7F) & ~0x7F;
        if (start + (count << 4) <= D_0066C2C0)
        {
            D_0066C2C4 = start + (count << 4);
            D_0066C270 = D_0066C28C;
            D_0066C2DC = 0x1101;
            D_0066C2D0 = (RwUInt128 *)start;
            D_0066C290 = (RwUInt128 *)start;
            if (flags)
            {
                D_0066C290 = (RwUInt128 *)(start + 0x10);
                D_0066C2DC = 0x80001101;
                D_0066C2D8 = start;
            }
            return TRUE;
        }
    }
    if (flags)
        count--;
    if (D_0066C2B0 < (count << 4) + 0xC0)
        return FALSE;
    func_0034DD70();
    // the overhead added above isn't taken off again (only one quadword is)
    return func_0034E968(flags, count - 1);
}

/* Copies the packet filled so far out of the scratchpad and waits for it. */
void func_0034EE20(void)
{
    _rwDMAKickSPR();
    _rwDMAWaitSPR();
}

/* Takes size bytes off the top of the DMA buffer for data that stays there until the buffer is dispatched, first
 * copying the open packet out of the scratchpad if asked to. When the buffer is too full it's swapped, and the open
 * packet, closed for the swap, is opened again (its type at 0x0034F164) */
void *func_0034EF80(RwUInt32 size, RwBool flush)
{
    RwUInt32 align;
    RwUInt32 top;
    RwUInt32 used;
    RwUInt32 type;

retry:
    if (flush)
    {
        _rwDMAKickSPR();
        _rwDMAWaitSPR();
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
        return (void *)top;
    }

    used = (D_0066C2C4 - (RwUInt32)D_0066C290 + 0x9F) & ~0x7F;
    if (D_0066C2B0 < size + 0x80 + used)
        return NULL;
    type = D_0066C2DC;
    func_0034D8F8();
    if (rwDMADmaBufs[rwDMACurrentBuf] != rwDMABufCtrlPtr)
        func_0034DD70();
    if (type == 0x102)
        func_0034E468(used >> 4);
    else
        func_0034E968(type & 0x80000000, used >> 4);
    goto retry;
}

/* Opens a packet that uploads qwc quadwords from main memory through the GIF's PATH3: a VIF packet holding the gate
 * that waits for PATH3, and the upload's own chain, in the space left after the last one if it fits or a new
 * persistent block if not. The tags are added with plain statements, not ADD_TO_PKT: its do-while's loop notes make
 * gcc merge the arms' increments of the packet pointer, which the game keeps in each arm (0x0034F384). */
RwBool func_0034F1E8(RwUInt32 flags, RwUInt32 qwc)
{
    RwUInt32 addr;
    RwUInt128 ltmp;

    if (!func_0034E968(0, 2))
        return FALSE;

    if (!D_0066C274 || D_0066C2BC - (RwUInt32)D_0066C274 < (qwc + 4) << 4)
    {
        addr = (RwUInt32)func_0034EF80((qwc + 3) << 4, FALSE);
        if (!addr)
            return FALSE;
        D_0066C2BC = D_0066C2B8 | 0x30000000;
    }
    else
        addr = ((RwUInt32)D_0066C274 + 0x10) & 0xCFFFFFFF;

    if (D_0066C274)
    {
        RwUInt128 *pkt = D_0066C274;

        MAKE128(ltmp, 0L, ((u_long)((RwUInt32)rwDMAVIFGate + 0x3F0) << 32) | 0x50000003);
        pkt[-3] = ltmp;
        MAKE128(ltmp, 0xEL, ((u_long)0x10000000 << 32) | 0x40);
        *D_0066C274++ = ltmp;
        MAKE128(ltmp, 0L, ((u_long)addr << 32) | 0x20000000);
        *D_0066C274++ = ltmp;
    }
    else
        D_0066C2D4 = (RwUInt128 *)addr;
    D_0066C274 = (RwUInt128 *)(addr | 0x30000000);

    if (flags && D_0066C278)
    {
        if (((RwUInt32)D_0066C278 & 0xFFFFC000) != 0x70000000)
            _rwDMAWaitSPR();
        *D_0066C278 = D_00829D70;
        *D_0066C270++ = D_00829D80;
    }
    else
        *D_0066C270++ = D_00829D90;
    D_0066C278 = D_0066C270;
    *D_0066C270++ = D_00829DA0;
    return TRUE;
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

/* Near-miss (2 lines): the place of the GIF entry's address store of the last packet's control entry (0x0034F5AC,
 * see _rwDMAPutLastCtrl). */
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
