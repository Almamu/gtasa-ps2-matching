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

void WriteDefaultAtomicLightData(RpAtomic *pAtomic, RwInt32);
static bool bLastGeometryLit = true;

// Name inferred from the light packet setup at 0x003A9A90.
RwBool SetupDefaultAtomicLighting(rwPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = pData->pAtomic;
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
