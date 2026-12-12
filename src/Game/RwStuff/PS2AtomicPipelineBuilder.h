#pragma once

#include "PS2AtomicPipeline.h"

#define DEFINE_PS2_ATOMIC_NODE_PIPELINE(Name, Setup) \
RxPipeline *Name(RxPipeline *pMaterialPipeline) \
{ \
    if (pMaterialPipeline == NULL) \
        return NULL; \
\
    RxPipeline *pPipeline = RxPipelineCreate(); \
    if (pPipeline != NULL) \
    { \
        RxLockedPipe *pLocked = RxPipelineLock(pPipeline); \
        if (pLocked != NULL) \
        { \
            RxNodeDefinition *pNodeDefinition = RxNodeDefinitionGetPS2Atomic(); \
            pLocked = RxLockedPipeAddFragment(pLocked, NULL, pNodeDefinition, NULL); \
            RxPipelineFindNodeByName(pLocked, pNodeDefinition->name, NULL, NULL); \
            RxPipeline *pUnlocked = RxLockedPipeUnlock(pLocked); \
            if (pUnlocked != NULL) \
            { \
                RxPipelineNode *pNode = RxPipelineFindNodeByName(pUnlocked, pNodeDefinition->name, NULL, NULL); \
                RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, Setup); \
                RxPS2AtomicSetMaterialPipeline(pNode, pMaterialPipeline); \
                return pPipeline; \
            } \
        } \
        RxPipelineDestroy(pPipeline); \
    } \
\
    return NULL; \
}
