#include "uvanimprivate.h"

RpUVAnim *RpUVAnimAddRef(RpUVAnim *anim)
{
    _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;

    data->refCount++;

    return anim;
}

const RwChar *RpUVAnimGetName(const RpUVAnim *anim)
{
    const _rpUVAnimCustomData *data = (const _rpUVAnimCustomData *)anim->customData;

    return data->name;
}

RpUVAnimInterpolator *RpMaterialUVAnimGetInterpolator(RpMaterial *material, RwUInt32 slot)
{
    return MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot];
}

RpMaterial *RpMaterialUVAnimSetInterpolator(RpMaterial *material, RpUVAnimInterpolator *interp, RwUInt32 slot)
{
    MATERIALUVANIMEXTFROMMATERIAL(material)->interp[slot] = interp;

    return material;
}
