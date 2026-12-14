#include <rwcore.h>
#include <rpworld.h>

#include "../../../src/pipe/p2/baim3d.h"
#include "../../../src/pipe/p2/p2nodetypes.h"
#include "../../../src/pipe/p2/pipelineglobals.h"

extern RxPipeline *func_00369FA0(RxPipeline *pipeline, RwPrimitiveType primType);
extern void func_00397160(void);
extern void func_00397140(void);
extern void func_00397120(void);
extern RwBool func_00396FA0(void);
extern RwBool func_003970A0(void);
extern RwBool func_00397020(void);
extern RwBool func_0038DBC8(void);
void func_0038DD38(void);

RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformWorldSectorPipeline);
    }
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformAtomicPipeline);
    }
    RXPIPELINEGLOBAL(currentAtomicPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformMaterialPipeline);
    }
    RXPIPELINEGLOBAL(currentMaterialPipeline) = pipeline;
    return pipeline;
}

inline void _rpWorldPipelineClose(void)
{
    func_0038DD38();
    func_00397160();
    func_00397140();
    func_00397120();
}


RwBool _rpWorldPipelineOpen(void)
{
    RwBool success;

    RXPIPELINEGLOBAL(currentAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(currentMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(genericAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(genericWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(genericMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(platformAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(platformWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(platformMaterialPipeline) = NULL;

    success = func_00396FA0();
    if (success)
    {
        success = func_003970A0();
    }
    if (success)
    {
        success = func_00397020();
    }
    if (success)
    {
        success = func_0038DBC8();
    }

    if (success)
    {
        return TRUE;
    }

    _rpWorldPipelineClose();
    return FALSE;
}

RwBool _rpWorldPipeAttach(void)
{
    return TRUE;
}

/* Release the world module's platform Im3D pipelines (0x0038DD38). */
void func_0038DD38(void)
{
    func_00369FA0(NULL, rwPRIMTYPEPOLYLINE);
    func_00369FA0(NULL, rwPRIMTYPELINELIST);
    func_00369FA0(NULL, rwPRIMTYPETRISTRIP);
    func_00369FA0(NULL, rwPRIMTYPETRIFAN);
    func_00369FA0(NULL, rwPRIMTYPETRILIST);
    RwIm3DSetTransformPipeline(NULL);

    /* Clear the extra platform pipeline slots at 0x38 and 0x3C. */
    RWIM3DGLOBAL(reserved)[1] = 0;
    RWIM3DGLOBAL(reserved)[0] = 0;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine = NULL;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList = NULL;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan = NULL;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip = NULL;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).triList = NULL;

    RxPipelineDestroy(RWIM3DGLOBAL(platformIm3DTransformPipeline));
    RWIM3DGLOBAL(platformIm3DTransformPipeline) = NULL;
}

/* Platform pipeline getters retain their address-based linker names. */
RxPipeline *func_0038DDD8(RwPrimitiveType primType)
{
    if (primType == rwPRIMTYPEPOINTLIST)
    {
        return NULL;
    }

    return RWIM3DGLOBAL(platformIm3DRenderPipelines).triList;
}

RxPipeline *func_0038DE48(void)
{
    return RWIM3DGLOBAL(platformIm3DTransformPipeline);
}

struct RxPipelineNodeParam
{
    void *dataParam;
    struct RxHeap *heap;
};

/* The PS2Im3DFastTransform node definition at 0x006012E0 uses this callback. */
RwBool func_0038DE60(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    PS2Im3DPool *pool = (PS2Im3DPool *)params->dataParam;

    if (!pool->numElements)
    {
        return FALSE;
    }

    pool->stash.objVerts = pool->elements;
    if (!(pool->stash.flags & rwIM3D_VERTEXUV))
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    }

    return TRUE;
}

typedef struct SortVert SortVert;

struct SortVert
{
    RwInt32 faceIndex; /* the triangle's index, with the vertex's number in it (0 to 2) in the top two bits */
    RwInt16 matIndex;
    RwUInt16 origIndex;
};

/* SortVertsByMaterialCB retains its address-based linker name. */
int func_0038DB78(const void *data1, const void *data2)
{
    const SortVert *vert1 = (const SortVert *)data1;
    const SortVert *vert2 = (const SortVert *)data2;

    if (vert1->matIndex > vert2->matIndex)
    {
        return 1;
    }
    if (vert1->matIndex < vert2->matIndex)
    {
        return -1;
    }
    if (vert1->origIndex > vert2->origIndex)
    {
        return 1;
    }
    if (vert1->origIndex < vert2->origIndex)
    {
        return -1;
    }
    return 0;
}
