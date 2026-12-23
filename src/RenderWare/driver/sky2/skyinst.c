#include <rwcore.h>
#include <eetypes.h>
#include <eekernel.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/sky2/skyinst.c#1 $";

typedef struct SkyDispatchModel SkyDispatchModel;

/* The 2D dispatch models: the function that opens a VU1 batch and the microcode of each primitive (names invented;
 * addCopyVU1Line passes the second word at 0x00364554, addCopyVU1Triangle the third at 0x003646C4) */
struct SkyDispatchModel
{
    RwBool (*openVU1)(RwInt32 kind, RwInt32 numQwords, RwBool numPrims, RwInt32 primType, const void *code,
                      const void *data);
    const void *lineCode;
    const void *triangleCode;
};
typedef void (*SkyCopyIndexedPrimitive)(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwImVertexIndex *, RwInt32);

enum { rxSKYTRANSTYPEFOG = 1, rxSKYTRANSTYPEISO = 8 };
extern const SkyDispatchModel dispatchModel2DFog;
extern const SkyDispatchModel dispatchModel2DNoFog;
typedef void (*SkyCopyPrimitive)(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwInt32);
// Invented name: the non-indexed counterpart of SkyAddCopyVU1IndPrimFuncArray, just before it
extern SkyCopyPrimitive SkyAddCopyVU1PrimFuncArray[];
extern SkyCopyIndexedPrimitive SkyAddCopyVU1IndPrimFuncArray[];
extern void initVu1DispatchStuff(void);
extern void addCopyVU1Line(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwIm2DVertex *);
extern void addCopyVU1Triangle(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwIm2DVertex *, RwIm2DVertex *);

extern RwUInt128 *_rwDMAPktPtr;

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_LOCAL_PKT(_q) MACRO_START { *pkt++ = (_q); } MACRO_STOP
/* The local packet pointer's write back. TODO(#1514): a statement macro of its own, as the game's schedule shows: the
 * store comes before the epilogue's restores (0x00363E10, 0x003640F8), which only a barrier after it gives */
#define CLOSE_LOCAL_PKT() MACRO_START { _rwDMAPktPtr = pkt; } MACRO_STOP
#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP

extern void closeVU1Batch(void);
extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
extern u_long skyPrim_State;

RwUInt128 skyVU1ContinueQW = 0;
RwUInt128 skyDmaCnt10Tag = 0;
RwUInt128 skyVU1CloseCntTag = 0;
RwUInt128 skyVU1CntTag = 0;
RwUInt128 skyDmaRet1Tag = 0;
RwUInt128 gifTag128 = 0; /* the GIF tag's shadow, PRIM in bits 47-57 (GTA III's RW patches PRIM into gifTagPrim128 instead) */

RwUInt128 skyGifTagCopy = 0;
RwUInt128 skyVifFlush3QW = 0;
/* the VU1 code's initial upload, SyncDCache'd with the qwords after it (0x00364508) */
RwUInt128 skyVU1InitUpload[2] = {0};
RwUInt128 runCmd128 = 0; /* the VIF command that starts the VU1 code (GTA III's name) */
RwUInt128 skyVifFlushQW = 0;
RwUInt128 skyZeroQW = 0;
/* the clip planes' scales the camera sets (GTA III's names) */
RwUInt128 skyClipVect1 = 0;
RwUInt128 skyClipVect2 = 0;
RwUInt128 skyCClipVect1 = 0;
RwUInt128 skyCClipVect2 = 0;
RwUInt128 skyNearClipQW = 0;
RwUInt128 skyFarClipQW = 0;
RwUInt128 skyGuardScaleFogQW = 0;
RwUInt128 skyCamSizeZScaleQW = 0;
RwUInt128 skyZShiftQW = 0;
RwUInt128 skyScreenCentreQW = 0;
RwUInt128 skyVifBaseOffsetQW = 0;

RwUInt128 skyVifFlushHighQW = 0;
RwUInt128 skyDmaCnt0Tag = 0;
RwUInt128 skyColScale = 0;
RwUInt128 skyColScaleModulated = 0;
RwUInt128 skyVU1HeaderUnpackTag = 0;
RwUInt128 skyVU1MatrixUnpackTag = 0;
RwUInt128 skyScreenOffsetQW = 0;

// The transform flag byte (the SDK's skyTransType, 0x00366A20).
RwUInt8 skyTransType = 0;
const void *skyUploadedCode = NULL; /* the VU1 code last sent */
/* the material pipelines' and render states' VU1 settings (ps2allmaterial.c, basky.c; RenderWare's names) */
RwUInt32 skyUserSwitch1 = 0;
RwUInt32 skyUserSwitch2 = 0;
RwBool skyTSClipperMode = FALSE;
RwBool skyTLClipperMode = TRUE;
RwUInt32 maxCopyLinePacketSize = 0; /* GTA III's name; unsigned: the batch size search compares unsigned (0x00364424) */
RwUInt32 maxCopyTriPacketSize = 0; /* GTA III's name */
/* four words after it that nothing refers to, the first two 1 (names invented) */
RwUInt32 skyInstUnused1 = 1;
RwUInt32 skyInstUnused2 = 1;
RwUInt32 skyInstUnused3 = 0;
RwUInt32 skyInstUnused4 = 0;

/* The 2D dispatch models' openVU1 (name invented): reserves the batch's packet space and sends the qwords that start
 * it, the GIF tag with the primitive's PRIM among them, and an MPG of the batch's microcode when another one is loaded */
RwBool openVU1Batch2D(RwInt32 kind, RwInt32 numQwords, RwBool numPrims, RwInt32 primType, const void *code,
                      const void *data)
{
    RwInt32 batchQW = numQwords * numPrims + 9;
    RwInt32 size = kind * ((RwUInt32)(numPrims + 15) >> 4);
    RwUInt128 ltmp;
    u_long tmp;

    size += batchQW;
    _rwDMAOpenVIFPkt(0, skyUploadedCode == code ? size + 12 : size + 13);

    ADD_TO_PKT(skyVU1CntTag);
    tmp = 0x01000404L;
    MAKE128(ltmp, 0x11000000L, tmp);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(skyVU1HeaderUnpackTag);
    ADD_TO_PKT(skyScreenOffsetQW);
    ((RwUInt32 *)&gifTag128)[1] = (((RwUInt32 *)&gifTag128)[1] & 0xFC007FFF) |
                                   ((RwInt32)((skyPrim_State | (RwUInt32)primType) & 0x7FF) << 15);
    ADD_TO_PKT(gifTag128);
    if (skyPrim_State & 0x10)
        ADD_TO_PKT(skyColScaleModulated);
    else
        ADD_TO_PKT(skyColScale);
    ADD_TO_PKT(skyVU1CntTag);
    ADD_TO_PKT(skyVifBaseOffsetQW);
    if (skyUploadedCode != code)
    {
        tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;
        MAKE128(ltmp, 0L, tmp);
        ADD_TO_PKT(ltmp);
        skyUploadedCode = code;
    }

    return TRUE;
}

/* skyinst.dsm's 2D programs */
extern const RwUInt32 vu_005A2A50[];
extern const RwUInt32 vu_005A2C50[];
extern const RwUInt32 vu_005A2EC0[];
extern const RwUInt32 vu_005A3020[];

const SkyDispatchModel dispatchModel2DNoFog = {openVU1Batch2D, vu_005A2EC0, vu_005A3020};
const SkyDispatchModel dispatchModel2DFog = {openVU1Batch2D, vu_005A2A50, vu_005A2C50};

/* A matrix row as a quadword, x and y in the low half, z in both words of the high one, through the caller's vec,
 * tmp, tmp1 and ltmp as the GIF macros use theirs: the row pointer is the function's (assigned per row, so global
 * allocation gives it a register after the rows' words: y's load reuses the pointer's, 0x00363B80) */
#define V3D_TO_PKT(_v)                                                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        vec = (_v);                                                                                                    \
        tmp = *(const RwUInt32 *)&vec->x | ((u_long)*(const RwUInt32 *)&vec->y << 32);                                 \
        tmp1 = *(const RwUInt32 *)&vec->z | ((u_long)*(const RwUInt32 *)&vec->z << 32);                                \
        MAKE128(ltmp, tmp1, tmp);                                                                                      \
        ADD_TO_LOCAL_PKT(ltmp);                                                                                        \
    }                                                                                                                  \
    MACRO_STOP

/* The batch's copy of the GIF tag shadow (skyGifTagCopy) and its send (name invented). TODO(#1514): a statement macro of
 * its own, as the game's schedule shows: the copy's address is only set up after the PRIM field's store (0x00363CB8),
 * which only a barrier before it gives */
#define ADD_GIFTAG_COPY_TO_LOCAL_PKT()                                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        skyGifTagCopy = gifTag128;                                                                                     \
        ADD_TO_LOCAL_PKT(skyGifTagCopy);                                                                               \
    }                                                                                                                  \
    MACRO_STOP

/* Opens a VU1 batch with a matrix (name invented): as openVU1, with the matrix's rows, the qwords at 0x00601050 and
 * numQwords qwords of data in the batch header; no caller in the game.
 * The size is the + 20 one unless the code was the last one sent or there is none, as the game tests (0x00363AE4: the
 * + 20 set before both branches; a conditional expression gives a movn). The data's copy is pointer and increment
 * apart: *data++ in ADD_TO_LOCAL_PKT's do-while gives other registers to the unrolled loop */
RwBool openVU1MatrixBatch(RwInt32 primType, const void *code, const RwMatrix *matrix, const RwUInt128 *data,
                     RwUInt32 numQwords)
{
    RwUInt128 *pkt;
    RwUInt128 ltmp;
    u_long tmp, tmp1;
    const RwV3d *vec;
    RwUInt32 size;

    size = numQwords + 20;
    if (skyUploadedCode == code || !code)
        size = numQwords + 19;
    _rwDMAOpenVIFPkt(0, size);
    pkt = _rwDMAPktPtr;

    ADD_TO_LOCAL_PKT(skyVU1CntTag);
    tmp = 0x11000000L;
    MAKE128(ltmp, tmp, tmp);
    ADD_TO_LOCAL_PKT(ltmp);
    tmp = 0x1000000DL;
    tmp1 = 0x6C0D03F001000404L;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_LOCAL_PKT(ltmp);
    V3D_TO_PKT(&matrix->right);
    V3D_TO_PKT(&matrix->up);
    V3D_TO_PKT(&matrix->at);
    V3D_TO_PKT(&matrix->pos);
    ADD_TO_LOCAL_PKT(skyNearClipQW);
    ADD_TO_LOCAL_PKT(skyFarClipQW);
    ADD_TO_LOCAL_PKT(skyGuardScaleFogQW);
    ADD_TO_LOCAL_PKT(skyCamSizeZScaleQW);
    ADD_TO_LOCAL_PKT(skyZShiftQW);
    ADD_TO_LOCAL_PKT(skyScreenCentreQW);
    ((RwUInt32 *)&gifTag128)[1] = (((RwUInt32 *)&gifTag128)[1] & 0xFC007FFF) |
                                   ((RwInt32)((skyPrim_State | (RwUInt32)primType) & 0x7FF) << 15);
    ADD_GIFTAG_COPY_TO_LOCAL_PKT();
    ADD_TO_LOCAL_PKT(skyZeroQW);
    ADD_TO_LOCAL_PKT(skyZeroQW);
    ADD_TO_LOCAL_PKT(skyVU1CntTag);
    ADD_TO_LOCAL_PKT(skyVifBaseOffsetQW);
    while (numQwords--)
    {
        ADD_TO_LOCAL_PKT(*data);
        data++;
    }
    if (code && skyUploadedCode != code)
    {
        tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;
        MAKE128(ltmp, 0L, tmp);
        ADD_TO_LOCAL_PKT(ltmp);
        skyUploadedCode = code;
    }
    CLOSE_LOCAL_PKT();

    return TRUE;
}

/* Takes the DMA packet's write position as the local packet and starts it with a DMA cnt tag of qwc qwords (name
 * invented). TODO(#1514): a statement macro of its own, as the game's schedule shows: the tag's constant and zero
 * only come after the packet pointer's load (0x00363E94), which only a barrier on the load gives */
#define OPEN_LOCAL_PKT_CNT(qwc)                                                                                        \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        pkt = _rwDMAPktPtr;                                                                                              \
        tmp = (u_long)((qwc) | 0x10000000);                                                                            \
        MAKE128(ltmp, 0L, tmp);                                                                                        \
        ADD_TO_LOCAL_PKT(ltmp);                                                                                        \
    }                                                                                                                  \
    MACRO_STOP

/* Opens a VU1 batch for the PS2All atomic pipeline's lights (name invented; ps2allatomic.c calls it with the lighting
 * packet): the matrix's rows (when there is one), the qwords at 0x00601070 and numQwords qwords of data.
 * The header's qword count is the matrix's plus 4, a variable set once (so local-alloc ties the UNPACK code's shifts
 * to it, $s1 at 0x00363ECC). The DMA count is written header + 2 + data + 1: fold moves the 2 onto numQwords (the
 * game's numQwords + 2, then + header, 0x00363E7C; next to the header, cse folds it into numMatrix + 6), and the + 1
 * is computed before the call, the count crossing it in $s0 (the delay slot's addiu, 0x00363E90). The UNPACK code's
 * constant goes before addr (0x00363EDC). The data's copy as openVU1MatrixBatch's */
RwBool openVU1LightingBatch(const RwMatrix *matrix, const RwUInt128 *data, RwUInt32 numQwords)
{
    RwUInt128 *pkt;
    RwUInt128 ltmp;
    u_long tmp, tmp1;
    const RwV3d *vec;
    RwUInt32 numMatrix = 6;
    RwUInt32 addr = 0x3F0;
    RwUInt32 numHeader;
    RwUInt32 size;

    if (!matrix)
    {
        numMatrix = 0;
        addr = 0x3F6;
    }
    numHeader = numMatrix + 4;
    size = numHeader + 2 + numQwords + 1;
    _rwDMAOpenVIFPkt(0, size + 2);

    OPEN_LOCAL_PKT_CNT(size);
    ADD_TO_LOCAL_PKT(skyVifFlushHighQW);
    tmp1 = ((u_long)((numHeader << 16) | 0x6C000000 | addr) << 32) | 0x01000404L;
    MAKE128(ltmp, tmp1, 0L);
    ADD_TO_LOCAL_PKT(ltmp);
    if (matrix)
    {
        V3D_TO_PKT(&matrix->right);
        V3D_TO_PKT(&matrix->up);
        V3D_TO_PKT(&matrix->at);
        V3D_TO_PKT(&matrix->pos);
        ltmp = 0;
        ADD_TO_LOCAL_PKT(ltmp);
        ADD_TO_LOCAL_PKT(ltmp);
    }
    ADD_TO_LOCAL_PKT(skyGuardScaleFogQW);
    ADD_TO_LOCAL_PKT(skyCamSizeZScaleQW);
    ADD_TO_LOCAL_PKT(skyZShiftQW);
    ADD_TO_LOCAL_PKT(skyScreenCentreQW);
    ADD_TO_LOCAL_PKT(skyVifBaseOffsetQW);
    while (numQwords--)
    {
        ADD_TO_LOCAL_PKT(*data);
        data++;
    }
    CLOSE_LOCAL_PKT();

    return TRUE;
}

/* Ends a VU1 dispatch: the qwords initVu1DispatchStuff builds at 0x00600F70, 0x00600F60 and 0x00600FF0 around a
 * FLUSH. Name invented. */
void closeVU1Batch(void)
{
    RwUInt128 ltmp;

    ADD_TO_PKT(skyVU1CntTag);
    MAKE128(ltmp, 0L, 0x11000000L);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(skyVU1CloseCntTag);
    ADD_TO_PKT(skyVifFlushQW);
}
extern const RwVideoMode *skyCurrentVideoMode;
/* the guard band's half size: a literal both this file and the other sky2 file use (the game's one
 * pool entry at 0x663240 is the linker sharing them) */
#define SKYGUARDBANDHALFSIZE ((RwReal)2047.9374f)
#define QWFLOATS(_q) ((RwReal *)&(_q))
#define QWWORDS(_q) ((RwUInt32 *)&(_q))

/* Builds the VU1 dispatch's constant qwords: the DMA and VIF tags the dispatches send, the guard band's scale and
 * the batch sizes that fit VU1's memory (name from _rwSkyOverloadPipelines' call, 0x00366A08). The tags here are
 * per the VIF codes they hold (0x11 FLUSH, 0x15 MSCALF, 0x17 MSCNT, 0x6C UNPACK V4-32). Each tag is written straight
 * into its global (the asm's output a pseudo of its own, which local-alloc leaves to the stack when it runs out of
 * registers: the game makes them all first and spills six, 0x003641D0-0x0036428C), the nonzero high halves through
 * tmp1. The guard band's scale comes after the UNPACK tags: its stores are then the first of the floats' and its
 * address registers short-lived ($s5 and $v1, 0x00364330), which leaves six tags (skyVU1MatrixUnpackTag to skyVU1CntTag) on the
 * stack and gives skyVU1InitUpload + 16's %hi (gcse's PRE copy at the end of the first block) $s5 across the batch-size
 * loops (0x003643B0). The clip qwords' values are float literals (the .lit4 loads at 0x00364354 and 0x00364378): a
 * constant isn't a load before sched2, so it waits for the scale's stores there, where a global's load ahead of them
 * has to stay ahead.
 * The batch sizes count up past the last one that fits and step back (the restore store after each loop,
 * 0x00364430), with the 32 on the GIF tags' term: the vertices' qwords and the 32 in a term of their own after it,
 * whose literal fold moves onto the first term, so the sum adds the tags' term first (0x0036441C-0x00364420).
 * skyVifFlushQW's high half is tmp1's zero, set after tmp (cse would otherwise make tmp1's 0x11000000 its low half),
 * and the upload's first qword is zeroed before its tag, so cse bases the tail on &skyVU1InitUpload[1] (0x003644C8). */
void initVu1DispatchStuff(void)
{
    u_long tmp, tmp1;

    tmp = 0x1000000DL;
    tmp1 = (u_long)0x6C0D03F0 << 32;
    MAKE128(skyVU1MatrixUnpackTag, tmp1, tmp);
    tmp = 0x10000003L;
    tmp1 = (u_long)0x6C0303F9 << 32;
    MAKE128(skyVU1HeaderUnpackTag, tmp1, tmp);
    QWFLOATS(skyGuardScaleFogQW)[0] =
        (RwReal)skyCurrentVideoMode->width / (SKYGUARDBANDHALFSIZE - (RwReal)(skyCurrentVideoMode->width >> 1));
    QWFLOATS(skyGuardScaleFogQW)[1] =
        (RwReal)skyCurrentVideoMode->height / (SKYGUARDBANDHALFSIZE - (RwReal)(skyCurrentVideoMode->height >> 1));
    MAKE128(skyZeroQW, 0L, 0L);
    tmp = ((u_long)0x30004000 << 32) | 1;
    tmp1 = 0x412L;
    MAKE128(gifTag128, tmp1, tmp);
    tmp = 0x10000001L;
    MAKE128(skyVU1CloseCntTag, 0L, tmp);
    tmp = 0x60000001L;
    MAKE128(skyDmaRet1Tag, 0L, tmp);
    tmp = 0x10000001L;
    MAKE128(skyVU1CntTag, 0L, tmp);
    tmp = 0x1000000AL;
    MAKE128(skyDmaCnt10Tag, 0L, tmp);
    tmp = ((u_long)0x15000000 << 32) | 0x11000000;
    MAKE128(runCmd128, 0L, tmp);
    tmp = ((u_long)0x17000000 << 32) | 0x10000000;
    MAKE128(skyVU1ContinueQW, 0L, tmp);
    tmp = 0x11000000L;
    MAKE128(skyVifFlushHighQW, tmp, 0L);
    tmp = 0x10000000L;
    MAKE128(skyDmaCnt0Tag, 0L, tmp);
    tmp = ((u_long)0x020001E1 << 32) | 0x03000000;
    MAKE128(skyVifBaseOffsetQW, 0L, tmp);

    QWFLOATS(skyColScaleModulated)[0] = 0.50200003f;
    QWFLOATS(skyColScaleModulated)[1] = 0.50200003f;
    QWFLOATS(skyColScaleModulated)[2] = 0.50200003f;
    QWFLOATS(skyColScaleModulated)[3] = 0.50200003f;
    QWFLOATS(skyColScale)[0] = 1.0000392f;
    QWFLOATS(skyColScale)[1] = 1.0000392f;
    QWFLOATS(skyColScale)[2] = 1.0000392f;
    QWFLOATS(skyColScale)[3] = 0.50200003f;

    /* the most vertices a batch takes: 12 qwords each, a GIF tag's 3 for each 16, and 32 more within 511 */
    maxCopyTriPacketSize = 0;
    do
        maxCopyTriPacketSize++;
    while (((maxCopyTriPacketSize + 15) >> 4) * 3 + (maxCopyTriPacketSize * 12 + 32) < 0x1FF);
    maxCopyTriPacketSize--;
    maxCopyLinePacketSize = 0;
    do
        maxCopyLinePacketSize++;
    while (((maxCopyLinePacketSize + 15) >> 4) * 3 + (maxCopyLinePacketSize * 12 + 32) < 0x1FF);
    maxCopyLinePacketSize--;

    tmp = ((u_long)0x11000000 << 32) | 0x11000000;
    tmp1 = 0x11000000L;
    MAKE128(skyVifFlush3QW, tmp1, tmp);
    tmp = 0x11000000L;
    tmp1 = 0L;
    MAKE128(skyVifFlushQW, tmp1, tmp);
    QWWORDS(skyVU1InitUpload[1])[0] = 0;
    QWWORDS(skyVU1InitUpload[1])[1] = 0;
    QWWORDS(skyVU1InitUpload[1])[2] = 0;
    QWWORDS(skyVU1InitUpload[1])[3] = 0;
    tmp = 0x10000001L;
    tmp1 = 0x6C0103D401000404L;
    MAKE128(skyVU1InitUpload[0], tmp1, tmp);
    SyncDCache(skyVU1InitUpload, (RwUInt8 *)skyVU1InitUpload + 10 * sizeof(RwUInt128) - 1);
}

/* Sends one 2D line to VU1: its two vertices of four qwords each between the batch header and the end-of-batch qword
 * (runCmd128), when lines are sent at all (maxCopyLinePacketSize). The vertices' qwords go straight into the packet,
 * as the batch functions' do: through ltmp, the packet pointer's updates would share the copies' register (0x003645D0).
 * The end qword is a plain statement, not ADD_TO_PKT: the game works the packet pointer's last update out in $v1
 * before loading it (0x00364650), and the macro's do-while puts runCmd128's address in $a0 instead */
void addCopyVU1Line(const SkyDispatchModel *model, const void *data, RwIm2DVertex *vert1, RwIm2DVertex *vert2)
{
    RwBool send = maxCopyLinePacketSize != 0;

    if (!model->openVU1(3, 8, send, 1, model->lineCode, data))
        send = FALSE;
    if (send)
    {
        RwUInt128 ltmp;
        u_long tmp, tmp1;

        tmp = 0x1000000AL;
        tmp1 = 0x0100040404000001L;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        tmp1 = 0xF811L << 47;
        tmp = 0xC000C00020000000L;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
        *_rwDMAPktPtr++ = runCmd128;
        closeVU1Batch();
    }
}

/* As addCopyVU1Line, for a triangle (sent when maxCopyTriPacketSize isn't 0) */
void addCopyVU1Triangle(const SkyDispatchModel *model, const void *data, RwIm2DVertex *vert1, RwIm2DVertex *vert2,
                        RwIm2DVertex *vert3)
{
    RwBool send = maxCopyTriPacketSize != 0;

    if (!model->openVU1(3, 12, send, 5, model->triangleCode, data))
        send = FALSE;
    if (send)
    {
        RwUInt128 ltmp;
        u_long tmp, tmp1;

        tmp = 0x1000000EL;
        tmp1 = 0x0100040404000001L;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        tmp1 = 0xF819L << 47;
        tmp = 0xC000C00020000000L;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
        ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
        ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
        ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
        ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
        ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
        ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
        *_rwDMAPktPtr++ = runCmd128;
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1PrimFuncArray's line list (name invented): sends the lines in batches of up to maxCopyLinePacketSize, each batch in
 * chunks of up to 16 lines behind their GIF tag; the first chunk ends with runCmd128, the others with skyVU1ContinueQW.
 * Its copy loop is unrolled by two (0x00364A08), as 0x00363AB0's and 0x00363E38's are by four: the unit is built
 * with -funroll-loops -freduce-all-givs -fmove-all-movables. */
void addCopyVU1LineList(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numLines = (RwUInt32)numVerts >> 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = maxCopyLinePacketSize) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numLines -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n << 3) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)((n << 19) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[0];
                RwIm2DVertex *vert2 = &verts[1];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                verts += 2;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1PrimFuncArray's polyline (name invented): as the line list, each line from a vertex to the next */
void addCopyVU1PolyLine(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numLines = numVerts - 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = maxCopyLinePacketSize) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numLines -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n << 3) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)((n << 19) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[0];
                RwIm2DVertex *vert2 = &verts[1];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                verts++;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle list (name invented): as the line list, with maxCopyTriPacketSize triangles a batch */
void addCopyVU1TriList(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts / 3;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[0];
                RwIm2DVertex *vert2 = &verts[1];
                RwIm2DVertex *vert3 = &verts[2];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                verts += 3;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle strip (name invented): as the triangle list, each triangle from a vertex and
 * the next two, those two swapped every other triangle to keep the winding */
void addCopyVU1TriStrip(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts < 3 ? 0 : numVerts - 2;
    RwUInt32 flip = 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[0];
                RwIm2DVertex *vert2 = &verts[flip];
                RwIm2DVertex *vert3 = &verts[flip ^ 3];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                /* TODO(#1511) the step to the next triangle as a statement of its own: one loop level deeper, its
                 * pseudos outrank the copy loop's count, which takes $t1 and leaves $t0 to the vertex pointer's copy
                 * as in the game (0x00365288-0x003653FC); RenderWare's own advance macro isn't known */
                MACRO_START
                {
                    verts++;
                    flip ^= 3;
                }
                MACRO_STOP;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle fan (name invented): as the triangle list, each triangle from the first vertex
 * and the next two */
void addCopyVU1TriFan(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts < 3 ? 0 : numVerts - 2;
    RwIm2DVertex *centre = verts;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert2 = &verts[1];
                RwIm2DVertex *vert3 = &verts[2];

                ADD_TO_PKT(((RwUInt128 *)centre)[0]);
                ADD_TO_PKT(((RwUInt128 *)centre)[1]);
                ADD_TO_PKT(((RwUInt128 *)centre)[2]);
                ADD_TO_PKT(((RwUInt128 *)centre)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                verts++;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's line list (name invented): as the non-indexed one, its vertices by index */
void addCopyVU1IndLineList(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numLines = (RwUInt32)numIndices >> 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = maxCopyLinePacketSize) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numLines -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n << 3) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)((n << 19) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[indices[0]];
                RwIm2DVertex *vert2 = &verts[indices[1]];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                indices += 2;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's polyline (name invented) */
void addCopyVU1IndPolyLine(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numLines = numIndices - 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = maxCopyLinePacketSize) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numLines -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n << 3) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)((n << 19) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[indices[0]];
                RwIm2DVertex *vert2 = &verts[indices[1]];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                indices++;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle list (name invented) */
void addCopyVU1IndTriList(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices / 3;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[indices[0]];
                RwIm2DVertex *vert2 = &verts[indices[1]];
                RwIm2DVertex *vert3 = &verts[indices[2]];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                indices += 3;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle strip (name invented) */
void addCopyVU1IndTriStrip(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices < 3 ? 0 : numIndices - 2;
    RwUInt32 flip = 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert1 = &verts[indices[0]];
                RwIm2DVertex *vert2 = &verts[indices[flip]];
                RwIm2DVertex *vert3 = &verts[indices[flip ^ 3]];

                ADD_TO_PKT(((RwUInt128 *)vert1)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert1)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                indices++;
                flip ^= 3;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle fan (name invented) */
void addCopyVU1IndTriFan(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices < 3 ? 0 : numIndices - 2;
    RwIm2DVertex *centre = &verts[indices[0]];

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = maxCopyTriPacketSize) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = runCmd128;
        numTris -= batch;
        do
        {
            RwUInt32 n = batch < 17 ? batch : 16;
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = (u_long)(n * 12) + 2 | 0x10000000;
            tmp1 = (u_long)(n | 0x04000000) | ((u_long)0x01000404 << 32);
            MAKE128(ltmp, tmp1, tmp);
            batch -= n;
            ADD_TO_PKT(ltmp);
            tmp1 = (u_long)(((n * 12) << 16) | 0x7C008000) << 32;
            tmp = 0xC000C00020000000L;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            while (n--)
            {
                RwIm2DVertex *vert2 = &verts[indices[1]];
                RwIm2DVertex *vert3 = &verts[indices[2]];

                ADD_TO_PKT(((RwUInt128 *)centre)[0]);
                ADD_TO_PKT(((RwUInt128 *)centre)[1]);
                ADD_TO_PKT(((RwUInt128 *)centre)[2]);
                ADD_TO_PKT(((RwUInt128 *)centre)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert2)[3]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[0]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[1]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[2]);
                ADD_TO_PKT(((RwUInt128 *)vert3)[3]);
                indices++;
            }
            ADD_TO_PKT(endQW);
            endQW = skyVU1ContinueQW;
        } while (batch);
        closeVU1Batch();
    }
}

/* The copies by primitive type (rwPRIMTYPELINELIST to rwPRIMTYPETRIFAN), non-indexed and indexed */
SkyCopyPrimitive SkyAddCopyVU1PrimFuncArray[6] = {
    NULL, addCopyVU1LineList, addCopyVU1PolyLine, addCopyVU1TriList, addCopyVU1TriStrip, addCopyVU1TriFan
};
SkyCopyIndexedPrimitive SkyAddCopyVU1IndPrimFuncArray[6] = {
    NULL, addCopyVU1IndLineList, addCopyVU1IndPolyLine, addCopyVU1IndTriList, addCopyVU1IndTriStrip, addCopyVU1IndTriFan
};

RwBool skyFogDistanceIsFarPlane;
RwReal skyFogDistance;
extern const RwVideoMode *skyCurrentVideoMode;

#define QWFLOATS(_q) ((RwReal *)&(_q))
#define QWWORDS(_q) ((RwUInt32 *)&(_q))

/* Sets up the VU1 batch header's camera qwords (name invented; the camera begin update calls it, 0x00351234): the
 * near and far planes, the frame buffer's size, the z scale and shift, the raster's offset on the GS's 4096x4096
 * drawing plane, the fog range, the guard band clip planes and the projection, perspective or parallel.
 * The clip planes are set a qword at a time and the projection's pairs as chained assignments: the camera's floats
 * may alias the qwords (the loads of the planes for the [3]s wait for the stores before them, 0x00366908), the flags
 * byte everything (its store follows the arm's loads, 0x00366978); the qwords' symbols don't alias each other.
 * The raster's offset is a variable per axis, each worked out just before the centre qword's store (skyScreenCentreQW) needs
 * it, and the offset qword (skyScreenOffsetQW) is written after: fold turns nOffsetX + 2048 - half into the game's
 * nOffsetX - (half - 2048) (the addiu of -2048, 0x003667AC), the offset's halfword read waits for the centre's x store
 * before it (the raster's RwInt16 is alias set 0), and the offsets' float stores come last, so the centre's sum is
 * stored first and converted into $f0 (0x003667C0). */
void skyVU1CameraSetup(RwCamera *camera)
{
    RwRaster *raster = camera->frameBuffer;
    RwRaster *parent;
    RwInt32 halfWidth, halfHeight, offsetX, offsetY;
    RwReal recipDepth;

    QWFLOATS(skyNearClipQW)[0] = QWFLOATS(skyNearClipQW)[1] = QWFLOATS(skyNearClipQW)[2] = QWFLOATS(skyNearClipQW)[3] =
        camera->nearPlane;
    QWFLOATS(skyFarClipQW)[0] = QWFLOATS(skyFarClipQW)[1] = QWFLOATS(skyFarClipQW)[2] = QWFLOATS(skyFarClipQW)[3] =
        camera->farPlane;
    QWFLOATS(skyCamSizeZScaleQW)[0] = (RwReal)raster->width;
    QWFLOATS(skyCamSizeZScaleQW)[1] = (RwReal)raster->height;
    QWFLOATS(skyCamSizeZScaleQW)[2] = camera->zScale;
    QWFLOATS(skyCamSizeZScaleQW)[3] = 0.0f;
    QWFLOATS(skyZShiftQW)[0] = 0.0f;
    QWFLOATS(skyZShiftQW)[1] = 0.0f;
    QWFLOATS(skyZShiftQW)[2] = camera->zShift;
    QWFLOATS(skyZShiftQW)[3] = 0.0f;

    parent = raster->parent;
    halfWidth = raster->width / 2;
    halfHeight = raster->height / 2;
    offsetX = raster->nOffsetX + 2048 - parent->width / 2;
    QWFLOATS(skyScreenCentreQW)[0] = (RwReal)(offsetX + halfWidth);
    offsetY = raster->nOffsetY + 2048 - parent->height / 2;
    QWFLOATS(skyScreenCentreQW)[1] = (RwReal)(offsetY + halfHeight);
    QWFLOATS(skyScreenCentreQW)[2] = 0.0f;
    QWFLOATS(skyScreenCentreQW)[3] = 0.0f;
    QWFLOATS(skyScreenOffsetQW)[0] = (RwReal)offsetX;
    QWFLOATS(skyScreenOffsetQW)[1] = (RwReal)offsetY;
    QWFLOATS(skyScreenOffsetQW)[2] = 0.0f;
    QWFLOATS(skyScreenOffsetQW)[3] = 0.0f;

    if (skyFogDistanceIsFarPlane)
    {
        QWFLOATS(skyGuardScaleFogQW)[3] = camera->farPlane;
        QWFLOATS(skyGuardScaleFogQW)[2] = -255.0f / (camera->farPlane - camera->fogPlane);
    }
    else
    {
        QWFLOATS(skyGuardScaleFogQW)[3] = skyFogDistance;
        QWFLOATS(skyGuardScaleFogQW)[2] = -255.0f / (skyFogDistance - camera->fogPlane);
    }

    recipDepth = 1.0f / (camera->farPlane - camera->nearPlane);
    QWFLOATS(skyClipVect1)[0] = SKYGUARDBANDHALFSIZE - (RwReal)(skyCurrentVideoMode->width >> 1);
    QWFLOATS(skyClipVect1)[1] = 1.0f / QWFLOATS(skyClipVect1)[0];
    QWFLOATS(skyClipVect1)[3] = camera->farPlane;
    QWFLOATS(skyClipVect2)[0] = SKYGUARDBANDHALFSIZE - (RwReal)(skyCurrentVideoMode->height >> 1);
    QWFLOATS(skyClipVect2)[1] = 1.0f / QWFLOATS(skyClipVect2)[0];
    QWFLOATS(skyClipVect2)[3] = camera->nearPlane;
    QWFLOATS(skyCClipVect1)[0] = (RwReal)((skyCurrentVideoMode->width >> 1) + 5);
    QWFLOATS(skyCClipVect1)[1] = 1.0f / QWFLOATS(skyCClipVect1)[0];
    QWFLOATS(skyCClipVect1)[3] = camera->farPlane;
    QWFLOATS(skyCClipVect2)[0] = (RwReal)((skyCurrentVideoMode->height >> 1) + 5);
    QWFLOATS(skyCClipVect2)[1] = 1.0f / QWFLOATS(skyCClipVect2)[0];
    QWFLOATS(skyCClipVect2)[3] = camera->nearPlane;

    if (camera->projectionType == rwPERSPECTIVE)
    {
        QWFLOATS(skyClipVect1)[2] = QWFLOATS(skyCClipVect1)[2] =
            camera->farPlane * (camera->nearPlane * -2.0f) * recipDepth;
        QWFLOATS(skyClipVect2)[2] = QWFLOATS(skyCClipVect2)[2] = (camera->farPlane + camera->nearPlane) * recipDepth;
        skyTransType &= ~rxSKYTRANSTYPEISO;
    }
    else
    {
        QWFLOATS(skyClipVect1)[2] = QWFLOATS(skyCClipVect1)[2] = (camera->farPlane + camera->nearPlane) * -recipDepth;
        QWFLOATS(skyClipVect2)[2] = QWFLOATS(skyCClipVect2)[2] = recipDepth + recipDepth;
        skyTransType |= rxSKYTRANSTYPEISO;
    }
}

extern RwBool SkyIm2DRenderLine(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second);
extern RwBool SkyIm2DRenderTriangle(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second,
                                    RwInt32 third);
extern RwBool SkyIm2DRenderPrimitive(RwPrimitiveType prim, RwIm2DVertex *verts, RwInt32 vertexCount);
extern RwBool SkyIm2DRenderIndexedPrimitive(RwPrimitiveType prim, RwIm2DVertex *verts, RwInt32 vertexCount,
                                            RwImVertexIndex *indices, RwInt32 numIndices);

void _rwSkyOverloadPipelines(void)
{
    RWSRCGLOBAL(dOpenDevice).fpIm2DRenderLine = (void *)SkyIm2DRenderLine;
    RWSRCGLOBAL(dOpenDevice).fpIm2DRenderTriangle = (void *)SkyIm2DRenderTriangle;
    RWSRCGLOBAL(dOpenDevice).fpIm2DRenderPrimitive = (void *)SkyIm2DRenderPrimitive;
    RWSRCGLOBAL(dOpenDevice).fpIm2DRenderIndexedPrimitive = (void *)SkyIm2DRenderIndexedPrimitive;
    initVu1DispatchStuff();
}

// The SDK shutdown hook is empty (0x00366A18).
void _rwSkyUnOverloadPipelines(void)
{
}


RwBool SkyIm2DRenderLine(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second)
{
    const SkyDispatchModel *model = skyTransType & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    addCopyVU1Line(model, NULL, &verts[first], &verts[second]);
    return TRUE;
}

RwBool SkyIm2DRenderTriangle(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second, RwInt32 third)
{
    const SkyDispatchModel *model = skyTransType & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    addCopyVU1Triangle(model, NULL, &verts[first], &verts[second], &verts[third]);
    return TRUE;
}

RwBool SkyIm2DRenderPrimitive(RwPrimitiveType prim, RwIm2DVertex *verts, RwInt32 vertexCount)
{
    const SkyDispatchModel *model = skyTransType & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    if (prim >= rwPRIMTYPELINELIST && prim <= rwPRIMTYPETRIFAN)
    {
        // TODO(#1429) the call sits in a do-while(0): its loop note makes ee-gcc end the block with the nop after
        // the jalr (0x00366B34) that the indexed version, written plainly, doesn't have
        do
        {
            SkyAddCopyVU1PrimFuncArray[prim](model, NULL, verts, vertexCount);
        } while (0);
    }
    return TRUE;
}

RwBool SkyIm2DRenderIndexedPrimitive(RwPrimitiveType prim, RwIm2DVertex *verts, RwInt32 vertexCount,
                                     RwImVertexIndex *indices, RwInt32 indexCount)
{
    const SkyDispatchModel *model = skyTransType & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    if (prim >= rwPRIMTYPELINELIST && prim <= rwPRIMTYPETRIFAN)
        SkyAddCopyVU1IndPrimFuncArray[prim](model, NULL, verts, indices, indexCount);
    return TRUE;
}
