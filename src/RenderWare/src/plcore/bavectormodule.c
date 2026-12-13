#include "bavector.h"

extern RwModuleInfo vectorModule;

extern RwV3d *VectorMultPoint(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *func_00339318(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);
extern RwV3d *VectorMultVector(RwV3d *, const RwV3d *, const RwMatrix *);
extern RwV3d *func_003395C8(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

/* TODO(#787) Confirm the original vector module compiler settings before combining the lifecycle and dispatch units. */
void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rwVectorGlobals *globals = RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, offset);

    globals->multPoint = VectorMultPoint;
    globals->multPoints = func_00339318;
    globals->multVector = VectorMultVector;
    globals->multVectors = func_003395C8;
    vectorModule.numInstances++;
    vectorModule.globalsOffset = offset;
    return instance;
}

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.numInstances--;
    return instance;
}
