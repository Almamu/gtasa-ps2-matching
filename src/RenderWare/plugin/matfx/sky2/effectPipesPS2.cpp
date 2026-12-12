#include "Game/RwStuff/PS2PDSPipeline.h"
#include <rpmatfx.h>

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

struct MatFXDualData;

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
