#include <rwcore.h>
#include <eetypes.h>
#include <eekernel.h>
#include <eeregs.h>
#include <libdma.h>
#include <libgraph.h>

enum { dmaBufferAlignment = 128 };

typedef void (*rwDMAYieldCallback)(RwBool blocked, RwUInt32 freeSpace);

extern void _rwDMAUnhook(void);
RwUInt128 *rwDMAVIFGate = NULL;
rwDMAYieldCallback rwDMAHYieldFunc = NULL;
RwUInt8 rwDMAMinVsyncCnt = 0;
RwUInt16 rwDMAPURefSize = 1024;
RwUInt128 *rwDMAbuf = NULL;
RwUInt32 rwDMAbufSize = 0;

RwInt32 rwVSYNCHandlerHid = -1;
RwInt32 rwDMAHandlerVIF1Hid = -1;
RwInt32 rwDMAHandlerGIFHid = -1;
RwUInt8 rwDMAOwnVSYNC = FALSE;
RwUInt8 rwDMAOwnVIF1 = FALSE;
RwUInt8 rwDMAOwnGIF = FALSE;
/* Four words after them that nothing refers to, the first 1 (names unknown) */
RwUInt32 D_006679E8 = 1;
RwUInt32 D_006679EC = 0;
RwUInt32 D_006679F0 = 0;
RwUInt32 D_006679F4 = 0;

RwUInt8 rwDMAWaited;
volatile RwUInt8 rwDMADispatching;
volatile RwUInt8 _rwDMAFlipPending;
RwUInt32 *rwDMADispatchPtr;
RwUInt32 *rwDMADispatchEnd;
RwUInt8 rwDMACurrentBuf;
RwUInt32 *rwDMADmaBufs[2];
RwUInt32 *rwDMABufCtrlPtr;

/* The open packet: its write position in the scratchpad (0x0066C270), the qword its GIF tag goes in (0x0066C274), the
 * last DMA tag written (0x0066C278), the scratchpad half being filled (0x0066C28C) and where in main memory it's
 * copied to (0x0066C290). */
RwUInt128 *D_0066C270;
RwUInt128 *D_0066C274;
RwUInt128 *D_0066C278;
volatile RwUInt8 D_0066C27E;
RwUInt128 *D_0066C28C;
RwUInt128 *D_0066C290;
/* The control entry of the last packet closed, written once its copy out of the scratchpad is waited for. */
RwUInt128 *D_0066C294;
RwUInt128 *D_0066C298;
RwUInt32 D_0066C29C;
RwUInt32 *D_0066C2A0;
/* The current buffer: its size (0x0066C2B0), the bottom and top of the space left in it (0x0066C2C4 and 0x0066C2C0)
 * and the end of the current block of control entries (0x0066C2C8). */
RwUInt32 D_0066C2B0;
RwUInt32 D_0066C2B8;
RwUInt32 D_0066C2BC;
RwUInt32 D_0066C2C0;
/* Byte cursor; queued integer commands do not alias its update (0x0034E0D0-0x0034E0DC). */
RwUInt8 *D_0066C2C4;
RwUInt32 *D_0066C2C8;
/* The open packet's start, GIF part, VIF direct tag and type (0x1101 VIF, 0x102 GIF, the top bit a DIRECT open). */
RwUInt128 *D_0066C2D0;
RwUInt128 *D_0066C2D4;
RwUInt32 D_0066C2D8;
RwUInt32 D_0066C2DC;
RwUInt8 D_0066C2F1;
RwUInt8 D_0066C27C;
/* The field the flip showed: written by the VSYNC handler, so volatile (the handler's odd-field arm keeps its store
 * out of the branch's delay slot, 0x0034D7F0) */
volatile RwUInt8 D_0066C27D;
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

/* the double buffer the flips show (name unknown) */
SkyFlipData D_008299A0;

/* An XYOFFSET register's OFY word */
#define SKYXYOFFSETY(_reg) (((RwUInt32 *)&(_reg))[1])

/* The flip's frame (0x0066C280) and the buffers it shows (0x0066C2E4), set by the flip's control entry. */
RwUInt8 D_0066C280;
/* Two words after it that nothing refers to (names unknown) */
RwUInt32 D_0066C284;
RwUInt32 D_0066C288;
SkyFlipData *D_0066C2E4;
void **D_0066C2F4;
RwUInt16 D_0066C2F8;
RwUInt16 D_0066C2FA;
/* the driver's $gp, for the handlers (func_0034F3E0 saves it), and a word after it that nothing refers to (names
 * unknown) */
RwUInt32 D_0066C2FC;
RwUInt32 D_0066C300;
/* the DMA tags a closed packet is chained with, built when the DMA opens: the calls into the VIF gate and the tags
 * after them (names unknown) */
RwUInt128 D_00829D70;
RwUInt128 D_00829D80;
RwUInt128 D_00829D90;
RwUInt128 D_00829DA0;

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

/* Control entry type, field and enumerator names invented. The first word selects the DMA channel and synchronization flags;
 * the second is the packet's address. Keep the command type distinct from the address word: in the
 * paired-entry write at 0x0034DC48, command stores can pass address stores, but the two addresses stay ordered. */
typedef enum DMAControlCode
{
    DMA_VIF_CHAIN = 0x1101,
    DMA_GIF_CHAIN = 0x102,
    DMA_PAIRED_VIF_CHAIN = 0x1121,
    DMA_PAIRED_GIF_CHAIN = 0x122
} DMAControlCode;

typedef struct DMAControlEntry
{
    DMAControlCode command;
    RwUInt32 address;
} DMAControlEntry;

/* Name and fields invented. Link entries use the same word buffer for commands and next-block
 * pointers (0x0034ED44, 0x0034ED58); the union view keeps their stores ordered with pointer globals. */
typedef union DMAControlWord
{
    RwUInt32 word;
    RwUInt32 *next;
} DMAControlWord;

/* Writes the last closed packet's VIF entry and its following GIF entry, if present. Plain braces:
 * a statement macro's loop note would align the else arm, unlike the game (0x0034F5BC). */
#define _rwDMAPutLastCtrl()                                                                                            \
    {                                                                                                                  \
        if (D_0066C298)                                                                                                \
        {                                                                                                              \
            DMAControlEntry *ctrl = (DMAControlEntry *)D_0066C2A0;                                                     \
            D_0066C2A0 = (RwUInt32 *)(ctrl + 1);                                                                       \
            ctrl[0].address = (RwUInt32)D_0066C294;                                                                    \
            ((DMAControlEntry *)D_0066C2A0)->address = (RwUInt32)D_0066C298;                                           \
            ctrl[0].command = DMA_PAIRED_VIF_CHAIN;                                                                    \
            ctrl[1].command = DMA_PAIRED_GIF_CHAIN;                                                                    \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            ((DMAControlEntry *)D_0066C2A0)->command = D_0066C29C;                                                     \
            ((DMAControlEntry *)D_0066C2A0)->address = (RwUInt32)D_0066C294;                                           \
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

/* Writes the last packet once its scratchpad copy completes. Inline helper, name invented:
 * a surrounding statement-macro loop changes the control-entry registers at 0x0034F590. */
static inline void _rwDMAWriteLastCtrl(void)
{
    if (D_0066C29C)
    {
        _rwDMAWaitSPR();
        _rwDMAPutLastCtrl();
        D_0066C294 = NULL;
        D_0066C298 = NULL;
        D_0066C29C = 0;
        D_0066C2A0 = NULL;
    }
}

/* TODO(#1553): the paired queue's polling loop has six NOPs before bc0f (0x0034E164-0x0034E17C).
 * Automatic short-loop padding produces five; spell out the observed delay until the original wait
 * variant is recovered. The reason for the extra instruction is unknown. These helper names are invented. */
#define _rwDMAWaitSPRSixNops()                                                                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if (*D8_CHCR & D_CHCR_STR_M)                                                                                   \
        {                                                                                                              \
            *D_PCR = 0x100;                                                                                            \
            __asm__ volatile("sync.l\n\tsync.p\n1:\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tbc0f 1b");                                                     \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

static inline void _rwDMAWriteLastCtrlSixNops(void)
{
    if (D_0066C29C)
    {
        _rwDMAWaitSPRSixNops();
        _rwDMAPutLastCtrl();
        D_0066C294 = NULL;
        D_0066C298 = NULL;
        D_0066C29C = 0;
        D_0066C2A0 = NULL;
    }
}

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
static inline RwUInt32 rwDMAGetPathsBusy(void)
{
    RwUInt32 vif1Dma = ((RwInt32)*D1_CHCR >> 8) & 1;
    RwUInt32 gifDma = (*D2_CHCR & D_CHCR_STR_M) ? vif1Dma | 2 : vif1Dma;
    RwUInt32 vif1 = (*VIF1_STAT & 0x1F000003) ? gifDma | 4 : gifDma;
    RwUInt32 vu1Stat;

    __asm__ volatile("cfc2.ni %0, $vi29" : "=r"(vu1Stat));
    return (vu1Stat & 0x100) ? vif1 | 8 : vif1;
}

/* The DMA end handler for VIF1 and the GIF (and called with -1 to start the queue): unless a transfer is still running
 * or a flip waits for its VSYNC, it dispatches the queued control entries in turn. A VIF/GIF pair (0x1121, 0x122)
 * waits for both paths to be idle and starts the two together with PATH3 masked; a VIF (0x1101) or GIF (0x102) entry
 * starts its transfer; 0x40/0x41 queue a flip, 0x42 releases packet references, 0x4F calls back and 0x7F links to
 * the next block of entries. The PATH3 waits are `for (;;) { if (...) break; }`: they test once before the loop
 * (0x0034D34C, 0x0034D3B4), as a `while (...);` doesn't. The paths-busy waits are an inline function, not a
 * do { } while (0) statement macro: the macro's loop note stops expand_end_loop from moving a loop's exit test, and the
 * game's waits are a while loop whose test (the paths read, then APATH) was moved behind its body and, holding an
 * asm with operands, never copied ahead of it by jump.c (the entry jump into the test, 0x0034D2DC, and the body's busy
 * test above it, 0x0034D2E8). The flip cases store D_0066C2E4 before the flag (its load leads the flag's store,
 * 0x0034D590): plain stores, but for the volatile flag and D_0066C27E. 0x21 reads the queue's tag addresses as
 * pointers: with the u_int the DMA registers are, each load would wait for the GIF_MODE store (0x0034D37C). Spimdisasm
 * flags the function as handwritten for the `ei` alone: the rest is ee-gcc's (the caller-saves, the movz
 * if-conversions), so it's C with inline asm.
 * TODO(#1570): the waits' `while (busy = ..., !apath) if (!busy) goto ...;` inside for (;;) and 0x21's void * reads give
 * the game's code exactly; the original's own form of either (a queue entry type, a wait macro) isn't known. */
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

                for (;;)
                {
                    while (busy = rwDMAGetPathsBusy(), !(*GIF_STAT & GIF_STAT_APATH_M))
                    {
                        if (!busy)
                            goto pathsIdle;
                    }
                }
            pathsIdle:
                MAKE128(ltmp, 0L, 0x06008000L);
                *VIF1_FIFO = ltmp;
                rwDMASyncL();
                for (;;)
                {
                    if (*GIF_STAT & GIF_STAT_M3P_M)
                        break;
                }
                *GIF_MODE = GIF_MODE_IMT_M;
                *D2_TADR = (u_int)((void **)rwDMADispatchPtr)[3];
                *D2_QWC = 0;
                *D2_CHCR = 0x104;
                *D1_TADR = (u_int)((void **)rwDMADispatchPtr)[1];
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

                for (;;)
                {
                    while (busy = rwDMAGetPathsBusy(), !(*GIF_STAT & GIF_STAT_APATH_M))
                    {
                        if (!busy)
                            goto gifIdle;
                    }
                }
            gifIdle:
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
                if (cmd & 0x0FFFF000)
                    *(RwInt32 *)rwDMADispatchPtr[1] -= (cmd & 0x0FFFF000) >> 12;
                else
                    (*(RwInt32 *)rwDMADispatchPtr[1])--;
                break;
            }
            case 0x40:
                D_0066C2E4 = (SkyFlipData *)rwDMADispatchPtr[1];
                _rwDMAFlipPending = TRUE;
                D_0066C280 = 0;
                D_0066C27E--;
                break;
            case 0x41:
                D_0066C2E4 = (SkyFlipData *)rwDMADispatchPtr[1];
                _rwDMAFlipPending = TRUE;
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
 * first store, 0x0034DC6C, and moves the control pointer on twice, 0x0034DC94). */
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

/* The buffer swap's DI variant declares Status as an early-clobber output; the compiler keeps the mask
 * across both calls and chooses $v0 for Status (0x0034DE90, 0x0034DF50). The DI()/EI() instructions require
 * assembly. TODO(#1488): recover the original SDK helper; the other DI() sites still lack a declared clobber.
 * These private helper names and statement-macro boundaries are inferred. */
#define _rwDMADisableInterrupts() \
    MACRO_START \
    { \
        RwUInt32 status; \
        __asm__ volatile(".set push\n\t.set noreorder\n" \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 %0, $12\n\tand %0, %0, %1\n\tnop\n\tbnez %0, 1b\n\tnop\n" \
                         ".set pop" : "=&r"(status) : "r"(0x00010000) : "memory"); \
    } \
    MACRO_STOP

/* Start allocating in the current DMA buffer again. The statement boundary keeps the cache-invalidation
 * range calculation after publication of the new cursors (0x0034DF24-0x0034DF38). */
#define _rwDMAResetCurrentBuffer() \
    MACRO_START \
    { \
        rwDMABufCtrlPtr = rwDMADmaBufs[rwDMACurrentBuf]; \
        D_0066C2C8 = (RwUInt32 *)((RwUInt32)rwDMADmaBufs[rwDMACurrentBuf] + 0x78); \
        D_0066C2C4 = (RwUInt8 *)rwDMADmaBufs[rwDMACurrentBuf] + 0x80; \
        D_0066C2B8 = D_0066C2C0 = (RwUInt32)rwDMABufCtrlPtr + D_0066C2B0; \
        D_0066C270 = NULL; \
        D_0066C274 = NULL; \
    } \
    MACRO_STOP

void func_0034DD70(void)
{
    RwUInt32 freeSpace;
    RwBool busy;

    func_0034D8F8();
    _rwDMAWriteLastCtrl();

    freeSpace = D_0066C2C0 - (RwUInt32)D_0066C2C4;
    do
    {
        busy = FALSE;
        /* Poll shared queue bounds through volatile accesses while dispatch may advance. */
        if (*(RwUInt32 *volatile *)&rwDMADispatchPtr != *(RwUInt32 *volatile *)&rwDMADispatchEnd || rwDMADispatching)
            busy = TRUE;
        if (rwDMAHYieldFunc)
            rwDMAHYieldFunc(busy, freeSpace);
    } while (busy);

    _rwDMADisableInterrupts();
    rwDMADispatchPtr = rwDMADmaBufs[rwDMACurrentBuf];
    rwDMADispatchEnd = rwDMABufCtrlPtr;
    EI();

    rwDMACurrentBuf ^= 1;
    _rwDMAResetCurrentBuffer();
    InvalidDCache(rwDMADmaBufs[rwDMACurrentBuf], (RwUInt8 *)rwDMADmaBufs[rwDMACurrentBuf] + D_0066C2B0 - 1);

    _rwDMADisableInterrupts();
    rwDMAHandler(-1);
    EI();
}

/* Queues one control entry, allocating a new control block when needed. */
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
        RwUInt32 block = ((RwUInt32)D_0066C2C4 + 0x3F) & ~0x3F;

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
            D_0066C2C4 = (RwUInt8 *)(block + 0x80);
            rwDMABufCtrlPtr = (RwUInt32 *)block;
            rwDMABufCtrlPtr[0] = cmd;
            rwDMABufCtrlPtr[1] = (RwUInt32)addr;
            rwDMABufCtrlPtr += 2;
        }
    }
}

/* Queues a VIF/GIF control entry pair. Its scratchpad wait uses the distinct delay tracked above.
 * Publish both new block limits before writing the link entry (0x0034E284-0x0034E290). */
void func_0034E100(RwUInt32 a, RwUInt32 b)
{
    if ((RwUInt32)D_0066C270 | (RwUInt32)D_0066C274)
        func_0034D8F8();
    _rwDMAWriteLastCtrlSixNops();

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
        RwUInt32 block = ((RwUInt32)D_0066C2C4 + 0x3F) & ~0x3F;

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
            D_0066C2C4 = (RwUInt8 *)(block + 0x80);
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

/* Opens a GIF packet of count quadwords in main memory, after a GIF tag in the scratchpad that points at it: an open
 * GIF packet is grown if the space allows, else the open VIF packet with a GIF part gets its GIF part ended and
 * pointed here. The size is counted with the tag's quadword and the retry passes it back without (0x0034E948): a
 * tail call. The new control block is func_0034E968's: the free-space cursor aligned in place, the link words through
 * the union view and the cursor read back from D_0066C2C4 (0x0034E89C-0x0034E8CC); the space found is then aligned
 * into start, and the packet's start is the cursor again, as the game's registers have them ($a0 and $a2,
 * 0x0034E8D8-0x0034E904).
 * The D_0066C274 arm stores its start into D_0066C270 before resetting it to the scratchpad base (0x0034E848).
 * The D_0066C274 arm's start is a variable of its own: local to the arm's block, local-alloc ties it to the aligned
 * cursor it's taken from and keeps it in $v1 (0x0034E824-0x0034E864), where the function's start, a global pseudo,
 * conflicted with the 0x102 type's constant there and took $t2 from the PRE register.
 * The arms compute count << 4 themselves and copy it to the PRE register for their later uses as the game does (see
 * the final test). The free arm sets D_0066C290 before D_0066C2D0: of two stores of one value the last, where it
 * dies, issues first (0x0034E924). */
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
                D_0066C2C4 = (RwUInt8 *)((RwUInt32)D_0066C290 + (count << 4) + (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C);
                return TRUE;
            }
        }
        if (D_0066C274)
        {
            RwUInt32 used = (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C;
            RwUInt32 start;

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
                D_0066C270 = (RwUInt128 *)start;
                MAKE128(ltmp, 0L, ((u_long)start << 32) | 0x20000000);
                *D_0066C274 = ltmp;
                D_0066C2C4 = (RwUInt8 *)(start + (count << 4));
                D_0066C2DC = 0x102;
                D_0066C290 = (RwUInt128 *)start;
                D_0066C270 = D_0066C28C;
                return TRUE;
            }
        }
        func_0034D8F8();
    }

    if (rwDMABufCtrlPtr != D_0066C2C8)
        free = (RwUInt32)D_0066C2C4;
    else
    {
        free = ((RwUInt32)D_0066C2C4 + 0x3F) & ~0x3F;

        if (free + 0x80 < D_0066C2C0)
        {
            DMAControlWord *ctrl = (DMAControlWord *)rwDMABufCtrlPtr;

            ctrl[1].next = (RwUInt32 *)free;
            rwDMABufCtrlPtr = (RwUInt32 *)free;
            D_0066C2C8 = (RwUInt32 *)(free + 0x78);
            ctrl[0].word = 0x7F;
            D_0066C2C4 = (RwUInt8 *)(free + 0x80);
            free = (RwUInt32)D_0066C2C4;
        }
        else
            free = 0;
    }
    if (free)
    {
        start = (free + 0x8F) & ~0x7F;
        if (start + ((count - 1) << 4) <= D_0066C2C0)
        {
            free = start - 0x10;
            D_0066C2C4 = (RwUInt8 *)(free + (count << 4));
            D_0066C270 = D_0066C28C;
            D_0066C2DC = 0x102;
            D_0066C290 = (RwUInt128 *)free;
            D_0066C2D0 = (RwUInt128 *)free;
            return TRUE;
        }
    }
    /* The game computes (count << 4) + 0x130 here (0x0034E930), but not as the arms' count << 4: written so, the
     * expression is anticipated on every path from the 0x102 test and gcse's PRE inserts it at the end of the test's
     * block, so the D_0066C274 arm reuses it instead of computing it itself and copying it to $t2 as the game does
     * (0x0034E604). A sum of its own keeps it from gcse, and combine folds its three insns into the shift and one
     * add (simplify_shift_const's (ashift (plus x c) n), split back into two). The exact constants are inferred. */
    if (D_0066C2B0 < ((count + 0x14) << 4) - 0x10)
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
 * The free-space cursor is reused for the aligned control block so both paths retain it in $a1.
 * Link words use the integer/pointer union view above, keeping the writes to the link and buffer globals ordered. */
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
                D_0066C2C4 = (RwUInt8 *)((RwUInt32)D_0066C290 + (count << 4) + (RwUInt32)D_0066C270 - (RwUInt32)D_0066C28C);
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
        free = (RwUInt32)D_0066C2C4;
    else
    {
        free = ((RwUInt32)D_0066C2C4 + 0x3F) & ~0x3F;

        if (free + 0x80 < D_0066C2C0)
        {
            DMAControlWord *ctrl = (DMAControlWord *)rwDMABufCtrlPtr;

            ctrl[1].next = (RwUInt32 *)free;
            rwDMABufCtrlPtr = (RwUInt32 *)free;
            D_0066C2C8 = (RwUInt32 *)(free + 0x78);
            ctrl[0].word = 0x7F;
            D_0066C2C4 = (RwUInt8 *)(free + 0x80);
            free = (RwUInt32)D_0066C2C4;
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
            D_0066C2C4 = (RwUInt8 *)(start + (count << 4));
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
    if (top > (RwUInt32)D_0066C2C4)
    {
        D_0066C2B8 = D_0066C2C0;
        D_0066C2C0 = top;
        return (void *)top;
    }

    used = ((RwUInt32)D_0066C2C4 - (RwUInt32)D_0066C290 + 0x9F) & ~0x7F;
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

/* Closes the current packet and drains pending DMA work before removing the handlers. */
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

/* Starts the control entries at the start of a DMA buffer, its packets after the first control block, with the
 * space up to the end given (name and statement boundaries inferred: the statement macro's loop notes keep gcc's
 * scheduler from moving its stores among the hook's others, as the game has them, 0x0034F7C8-0x0034F7EC). */
#define _rwDMAOpenBuffer(_buf, _end)                                                                                       MACRO_START                                                                                                            {                                                                                                                          rwDMABufCtrlPtr = (RwUInt32 *)(_buf);                                                                                  D_0066C270 = NULL;                                                                                                     D_0066C2C8 = (RwUInt32 *)(_buf) + 30;                                                                                  D_0066C2C4 = (RwUInt8 *)((_buf) + 8);                                                                                  D_0066C2C0 = (RwUInt32)(_end);                                                                                         D_0066C2B8 = (RwUInt32)(_end);                                                                                         D_0066C274 = NULL;                                                                                                 }                                                                                                                      MACRO_STOP

/* Sets the DMA buffers up in rwDMAbuf (the driver's own 1MB, unless _rwDMAPreAlloc gave a size or a buffer): the VIF
   gate's 0x800 bytes, then the two packet buffers sharing what the PU references leave (0x0034F6F0, named as
   _rwDMAUnhook's counterpart). The buffer's cursors are set by a statement macro (its loop notes are scheduling
   barriers: without them gcc moves the cursors' sums and the gate's address up among the stores,
   0x0034F7C8-0x0034F7F0), and the gate's address is read into a local ahead of the two zeroed counters (0x0034F7F0).
   The open packet's start is cleared after the macro, with the other packet state, not inside it: the macro's end
   note then makes that store the barrier, so the gate's load and the clearing value's zero issue together after it
   and the pcpyld falls between the counters' stores (0x0034F7FC). The macro sets the end's D_0066C2C0 before its
   D_0066C2B8: of two stores of one value the last, where it dies, issues first (0x0034F7E0). */
RwBool _rwDMAHook(void)
{
    RwUInt32 bufSize;
    RwUInt128 *buf;
    RwUInt32 half;
    RwUInt128 *gate;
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
    bufSize -= 0x800 + rwDMAPURefSize * 4;
    buf += 0x80;
    rwDMADmaBufs[0] = (RwUInt32 *)buf;
    rwDMACurrentBuf = 0;
    half = (bufSize >> 1) & ~(dmaBufferAlignment - 1);
    D_0066C2F8 = 0;
    D_0066C2B0 = half;
    rwDMADmaBufs[1] = (RwUInt32 *)((RwUInt32)buf + half);
    D_0066C2F4 = (void **)((RwUInt32)rwDMADmaBufs[1] + half);
    D_0066C2FA = 0;
    _rwDMAOpenBuffer(buf, rwDMADmaBufs[1]);
    D_0066C2D0 = NULL;
    gate = rwDMAVIFGate;
    D_0066C2D8 = 0;
    D_0066C2DC = 0;

    for (i = 127; i >= 0; i--)
    {
        MAKE128(ltmp, 0L, 0L);
        gate[i] = ltmp;
    }

    /* FLUSH, then MSKPATH3 (VIF code 0x06, 0x0034F860) */
    MAKE128(ltmp, 0x0600000000000000L, 0x11000000L);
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

    SyncDCache(rwDMAVIFGate, (void *)(D_0066C2B0 * 2 + (RwUInt32)rwDMAVIFGate + 0x800 - 1));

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
    if (top > (RwUInt32)D_0066C2C4)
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

/* Resets the VIFs, the GIF and VU0 and VU1, then the GS path and the DMA controller. Name invented. It follows the DMA
 * code (0x0034FDF0, after _rwDMAPreAlloc), and the device start (basky.c's SkyDeviceSystemStart) calls it where an earlier
 * definition in its own file would be inlined (0x00358F48). The VU resets are written to VU0's FBRST control register
 * with ctc2, which ee-gcc never emits (0x0034FE1C-0x0034FE34). */
void func_0034FDF0(void)
{
    u_int vu1;
    u_int vu0;

    *VIF1_FBRST = 1;
    *VIF0_FBRST = 1;
    *GIF_CTRL = 1;
    /* reset VU1, then VU0 */
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu1));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu1 | 0x200));
    __asm__("cfc2.ni %0, $vi28" : "=r"(vu0));
    __asm__ volatile("ctc2.ni %0, $vi28" : : "r"(vu0 | 0x2));
    sceGsResetPath();
    sceDmaReset(1);
}
