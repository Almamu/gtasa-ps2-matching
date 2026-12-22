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

// The definition is a union member: an access straight through a union is in alias set 0 under -fstrict-aliasing,
// so the registry's store of it orders the loads after it (PS2PipelineRegistryAdd reloads the entries and the
// pipelinesBuilt flag after it, 0x003C1AFC, 0x003C1B4C). TODO(#1578): the union's other members (the definitions' own
// pointer types, presumably) are not known.
struct PS2PipelineRegistration
{
    union
    {
        const void *pDefinition;
    };
    RwUInt32 materialPipelineId;
    RwUInt32 pipelineId;
    RwUInt32 definitionType;
    RxPipeline *pPipeline;
};

extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration);  // 0x003C1838, name invented
extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);  // 0x003C1888, name invented
