#include <rwcore.h>

typedef struct SkyDispatchModel SkyDispatchModel;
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
