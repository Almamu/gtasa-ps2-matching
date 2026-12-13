#ifndef RW_PS2_PIPELINEGLOBALS_H
#define RW_PS2_PIPELINEGLOBALS_H

#include <rwcore.h>

typedef struct RxRenderStateVector
{
    RwUInt32 Flags;
    RwShadeMode ShadeMode;
    RwBlendFunction SrcBlend;
    RwBlendFunction DestBlend;
    RwRaster *TextureRaster;
    RwTextureAddressMode AddressModeU;
    RwTextureAddressMode AddressModeV;
    RwTextureFilterMode FilterMode;
    RwRGBA BorderColor;
    RwFogType FogType;
    RwRGBA FogColor;
} RxRenderStateVector;

typedef struct RxPipelineGlobals
{
    RwFreeList *pipesFreeList; /* _rxPipelineClose reads offset 0 at 0x0036B5C8. */
    RxRenderStateVector defaultRenderState; /* The default vector starts at offset 0x4 (0x00372870). */
    RwUInt8 coreFields[0xC]; /* Remaining core fields precede the world defaults. */
    RxPipeline *currentAtomicPipeline;
    RxPipeline *currentWorldSectorPipeline;
    RxPipeline *currentMaterialPipeline;
    RxPipeline *genericAtomicPipeline;
    RxPipeline *genericWorldSectorPipeline;
    RxPipeline *genericMaterialPipeline;
    RxPipeline *platformAtomicPipeline;
    RxPipeline *platformWorldSectorPipeline;
    RxPipeline *platformMaterialPipeline;
} RxPipelineGlobals;

extern RwInt32 D_0066C370;
#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(RxPipelineGlobals, RwEngineInstance, D_0066C370)->var)

#endif
