#include "baim3d.h"
#include "../../plcore/batkreg.h"

#include <string.h>

enum
{
    rwID_COREPLUGIN = 1,
    E_RX_INVALIDPRIMTYPE = 0x25
};

extern RwBool _rwIm3DCreatePlatformTransformPipeline(RxPipeline **pipeline);
extern RwBool _rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *pipelines);
extern void _rwIm3DDestroyPlatformTransformPipeline(RxPipeline **pipeline);
extern void _rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *pipelines);

PS2Im3DPool *_rwIm3DGetPool(void)
{
    PS2Im3DPool *pool = &RWIM3DGLOBAL(curPool);

    return pool;
}

void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DDestroyPlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
    _rwIm3DDestroyPlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline));

    _rwIm3DModule.numInstances--;

    return instance;
}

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
        error.errorCode = func_003331D8(E_RX_INVALIDPRIMTYPE, primType);
        func_003332A0(&error);
        break;
    }
    }

    return result;
}
