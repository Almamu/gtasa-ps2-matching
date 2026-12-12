#include "CarFXRenderer.h"
#include "../RwStuff/lights.h"
#include <rpskin.h>

// Names inferred from the light-change store at 0x003AAE98 and the pipeline load at 0x003AAEC0.
static bool bPipelineLightsChanged = true;
extern RxPipeline *gDefaultAtomicPipeline;

void FlagPipelineLightsChanged()
{
    bPipelineLightsChanged = true;
}

void SetDefaultAtomicPipeline(RpAtomic *pAtomic)
{
    if (!RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic)))
        pAtomic->pipeline = gDefaultAtomicPipeline;
}
