#include <rwcore.h>
#include <eetypes.h>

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

enum { rxSKYTRANSTYPEFOG = 1 };

// The SDK names this transform flag byte skyTransType (0x00366A20).
extern RwUInt8 D_00667AC0;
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
extern RwUInt128 D_00600F60;
extern RwUInt128 D_00600F70;
extern RwUInt128 D_00600FF0;
extern const RwUInt128 D_00600FE0;
extern RwInt32 D_00667AD8;
extern RwInt32 D_00667ADC;

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *D_0066C270++ = (_q); } MACRO_STOP

extern void func_00364128(void);

/* Sends one 2D line to VU1: its two vertices of four qwords each between the batch header and the end-of-batch qword
 * (D_00600FE0). D_00667AD8 asks for clipping.
 * Near miss (66/89 words; addCopyVU1Triangle 77/108): the code and schedule are the game's but for the temporaries'
 * registers in the vertex copies (the packet pointer's updates in $v1 and the end qword's address in $a1 in the game,
 * 0x003645D0-0x0036465C) */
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
        ltmp = ((RwUInt128 *)vert1)[0];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[1];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[2];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[3];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[0];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[1];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[2];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[3];
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_00600FE0);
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
        ltmp = ((RwUInt128 *)vert1)[0];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[1];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[2];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert1)[3];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[0];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[1];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[2];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert2)[3];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert3)[0];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert3)[1];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert3)[2];
        ADD_TO_PKT(ltmp);
        ltmp = ((RwUInt128 *)vert3)[3];
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_00600FE0);
        func_00364128();
    }
}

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
