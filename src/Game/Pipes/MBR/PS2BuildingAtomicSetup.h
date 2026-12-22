#pragma once

#include <rpworld.h>

// The Sky pipeline gives the atomic callback this prefix at 0x004BF7C0.
struct rwPS2AllPipeData
{
    RwUInt32 reserved0[2];
    RpAtomic *atomic;
    RpMeshHeader *meshState;
    RwMeshCache *meshCache;
    RwUInt32 pipelineFlags;
    RwUInt32 geometrySignature;
    RwReal morphScale;
    RwInt32 numMorphTargets;
    RwUInt32 reserved24;
    RwUInt8 vifFlags;
    RwUInt8 primitiveGroupSize;
    RwUInt8 modulateMaterialColour;
};

// This instance data follows RwResEntry. The signature and morph indices are read at 0x004BF940 and 0x004BF9F8.
struct BuildingMeshInstance
{
    RwUInt32 reserved0[4];
    RwUInt32 geometrySignature;
    RwUInt32 reserved14[4];
    RwInt32 startMorphTarget;
    RwInt32 endMorphTarget;
};

extern RwInt32 skyCameraExt;
extern RwInt32 meshCacheAtomicOffset;
extern RwInt32 meshCacheGeometryOffset;
extern RwUInt8 skyTransType;
extern "C" RwMeshCache **_rwMeshCacheReset(RwMeshCache **cache, RwInt32 numMeshes);
extern "C" const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);

static inline RwMeshCache **GetBuildingMeshCache(RwMeshCache **cache, RpGeometry *geometry)
{
    RwBool8 valid = FALSE;
    if (*cache && geometry->mesh->numMeshes == (*cache)->lengthOfMeshesArray)
        valid = TRUE;
    if (valid)
        return cache;
    return _rwMeshCacheReset(cache, geometry->mesh->numMeshes);
}

static inline void SetBuildingAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode)
{
    *clipMode = 2;
    const RwSphere *sphere = RpAtomicGetWorldBoundingSphere(atomic);
    // The Sky camera extension stores six clipping planes from offset 0x60 (0x004BFA98).
    const RwFrustumPlane *plane = reinterpret_cast<const RwFrustumPlane *>(
        static_cast<const RwUInt8 *>(RWSRCGLOBAL(curCamera)) + skyCameraExt + 0x60);
    RwInt32 planesLeft = 6;
    while (planesLeft--)
    {
        RwReal distance = RwV3dDotProduct(&sphere->center, &plane->plane.normal);
        distance -= plane->plane.distance;
        if (distance > -sphere->radius)
        {
            *clipMode = 1;
            break;
        }
        ++plane;
    }
}

static inline RwBool SetupBuildingAtomic(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    RpAtomic *atomic = pData->atomic;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    pData->meshState = geometry->mesh;
    if (RpGeometryGetNumMorphTargets(geometry) != 1)
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)atomic + meshCacheAtomicOffset), geometry);
    else
        pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)geometry + meshCacheGeometryOffset), geometry);

    pData->numMorphTargets = RpGeometryGetNumMorphTargets(RpAtomicGetGeometry(atomic));
    if (pData->numMorphTargets > 1)
        pData->morphScale = atomic->interpolator.recipTime * atomic->interpolator.position;

    const RpGeometry *const currentGeometry = RpAtomicGetGeometry(atomic);
    const RwUInt32 geometryFlags = RpGeometryGetFlags(currentGeometry);
    if (!(geometryFlags & rpGEOMETRYNATIVE))
    {
        const RwUInt8 vertexFlags = geometryFlags & (rpGEOMETRYFLAGSMASK &
            ~(rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR));
        pData->geometrySignature = pData->meshState->serialNum | (vertexFlags << 16) |
            (static_cast<RwUInt8>(RpGeometryGetNumMorphTargets(currentGeometry)) << 24);
        pData->pipelineFlags &= ~1;
        const RwResEntry *entry = pData->meshCache->meshes[0];
        if (entry)
        {
            const BuildingMeshInstance *instance = reinterpret_cast<const BuildingMeshInstance *>(entry + 1);
            RpInterpolator *interpolator = &atomic->interpolator;
            const RwUInt32 oldSignature = instance->geometrySignature;
            const RwUInt32 signature = pData->geometrySignature;
            if (signature != oldSignature)
            {
                if (static_cast<RwUInt8>(signature >> 16) != static_cast<RwUInt8>(oldSignature >> 16) ||
                    static_cast<RwUInt8>(signature >> 24) != static_cast<RwUInt8>(oldSignature >> 24))
                    pData->pipelineFlags |= 8;
                else
                    pData->pipelineFlags |= 4;
            }

            if (currentGeometry->lockedSinceLastInst != 0)
            {
                if ((currentGeometry->lockedSinceLastInst & rpGEOMETRYLOCKPOLYGONS) != 0)
                    pData->pipelineFlags |= 8;
                else
                {
                    pData->pipelineFlags |= 2;
                    pData->pipelineFlags |= currentGeometry->lockedSinceLastInst << 3;
                }
            }

            if ((interpolator->flags & 1) &&
                (instance->endMorphTarget != interpolator->endMorphTarget ||
                 instance->startMorphTarget != interpolator->startMorphTarget))
                pData->pipelineFlags |= 4;
        }
    }

    RpAtomicGetGeometry(atomic)->lockedSinceLastInst = 0;
    atomic->interpolator.flags &= ~1;
    const RwMatrix *view = RwCameraGetViewMatrix((RwCamera *)RWSRCGLOBAL(curCamera));
    RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));
    RwMatrixMultiply(*matrix, ltm, view);

    RwInt32 clipMode;
    RwInt32 *pMode = &clipMode;
    SetBuildingAtomicClipMode(atomic, pMode);
    const RwUInt32 flags = pData->meshState->flags;
    const RwInt32 mode = clipMode;
    if ((flags & 1) == 1)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = skyTransType;
    }
    else if ((flags & 0xFF) == 0 || (flags & 2) == 2)
    {
        pData->primitiveGroupSize = 3;
        pData->vifFlags = skyTransType | 4;
    }
    else if ((flags & 0x10) == 0x10)
    {
        pData->primitiveGroupSize = 4;
        pData->vifFlags = skyTransType;
    }
    else if ((flags & 8) == 8)
    {
        pData->primitiveGroupSize = 2;
        pData->vifFlags = skyTransType | 0x10;
    }
    else
    {
        pData->primitiveGroupSize = 1;
        pData->vifFlags = skyTransType | 0x14;
    }
    if (mode != 2)
        pData->vifFlags |= 2;

    pData->modulateMaterialColour = (RpGeometryGetFlags(RpAtomicGetGeometry(atomic)) &
        rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
    return TRUE;
}
