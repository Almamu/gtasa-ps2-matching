/* include guards, not #pragma once: SN's ee-gcc cc1 drops the rest of a C file after one */
#ifndef PS2_ATOMIC_PIPELINE_H
#define PS2_ATOMIC_PIPELINE_H

#include <rwcore.h>

/* shared with PS2DefaultPipelines.c: C declarations, C linkage for the C++ files */
#ifdef __cplusplus
extern "C" {
#endif

typedef struct RxPipelineNode RxPipelineNode;
typedef struct RxNodeDefinition RxNodeDefinition;

/* Only the name at the start of the node definition is needed here. */
struct RxNodeDefinition
{
    const RwChar *name;
};

typedef RxPipeline RxLockedPipe;
typedef struct rwPS2AllPipeData rwPS2AllPipeData;
typedef RwBool (*PS2AtomicSetupCallback)(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

/* the atomic node's callback slots (RxPS2AtomicSetSetupCallback's type) */
enum
{
    PS2_ATOMIC_SETUP_CALLBACK = 1,
    PS2_ATOMIC_FINALIZE_CALLBACK = 2
};

RxPipeline *RxPipelineCreate(void);
RxLockedPipe *RxPipelineLock(RxPipeline *pPipeline);
RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *pPipeline, RwUInt32 *pFirstIndex, RxNodeDefinition *pNode, ...);
RxPipeline *RxLockedPipeUnlock(RxLockedPipe *pPipeline);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pPipeline, const RwChar *pName, RxPipelineNode *pStart,
                                         RwInt32 *pIndex);
RxNodeDefinition *RxNodeDefinitionGetPS2Atomic(void);  /* 0x00391908, name invented */
RxPipelineNode *RxPS2AtomicSetSetupCallback(RxPipelineNode *pNode, RwUInt32 callbackType,
                                            PS2AtomicSetupCallback callback);  /* 0x00391918, name invented */
RxPipelineNode *RxPS2AtomicSetMaterialPipeline(RxPipelineNode *pNode,
                                               RxPipeline *pMaterialPipeline);  /* 0x00391970, name invented */

#ifdef __cplusplus
}
#endif

#endif
