#ifndef RWPS2_MATFXDATA_H
#define RWPS2_MATFXDATA_H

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
    RwTexture *bumpTexture;
    RwTexture *texture;
    RwReal coef;
};

struct MatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
    RwReal coef;
    RwBool useFrameBufferAlpha;
};

struct MatFXDualData
{
    RwTexture *texture;
    RwBlendFunction srcBlendMode;
    RwBlendFunction dstBlendMode;
};

struct MatFXUVAnimData
{
    RwMatrix *baseTransform;
    RwMatrix *dualTransform;
};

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
    RwUInt8 opaqueData[0x1C];
};

/* The PS2 allocates these from a 16-byte-aligned freelist (0x0039AB90). */
struct __attribute__((aligned(16))) rpMatFXMaterialData
{
    MatFXEffectData data[rpMAXPASS];
    RpMatFXMaterialFlags flags;
};

#endif
