#include "../../src/pipe/p2/pipelineglobals.h"

/* These Sky platform-default getters have inferred names (0x00396F58 to 0x00396F88). */
RxPipeline *SkyGetPlatformMaterialPipeline(void)
{
    return RXPIPELINEGLOBAL(platformMaterialPipeline);
}

RxPipeline *SkyGetPlatformAtomicPipeline(void)
{
    return RXPIPELINEGLOBAL(platformAtomicPipeline);
}

RxPipeline *SkyGetPlatformSectorPipeline(void)
{
    return RXPIPELINEGLOBAL(platformWorldSectorPipeline);
}

extern RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);

void func_00397120(void)
{
    RpMaterialSetDefaultPipeline(NULL);
}

void func_00397140(void)
{
    RpAtomicSetDefaultPipeline(NULL);
}

void func_00397160(void)
{
    RpWorldSetDefaultSectorPipeline(NULL);
}
