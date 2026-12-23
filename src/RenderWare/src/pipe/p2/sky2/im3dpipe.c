#include "../baim3d.h"

/* pipe/p2/sky2/im3dpipe.c (as the D3D9 driver's pipe/p2/d3d9/im3dpipe.c): the platform hooks baim3d.c's module open and
   close call. In the original after p2resort.c (0x373318; GTA III has them after _rxSelectionSort too) */
/* The PS2 world module installs the platform pipelines after core initialization. */
RwBool _rwIm3DCreatePlatformTransformPipeline(RxPipeline **pipeline)
{
    return TRUE;
}

RwBool _rwIm3DCreatePlatformRenderPipelines(rwIm3DRenderPipelines *pipelines)
{
    return TRUE;
}

void _rwIm3DDestroyPlatformTransformPipeline(RxPipeline **pipeline)
{
}

void _rwIm3DDestroyPlatformRenderPipelines(rwIm3DRenderPipelines *pipelines)
{
}
