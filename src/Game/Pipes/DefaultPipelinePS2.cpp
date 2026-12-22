#include "CarFXRenderer.h"
#include "CustomBuildingRenderer.h"
#include "../Maths/matrix.h"
#include "../RwStuff/lights.h"
#include <rpskin.h>
#include "MBR/PS2BuildingAtomicSetup.h"
#include "../RwStuff/PS2GSState.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include <eekernel.h>
// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls, but the bridge inlines DI's loop and EI, as
// BuildingEnvMapPipelinePS2.cpp has them
#undef DI
#undef EI
#define EI()                    __asm__ volatile("ei")
// TODO(#1424) DI() keeps the Status mask in a local, as Sony's own interrupt-disable code does (see
// BuildingEnvMapPipelinePS2.cpp)
#define DI() \
{ \
      u_int stat; \
      u_int mask = 0x00010000; \
      do { \
        __asm__ volatile (".p2align 3"); \
        __asm__ volatile ("di"); \
        __asm__ volatile ("sync.p"); \
        __asm__ volatile ("mfc0 %0, $12" : "=r"(stat):); \
      } while (stat & mask); \
}

extern RwReal *gLightingPacketCursor;
extern RwInt32 gLightingPacketQuadwordCount;

static inline void WriteLightingPacketValue(RwReal value)
{
    *gLightingPacketCursor = value;
    ++gLightingPacketCursor;
}

// Pack the inverse object matrix ahead of the default pipeline's light data.
void WriteDefaultLightingMatrix(const CMatrix &matrix)
{
    WriteLightingPacketValue(matrix.xx);
    WriteLightingPacketValue(matrix.yx);
    WriteLightingPacketValue(matrix.zx);
    WriteLightingPacketValue(1.0f);
    WriteLightingPacketValue(matrix.xy);
    WriteLightingPacketValue(matrix.yy);
    WriteLightingPacketValue(matrix.zy);
    WriteLightingPacketValue(1.0f);
    WriteLightingPacketValue(matrix.xz);
    WriteLightingPacketValue(matrix.yz);
    WriteLightingPacketValue(matrix.zz);
    WriteLightingPacketValue(1.0f);
    WriteLightingPacketValue(matrix.tx);
    WriteLightingPacketValue(matrix.ty);
    WriteLightingPacketValue(matrix.tz);
    WriteLightingPacketValue(1.0f);
    gLightingPacketQuadwordCount += 4;
}

// Names inferred from the light-change store at 0x003AAE98 and the pipeline load at 0x003AAEC0.
static bool bPipelineLightsChanged = true;
RxPipeline *gDefaultAtomicPipeline;  // (DefaultPipelines_overlay.cpp creates them)
RxPipeline *gDefaultSkinAtomicPipeline;  // (the skinned one: name invented)

void FlagPipelineLightsChanged()
{
    bPipelineLightsChanged = true;
}

void SetDefaultAtomicPipeline(RpAtomic *pAtomic)
{
    if (!RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic)))
        pAtomic->pipeline = gDefaultAtomicPipeline;
}

RxPipeline *gDefaultMaterialPipeline;

// Preserve a custom building pipeline when supplying the default material pipeline.
void SetDefaultMaterialPipeline(RpMaterial *pMaterial)
{
    if (!CCustomBuildingRenderer::IsCBPCMaterialPipelineAttached(pMaterial))
        pMaterial->pipeline = gDefaultMaterialPipeline;
}

void WriteDefaultAtomicLightData(RpAtomic *pAtomic, RwInt32);
static bool bLastGeometryLit = true;

// Name inferred from the light packet setup at 0x003A9A90.
RwBool SetupDefaultAtomicLighting(rwPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = pData->atomic;
    const bool bLit = (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic)) & rpGEOMETRYLIGHT) == rpGEOMETRYLIGHT;
    bPipelineLightsChanged = false;
    bLastGeometryLit = bLit;
    WriteDefaultAtomicLightData(pAtomic, 0);
    return TRUE;
}

extern int32 NumExtraDirLightsInWorld;

static inline void WriteLightingColour(const RwRGBAReal &colour, RwInt32 kind)
{
    gLightingPacketCursor[0] = colour.red;
    gLightingPacketCursor[1] = colour.green;
    gLightingPacketCursor[2] = colour.blue;
    reinterpret_cast<RwInt32 *>(gLightingPacketCursor)[3] = kind;
    gLightingPacketCursor += 4;
}

static inline void WriteDirectionalLightingVector(const RwV3d &at)
{
    WriteLightingPacketValue(at.x);
    WriteLightingPacketValue(at.y);
    WriteLightingPacketValue(at.z);
    WriteLightingPacketValue(0.0f);
}

// The default lighting setup calls this at 0x003A9AB8 when selecting the light packet for an atomic.
// The name is inferred from the emitted inverse transform and ambient and directional light data.
void WriteDefaultAtomicLightData(RpAtomic *pAtomic, RwInt32)
{
    if (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic)) & rpGEOMETRYLIGHT)
    {
        if (RpLightGetFlags(pDirect) & rpLIGHTLIGHTATOMICS)
        {
            // Retail reserves a raw 0x40-byte matrix at SP+0x10 (0x003A9824). Both PS2 matrix types
            // have the same float offsets and 16-byte alignment. Invert preserves the output words at
            // 0x0C and 0x1C, and the light packet writer reads only the transform floats.
            RwMatrix inverse;
            const RwFrame *frame = RpAtomicGetFrame(pAtomic);
            Invert(reinterpret_cast<const CMatrix &>(frame->ltm), reinterpret_cast<CMatrix &>(inverse));
            WriteDefaultLightingMatrix(reinterpret_cast<const CMatrix &>(inverse));

            WriteLightingColour(*RpLightGetColor(pAmbient), rpLIGHTAMBIENT);
            ++gLightingPacketQuadwordCount;
            const RpLight *light = pDirect;
            const RwFrame *lightFrame = RpLightGetFrame(light);
            WriteLightingColour(*RpLightGetColor(light), rpLIGHTDIRECTIONAL);
            WriteDirectionalLightingVector(lightFrame->modelling.at);
            gLightingPacketQuadwordCount += 2;

            for (int32 i = 0; i < NumExtraDirLightsInWorld; ++i)
            {
                RpLight *light = pExtraDirectionals[i];
                const RwFrame *lightFrame = RpLightGetFrame(light);
                WriteLightingColour(*RpLightGetColor(light), rpLIGHTDIRECTIONAL);
                WriteDirectionalLightingVector(lightFrame->modelling.at);
                gLightingPacketQuadwordCount += 2;
            }
        }
        else
        {
            // The ambient-only packet reserves four quadwords for the inverse matrix (0x003A9A20).
            gLightingPacketCursor += 16;
            gLightingPacketQuadwordCount += 4;
            WriteLightingColour(*RpLightGetColor(pAmbient), rpLIGHTAMBIENT);
            ++gLightingPacketQuadwordCount;
        }
    }
}

// The skinned pipelines' lighting setup (0x003AA3B8, and the skinned vehicle setup at 0x005101FC). Name invented.
// While the lights and the last atomic's lighting are unchanged, VU1 keeps the light data it has and only the inverse
// object matrix is sent: the count is then negative, less one
RwBool SetupSkinnedAtomicLighting(rwPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = pData->atomic;
    if (!bPipelineLightsChanged && bLastGeometryLit == true)
    {
        RwMatrix inverse;
        const RwFrame *frame = RpAtomicGetFrame(pAtomic);
        Invert(reinterpret_cast<const CMatrix &>(frame->ltm), reinterpret_cast<CMatrix &>(inverse));
        // the game tests the matrix's address (0x003A9B08) and counts -1 without it
        const CMatrix *pInverse = reinterpret_cast<const CMatrix *>(&inverse);
        if (pInverse)
        {
            WriteLightingPacketValue(pInverse->xx);
            WriteLightingPacketValue(pInverse->yx);
            WriteLightingPacketValue(pInverse->zx);
            WriteLightingPacketValue(1.0f);
            WriteLightingPacketValue(pInverse->xy);
            WriteLightingPacketValue(pInverse->yy);
            WriteLightingPacketValue(pInverse->zy);
            WriteLightingPacketValue(1.0f);
            WriteLightingPacketValue(pInverse->xz);
            WriteLightingPacketValue(pInverse->yz);
            WriteLightingPacketValue(pInverse->zz);
            WriteLightingPacketValue(1.0f);
            WriteLightingPacketValue(pInverse->tx);
            WriteLightingPacketValue(pInverse->ty);
            WriteLightingPacketValue(pInverse->tz);
            WriteLightingPacketValue(1.0f);
            gLightingPacketQuadwordCount = -(4 + 1);
        }
        else
            gLightingPacketQuadwordCount = -1;
    }
    else
    {
        bLastGeometryLit = true;
        bPipelineLightsChanged = false;
        WriteDefaultAtomicLightData(pAtomic, 0);
    }
    return TRUE;
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)

// The default atomic pipeline's setup callback (InitialiseDefaultAtomicPipelines, 0x0050FE30's table). Name invented.
// The building callback's (SetupBuildingAtomic) without the morph target meshes and their interpolation
RwBool DefaultAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    RpAtomic *atomic = pData->atomic;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    pData->meshState = geometry->mesh;
    pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)geometry + meshCacheGeometryOffset), geometry);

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
    SetupDefaultAtomicLighting(pData);
    return TRUE;
}

void SetSkinnedAtomicClipMode(RpAtomic *atomic, RwInt32 *clipMode);
extern "C" const RwMatrix *_rpSkinPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin);
extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *_rwDMAPktPtr;

// The default skinned atomic pipeline's setup callback (InitialiseDefaultAtomicPipelines' alpha pipeline and the
// skinned pipeline 0x11002's). Name invented. The default setup, with the skinned clip test and lighting, then the
// bones' matrices sent to VU1
RwBool DefaultSkinAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    RpAtomic *atomic = pData->atomic;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    RpSkin *skin = RpSkinGeometryGetSkin(geometry);
    RwUInt32 numBones = RpSkinGetNumBones(skin);
    pData->meshState = geometry->mesh;
    pData->meshCache = *GetBuildingMeshCache((RwMeshCache **)((RwUInt8 *)geometry + meshCacheGeometryOffset), geometry);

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
    SetSkinnedAtomicClipMode(atomic, &clipMode);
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
    SetupSkinnedAtomicLighting(pData);

    // the bones' matrices: STCYCL 4/4 and an UNPACK V4-32 of them to VU1 memory (0x2BC)
    const RwMatrix *matrices = _rpSkinPrepareAtomicMatrix(atomic, skin);
    RwUInt32 numQW = numBones * 4;
    _rwDMAOpenVIFPkt(0, numQW + 2);
    RwUInt128 *pDma = _rwDMAPktPtr;
    {
        RwUInt128 ltmp;
        // the count as a signed long ored with the UNPACK, then the address: the game ors 0x6C000000 and 0x2BC in
        // one at a time (0x003AA404), which Metrowerks only does when the two ors' types differ.
        // TODO(#1512): the casts stand in for the original UNPACK macro's types
        RwUInt64 tmp1 = (((RwUInt64)((RwInt64)((numQW & 0xFF) << 16) | 0x6C000000) | 0x2BC) << 32) | 0x01000404;
        RwUInt64 tmp = (1 << 28) | (RwUInt64)numQW;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
    }
    for (RwUInt32 i = 0; i < numBones; i++)
    {
        RwUInt128 q1 = reinterpret_cast<const RwUInt128 *>(matrices)[1];
        RwUInt128 q2 = reinterpret_cast<const RwUInt128 *>(matrices)[2];
        RwUInt128 q3 = reinterpret_cast<const RwUInt128 *>(matrices)[3];
        RwUInt128 q0 = reinterpret_cast<const RwUInt128 *>(matrices)[0];
        matrices++;
        *pDma++ = q0;
        *pDma++ = q1;
        *pDma++ = q2;
        *pDma++ = q3;
    }
    _rwDMAPktPtr = pDma;
    return TRUE;
}
#pragma pop

// RenderWare's PS2 all-in-one material pipeline data (RxPS2AllPipeData), as the bridge callbacks read it
struct RxPS2AllMatPvtData
{
    void *callbacks[5];
    RwInt32 vifOffset;
    void **vu1CodeArray;
};

struct RxPS2AllPipeData
{
    void *objPvtData;
    RxPS2AllMatPvtData *matPvtData;
    void *sourceObject;
    const RpMeshHeader *meshHeader;
    void *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    const RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
};

// what follows a mesh's RwResEntry: the counts of the DMA chains that reference its instance data
struct PS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
};

extern "C" void _rwDMAAddPURef(PS2AllResEntryHeader *header);
extern "C" void skyTexCachePrefetchRaster(RwRaster *raster);
extern "C" RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern "C" void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode mode);
extern "C" void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
extern "C" void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);
extern RwRaster *skyTextureRaster;
extern RwBool skyVertexAlpha;
extern RwInt32 skyCullMode;
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern long skyTex1_1;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwSurfaceProperties gLightSurfProps;  // VehicleModelInfo.cpp's: a light's surface when it's on, 16, 0, 0

#define ADD_TO_PKT(q) (*_rwDMAPktPtr = (q), _rwDMAPktPtr++)

// The default material pipeline's bridge callback (the fourth callback of the template at 0x008A1F90). It puts the
// car's colours and lights into the mesh's material colour and texture, as PC's
// CVehicleModelInfo::SetEditableMaterialsCB does to the materials (the vehicle environment-map bridge does the same).
// The rest is RenderWare's default bridge, each of its upload macros a block with its own tmp/tmp1/ltmp. Name invented
RwBool DefaultMaterialBridgeCallBack(RxPS2AllPipeData *pData)
{
    // the light, or the colour slot: one variable (the game keeps both in a2, 0x003AA684 and 0x003AA728)
    RwInt32 index;
    RwUInt32 colour = *(RwUInt32 *)&pData->matCol & 0xFFFFFF;
    RwTexture *pRemapTexture = CVehicleModelInfo::ms_pRemapTexture;
    if (pRemapTexture && pData->texture && pData->texture->name[0] == '#')
        pData->texture = pRemapTexture;
    if (pData->texture == CVehicleModelInfo::ms_pLightsTexture)
    {
        index = -1;
        if (colour == 0x00AFFF)
            index = CVehicleModelInfo::FRONT_LEFT_LIGHT;
        else if (colour == 0xC8FF00)
            index = CVehicleModelInfo::FRONT_RIGHT_LIGHT;
        else if (colour == 0x00FFB9)
            index = CVehicleModelInfo::REAR_LEFT_LIGHT;
        else if (colour == 0x003CFF)
            index = CVehicleModelInfo::REAR_RIGHT_LIGHT;
        *(RwUInt32 *)&pData->matCol |= 0xFFFFFF;
        if (index != -1 && CVehicleModelInfo::ms_lightsOn[index])
        {
            pData->texture = CVehicleModelInfo::ms_pLightsOnTexture;
            pData->surfProps = &gLightSurfProps;
        }
    }
    else
    {
        if (colour == 0x00FF3C)
            index = CVehicleModelInfo::ms_currentCol[0];
        else if (colour == 0xAF00FF)
            index = CVehicleModelInfo::ms_currentCol[1];
        else if (colour == 0xFFFF00)
            index = CVehicleModelInfo::ms_currentCol[2];
        else if (colour == 0xFF00FF)
            index = CVehicleModelInfo::ms_currentCol[3];
        else
            goto colourDone;
        pData->matCol.red = CVehicleModelInfo::ms_vehicleColourTable[index].red;
        pData->matCol.green = CVehicleModelInfo::ms_vehicleColourTable[index].green;
        pData->matCol.blue = CVehicleModelInfo::ms_vehicleColourTable[index].blue;
    }
colourDone:

    // asynchronous texture upload
    if (pData->texture)
        skyTexCachePrefetchRaster(pData->texture->raster);

    // synchronous texture upload
    RwTexture *pTexture = pData->texture;
    RwRaster *pRaster = NULL;
    if (pTexture)
        pRaster = pTexture->raster;
    skyAlphaTex = FALSE;
    if (pRaster)
    {
        RwUInt32 format = pRaster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8);
        skyAlphaTex |= (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));
    }
    if (pRaster != skyTextureRaster)
    {
        if (pRaster)
        {
            skyPrim_State |= 0x10;
            skyTexCacheAccessRaster(pRaster, FALSE);
        }
        else
            skyPrim_State &= ~0x10;
        skyTextureRaster = pRaster;
        if (pTexture)
        {
            _rpMeshPS2AllTex1FilterSetup(RwTextureGetFilterMode(pTexture));
            skyClamp_1 = 0;
            if (RwTextureGetAddressingU(pTexture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 |= 1;
            if (RwTextureGetAddressingV(pTexture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 |= 4;
        }
    }
    if (skyAlphaTex)
        skyTest_1 |= 1;
    else
        skyTest_1 &= ~1;

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 15;
        RwUInt32 numExtraQW = 1;
        _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
        if (numInitialQW)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = (1 << 28) | (RwUInt64)numInitialQW;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the GIF tag
    {
        RwUInt64 tmp;
        RwUInt128 ltmp;
        RwInt32 prim;
        tmp = ((RwUInt64)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        skyVertexAlpha = pData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;
        prim = skyPrim_State | pData->primType;
        tmp = ((RwUInt64 *)&gifTag128)[0] & ~((RwUInt64)0x7FF << 47);
        tmp |= ((RwUInt64)prim & 0x7FF) << 47;
        MAKE128(ltmp, ((RwUInt64 *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }

    // the material colour
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FB << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    RwReal colScale;
    if (skyPrim_State & 0x10)
        colScale = 128.1f / (255.0f * 255.0f);
    else
        colScale = 1.0f / 255.0f;
    _rpMeshPS2AllMatColourUpload(&pData->matCol, colScale);

    // the surface properties
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    _rpMeshPS2AllSurfacePropertiesUpload(pData->surfProps, pData->spExtra);

    // the clipping information
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = pData->transType & 7;
        tmp = ((RwUInt64)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((RwUInt64)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }

    // the texture state
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp = 0;
        if (pData->texture)
        {
            tmp1 = (RwUInt64)0x50000004 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x14;
            tmp = skyTex1_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x8;
            tmp = skyClamp_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            ADD_TO_PKT(ltmp);
            ADD_TO_PKT(ltmp);
            tmp1 = (RwUInt64)0x50000002 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8001;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the VU1 code: fogging, and the culling or clipping of the transform type
    pData->vu1CodeIndex = ((pData->transType & 0x20) >> 5) | ((pData->transType & 0x18) >> 2);
    {
        void *code = pData->matPvtData->vu1CodeArray[pData->vu1CodeIndex];
        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = ((RwUInt64)(RwUInt32)code << 32) | 0x50000000;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = code;
        }
    }

    // end the VIF uploads
    {
        PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)(RwUInt32)pHeader->data << 32) | 0x50000000;
        RwUInt64 tmp1 = (((RwUInt64)pData->matPvtData->vifOffset | 0x02000000) << 32) | 0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        // the instance data is referenced by one more DMA chain: counted with interrupts off
        DI();
        pHeader->refCnt++;
        EI();
        pHeader->clrCnt++;
        if (pHeader->clrCnt == 1)
            _rwDMAAddPURef(pHeader);
    }
    return TRUE;
}
