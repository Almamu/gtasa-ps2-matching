/* include guards, not #pragma once: SN's ee-gcc cc1 drops the rest of a C file after one */
#ifndef PS2_DEFAULT_MATERIAL_PIPELINE_H
#define PS2_DEFAULT_MATERIAL_PIPELINE_H

#include <rwcore.h>

/* shared with PS2DefaultPipelines.c: C declarations, C linkage for the C++ files */
#ifdef __cplusplus
extern "C" {
#endif

typedef struct PS2MaterialCluster PS2MaterialCluster;
typedef struct PS2MaterialClusterSlot PS2MaterialClusterSlot;
typedef struct PS2DefaultMaterialPipelineDefinition PS2DefaultMaterialPipelineDefinition;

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

RxPipeline *RpPDSSkyMatPipeCreate(PS2DefaultMaterialPipelineDefinition *pDefinition);

#ifdef __cplusplus
}
#endif

#endif
