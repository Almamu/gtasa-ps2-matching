#include "Game/RwStuff/PS2PDSPipeline.h"
#include <rpmatfx.h>

#include <eetypes.h>
#include <libgraph.h>

#include "matfxdata.h"

extern "C" RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
extern "C" RwTexture *func_00399698(const RwTexture *baseTexture, const RwTexture *effectTexture);

static const RwUInt32 rpWORLDTEXTURED2 = 0x80;
// MatFX registration IDs selected by the sector setup at 0x0039B2F8.
static const RwUInt32 MATFX_WORLD_SECTOR_PIPELINE = 0x1100F;
static const RwUInt32 MATFX_WORLD_SECTOR_UV2_PIPELINE = 0x11010;

extern "C" RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector)
{
    RpWorld *world = RpWorldSectorGetWorld(worldSector);
    RxPipeline *pPipeline;
    if (world->flags & rpWORLDTEXTURED2)
        pPipeline = GetPS2Pipeline(MATFX_WORLD_SECTOR_UV2_PIPELINE);
    else
        pPipeline = GetPS2Pipeline(MATFX_WORLD_SECTOR_PIPELINE);
    worldSector->pipeline = pPipeline;
    return worldSector;
}

extern "C" RwBool _rpMatFXSetupDualRenderState(MatFXDualData *, RwRenderState)
{
    return TRUE;
}

extern "C" RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture)
{
    return func_00399698(baseTexture, effectTexture);
}

extern RwInt32 _rpMatFXMaterialDataFreeListBlockSize;
extern RwInt32 _rpMatFXMaterialDataFreeListPreallocBlocks;
extern RwInt32 MatFXAtomicDataOffset;
extern RwInt32 MatFXWorldSectorDataOffset;

static const RwUInt32 MATFX_ATOMIC_PIPELINE = 0x1100D;
static const RwUInt32 MATFX_ATOMIC_UV2_PIPELINE = 0x1100E;

namespace
{

struct MatFXAtomicData
{
    RwBool enabled;
};

struct MatFXWorldSectorData
{
    RwBool enabled;
};

#define MATFXATOMICGETDATA(atomic) RWPLUGINOFFSET(MatFXAtomicData, atomic, MatFXAtomicDataOffset)
#define MATFXWORLDSECTORGETDATA(sector) RWPLUGINOFFSET(MatFXWorldSectorData, sector, MatFXWorldSectorDataOffset)

} // namespace

extern "C" RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic)
{
    RpGeometry *geometry = atomic->geometry;
    RxPipeline *pipeline;
    if (geometry->flags & rpGEOMETRYTEXTURED2)
        pipeline = GetPS2Pipeline(MATFX_ATOMIC_UV2_PIPELINE);
    else
        pipeline = GetPS2Pipeline(MATFX_ATOMIC_PIPELINE);

    atomic->pipeline = pipeline;
    return atomic;
}

void RpMatFXMaterialDataSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpMatFXMaterialDataFreeListBlockSize = blockSize;
    _rpMatFXMaterialDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

RpAtomic *RpMatFXAtomicEnableEffects(RpAtomic *atomic)
{
    MatFXAtomicData *atomicData;

    atomicData = MATFXATOMICGETDATA(atomic);

    if (!atomicData->enabled)
    {
        if (!_rpMatFXPipelineAtomicSetup(atomic))
            return NULL;

        atomicData->enabled = TRUE;
    }

    return atomic;
}

RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(atomic);

    return atomicData->enabled;
}

RpWorldSector *RpMatFXWorldSectorEnableEffects(RpWorldSector *worldSector)
{
    MatFXWorldSectorData *worldSectorData;

    worldSectorData = MATFXWORLDSECTORGETDATA(worldSector);

    if (!worldSectorData->enabled)
    {
        if (!_rpMatFXPipelineWorldSectorSetup(worldSector))
            return NULL;

        worldSectorData->enabled = TRUE;
    }

    return worldSector;
}

RwBool RpMatFXWorldSectorQueryEffects(RpWorldSector *worldSector)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(worldSector);

    return worldSectorData->enabled;
}

extern "C" RwBool _rpMatFXPipelinesCreate(void)
{
    return TRUE;
}

extern "C" RwBool _rpMatFXPipelinesDestroy(void)
{
    return TRUE;
}

extern "C" RwInt32 MatFXMaterialDataOffset;

#define MATFXMATERIALGETDATA(material) RWPLUGINOFFSET(rpMatFXMaterialData *, material, MatFXMaterialDataOffset)

static inline u_long MatFXGetEnvMapAlpha(RwBool useFrameBufferAlpha)
{
    if (useFrameBufferAlpha)
        return SCE_GS_SET_ALPHA(SCE_GS_ALPHA_CS, SCE_GS_ALPHA_ZERO, SCE_GS_ALPHA_AD, SCE_GS_ALPHA_CD, 0);

    return SCE_GS_SET_ALPHA(SCE_GS_ALPHA_CS, SCE_GS_ALPHA_ZERO, SCE_GS_ALPHA_FIX, SCE_GS_ALPHA_CD, 0x80);
}

// 0x0039B060, name inferred.
extern "C" void _rpMatFXSetupEnvMapAlpha(RpMaterial *material)
{
    rpMatFXMaterialData *materialData = *MATFXMATERIALGETDATA(material);

    if (materialData->flags == rpMATFXEFFECTBUMPENVMAP)
    {
        materialData->data[rpTHIRDPASS].gsState[0] =
            MatFXGetEnvMapAlpha(materialData->data[rpTHIRDPASS].data.envMap.useFrameBufferAlpha);
    }
    else
    {
        materialData->data[rpSECONDPASS].gsState[0] =
            MatFXGetEnvMapAlpha(materialData->data[rpSECONDPASS].data.envMap.useFrameBufferAlpha);
    }
}

// 0x0039AFC8, name inferred.
extern "C" void _rpMatFXSetupMaterialRenderState(RpMaterial *material)
{
    rpMatFXMaterialData *materialData = *MATFXMATERIALGETDATA(material);

    switch (materialData->flags)
    {
    case rpMATFXEFFECTBUMPENVMAP:
        materialData->data[rpTHIRDPASS].gsState[0] =
            SCE_GS_SET_ALPHA(SCE_GS_ALPHA_CS, SCE_GS_ALPHA_ZERO, SCE_GS_ALPHA_AD, SCE_GS_ALPHA_CD, 0);
        materialData->data[rpTHIRDPASS].gsState[1] = 0;
        materialData->data[rpTHIRDPASS].gsState[2] = 0;
        // Fall through.
    case rpMATFXEFFECTBUMPMAP:
        materialData->data[rpSECONDPASS].gsState[0] =
            SCE_GS_SET_ALPHA(SCE_GS_ALPHA_CS, SCE_GS_ALPHA_ZERO, SCE_GS_ALPHA_AS, SCE_GS_ALPHA_CD, 0x80);
        materialData->data[rpSECONDPASS].gsState[1] = 0;
        materialData->data[rpSECONDPASS].gsState[2] = 0;
        break;
    case rpMATFXEFFECTENVMAP:
        materialData->data[rpSECONDPASS].gsState[0] =
            SCE_GS_SET_ALPHA(SCE_GS_ALPHA_CS, SCE_GS_ALPHA_ZERO, SCE_GS_ALPHA_FIX, SCE_GS_ALPHA_CD, 0x80);
        materialData->data[rpSECONDPASS].gsState[1] = 0;
        materialData->data[rpSECONDPASS].gsState[2] = 0;
        break;
    case rpMATFXEFFECTDUAL:
        materialData->data[rpSECONDPASS].gsState[1] = 0x1000000;
        materialData->data[rpSECONDPASS].gsState[2] = 0;
        break;
    case rpMATFXEFFECTDUALUVTRANSFORM:
        materialData->data[rpTHIRDPASS].gsState[1] = 0x1000000;
        materialData->data[rpTHIRDPASS].gsState[2] = 0;
        break;
    case rpMATFXEFFECTNULL:
    case rpMATFXEFFECTUVTRANSFORM:
    default:
        break;
    }
}

/* The Sky pipeline slots are one-based (0x0039B0C4). The lookup table is at 0x00601608. */
static const RwUInt32 matFXPipelineIds[] =
{
    MATFX_ATOMIC_PIPELINE,
    MATFX_ATOMIC_UV2_PIPELINE,
    MATFX_WORLD_SECTOR_PIPELINE,
    MATFX_WORLD_SECTOR_UV2_PIPELINE,
    0x1100B,
    0x1100C
};

// Name inferred from the MatFX pipeline ID lookup at 0x0039B0C0.
RxPipeline *RpMatFXGetPS2Pipeline(RwUInt32 pipeline)
{
    return GetPS2Pipeline(matFXPipelineIds[pipeline - 1]);
}
