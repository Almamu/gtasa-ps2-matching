#include "PS2AtomicPipelineBuilder.h"

extern RxPipeline *gImmediateMode3DMaterialPipeline;
extern RxPipeline *gImmediateMode3DAtomicPipeline;
RxPipeline *CreateImmediateMode3DMaterialPipeline();  // 0x0089DF70, name invented
RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);  // 0x003C6500, name invented

DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateImmediateMode3DAtomicPipeline, ImmediateMode3DAtomicSetup)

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
