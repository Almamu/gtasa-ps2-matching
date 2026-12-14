#include "matfxdata.h"

extern "C" RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);
extern "C" RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern "C" const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
extern "C" RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
extern "C" RwTexture *RwTextureStreamRead(RwStream *stream);
extern "C" RwError *func_003332A0(RwError *error);

enum { rwCHUNKHEADERSIZE = 12 };
const RwInt32 E_RW_NOERROR = 0x80000000;
const RwInt32 E_RW_READTEXMASK = 0x16;

RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture)
{
    RwBool present;

    present = (texture != NULL);

    if (!func_00332F40(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        if (!RwTextureStreamWrite(texture, stream))
            return NULL;
    }

    return stream;
}

RwStream *_rpMatFXStreamReadTexture(RwStream *stream, RwTexture **texture)
{
    RwBool present;

    if (!func_00332FE0(stream, &present, sizeof(RwBool)))
        return NULL;

    if (present)
    {
        RwError err;

        if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, NULL))
            return NULL;

        RwErrorGet(&err);

        *texture = RwTextureStreamRead(stream);

        /* a texture that isn't found (or whose mask couldn't be read) isn't an error: the effect goes on without it */
        if (*texture == NULL)
        {
            RwErrorGet(&err);

            if (err.errorCode != E_RW_NOERROR && err.errorCode != E_RW_READTEXMASK)
            {
                func_003332A0(&err);
                return NULL;
            }
        }
    }
    else
    {
        *texture = NULL;
    }

    return stream;
}

RwUInt32 _rpMatFXStreamSizeTexture(const RwTexture *texture)
{
    RwUInt32 size;

    size = sizeof(RwBool);

    if (texture)
        size += rwCHUNKHEADERSIZE + RwTextureStreamGetSize(texture);

    return size;
}

extern "C" RwInt32 MatFXMaterialDataOffset;
extern "C" RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *data, RwUInt32 numBytes);

#define MATFXMATERIALGETCONSTDATA(mat) ((const rpMatFXMaterialData *const *)(((const RwUInt8 *)(mat)) + MatFXMaterialDataOffset))

RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                          RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpMaterial *material;
    const rpMatFXMaterialData *materialData;
    RwUInt8 pass;
    RwInt32 temp;

    material = (const RpMaterial *)object;
    materialData = *MATFXMATERIALGETCONSTDATA(material);

    temp = materialData->flags;
    if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
        return NULL;

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = materialData->data[pass].flag;

        if (!func_00332F40(stream, (RwInt32 *)&effect, sizeof(RwInt32)))
            return NULL;

        switch (effect)
        {
        case rpMATFXEFFECTBUMPMAP:
        {
            const MatFXBumpMapData *bumpData;
            RwReal coef;

            bumpData = &materialData->data[pass].data.bumpMap;

            coef = -bumpData->coef;
            if (!RwStreamWriteReal(stream, &coef, sizeof(RwReal)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, bumpData->texture))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, bumpData->bumpTexture))
                return NULL;
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            const MatFXEnvMapData *envData;

            envData = &materialData->data[pass].data.envMap;

            if (!RwStreamWriteReal(stream, &envData->coef, sizeof(RwReal)))
                return NULL;

            temp = envData->useFrameBufferAlpha;
            if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, envData->texture))
                return NULL;
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            const MatFXDualData *dualData;

            dualData = &materialData->data[pass].data.dual;

            temp = dualData->srcBlendMode;
            if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
                return NULL;

            temp = dualData->dstBlendMode;
            if (!func_00332F40(stream, &temp, sizeof(RwInt32)))
                return NULL;

            if (!_rpMatFXStreamWriteTexture(stream, dualData->texture))
                return NULL;
        }
        break;
        case rpMATFXEFFECTNULL:
        case rpMATFXEFFECTUVTRANSFORM:
        default:
            break;
        }
    }

    return stream;
}
