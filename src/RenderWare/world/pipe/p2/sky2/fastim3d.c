/* The PS2 Im3D platform pipelines (rwsdk/world/pipe/p2/sky2/fastim3d.c: the exe has its rcsid with the
   "FastIm3DTransform" node name after it, ahead of matinstance.c's) */
#include <rwcore.h>
#include <rpworld.h>

#include "../../../../src/pipe/p2/baim3d.h"
#include "../../../../src/pipe/p2/p2nodetypes.h"
#include "../../../../src/pipe/p2/pipelineglobals.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/fastim3d.c#1 $";

extern RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType);
extern RwBool _rpCreatePlatformIm3DPipelines(void);
void _rpDestroyPlatformIm3DPipelines(void);

extern RxPipeline *RxPipelineCreate(void);
extern RxPipeline *RxPipelineLock(RxPipeline *pipeline);
extern RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...);
extern RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);

/* the game's own PS2 pipelines, by ID */
extern RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);

/* the PS2Im3DFastTransform node definition (its body is PS2Im3DFastTransformNodeBody) */
extern RxNodeDefinition nodePS2Im3DFastTransformCSL;

enum
{
    rwID_COREPLUGIN = 1,
    rwID_WORLDPLUGIN = 2,
    E_RW_DEFAULTPIPELINECREATION = 0x80000006
};

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

/* Creates the world module's platform Im3D pipelines (0x0038DBC8, name invented after
   _rpCreatePlatformWorldSectorPipelines): the fast transform pipeline, and the game's PS2 pipelines for rendering */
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
            lpipe = RxLockedPipeAddFragment(lpipe, NULL, &nodePS2Im3DFastTransformCSL, NULL);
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

RwBool _rpCreatePlatformIm3DPipelines(void)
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
    RwIm3DSetRenderPipeline(triPipe, rwPRIMTYPETRILIST);
    RwIm3DSetRenderPipeline(triPipe, rwPRIMTYPETRIFAN);
    RwIm3DSetRenderPipeline(triPipe, rwPRIMTYPETRISTRIP);
    RwIm3DSetRenderPipeline(linePipe, rwPRIMTYPELINELIST);
    RwIm3DSetRenderPipeline(linePipe, rwPRIMTYPEPOLYLINE);

    return TRUE;
}

/* Release the world module's platform Im3D pipelines (0x0038DD38, name invented). */
void _rpDestroyPlatformIm3DPipelines(void)
{
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPEPOLYLINE);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPELINELIST);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRISTRIP);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRIFAN);
    RwIm3DSetRenderPipeline(NULL, rwPRIMTYPETRILIST);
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

/* The platform Im3D pipeline getters (names invented) */
RxPipeline *_rpIm3DGetPlatformRenderPipeline(RwPrimitiveType primType)
{
    if (primType == rwPRIMTYPEPOINTLIST)
    {
        return NULL;
    }

    return RWIM3DGLOBAL(platformIm3DRenderPipelines).triList;
}

/* the extra platform pipeline for a primitive type (0x0038DE00) */
RxPipeline *_rpIm3DGetPlatformExtraPipeline(RwPrimitiveType primType)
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

RxPipeline *_rpIm3DGetPlatformTransformPipeline(void)
{
    return RWIM3DGLOBAL(platformIm3DTransformPipeline);
}

struct RxPipelineNodeParam
{
    void *dataParam;
    struct RxHeap *heap;
};

/* The PS2Im3DFastTransform node's body (name invented), the callback of nodePS2Im3DFastTransformCSL */
RwBool PS2Im3DFastTransformNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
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

static RwChar _PS2Im3DFastTransform_csl[] = "PS2Im3DFastTransform.csl";

/* the PS2Im3DFastTransform node definition (RenderWare's nodeXxxCSL naming; name invented) */
RxNodeDefinition nodePS2Im3DFastTransformCSL = {
    _PS2Im3DFastTransform_csl,
    { PS2Im3DFastTransformNodeBody, NULL, NULL, NULL, NULL, NULL, NULL },
    { 0, NULL, NULL, 0, NULL },
    0,
    rxNODEDEFCONST,
    0
};
