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
    RwBool (*openVU1)(RwInt32 kind, RwInt32 numQwords, RwBool clip, RwInt32 primType, const void *code,
                      const void *data);
    const void *lineCode;
    const void *triangleCode;
};
typedef void (*SkyCopyIndexedPrimitive)(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwImVertexIndex *, RwInt32);

enum { rxSKYTRANSTYPEFOG = 1, rxSKYTRANSTYPEISO = 8 };

// The SDK names this transform flag byte skyTransType (0x00366A20).
RwUInt8 D_00667AC0 = 0;
extern const SkyDispatchModel dispatchModel2DFog;
extern const SkyDispatchModel dispatchModel2DNoFog;
typedef void (*SkyCopyPrimitive)(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwInt32);
// Invented name: the non-indexed counterpart of SkyAddCopyVU1IndPrimFuncArray, just before it
extern SkyCopyPrimitive SkyAddCopyVU1PrimFuncArray[];
extern SkyCopyIndexedPrimitive SkyAddCopyVU1IndPrimFuncArray[];
extern void initVu1DispatchStuff(void);
extern void addCopyVU1Line(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwIm2DVertex *);
extern void addCopyVU1Triangle(const SkyDispatchModel *, const void *, RwIm2DVertex *, RwIm2DVertex *, RwIm2DVertex *);

extern RwUInt128 *D_0066C270;
RwUInt128 D_00600F60 = 0;
RwUInt128 D_00600F70 = 0;
extern RwUInt128 D_00600FF0;
extern RwUInt128 D_00600FE0;
RwUInt32 D_00667AD8 = 0; /* unsigned: the batch size search compares unsigned (0x00364424) */
RwUInt32 D_00667ADC = 0;
/* four words after it that nothing refers to, the first two 1 (names unknown) */
RwUInt32 D_00667AE0 = 1;
RwUInt32 D_00667AE4 = 1;
RwUInt32 D_00667AE8 = 0;
RwUInt32 D_00667AEC = 0;

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_LOCAL_PKT(_q) MACRO_START { *pkt++ = (_q); } MACRO_STOP
/* The local packet pointer's write back. TODO(#1514): a statement macro of its own, as the game's schedule shows: the
 * store comes before the epilogue's restores (0x00363E10, 0x003640F8), which only a barrier after it gives */
#define CLOSE_LOCAL_PKT() MACRO_START { D_0066C270 = pkt; } MACRO_STOP
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

extern void func_00364128(void);
extern RwBool func_0034E968(RwUInt32 flags, RwUInt32 count);
extern u_long skyPrim_State;
RwUInt128 D_00600F90 = 0; /* the GIF tag's shadow, PRIM in bits 47-57 */
RwUInt128 D_006010B0 = 0;
RwUInt128 D_006010E0 = 0;
RwUInt128 D_006010F0 = 0;
RwUInt128 D_00601100 = 0;
RwUInt128 D_00601120 = 0;
const void *D_00667AC4 = NULL; /* the VU1 code last sent */
/* the material pipelines' and render states' VU1 settings (ps2allmaterial.c, skyrenderstate.cpp; names unknown) */
RwUInt32 D_00667AC8 = 0;
RwUInt32 D_00667ACC = 0;
RwBool D_00667AD0 = FALSE;
RwBool D_00667AD4 = TRUE;

/* The 2D dispatch models' openVU1 (name invented): reserves the batch's packet space and sends the qwords that start
 * it, the GIF tag with the primitive's PRIM among them, and an MPG of the batch's microcode when another one is loaded */
RwBool func_00363900(RwInt32 kind, RwInt32 numQwords, RwBool clip, RwInt32 primType, const void *code,
                     const void *data)
{
    RwInt32 batchQW = numQwords * clip + 9;
    RwInt32 size = kind * ((RwUInt32)(clip + 15) >> 4);
    RwUInt128 ltmp;
    u_long tmp;

    size += batchQW;
    func_0034E968(0, D_00667AC4 == code ? size + 12 : size + 13);

    ADD_TO_PKT(D_00600F70);
    tmp = 0x01000404L;
    MAKE128(ltmp, 0x11000000L, tmp);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(D_00601100);
    ADD_TO_PKT(D_00601120);
    ((RwUInt32 *)&D_00600F90)[1] = (((RwUInt32 *)&D_00600F90)[1] & 0xFC007FFF) |
                                   ((RwInt32)((skyPrim_State | (RwUInt32)primType) & 0x7FF) << 15);
    ADD_TO_PKT(D_00600F90);
    if (skyPrim_State & 0x10)
        ADD_TO_PKT(D_006010F0);
    else
        ADD_TO_PKT(D_006010E0);
    ADD_TO_PKT(D_00600F70);
    ADD_TO_PKT(D_006010B0);
    if (D_00667AC4 != code)
    {
        tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;
        MAKE128(ltmp, 0L, tmp);
        ADD_TO_PKT(ltmp);
        D_00667AC4 = code;
    }

    return TRUE;
}

/* skyinst.dsm's 2D programs */
extern const RwUInt32 vu_005A2A50[];
extern const RwUInt32 vu_005A2C50[];
extern const RwUInt32 vu_005A2EC0[];
extern const RwUInt32 vu_005A3020[];

const SkyDispatchModel dispatchModel2DNoFog = {func_00363900, vu_005A2EC0, vu_005A3020};
const SkyDispatchModel dispatchModel2DFog = {func_00363900, vu_005A2A50, vu_005A2C50};

RwUInt128 D_00600FA0 = 0;
extern RwUInt128 D_00601000;
extern RwUInt128 D_00601050;
RwUInt128 D_00601060 = 0;
RwUInt128 D_00601070 = 0;
RwUInt128 D_00601080 = 0;
RwUInt128 D_00601090 = 0;
RwUInt128 D_006010A0 = 0;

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

/* The batch's copy of the GIF tag shadow (D_00600FA0) and its send (name invented). TODO(#1514): a statement macro of
 * its own, as the game's schedule shows: the copy's address is only set up after the PRIM field's store (0x00363CB8),
 * which only a barrier before it gives */
#define ADD_GIFTAG_COPY_TO_LOCAL_PKT()                                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        D_00600FA0 = D_00600F90;                                                                                       \
        ADD_TO_LOCAL_PKT(D_00600FA0);                                                                                  \
    }                                                                                                                  \
    MACRO_STOP

/* Opens a VU1 batch with a matrix (name invented): as openVU1, with the matrix's rows, the qwords at 0x00601050 and
 * numQwords qwords of data in the batch header; no caller in the game.
 * The size is the + 20 one unless the code was the last one sent or there is none, as the game tests (0x00363AE4: the
 * + 20 set before both branches; a conditional expression gives a movn). The data's copy is pointer and increment
 * apart: *data++ in ADD_TO_LOCAL_PKT's do-while gives other registers to the unrolled loop */
RwBool func_00363AB0(RwInt32 primType, const void *code, const RwMatrix *matrix, const RwUInt128 *data,
                     RwUInt32 numQwords)
{
    RwUInt128 *pkt;
    RwUInt128 ltmp;
    u_long tmp, tmp1;
    const RwV3d *vec;
    RwUInt32 size;

    size = numQwords + 20;
    if (D_00667AC4 == code || !code)
        size = numQwords + 19;
    func_0034E968(0, size);
    pkt = D_0066C270;

    ADD_TO_LOCAL_PKT(D_00600F70);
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
    ADD_TO_LOCAL_PKT(D_00601050);
    ADD_TO_LOCAL_PKT(D_00601060);
    ADD_TO_LOCAL_PKT(D_00601070);
    ADD_TO_LOCAL_PKT(D_00601080);
    ADD_TO_LOCAL_PKT(D_00601090);
    ADD_TO_LOCAL_PKT(D_006010A0);
    ((RwUInt32 *)&D_00600F90)[1] = (((RwUInt32 *)&D_00600F90)[1] & 0xFC007FFF) |
                                   ((RwInt32)((skyPrim_State | (RwUInt32)primType) & 0x7FF) << 15);
    ADD_GIFTAG_COPY_TO_LOCAL_PKT();
    ADD_TO_LOCAL_PKT(D_00601000);
    ADD_TO_LOCAL_PKT(D_00601000);
    ADD_TO_LOCAL_PKT(D_00600F70);
    ADD_TO_LOCAL_PKT(D_006010B0);
    while (numQwords--)
    {
        ADD_TO_LOCAL_PKT(*data);
        data++;
    }
    if (code && D_00667AC4 != code)
    {
        tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;
        MAKE128(ltmp, 0L, tmp);
        ADD_TO_LOCAL_PKT(ltmp);
        D_00667AC4 = code;
    }
    CLOSE_LOCAL_PKT();

    return TRUE;
}

RwUInt128 D_006010C0 = 0;

/* Takes the DMA packet's write position as the local packet and starts it with a DMA cnt tag of qwc qwords (name
 * invented). TODO(#1514): a statement macro of its own, as the game's schedule shows: the tag's constant and zero
 * only come after the packet pointer's load (0x00363E94), which only a barrier on the load gives */
#define OPEN_LOCAL_PKT_CNT(qwc)                                                                                        \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        pkt = D_0066C270;                                                                                              \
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
 * constant goes before addr (0x00363EDC). The data's copy as func_00363AB0's */
RwBool func_00363E38(const RwMatrix *matrix, const RwUInt128 *data, RwUInt32 numQwords)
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
    func_0034E968(0, size + 2);

    OPEN_LOCAL_PKT_CNT(size);
    ADD_TO_LOCAL_PKT(D_006010C0);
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
    ADD_TO_LOCAL_PKT(D_00601070);
    ADD_TO_LOCAL_PKT(D_00601080);
    ADD_TO_LOCAL_PKT(D_00601090);
    ADD_TO_LOCAL_PKT(D_006010A0);
    ADD_TO_LOCAL_PKT(D_006010B0);
    while (numQwords--)
    {
        ADD_TO_LOCAL_PKT(*data);
        data++;
    }
    CLOSE_LOCAL_PKT();

    return TRUE;
}

/* Sends one 2D line to VU1: its two vertices of four qwords each between the batch header and the end-of-batch qword
 * (D_00600FE0). D_00667AD8 asks for clipping. The vertices' qwords go straight into the packet, as the batch
 * functions' do: through ltmp, the packet pointer's updates would share the copies' register (0x003645D0).
 * The end qword is a plain statement, not ADD_TO_PKT: the game works the packet pointer's last update out in $v1
 * before loading it (0x00364650), and the macro's do-while puts D_00600FE0's address in $a0 instead */
void addCopyVU1Line(const SkyDispatchModel *model, const void *data, RwIm2DVertex *vert1, RwIm2DVertex *vert2)
{
    RwBool clip = D_00667AD8 != 0;

    if (!model->openVU1(3, 8, clip, 1, model->lineCode, data))
        clip = FALSE;
    if (clip)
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
        *D_0066C270++ = D_00600FE0;
        func_00364128();
    }
}

/* As addCopyVU1Line, for a triangle (D_00667ADC asks for clipping) */
void addCopyVU1Triangle(const SkyDispatchModel *model, const void *data, RwIm2DVertex *vert1, RwIm2DVertex *vert2,
                        RwIm2DVertex *vert3)
{
    RwBool clip = D_00667ADC != 0;

    if (!model->openVU1(3, 12, clip, 5, model->triangleCode, data))
        clip = FALSE;
    if (clip)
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
        *D_0066C270++ = D_00600FE0;
        func_00364128();
    }
}

RwUInt128 D_00600F40 = 0;

/* SkyAddCopyVU1PrimFuncArray's line list (name invented): sends the lines in batches of up to D_00667AD8, each batch in
 * chunks of up to 16 lines behind their GIF tag; the first chunk ends with D_00600FE0, the others with D_00600F40.
 * Its copy loop is unrolled by two (0x00364A08), as 0x00363AB0's and 0x00363E38's are by four: the unit is built
 * with -funroll-loops -freduce-all-givs -fmove-all-movables. */
void func_00364840(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numLines = (RwUInt32)numVerts >> 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = D_00667AD8) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1PrimFuncArray's polyline (name invented): as the line list, each line from a vertex to the next */
void func_00364BD0(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numLines = numVerts - 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = D_00667AD8) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle list (name invented): as the line list, with D_00667ADC triangles a batch */
void func_00364F68(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts / 3;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle strip (name invented): as the triangle list, each triangle from a vertex and
 * the next two, those two swapped every other triangle to keep the winding */
void func_003651F0(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts < 3 ? 0 : numVerts - 2;
    RwUInt32 flip = 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1PrimFuncArray's triangle fan (name invented): as the triangle list, each triangle from the first vertex
 * and the next two */
void func_003654A0(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwUInt32 numTris = (RwUInt32)numVerts < 3 ? 0 : numVerts - 2;
    RwIm2DVertex *centre = verts;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's line list (name invented): as the non-indexed one, its vertices by index */
void func_00365728(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numLines = (RwUInt32)numIndices >> 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = D_00667AD8) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's polyline (name invented) */
void func_00365AD8(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numLines = numIndices - 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numLines ||
            !model->openVU1(3, 8, batch = ((batch = D_00667AD8) < numLines ? batch : numLines), 1, model->lineCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle list (name invented) */
void func_00365E88(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices / 3;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle strip (name invented) */
void func_00366148(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices < 3 ? 0 : numIndices - 2;
    RwUInt32 flip = 1;

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* SkyAddCopyVU1IndPrimFuncArray's triangle fan (name invented) */
void func_00366418(const SkyDispatchModel *model, const void *data, RwIm2DVertex *verts, RwImVertexIndex *indices,
                   RwInt32 numIndices)
{
    RwUInt32 numTris = (RwUInt32)numIndices < 3 ? 0 : numIndices - 2;
    RwIm2DVertex *centre = &verts[indices[0]];

    for (;;)
    {
        RwUInt32 batch;
        RwUInt128 endQW;

        if (!numTris ||
            !model->openVU1(3, 12, batch = ((batch = D_00667ADC) < numTris ? batch : numTris), 5, model->triangleCode, data))
            batch = 0;
        if (!batch)
            break;

        endQW = D_00600FE0;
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
            endQW = D_00600F40;
        } while (batch);
        func_00364128();
    }
}

/* The copies by primitive type (rwPRIMTYPELINELIST to rwPRIMTYPETRIFAN), non-indexed and indexed */
SkyCopyPrimitive SkyAddCopyVU1PrimFuncArray[6] = {
    NULL, func_00364840, func_00364BD0, func_00364F68, func_003651F0, func_003654A0
};
SkyCopyIndexedPrimitive SkyAddCopyVU1IndPrimFuncArray[6] = {
    NULL, func_00365728, func_00365AD8, func_00365E88, func_00366148, func_00366418
};

/* Ends a VU1 dispatch: the qwords initVu1DispatchStuff builds at 0x00600F70, 0x00600F60 and 0x00600FF0 around a
 * FLUSH. Name invented. */
void func_00364128(void)
{
    RwUInt128 ltmp;

    ADD_TO_PKT(D_00600F70);
    MAKE128(ltmp, 0L, 0x11000000L);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(D_00600F60);
    ADD_TO_PKT(D_00600FF0);
}
RwUInt128 D_00600F50 = 0;
RwUInt128 D_00600F80 = 0;
extern const RwVideoMode *D_006679F8;
extern RwReal D_00663240;
#define QWFLOATS(_q) ((RwReal *)&(_q))
#define QWWORDS(_q) ((RwUInt32 *)&(_q))
RwUInt128 D_00600FB0 = 0;
/* the VU1 code's initial upload, SyncDCache'd as a whole (0x00364508) */
RwUInt128 D_00600FC0[10] = {0};
RwUInt128 D_006010D0 = 0;
RwUInt128 D_00601110 = 0;
extern RwReal D_00663244;
extern RwReal D_00663248;

/* Builds the VU1 dispatch's constant qwords: the DMA and VIF tags the dispatches send, the guard band's scale and
 * the batch sizes that fit VU1's memory (name from _rwSkyOverloadPipelines' call, 0x00366A08). The tags here are
 * per the VIF codes they hold (0x11 FLUSH, 0x15 MSCALF, 0x17 MSCNT, 0x6C UNPACK V4-32). Not matched yet (#1321):
 * draft (230 instructions, as the game's): the game makes all the tags first, spilling six to the stack
 * (0x003641D0-0x0036428C), and stores them after: each tag is written straight into its global (the asm's output a
 * pseudo of its own, which local-alloc leaves to the stack when it runs out of registers), the nonzero high halves
 * through tmp1, and the tags in the order the game stores them (D_00601000 third, 0x00364344).
 * TODO(#1321): the game spills six tags where this spills five (frame 0x100, here 0xF0), so the registers differ
 * throughout (219 lines; the old ltmp form was 230 but is the wrong shape). The extra pressure is the %hi of
 * D_00600FD0, which the game makes in the first block ($s5, 0x003643B0) and keeps across the batch-size loops for the
 * upload's zeroing at the end (0x003644C8); moving that zeroing ahead of the loops gives the game's frame and 173
 * lines, but the game's stores are at the end, so the source keeps them there. That %hi isn't loop.c's: gcse's PRE
 * (the .gcse dump's `PRE/HOIST: end of bb 0`) moves every %hi the end block makes up to the end of the first block,
 * as the block-based LCM finds them anticipated through both loops, and ours are D_00600FB0's, D_00600FF0's and
 * D_00600FC0 + 16's (all spilled and remade at the end). The game's tail is based on D_00600FC0 + 16 (the zeroing's
 * address in $v0, the tag's store at -0x10 from it, SyncDCache's range from it, 0x003644C8-0x003644F4) and its first
 * zero is stored before the tag (0x003644D4): the code's first word is zeroed before the tag is made, so cse's first
 * address is &D_00600FC0[1] (230 instructions, as the game's; 219 lines). Its %hi still goes to the stack (refs 3,
 * length 134, the last of global-alloc's order with no register free) where the game's gets $s5.
 * The batch sizes count up past the last one that fits and step back (the restore store after each loop,
 * 0x00364430), with the 32 on the GIF tags' term: the vertices' qwords and the 32 in a term of their own after it,
 * whose literal fold moves onto the first term, so the sum adds the tags' term first (0x0036441C-0x00364420; the loops'
 * blocks are then the game's but for the second count's register, 0x00364440). */
void initVu1DispatchStuff(void)
{
    u_long tmp, tmp1;

    tmp = 0x1000000DL;
    tmp1 = (u_long)0x6C0D03F0 << 32;
    MAKE128(D_00601110, tmp1, tmp);
    tmp = 0x10000003L;
    tmp1 = (u_long)0x6C0303F9 << 32;
    MAKE128(D_00601100, tmp1, tmp);
    MAKE128(D_00601000, 0L, 0L);
    tmp = ((u_long)0x30004000 << 32) | 1;
    tmp1 = 0x412L;
    MAKE128(D_00600F90, tmp1, tmp);
    tmp = 0x10000001L;
    MAKE128(D_00600F60, 0L, tmp);
    tmp = 0x60000001L;
    MAKE128(D_00600F80, 0L, tmp);
    tmp = 0x10000001L;
    MAKE128(D_00600F70, 0L, tmp);
    tmp = 0x1000000AL;
    MAKE128(D_00600F50, 0L, tmp);
    tmp = ((u_long)0x15000000 << 32) | 0x11000000;
    MAKE128(D_00600FE0, 0L, tmp);
    tmp = ((u_long)0x17000000 << 32) | 0x10000000;
    MAKE128(D_00600F40, 0L, tmp);
    tmp = 0x11000000L;
    MAKE128(D_006010C0, tmp, 0L);
    tmp = 0x10000000L;
    MAKE128(D_006010D0, 0L, tmp);
    tmp = ((u_long)0x020001E1 << 32) | 0x03000000;
    MAKE128(D_006010B0, 0L, tmp);

    QWFLOATS(D_00601070)[0] =
        (RwReal)D_006679F8->width / (D_00663240 - (RwReal)(D_006679F8->width >> 1));
    QWFLOATS(D_00601070)[1] =
        (RwReal)D_006679F8->height / (D_00663240 - (RwReal)(D_006679F8->height >> 1));
    QWFLOATS(D_006010F0)[0] = QWFLOATS(D_006010F0)[1] = QWFLOATS(D_006010F0)[2] = QWFLOATS(D_006010F0)[3] =
        D_00663244;
    QWFLOATS(D_006010E0)[0] = QWFLOATS(D_006010E0)[1] = QWFLOATS(D_006010E0)[2] = D_00663248;
    QWFLOATS(D_006010E0)[3] = D_00663244;

    /* the most vertices a batch takes: 12 qwords each, a GIF tag's 3 for each 16, and 32 more within 511 */
    D_00667ADC = 0;
    do
        D_00667ADC++;
    while (((D_00667ADC + 15) >> 4) * 3 + (D_00667ADC * 12 + 32) < 0x1FF);
    D_00667ADC--;
    D_00667AD8 = 0;
    do
        D_00667AD8++;
    while (((D_00667AD8 + 15) >> 4) * 3 + (D_00667AD8 * 12 + 32) < 0x1FF);
    D_00667AD8--;

    tmp = ((u_long)0x11000000 << 32) | 0x11000000;
    tmp1 = 0x11000000L;
    MAKE128(D_00600FB0, tmp1, tmp);
    tmp = 0x11000000L;
    MAKE128(D_00600FF0, 0L, tmp);
    tmp = 0x10000001L;
    tmp1 = 0x6C0103D401000404L;
    QWWORDS(D_00600FC0[1])[0] = 0;
    MAKE128(D_00600FC0[0], tmp1, tmp);
    QWWORDS(D_00600FC0[1])[1] = 0;
    QWWORDS(D_00600FC0[1])[2] = 0;
    QWWORDS(D_00600FC0[1])[3] = 0;
    SyncDCache(D_00600FC0, (RwUInt8 *)&D_00600FC0[10] - 1);
}


RwBool SkyIm2DRenderLine(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second)
{
    const SkyDispatchModel *model = D_00667AC0 & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    addCopyVU1Line(model, NULL, &verts[first], &verts[second]);
    return TRUE;
}

RwBool SkyIm2DRenderTriangle(RwIm2DVertex *verts, RwInt32 vertexCount, RwInt32 first, RwInt32 second, RwInt32 third)
{
    const SkyDispatchModel *model = D_00667AC0 & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    addCopyVU1Triangle(model, NULL, &verts[first], &verts[second], &verts[third]);
    return TRUE;
}

RwBool SkyIm2DRenderPrimitive(RwPrimitiveType prim, RwIm2DVertex *verts, RwInt32 vertexCount)
{
    const SkyDispatchModel *model = D_00667AC0 & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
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
    const SkyDispatchModel *model = D_00667AC0 & rxSKYTRANSTYPEFOG ? &dispatchModel2DFog : &dispatchModel2DNoFog;
    if (prim >= rwPRIMTYPELINELIST && prim <= rwPRIMTYPETRIFAN)
        SkyAddCopyVU1IndPrimFuncArray[prim](model, NULL, verts, indices, indexCount);
    return TRUE;
}

extern RwUInt128 D_00601010;
extern RwUInt128 D_00601020;
extern RwUInt128 D_00601030;
extern RwUInt128 D_00601040;
RwBool D_0066C360;
RwReal D_0066C364;
extern const RwVideoMode *D_006679F8;
extern RwReal D_00663240;

#define QWFLOATS(_q) ((RwReal *)&(_q))
#define QWWORDS(_q) ((RwUInt32 *)&(_q))

/* Sets up the VU1 batch header's camera qwords (name invented; the camera begin update calls it, 0x00351234): the
 * near and far planes, the frame buffer's size, the z scale and shift, the raster's offset on the GS's 4096x4096
 * drawing plane, the fog range, the guard band clip planes and the projection, perspective or parallel.
 * The clip planes are set a qword at a time and the projection's pairs as chained assignments: the camera's floats
 * may alias the qwords (the loads of the planes for the [3]s wait for the stores before them, 0x00366908), the flags
 * byte everything (its store follows the arm's loads, 0x00366978); the qwords' symbols don't alias each other.
 * The raster's offset is a variable per axis, each worked out just before the centre qword's store (D_006010A0) needs
 * it, and the offset qword (D_00601120) is written after: fold turns nOffsetX + 2048 - half into the game's
 * nOffsetX - (half - 2048) (the addiu of -2048, 0x003667AC), the offset's halfword read waits for the centre's x store
 * before it (the raster's RwInt16 is alias set 0), and the offsets' float stores come last, so the centre's sum is
 * stored first and converted into $f0 (0x003667C0). */
void func_003666D0(RwCamera *camera)
{
    RwRaster *raster = camera->frameBuffer;
    RwRaster *parent;
    RwInt32 halfWidth, halfHeight, offsetX, offsetY;
    RwReal recipDepth;

    QWFLOATS(D_00601050)[0] = QWFLOATS(D_00601050)[1] = QWFLOATS(D_00601050)[2] = QWFLOATS(D_00601050)[3] =
        camera->nearPlane;
    QWFLOATS(D_00601060)[0] = QWFLOATS(D_00601060)[1] = QWFLOATS(D_00601060)[2] = QWFLOATS(D_00601060)[3] =
        camera->farPlane;
    QWFLOATS(D_00601080)[0] = (RwReal)raster->width;
    QWFLOATS(D_00601080)[1] = (RwReal)raster->height;
    QWFLOATS(D_00601080)[2] = camera->zScale;
    QWFLOATS(D_00601080)[3] = 0.0f;
    QWFLOATS(D_00601090)[0] = 0.0f;
    QWFLOATS(D_00601090)[1] = 0.0f;
    QWFLOATS(D_00601090)[2] = camera->zShift;
    QWFLOATS(D_00601090)[3] = 0.0f;

    parent = raster->parent;
    halfWidth = raster->width / 2;
    halfHeight = raster->height / 2;
    offsetX = raster->nOffsetX + 2048 - parent->width / 2;
    QWFLOATS(D_006010A0)[0] = (RwReal)(offsetX + halfWidth);
    offsetY = raster->nOffsetY + 2048 - parent->height / 2;
    QWFLOATS(D_006010A0)[1] = (RwReal)(offsetY + halfHeight);
    QWFLOATS(D_006010A0)[2] = 0.0f;
    QWFLOATS(D_006010A0)[3] = 0.0f;
    QWFLOATS(D_00601120)[0] = (RwReal)offsetX;
    QWFLOATS(D_00601120)[1] = (RwReal)offsetY;
    QWFLOATS(D_00601120)[2] = 0.0f;
    QWFLOATS(D_00601120)[3] = 0.0f;

    if (D_0066C360)
    {
        QWFLOATS(D_00601070)[3] = camera->farPlane;
        QWFLOATS(D_00601070)[2] = -255.0f / (camera->farPlane - camera->fogPlane);
    }
    else
    {
        QWFLOATS(D_00601070)[3] = D_0066C364;
        QWFLOATS(D_00601070)[2] = -255.0f / (D_0066C364 - camera->fogPlane);
    }

    recipDepth = 1.0f / (camera->farPlane - camera->nearPlane);
    QWFLOATS(D_00601010)[0] = D_00663240 - (RwReal)(D_006679F8->width >> 1);
    QWFLOATS(D_00601010)[1] = 1.0f / QWFLOATS(D_00601010)[0];
    QWFLOATS(D_00601010)[3] = camera->farPlane;
    QWFLOATS(D_00601020)[0] = D_00663240 - (RwReal)(D_006679F8->height >> 1);
    QWFLOATS(D_00601020)[1] = 1.0f / QWFLOATS(D_00601020)[0];
    QWFLOATS(D_00601020)[3] = camera->nearPlane;
    QWFLOATS(D_00601030)[0] = (RwReal)((D_006679F8->width >> 1) + 5);
    QWFLOATS(D_00601030)[1] = 1.0f / QWFLOATS(D_00601030)[0];
    QWFLOATS(D_00601030)[3] = camera->farPlane;
    QWFLOATS(D_00601040)[0] = (RwReal)((D_006679F8->height >> 1) + 5);
    QWFLOATS(D_00601040)[1] = 1.0f / QWFLOATS(D_00601040)[0];
    QWFLOATS(D_00601040)[3] = camera->nearPlane;

    if (camera->projectionType == rwPERSPECTIVE)
    {
        QWFLOATS(D_00601010)[2] = QWFLOATS(D_00601030)[2] =
            camera->farPlane * (camera->nearPlane * -2.0f) * recipDepth;
        QWFLOATS(D_00601020)[2] = QWFLOATS(D_00601040)[2] = (camera->farPlane + camera->nearPlane) * recipDepth;
        D_00667AC0 &= ~rxSKYTRANSTYPEISO;
    }
    else
    {
        QWFLOATS(D_00601010)[2] = QWFLOATS(D_00601030)[2] = (camera->farPlane + camera->nearPlane) * -recipDepth;
        QWFLOATS(D_00601020)[2] = QWFLOATS(D_00601040)[2] = recipDepth + recipDepth;
        D_00667AC0 |= rxSKYTRANSTYPEISO;
    }
}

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
