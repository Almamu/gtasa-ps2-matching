#ifndef RWPS2_MATFXDATA_H
#define RWPS2_MATFXDATA_H

#include <string.h>

#include <rpmatfx.h>

/* The PS2 puts each pass's effect tag at 0x20 in a 0x40-byte slot. */
enum MatFXPass
{
    rpSECONDPASS,
    rpTHIRDPASS,
    rpMAXPASS
};

struct MatFXBumpMapData
{
    RwFrame *frame;
    /* The texture setter (0x00399DA0) uses +0x04 for the generated texture and +0x08 for its input. */
    RwTexture *texture;
    RwTexture *bumpTexture;
    RwReal coef;
    /* 1 / the generated texture's width (0x003990B8, 0x00399DA0) */
    RwReal invBumpWidth;
};
typedef struct MatFXBumpMapData MatFXBumpMapData;

struct MatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
    RwReal coef;
    RwBool useFrameBufferAlpha;
};
typedef struct MatFXEnvMapData MatFXEnvMapData;

struct MatFXDualData
{
    RwTexture *texture;
    RwBlendFunction srcBlendMode;
    RwBlendFunction dstBlendMode;
};
typedef struct MatFXDualData MatFXDualData;

struct MatFXUVAnimData
{
    RwMatrix *baseTransform;
    RwMatrix *dualTransform;
};
typedef struct MatFXUVAnimData MatFXUVAnimData;

typedef union MatFXEffectUnion MatFXEffectUnion;
union MatFXEffectUnion
{
    MatFXBumpMapData bumpMap;
    MatFXEnvMapData envMap;
    MatFXDualData dual;
    MatFXUVAnimData uvAnim;
    RwUInt8 opaqueData[0x20];
};

struct MatFXEffectData
{
    MatFXEffectUnion data;
    RpMatFXMaterialFlags flag;
    RwUInt32 reserved;
    /* GS register values at 0x28 (0x0039AFC8). */
    unsigned long gsState[3];
};
typedef struct MatFXEffectData MatFXEffectData;

/* The PS2 allocates these from a 16-byte-aligned freelist (0x0039AB90). */
typedef struct rpMatFXMaterialData rpMatFXMaterialData;
struct __attribute__((aligned(16))) rpMatFXMaterialData
{
    MatFXEffectData data[rpMAXPASS];
    RpMatFXMaterialFlags flags;
};

struct RwMatFXInfo
{
    RwModuleInfo Module;
    RwFreeList *MaterialData;
};
typedef struct RwMatFXInfo RwMatFXInfo;

extern RwMatFXInfo MatFXInfo;
extern RwInt32 MatFXMaterialDataOffset;

enum
{
    rwID_MATERIALEFFECTSPLUGIN = 0x120,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000
};

/* A material's effect data, allocated on first use (inlined into the copy and stream read callbacks and
   RpMatFXMaterialSetEffects) */
static inline rpMatFXMaterialData *MatFXMaterialGetData(RpMaterial *material)
{
    rpMatFXMaterialData *materialData;

    materialData = *RWPLUGINOFFSET(rpMatFXMaterialData *, material, MatFXMaterialDataOffset);

    if (materialData == NULL)
    {
        materialData = (rpMatFXMaterialData *)RWSRCGLOBAL(memoryAlloc)(MatFXInfo.MaterialData,
                                                                       rwMEMHINTDUR_EVENT | rwID_MATERIALEFFECTSPLUGIN);
        if (materialData == NULL)
            return NULL;

        memset(materialData, 0, sizeof(rpMatFXMaterialData));
        *RWPLUGINOFFSET(rpMatFXMaterialData *, material, MatFXMaterialDataOffset) = materialData;
    }

    return materialData;
}

/* The effect data of the pass that has this effect (NULL if none does) */
static inline MatFXEffectUnion *MatFXGetData(RpMaterial *material, RpMatFXMaterialFlags flags)
{
    rpMatFXMaterialData *materialData;
    RwUInt8 pass;

    materialData = *RWPLUGINOFFSET(rpMatFXMaterialData *, material, MatFXMaterialDataOffset);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        MatFXEffectData *effect = &materialData->data[pass];
        if (effect->flag == flags)
        {
            return &effect->data;
        }
    }

    return NULL;
}

static inline const MatFXEffectUnion *MatFXGetConstData(const RpMaterial *material, RpMatFXMaterialFlags flags)
{
    const rpMatFXMaterialData *materialData;
    RwUInt8 pass;

    materialData = *RWPLUGINOFFSETCONST(rpMatFXMaterialData *, material, MatFXMaterialDataOffset);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        const MatFXEffectData *effect = &materialData->data[pass];
        if (effect->flag == flags)
        {
            return &effect->data;
        }
    }

    return NULL;
}

#endif
