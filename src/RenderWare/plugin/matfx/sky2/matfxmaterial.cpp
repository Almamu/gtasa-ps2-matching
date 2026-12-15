#include <string.h>

#include "matfxdata.h"

RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *texture);
RpMaterial *RpMatFXMaterialSetBumpMapFrame(RpMaterial *, RwFrame *);
RpMaterial *RpMatFXMaterialSetBumpMapCoefficient(RpMaterial *, RwReal);
RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *, RwBool);
RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *, RwTexture *);
RpMaterial *RpMatFXMaterialSetDualBlendModes(RpMaterial *, RwBlendFunction, RwBlendFunction);


RpMaterial *RpMatFXMaterialSetupBumpMap(RpMaterial *material, RwTexture *texture, RwFrame *frame, RwReal coef)
{
    if (!RpMatFXMaterialSetBumpMapTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetBumpMapFrame(material, frame))
        return NULL;

    if (!RpMatFXMaterialSetBumpMapCoefficient(material, coef))
        return NULL;

    return material;
}

RpMaterial *RpMatFXMaterialSetupEnvMap(RpMaterial *material, RwTexture *texture, RwFrame *frame,
                                       RwBool useFrameBufferAlpha, RwReal coef)
{
    if (!RpMatFXMaterialSetEnvMapTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapFrame(material, frame))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapFrameBufferAlpha(material, useFrameBufferAlpha))
        return NULL;

    if (!RpMatFXMaterialSetEnvMapCoefficient(material, coef))
        return NULL;

    return material;
}

RpMaterial *RpMatFXMaterialSetupDualTexture(RpMaterial *material, RwTexture *texture, RwBlendFunction srcBlendMode,
                                            RwBlendFunction dstBlendMode)
{
    if (!RpMatFXMaterialSetDualTexture(material, texture))
        return NULL;

    if (!RpMatFXMaterialSetDualBlendModes(material, srcBlendMode, dstBlendMode))
        return NULL;

    return material;
}

extern "C" RwInt32 MatFXMaterialDataOffset;

namespace
{

#define MATFXMATERIALGETDATA(_material) ((rpMatFXMaterialData **)(((RwUInt8 *)(_material)) + MatFXMaterialDataOffset))
#define MATFXMATERIALGETCONSTDATA(_material) \
    ((const rpMatFXMaterialData *const *)(((const RwUInt8 *)(_material)) + MatFXMaterialDataOffset))

static inline MatFXEffectUnion *MatFXGetData(RpMaterial *material, RpMatFXMaterialFlags flags)
{
    rpMatFXMaterialData *materialData;
    RwUInt8 pass;

    materialData = *MATFXMATERIALGETDATA(material);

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

    materialData = *MATFXMATERIALGETCONSTDATA(material);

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

} // namespace

RpMatFXMaterialFlags RpMatFXMaterialGetEffects(const RpMaterial *material)
{
    const rpMatFXMaterialData *materialData;

    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL)
        return rpMATFXEFFECTNULL;

    return materialData->flags;
}

RpMaterial *RpMatFXMaterialSetBumpMapFrame(RpMaterial *material, RwFrame *frame)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;
    bumpMapData->frame = frame;

    return material;
}

RpMaterial *RpMatFXMaterialSetBumpMapCoefficient(RpMaterial *material, RwReal coef)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;
    /* kept negated: the getter and the stream writer negate it back */
    bumpMapData->coef = -coef;

    return material;
}

RwTexture *RpMatFXMaterialGetBumpMapBumpedTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->texture;
}

RwTexture *RpMatFXMaterialGetBumpMapTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->bumpTexture;
}

RwFrame *RpMatFXMaterialGetBumpMapFrame(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->frame;
}

RwReal RpMatFXMaterialGetBumpMapCoefficient(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return -bumpMapData->coef;
}

RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->frame = frame;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapCoefficient(RpMaterial *material, RwReal coef)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->coef = coef;

    return material;
}

RwTexture *RpMatFXMaterialGetEnvMapTexture(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->texture;
}

RwFrame *RpMatFXMaterialGetEnvMapFrame(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->frame;
}

RwBool RpMatFXMaterialGetEnvMapFrameBufferAlpha(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->useFrameBufferAlpha;
}

RwReal RpMatFXMaterialGetEnvMapCoefficient(const RpMaterial *material)
{
    const MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetConstData(material, rpMATFXEFFECTENVMAP)->envMap;

    return envMapData->coef;
}

RwTexture *RpMatFXMaterialGetDualTexture(const RpMaterial *material)
{
    const MatFXDualData *dualData;

    dualData = &MatFXGetConstData(material, rpMATFXEFFECTDUAL)->dual;

    return dualData->texture;
}

const RpMaterial *RpMatFXMaterialGetDualBlendModes(const RpMaterial *material, RwBlendFunction *srcBlendMode,
                                                   RwBlendFunction *dstBlendMode)
{
    const MatFXDualData *dualData;

    dualData = &MatFXGetConstData(material, rpMATFXEFFECTDUAL)->dual;

    *srcBlendMode = dualData->srcBlendMode;
    *dstBlendMode = dualData->dstBlendMode;

    return material;
}

RpMaterial *RpMatFXMaterialSetUVTransformMatrices(RpMaterial *material, RwMatrix *baseTransform,
                                                  RwMatrix *dualTransform)
{
    MatFXUVAnimData *uvAnimData;

    uvAnimData = &MatFXGetData(material, rpMATFXEFFECTUVTRANSFORM)->uvAnim;

    uvAnimData->baseTransform = baseTransform;
    uvAnimData->dualTransform = dualTransform;

    return material;
}

const RpMaterial *RpMatFXMaterialGetUVTransformMatrices(const RpMaterial *material, RwMatrix **baseTransform,
                                                        RwMatrix **dualTransform)
{
    const MatFXUVAnimData *uvAnimData;

    uvAnimData = &MatFXGetConstData(material, rpMATFXEFFECTUVTRANSFORM)->uvAnim;

    if (NULL != baseTransform)
        *baseTransform = uvAnimData->baseTransform;

    if (NULL != dualTransform)
        *dualTransform = uvAnimData->dualTransform;

    return material;
}

extern "C" void _rpMatFXSetupEnvMapAlpha(RpMaterial *material);

RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *material, RwBool useFrameBufferAlpha)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->useFrameBufferAlpha = useFrameBufferAlpha;
    _rpMatFXSetupEnvMapAlpha(material);

    return material;
}

extern "C" RwBool _rpMatFXSetupDualRenderState(MatFXDualData *dualData, RwRenderState state);
extern "C" void _rpMatFXSetupDualBlendModes(RpMaterial *material);

RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;

    RwTexture *oldTexture = envMapData->texture;
    RwTextureAddRef(texture);

    if (oldTexture)
    {
        RwTextureDestroy(oldTexture);
        envMapData->texture = NULL;
    }

    envMapData->texture = texture;

    return material;
}

RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXDualData *dualData;

    dualData = &MatFXGetData(material, rpMATFXEFFECTDUAL)->dual;

    RwTexture *oldTexture = dualData->texture;
    RwTextureAddRef(texture);

    if (oldTexture)
    {
        RwTextureDestroy(oldTexture);
        dualData->texture = NULL;
    }

    dualData->texture = texture;

    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATETEXTUREADDRESS);
    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATETEXTURERASTER);

    return material;
}

RpMaterial *RpMatFXMaterialSetDualBlendModes(RpMaterial *material, RwBlendFunction srcBlendMode,
                                             RwBlendFunction dstBlendMode)
{
    MatFXDualData *dualData;

    dualData = &MatFXGetData(material, rpMATFXEFFECTDUAL)->dual;

    dualData->srcBlendMode = srcBlendMode;
    dualData->dstBlendMode = dstBlendMode;

    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATESRCBLEND);
    _rpMatFXSetupDualRenderState(dualData, rwRENDERSTATEDESTBLEND);

    _rpMatFXSetupDualBlendModes(material);

    return material;
}

rpMatFXMaterialData *MatFXMaterialDataClean(rpMatFXMaterialData *materialData)
{
    RwUInt8 pass;

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        switch (materialData->data[pass].flag)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            MatFXBumpMapData *bumpMapData = &materialData->data[pass].data.bumpMap;

            if (bumpMapData->texture)
                RwTextureDestroy(bumpMapData->texture);

            if (bumpMapData->bumpTexture)
                RwTextureDestroy(bumpMapData->bumpTexture);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            MatFXEnvMapData *envMapData = &materialData->data[pass].data.envMap;

            if (envMapData->texture)
                RwTextureDestroy(envMapData->texture);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            MatFXDualData *dualData = &materialData->data[pass].data.dual;

            if (dualData->texture)
                RwTextureDestroy(dualData->texture);
        }
        break;
        case rpMATFXEFFECTUVTRANSFORM:
        {
            MatFXUVAnimData *uvAnimData = &materialData->data[pass].data.uvAnim;

            uvAnimData->baseTransform = NULL;
            uvAnimData->dualTransform = NULL;
        }
        break;
        default:
            break;
        }
    }

    memset(materialData, 0, sizeof(rpMatFXMaterialData));

    return materialData;
}
