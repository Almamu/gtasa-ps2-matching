#include <rwcore.h>
#include <rpworld.h>

#include "../../../src/pipe/p2/baim3d.h"
#include "../../../src/pipe/p2/p2nodetypes.h"
#include "../../../src/pipe/p2/pipelineglobals.h"

extern RxPipeline *func_00369FA0(RxPipeline *pipeline, RwPrimitiveType primType);
extern void _rpDestroyPlatformWorldSectorPipelines(void);
extern void _rpDestroyPlatformAtomicPipelines(void);
extern void _rpDestroyPlatformMaterialPipelines(void);
extern RwBool _rpCreatePlatformMaterialPipelines(void);
extern RwBool _rpCreatePlatformAtomicPipelines(void);
extern RwBool _rpCreatePlatformWorldSectorPipelines(void);
extern RwBool func_0038DBC8(void);
void func_0038DD38(void);

extern RxPipeline *RxPipelineCreate(void);
extern RxPipeline *RxPipelineLock(RxPipeline *pipeline);
extern RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...);
extern RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);

/* the game's own PS2 pipelines, by ID */
extern RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);

/* the PS2Im3DFastTransform node definition (its body is func_0038DE60) */
extern RxNodeDefinition D_006012E0;

enum
{
    rwID_COREPLUGIN = 1,
    rwID_WORLDPLUGIN = 2,
    E_RW_DEFAULTPIPELINECREATION = 0x80000006
};

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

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
    _rpDestroyPlatformWorldSectorPipelines();
    _rpDestroyPlatformAtomicPipelines();
    _rpDestroyPlatformMaterialPipelines();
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

    success = _rpCreatePlatformMaterialPipelines();
    if (success)
    {
        success = _rpCreatePlatformAtomicPipelines();
    }
    if (success)
    {
        success = _rpCreatePlatformWorldSectorPipelines();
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

/* Creates the world module's platform Im3D pipelines (0x0038DBC8): the fast transform pipeline, and the game's PS2
   pipelines for rendering. Compiles to the game's bytes, but isn't recorded as matched: tools/auto-match.py can't
   place the string literal EE GCC puts in the plain .rodata section (its error message), TODO(#1425) */
static inline RxPipeline *CreateIm3DFastTransformPipeline(void)
{
    RxPipeline *pipe;

    pipe = RxPipelineCreate();
    if (pipe)
    {
        RxPipeline *lpipe;

        pipe->pluginId = rwID_COREPLUGIN;

        lpipe = RxPipelineLock(pipe);
        if (lpipe)
        {
            lpipe = RxLockedPipeAddFragment(lpipe, NULL, &D_006012E0, NULL);
            if (lpipe && RxLockedPipeUnlock(lpipe))
            {
                return pipe;
            }
        }

        RxPipelineDestroy(pipe);
    }

    RWERROR((E_RW_DEFAULTPIPELINECREATION, "FastIm3DTransform"));
    return NULL;
}

RwBool func_0038DBC8(void)
{
    RxPipeline *transform;
    RxPipeline *triPipe;
    RxPipeline *linePipe;
    RxPipeline *triStripPipe;
    RxPipeline *otherPipe;

    transform = CreateIm3DFastTransformPipeline();
    triStripPipe = GetPS2Pipeline(4);
    triPipe = GetPS2Pipeline(6);
    otherPipe = GetPS2Pipeline(5);
    linePipe = GetPS2Pipeline(7);

    RWIM3DGLOBAL(platformIm3DRenderPipelines).triList = triPipe;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan = triPipe;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip = triPipe;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList = linePipe;
    RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine = linePipe;
    RWIM3DGLOBAL(reserved)[1] = (RwUInt32)otherPipe;
    RWIM3DGLOBAL(reserved)[0] = (RwUInt32)triStripPipe;
    RWIM3DGLOBAL(platformIm3DTransformPipeline) = transform;

    RwIm3DSetTransformPipeline(transform);
    func_00369FA0(triPipe, rwPRIMTYPETRILIST);
    func_00369FA0(triPipe, rwPRIMTYPETRIFAN);
    func_00369FA0(triPipe, rwPRIMTYPETRISTRIP);
    func_00369FA0(linePipe, rwPRIMTYPELINELIST);
    func_00369FA0(linePipe, rwPRIMTYPEPOLYLINE);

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

/* the extra platform pipeline for a primitive type (0x0038DE00) */
RxPipeline *func_0038DE00(RwPrimitiveType primType)
{
    if (primType == rwPRIMTYPEPOINTLIST)
    {
        return NULL;
    }

    if (primType & 3)
    {
        return (RxPipeline *)RWIM3DGLOBAL(reserved)[1];
    }

    return (RxPipeline *)RWIM3DGLOBAL(reserved)[0];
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
