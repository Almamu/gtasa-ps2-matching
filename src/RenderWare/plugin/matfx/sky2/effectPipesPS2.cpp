#include "Game/RwStuff/PS2PDSPipeline.h"
#include <rpmatfx.h>

#include <eetypes.h>
#include <libgraph.h>

#include "matfxdata.h"

extern "C" RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture);
extern "C" RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic);
extern "C" RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector);

static const RwUInt32 rpWORLDTEXTURED2 = 0x80;
// MatFX registration IDs selected by the sector setup at 0x0039B2F8.
static const RwUInt32 MATFX_WORLD_SECTOR_PIPELINE = 0x1100F;
static const RwUInt32 MATFX_WORLD_SECTOR_UV2_PIPELINE = 0x11010;

extern "C" RwBool _rpMatFXSetupDualRenderState(MatFXDualData *, RwRenderState)
{
    return TRUE;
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

/* GS ALPHA A/B/C/D selectors for each dual pass blend mode pair, [dstBlendMode][srcBlendMode] (0x006015E0). */
static const RwUInt8 dualBlendModes[6][6] =
{
    { 0x8A, 0x0A, 0x88, 0x02, 0x98, 0x12 },
    { 0x4A, 0x68, 0x48, 0xAA, 0x58, 0xAA },
    { 0x89, 0x09, 0xAA, 0x01, 0xAA, 0xAA },
    { 0x46, 0xAA, 0x44, 0xAA, 0xAA, 0xAA },
    { 0x99, 0x19, 0xAA, 0xAA, 0xAA, 0x11 },
    { 0x56, 0xAA, 0xAA, 0xAA, 0x54, 0xAA }
};

/* Maps a blend function to its row/column in dualBlendModes; anything the GS can't do picks the last one. */
#define MatFXDualBlendModeIndexMacro(_index, _blendMode)                        \
    do                                                                          \
    {                                                                           \
        switch (_blendMode)                                                     \
        {                                                                       \
        case rwBLENDZERO:                                                       \
            (_index) = 0;                                                       \
            break;                                                              \
        case rwBLENDONE:                                                        \
            (_index) = 1;                                                       \
            break;                                                              \
        case rwBLENDSRCALPHA:                                                   \
            (_index) = 2;                                                       \
            break;                                                              \
        case rwBLENDINVSRCALPHA:                                                \
            (_index) = 3;                                                       \
            break;                                                              \
        case rwBLENDDESTALPHA:                                                  \
            (_index) = 4;                                                       \
            break;                                                              \
        case rwBLENDINVDESTALPHA:                                               \
        default:                                                                \
            (_index) = 5;                                                       \
            break;                                                              \
        }                                                                       \
    } while (0)

// 0x0039AEB8, name invented. RpMatFXMaterialSetDualBlendModes calls it after storing the modes.
extern "C" void _rpMatFXSetupDualBlendModes(RpMaterial *material)
{
    rpMatFXMaterialData *materialData = *MATFXMATERIALGETDATA(material);
    RwInt32 pass = (materialData->flags == rpMATFXEFFECTDUAL) ? rpSECONDPASS : rpTHIRDPASS;
    MatFXDualData *dualData = &materialData->data[pass].data.dual;
    MatFXEffectData *effectData;
    RwUInt32 src, dst;

    MatFXDualBlendModeIndexMacro(src, dualData->srcBlendMode);
    MatFXDualBlendModeIndexMacro(dst, dualData->dstBlendMode);

    effectData = &materialData->data[pass];
    effectData->gsState[0] = (u_long)dualBlendModes[dst][src] | SCE_GS_SET_ALPHA(0, 0, 0, 0, 0x80);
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

static inline MatFXEffectData *MatFXMaterialGetPassData(rpMatFXMaterialData *materialData, RwInt32 pass)
{
    return &materialData->data[pass];
}

/* The pass holding an effect's GS state: an environment map follows the bump map, and a dual pass the UV
 * transform. */
static inline RwInt32 MatFXMaterialGetEffectPass(const rpMatFXMaterialData *materialData, RpMatFXMaterialFlags effect)
{
    if ((materialData->flags == rpMATFXEFFECTBUMPENVMAP && effect == rpMATFXEFFECTENVMAP) ||
        materialData->flags == rpMATFXEFFECTDUALUVTRANSFORM)
        return rpTHIRDPASS;

    return rpSECONDPASS;
}

/* Which of an effect's GS register values (gsState) the get/set calls below address. Names invented. */
enum MatFXGSRegister
{
    rpMATFXGSREGISTERALPHA = 1,
    rpMATFXGSREGISTERSTATE1,
    rpMATFXGSREGISTERSTATE2
};

// 0x0039B0F0, name invented. ALPHA takes the A/B/C/D selectors in bits 0-7 and FIX in bits 24-31.
extern "C" RwBool _rpMatFXMaterialSetGSRegister(RpMaterial *material, RpMatFXMaterialFlags effect,
                                                RwUInt32 reg, RwUInt32 value)
{
    rpMatFXMaterialData *materialData = *MATFXMATERIALGETDATA(material);
    RwInt32 pass = MatFXMaterialGetEffectPass(materialData, effect);

    switch (reg)
    {
    case rpMATFXGSREGISTERALPHA:
        MatFXMaterialGetPassData(materialData, pass)->gsState[0] =
            (value & 0xFF) | ((u_long)(value & 0xFF000000) << 8);
        if (effect == rpMATFXEFFECTDUAL)
        {
            /* The blend modes no longer describe the GS state. */
            MatFXMaterialGetPassData(materialData, pass)->data.dual.srcBlendMode = rwBLENDNABLEND;
            MatFXMaterialGetPassData(materialData, pass)->data.dual.dstBlendMode = rwBLENDNABLEND;
        }
        break;
    case rpMATFXGSREGISTERSTATE1:
        MatFXMaterialGetPassData(materialData, pass)->gsState[1] = value;
        break;
    case rpMATFXGSREGISTERSTATE2:
        MatFXMaterialGetPassData(materialData, pass)->gsState[2] = value;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

// 0x0039B1D0, name invented.
extern "C" RwBool _rpMatFXMaterialGetGSRegister(RpMaterial *material, RpMatFXMaterialFlags effect,
                                                RwUInt32 reg, RwUInt32 *value)
{
    rpMatFXMaterialData *materialData = *MATFXMATERIALGETDATA(material);
    RwInt32 pass = MatFXMaterialGetEffectPass(materialData, effect);

    switch (reg)
    {
    case rpMATFXGSREGISTERALPHA:
        *value = (RwUInt32)(MatFXMaterialGetPassData(materialData, pass)->gsState[0] |
                            (MatFXMaterialGetPassData(materialData, pass)->gsState[0] >> 8));
        break;
    case rpMATFXGSREGISTERSTATE1:
        *value = (RwUInt32)MatFXMaterialGetPassData(materialData, pass)->gsState[1];
        break;
    case rpMATFXGSREGISTERSTATE2:
        *value = (RwUInt32)MatFXMaterialGetPassData(materialData, pass)->gsState[2];
        break;
    default:
        return FALSE;
    }

    return TRUE;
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

/* the pipeline setups follow the API (0x39b2a0 on): RpMatFXAtomicEnableEffects and RpMatFXWorldSectorEnableEffects
   call them rather than inline them (0x39a030, 0x39a0a0) */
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
    return _rpMatFXTextureMaskCreate(baseTexture, effectTexture);
}
