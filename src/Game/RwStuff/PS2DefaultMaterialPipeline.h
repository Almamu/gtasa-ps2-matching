#pragma once

#include <rwcore.h>

struct PS2MaterialCluster;

struct PS2MaterialClusterSlot
{
    const PS2MaterialCluster *cluster;
    RwUInt32 index;
};

struct PS2DefaultMaterialPipelineDefinition
{
    RwUInt32 pluginId;
    RwUInt32 pipelineId;
    PS2MaterialClusterSlot clusters[10];
    RwUInt32 primitiveConfig[5];
    const RwUInt32 *vuPrograms;
    void (*callbacks[5])();
};

extern "C" RxPipeline *RpPDSSkyMatPipeCreate(PS2DefaultMaterialPipelineDefinition *pDefinition);
