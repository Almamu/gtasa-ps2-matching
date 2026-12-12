#include "Game/RwStuff/PS2PDSPipeline.h"
#include <rpworld.h>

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

extern "C" RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture)
{
    return func_00399698(baseTexture, effectTexture);
}
