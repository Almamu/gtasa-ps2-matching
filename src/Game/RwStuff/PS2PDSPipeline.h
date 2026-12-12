#pragma once

#include "PS2AtomicPipeline.h"

struct PS2AtomicPipelineDefinition
{
    RwUInt32 pluginId;
    RwUInt32 pipelineId;
    PS2AtomicSetupCallback setup;
    PS2AtomicSetupCallback finalize;
    RxPipeline *pMaterialPipeline;
};

struct PS2PipelineRegistration
{
    const void *pDefinition;
    RwUInt32 materialPipelineId;
    RwUInt32 pipelineId;
    RwUInt32 definitionType;
    RxPipeline *pPipeline;
};

extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration);  // 0x003C1838, name invented
extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);  // 0x003C1888, name invented
