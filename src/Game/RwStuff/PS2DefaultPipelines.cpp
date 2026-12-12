#include "PS2PDSPipeline.h"

static const RwUInt32 PS2_ATOMIC_FINALIZE_CALLBACK = 2;

// Build a PS2 atomic pipeline from its registration definition (0x003C2160).

extern "C" RxPipeline *func_003C2160(PS2AtomicPipelineDefinition *pDefinition)
{
    RxPipeline *pPipeline = RxPipelineCreate();
    pPipeline->pluginId = pDefinition->pluginId;
    pPipeline->pluginData = pDefinition->pipelineId;

    RxLockedPipe *pLocked = RxPipelineLock(pPipeline);
    RxNodeDefinition *pAtomicNode = RxNodeDefinitionGetPS2Atomic();
    pLocked = RxLockedPipeAddFragment(pLocked, NULL, pAtomicNode, NULL);
    RxPipeline *pUnlocked = RxLockedPipeUnlock(pLocked);
    RxPipelineNode *pNode = RxPipelineFindNodeByName(pUnlocked, pAtomicNode->name, NULL, NULL);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, pDefinition->setup);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_FINALIZE_CALLBACK, pDefinition->finalize);
    RxPS2AtomicSetMaterialPipeline(pNode, pDefinition->pMaterialPipeline);
    return pPipeline;
}
