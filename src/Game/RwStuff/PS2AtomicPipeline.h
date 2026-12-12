#pragma once

#include <rwcore.h>

// Only the name at the start of the node definition is needed here.
struct RxNodeDefinition
{
    const RwChar *name;
};

typedef RxPipeline RxLockedPipe;
struct rwPS2AllPipeData;
typedef RwBool (*PS2AtomicSetupCallback)(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
static const RwUInt32 PS2_ATOMIC_SETUP_CALLBACK = 1;

extern "C" RxPipeline *RxPipelineCreate();
extern "C" RxLockedPipe *RxPipelineLock(RxPipeline *pPipeline);
extern "C" RxLockedPipe *RxLockedPipeAddFragment(RxLockedPipe *pPipeline, RwUInt32 *pFirstIndex, RxNodeDefinition *pNode, ...);
extern "C" RxPipeline *RxLockedPipeUnlock(RxLockedPipe *pPipeline);
extern "C" RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pPipeline, const RwChar *pName,
    RxPipelineNode *pStart, RwInt32 *pIndex);
extern "C" RxNodeDefinition *RxNodeDefinitionGetPS2Atomic();  // 0x00391908, name invented
extern "C" RxPipelineNode *RxPS2AtomicSetSetupCallback(RxPipelineNode *pNode, RwUInt32 callbackType,
    PS2AtomicSetupCallback callback);  // 0x00391918, name invented
extern "C" RxPipelineNode *RxPS2AtomicSetMaterialPipeline(RxPipelineNode *pNode,
    RxPipeline *pMaterialPipeline);  // 0x00391970, name invented
