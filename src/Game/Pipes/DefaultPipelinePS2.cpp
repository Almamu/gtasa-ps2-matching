#include "CarFXRenderer.h"
#include "CustomBuildingRenderer.h"
#include "../Maths/matrix.h"
#include "../RwStuff/lights.h"
#include <rpskin.h>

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
extern RxPipeline *gDefaultAtomicPipeline;

void FlagPipelineLightsChanged()
{
    bPipelineLightsChanged = true;
}

void SetDefaultAtomicPipeline(RpAtomic *pAtomic)
{
    if (!RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic)))
        pAtomic->pipeline = gDefaultAtomicPipeline;
}

extern RxPipeline *gDefaultMaterialPipeline;

// Preserve a custom building pipeline when supplying the default material pipeline.
void SetDefaultMaterialPipeline(RpMaterial *pMaterial)
{
    if (!CCustomBuildingRenderer::IsCBPCMaterialPipelineAttached(pMaterial))
        pMaterial->pipeline = gDefaultMaterialPipeline;
}

// Atomic pointer used by the default lighting callback at 0x003A9A9C.
struct rwPS2AllPipeData
{
    RwUInt32 pad[2];
    RpAtomic *pAtomic;
};

extern "C" void func_003A97F0(RpAtomic *pAtomic, RwInt32);
static bool bLastGeometryLit = true;

// Name inferred from the light packet setup at 0x003A9A90.
RwBool SetupDefaultAtomicLighting(rwPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = pData->pAtomic;
    const bool bLit = (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic)) & rpGEOMETRYLIGHT) == rpGEOMETRYLIGHT;
    bPipelineLightsChanged = false;
    bLastGeometryLit = bLit;
    func_003A97F0(pAtomic, 0);
    return TRUE;
}
