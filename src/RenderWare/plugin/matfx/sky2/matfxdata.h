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
    /* The texture setter (0x00399DA0) uses +0x04 for the generated texture and +0x08 for its input. */
    RwTexture *texture;
    RwTexture *bumpTexture;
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
    RwUInt32 reserved;
    /* GS register values at 0x28 (0x0039AFC8). */
    unsigned long gsState[3];
};

/* The PS2 allocates these from a 16-byte-aligned freelist (0x0039AB90). */
struct __attribute__((aligned(16))) rpMatFXMaterialData
{
    MatFXEffectData data[rpMAXPASS];
    RpMatFXMaterialFlags flags;
};

#endif
