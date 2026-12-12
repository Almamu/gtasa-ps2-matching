#include "PS2PDSPipeline.h"
#include <rpworld.h>

struct PS2PipelineRegistry
{
    PS2PipelineRegistration *entries;
    RwUInt32 count;
    RwUInt32 capacity;
    RwBool pipelinesBuilt;
    RwUInt32 initialCapacity;
};

extern PS2PipelineRegistry D_00604A7C;
extern "C" PS2PipelineRegistry *func_003C1D48(PS2PipelineRegistry *pRegistry, RwUInt32 capacity);
extern "C" PS2PipelineRegistry *func_003C19E8(PS2PipelineRegistry *pRegistry, PS2PipelineRegistration *pRegistration);
extern "C" PS2PipelineRegistration *func_003C1E48(PS2PipelineRegistry *pRegistry, RwUInt32 pipelineId);

extern "C" PS2PipelineRegistration *RegisterPS2Pipeline(PS2PipelineRegistration *pRegistration)
{
    PS2PipelineRegistry *pRegistry = &D_00604A7C;
    if (!pRegistry->entries)
        pRegistry = func_003C1D48(pRegistry, pRegistry->initialCapacity);

    func_003C19E8(pRegistry, pRegistration);
    return pRegistration;
}

extern "C" RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId)
{
    PS2PipelineRegistration *pRegistration = func_003C1E48(&D_00604A7C, pipelineId);
    return pRegistration ? pRegistration->pPipeline : NULL;
}

// The plugin assigns the registered material pipeline when streaming material rights (0x003C17F8).
extern "C" RwBool func_003C1958(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpMaterial *pMaterial = static_cast<RpMaterial *>(object);
    pMaterial->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}

// Atomic stream rights use the pipeline ID as well (0x003C1808).
extern "C" RwBool func_003C1988(void *object, RwInt32 offset, RwInt32 size, RwUInt32 pipelineId)
{
    RpAtomic *pAtomic = static_cast<RpAtomic *>(object);
    pAtomic->pipeline = GetPS2Pipeline(pipelineId);
    return TRUE;
}
