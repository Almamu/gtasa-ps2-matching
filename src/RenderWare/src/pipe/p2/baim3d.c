#include "baim3d.h"
#include "../../plcore/batkreg.h"

#include <string.h>

typedef struct RxHeap RxHeap;
extern RxHeap *RxHeapGetGlobalHeap(void);
extern void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
extern void RxHeapFree(RxHeap *heap, void *memory);
extern RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);

enum
{
    rwID_COREPLUGIN = 1,
    E_RX_IM3DNOTACTIVE = 0x23,
    E_RX_INVALIDPRIMTYPE = 0x25,
    E_RX_TOOMANYVERTS = 0x32,
    rwIM3DMAXVERTICES = 65536
};

#define SetIm3DError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = _rwerror args; \
        RwErrorSet(&error); \
    } while (0)

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/baim3d.c#1 $";

RwModuleInfo _rwIm3DModule;

rwImmediGlobals *_rwIm3DGlobals = NULL;

RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        PS2Im3DStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = indices;
        stash->numIndices = numIndices;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            stash->numIndices = numIndices - (numIndices % 3); /* whole triangles */
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            stash->numIndices = numIndices - (numIndices % 2);
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        SetIm3DError((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    /* RenderWare fetches the heap before dispatching unindexed primitives. */
    RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        PS2Im3DStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = NULL;
        stash->numIndices = RWIM3DGLOBAL(curPool).numElements;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        SetIm3DError((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType)
{
    if (pipeline != NULL)
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triList = pipeline;
            return pipeline;
        }
        case rwPRIMTYPETRIFAN:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triFan = pipeline;
            return pipeline;
        }
        case rwPRIMTYPETRISTRIP:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triStrip = pipeline;
            return pipeline;
        }
        case rwPRIMTYPELINELIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).lineList = pipeline;
            return pipeline;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).polyLine = pipeline;
            return pipeline;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).pointList = pipeline;
            return pipeline;
        }
        default:
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            pipeline = NULL;
            break;
        }
    }
    else
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triList = RWIM3DGLOBAL(platformIm3DRenderPipelines).triList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triList = NULL;
            }
            return RWIM3DGLOBAL(im3DRenderPipelines).triList;
        }
        case rwPRIMTYPETRIFAN:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triFan = RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triFan = NULL;
            }
            return RWIM3DGLOBAL(im3DRenderPipelines).triFan;
        }
        case rwPRIMTYPETRISTRIP:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triStrip = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triStrip = NULL;
            }
            return RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
        }
        case rwPRIMTYPELINELIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).lineList = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).lineList = NULL;
            }
            return RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).polyLine = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).polyLine = NULL;
            }
            return RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).pointList = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).pointList = NULL;
            }
            return RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
        }
        default:
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            pipeline = NULL;
            break;
        }
    }

    return pipeline;
}

extern RwBool _rwIm3DCreatePlatformTransformPipeline(RxPipeline **pipeline);
extern RwBool _rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *pipelines);
extern void _rwIm3DDestroyPlatformTransformPipeline(RxPipeline **pipeline);
extern void _rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *pipelines);

void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DModule.globalsOffset = offset;

    _rwIm3DGlobals = RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, offset);

    _rwIm3DModule.numInstances++;

    memset(_rwIm3DGlobals, 0, sizeof(rwImmediGlobals));

    if (!_rwIm3DCreatePlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline)) ||
        !_rwIm3DCreatePlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines)))
    {
        _rwIm3DDestroyPlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
        _rwIm3DDestroyPlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline));
        _rwIm3DModule.numInstances--;
        return NULL;
    }

    return instance;
}

void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DDestroyPlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
    _rwIm3DDestroyPlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline));

    _rwIm3DModule.numInstances--;

    return instance;
}

PS2Im3DPool *_rwIm3DGetPool(void)
{
    PS2Im3DPool *pool = &RWIM3DGLOBAL(curPool);

    return pool;
}

/* The original has the module's open, close and pool getter before these two (0x36A238-0x36A370), so there
   RwIm3DTransform and RwIm3DEnd were small enough for ee-gcc to hold back with them. Ours are written where they're
   defined, ahead of the held-back functions. */
void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags)
{
    if (numVerts > rwIM3DMAXVERTICES)
    {
        RegistryError error;
        error.pluginID = rwID_COREPLUGIN;
        error.errorCode = _rwerror(E_RX_TOOMANYVERTS);
        RwErrorSet(&error);
    }
    else
    {
        RWIM3DGLOBAL(curPool).numElements = (RwUInt16)numVerts;
        RWIM3DGLOBAL(curPool).elements = (void *)pVerts;
        RWIM3DGLOBAL(curPool).stride = sizeof(RwIm3DVertex);

        RWIM3DGLOBAL(curPool).stash.ltm = ltm;
        RWIM3DGLOBAL(curPool).stash.flags = flags | rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;

        if (RxPipelineExecute(RWIM3DGLOBAL(im3DTransformPipeline), (void *)&RWIM3DGLOBAL(curPool), TRUE))
        {
            return pVerts;
        }
    }

    return NULL;
}

RwBool RwIm3DEnd(void)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (!im3dactive)
    {
        return FALSE;
    }

    memset(&RWIM3DGLOBAL(curPool), 0, sizeof(PS2Im3DPool));

    return TRUE;
}

RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        PS2Im3DStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        stash->primType = rwPRIMTYPETRILIST;
        stash->indices = NULL;
        stash->numIndices = 3; /* one triangle */

        stash->indices = (RwImVertexIndex *)RxHeapAlloc(heap, 3 * sizeof(RwImVertexIndex));

        stash->indices[0] = (RwImVertexIndex)vert1;
        stash->indices[1] = (RwImVertexIndex)vert2;
        stash->indices[2] = (RwImVertexIndex)vert3;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        SetIm3DError((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2)
{
    RwBool im3dactive;
    RxHeap *heap;

    heap = RxHeapGetGlobalHeap();

    im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        PS2Im3DStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        stash->primType = rwPRIMTYPELINELIST;
        stash->indices = NULL;
        stash->numIndices = 2;

        stash->indices = (RwImVertexIndex *)RxHeapAlloc(heap, 2 * sizeof(RwImVertexIndex));

        stash->indices[0] = (RwImVertexIndex)vert1;
        stash->indices[1] = (RwImVertexIndex)vert2;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        SetIm3DError((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RxPipeline *RwIm3DGetTransformPipeline(void)
{
    return RWIM3DGLOBAL(im3DTransformPipeline);
}

RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType)
{
    RxPipeline *result = NULL;

    switch (primType)
    {
    case rwPRIMTYPETRILIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        break;
    }
    case rwPRIMTYPETRIFAN:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
        break;
    }
    case rwPRIMTYPETRISTRIP:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
        break;
    }
    case rwPRIMTYPELINELIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        break;
    }
    case rwPRIMTYPEPOLYLINE:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
        break;
    }
    case rwPRIMTYPEPOINTLIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).pointList;
        break;
    }
    default:
    {
        RegistryError error;
        error.pluginID = rwID_COREPLUGIN;
        error.errorCode = _rwerror(E_RX_INVALIDPRIMTYPE, primType);
        RwErrorSet(&error);
        break;
    }
    }

    return result;
}

RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline)
{
    if (pipeline != NULL)
    {
        RWIM3DGLOBAL(im3DTransformPipeline) = pipeline;
    }
    else if (RWIM3DGLOBAL(platformIm3DTransformPipeline) != NULL)
    {
        RWIM3DGLOBAL(im3DTransformPipeline) = RWIM3DGLOBAL(platformIm3DTransformPipeline);
    }
    else
    {
        RWIM3DGLOBAL(im3DTransformPipeline) = NULL;
    }

    return RWIM3DGLOBAL(im3DTransformPipeline);
}
