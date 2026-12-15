#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"

extern const PS2DefaultMaterialPipelineDefinition D_008A1F90;
// DefaultPipelinePS2.cpp's atomic setup callbacks: the default pipeline's and the skinned one's
RwBool DefaultAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
RwBool DefaultSkinAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RxPipeline *func_003C2160(PS2AtomicPipelineDefinition *pDefinition);

extern RxPipeline *gDefaultAtomicPipeline;
extern RxPipeline *D_0066C42C;
extern RxPipeline *gDefaultMaterialPipeline;

RwBool InitialiseDefaultAtomicPipelines()
{
    PS2AtomicPipelineDefinition atomicDefinition = {0x253F2, 0x5001, DefaultAtomicPipelineSetup, NULL, NULL};
    PS2AtomicPipelineDefinition skinAtomicDefinition = {0x253F2, 0x5002, DefaultSkinAtomicPipelineSetup, NULL, NULL};
    PS2DefaultMaterialPipelineDefinition materialDefinition = D_008A1F90;

    gDefaultAtomicPipeline = func_003C2160(&atomicDefinition);
    D_0066C42C = func_003C2160(&skinAtomicDefinition);
    gDefaultMaterialPipeline = func_003C1F30(&materialDefinition);

    RxPipeline *pPipeline = GetPS2Pipeline(0x11002);
    RxNodeDefinition *pNodeDefinition = RxNodeDefinitionGetPS2Atomic();
    RxPipelineNode *pNode = RxPipelineFindNodeByName(pPipeline, pNodeDefinition->name, NULL, NULL);
    RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, DefaultSkinAtomicPipelineSetup);
    return TRUE;
}
