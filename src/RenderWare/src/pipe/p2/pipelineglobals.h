#ifndef RW_PS2_PIPELINEGLOBALS_H
#define RW_PS2_PIPELINEGLOBALS_H

#include <rwcore.h>

typedef struct RxPipelineGlobals
{
    RwUInt8 coreFields[0x3C]; /* Pipeline core fields precede the world defaults. */
    RxPipeline *currentAtomicPipeline;
    RxPipeline *currentWorldSectorPipeline;
    RxPipeline *currentMaterialPipeline;
    RxPipeline *genericAtomicPipeline;
    RxPipeline *genericWorldSectorPipeline;
    RxPipeline *genericMaterialPipeline;
    RxPipeline *platformAtomicPipeline;
    RxPipeline *platformWorldSectorPipeline;
    RxPipeline *platformMaterialPipeline;
} RxPipelineGlobals;

extern RwInt32 D_0066C370;
#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(RxPipelineGlobals, RwEngineInstance, D_0066C370)->var)

#endif
