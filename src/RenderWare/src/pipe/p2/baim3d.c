#include "baim3d.h"
#include "../../plcore/batkreg.h"

typedef struct RxHeap RxHeap;
extern RxHeap *RxHeapGetGlobalHeap(void);
extern void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
extern void RxHeapFree(RxHeap *heap, void *memory);
extern RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);

enum
{
    rwID_COREPLUGIN = 1,
    E_RX_IM3DNOTACTIVE = 0x23,
    E_RX_INVALIDPRIMTYPE = 0x25
};

#define SetIm3DError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8 args; \
        func_003332A0(&error); \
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

RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType)
{
    if (pipeline != NULL)
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triList = pipeline;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triFan = pipeline;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triStrip = pipeline;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).lineList = pipeline;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).polyLine = pipeline;
            break;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).pointList = pipeline;
            break;
        }
        default:
        {
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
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
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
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
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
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
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            break;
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
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            break;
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
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            break;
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
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            break;
        }
        default:
        {
            SetIm3DError((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
        }
    }

    return pipeline;
}
