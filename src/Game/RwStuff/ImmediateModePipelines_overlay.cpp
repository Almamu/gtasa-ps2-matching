#include "PS2AtomicPipeline.h"

extern RxPipeline *gImmediateMode3DMaterialPipeline;
extern RxPipeline *gImmediateMode3DAtomicPipeline;
RxPipeline *CreateImmediateMode3DMaterialPipeline();  // 0x0089DF70, name invented
RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);  // 0x003C6500, name invented

RxPipeline *CreateImmediateMode3DAtomicPipeline(RxPipeline *pMaterialPipeline)
{
    if (pMaterialPipeline == NULL)
        return NULL;

    RxPipeline *pPipeline = RxPipelineCreate();
    if (pPipeline != NULL)
    {
        RxLockedPipe *pLocked = RxPipelineLock(pPipeline);
        if (pLocked != NULL)
        {
            RxNodeDefinition *pNodeDefinition = RxNodeDefinitionGetPS2Atomic();
            pLocked = RxLockedPipeAddFragment(pLocked, NULL, pNodeDefinition, NULL);
            RxPipelineFindNodeByName(pLocked, pNodeDefinition->name, NULL, NULL);
            RxPipeline *pUnlocked = RxLockedPipeUnlock(pLocked);
            if (pUnlocked != NULL)
            {
                RxPipelineNode *pNode = RxPipelineFindNodeByName(pUnlocked, pNodeDefinition->name, NULL, NULL);
                RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, ImmediateMode3DAtomicSetup);
                RxPS2AtomicSetMaterialPipeline(pNode, pMaterialPipeline);
                return pPipeline;
            }
        }
        RxPipelineDestroy(pPipeline);
    }

    return NULL;
}

RwBool CreateImmediateMode3DPipelines()
{
    gImmediateMode3DMaterialPipeline = CreateImmediateMode3DMaterialPipeline();
    if (gImmediateMode3DMaterialPipeline == NULL)
        return FALSE;

    gImmediateMode3DAtomicPipeline = CreateImmediateMode3DAtomicPipeline(gImmediateMode3DMaterialPipeline);
    return gImmediateMode3DAtomicPipeline != NULL;
}

bool InitialiseImmediateMode3DPipelines()
{
    return CreateImmediateMode3DPipelines() != FALSE;
}
