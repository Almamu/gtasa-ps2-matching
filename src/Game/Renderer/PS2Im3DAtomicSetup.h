#pragma once

// The immediate-mode pipelines' atomic setup (each pipeline's object callback: the sprite pipelines', the immediate
// mode 3D and the grass ones), which Sky's immediate mode setup (0x394EE0) has as well: the one-mesh cache and the
// clip mode from the immediate-mode pool's stash. (name invented)
#include "PS2Im3D.h"

// The immediate-mode setup initializes a one-mesh cache (0x394EE0).
struct PS2ImmediateModeMeshState
{
    RwUInt32 flags;
    RwUInt32 reserved4;
    RwUInt32 count;
    RwUInt32 reservedC;
    RwImVertexIndex *indices;
    RwUInt32 numIndices;
    const RpMaterial *material;
};

struct rwPS2AllPipeData
{
    RwUInt32 reserved0[3];
    PS2ImmediateModeMeshState *meshState;
    RwMeshCache *meshCache;
    RwUInt32 pipelineFlags;
    RwUInt32 reserved18[4];
    RwUInt8 vifFlags;
    RwUInt8 primitiveGroupSize;
};

struct PS2ImmediateModeGlobals
{
    RwUInt8 reserved0[0x27];
    RwUInt8 primitiveFlags[rwPRIMTYPEPOINTLIST + 1];
};

extern PS2ImmediateModeMeshState skyIm3DMeshHeader;
extern RwMeshCache skyIm3DMeshCache;
extern RwInt32 meshModule;
extern RwUInt8 skyTransType;
enum
{
    PS2_IMMEDIATE_CLIP = 1,
    PS2_IMMEDIATE_NO_CLIP = 2,
};

#pragma push
#pragma auto_inline on
static inline void SetImmediateModeClipMode(const PS2Im3DStash &stash, RwInt32 *pMode)
{
    if (stash.flags & rwIM3D_NOCLIP)
        *pMode = PS2_IMMEDIATE_NO_CLIP;
}
static inline RwBool SetupPS2ImmediateModeAtomic(rwPS2AllPipeData *pObject, RwMatrix **pMatrix,
                                                 const RpMaterial *pMaterial)
{
    PS2Im3DPool *pPool = _rwIm3DGetPool();
    PS2Im3DStash &stash = pPool->stash;
    pObject->meshCache = &skyIm3DMeshCache;
    pObject->meshState = &skyIm3DMeshHeader;
    pObject->meshState->count = stash.numIndices;
    pObject->meshState->reservedC = 0;
    pObject->meshState->flags = 0;
    const PS2ImmediateModeGlobals *pGlobals =
        (const PS2ImmediateModeGlobals *)((const RwUInt8 *)RwEngineInstance + meshModule);
    RwUInt8 primType = stash.primType;
    pObject->meshState->flags = (pObject->meshState->flags & ~0xFF) | pGlobals->primitiveFlags[primType];
    if (!stash.indices)
        pObject->meshState->flags |= 0x100;
    pObject->meshCache->meshes[0] = NULL;
    PS2ImmediateModeMeshState *pMeshState = pObject->meshState;
    pMeshState->material = pMaterial;
    pMeshState->indices = stash.indices;
    pMeshState->numIndices = stash.numIndices;
    pObject->pipelineFlags = 0x7FFF8;
    RwMatrix *pView = RwCameraGetViewMatrix((RwCamera *)RWSRCGLOBAL(curCamera));
    if (stash.ltm)
        RwMatrixMultiply(*pMatrix, stash.ltm, pView);
    else
        *pMatrix = pView;

    RwInt32 clipMode = PS2_IMMEDIATE_CLIP;
    // TODO(#638) Recover the original storage for this clip-mode output parameter.
    RwInt32 *pMode = &clipMode;
    SetImmediateModeClipMode(stash, pMode);

    const RwUInt32 flags = pObject->meshState->flags;
    const RwInt32 mode = clipMode;
    if ((flags & 1) == 1)
    {
        pObject->primitiveGroupSize = 4;
        pObject->vifFlags = skyTransType;
    }
    else if ((flags & 0xFF) == 0 || (flags & 2) == 2)
    {
        pObject->primitiveGroupSize = 3;
        pObject->vifFlags = skyTransType | 4;
    }
    else if ((flags & 0x10) == 0x10)
    {
        pObject->primitiveGroupSize = 4;
        pObject->vifFlags = skyTransType;
    }
    else if ((flags & 8) == 8)
    {
        pObject->primitiveGroupSize = 2;
        pObject->vifFlags = skyTransType | 0x10;
    }
    else
    {
        pObject->primitiveGroupSize = 1;
        pObject->vifFlags = skyTransType | 0x14;
    }
    if (mode != PS2_IMMEDIATE_NO_CLIP)
        pObject->vifFlags |= 2;
    return TRUE;
}
#pragma pop
