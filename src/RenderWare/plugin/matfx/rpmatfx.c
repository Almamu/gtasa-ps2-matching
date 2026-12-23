/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/matfx/rpmatfx.c#1 $";

#include <string.h>

#include "sky2/matfxdata.h"

/* The file's own functions gcc writes at the end of the file (small enough to inline), declared in the order it
 * writes them (the API's are rpmatfx.h's, in its order) */
RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture);
RwStream *_rpMatFXStreamReadTexture(RwStream *stream, RwTexture **texture);
RwUInt32 _rpMatFXStreamSizeTexture(const RwTexture *texture);
static void *MatFXClose(void *instance, RwInt32 offset, RwInt32 size);
static void *MatFXOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *MatFXMaterialConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXMaterialDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXAtomicConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXAtomicDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *MatFXAtomicStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *MatFXAtomicStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject);
static RwInt32 MatFXAtomicStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *MatFXWorldSectorConstructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXWorldSectorDestructor(void *object, RwInt32 offset, RwInt32 size);
static void *MatFXWorldSectorCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwStream *MatFXWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                             RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *MatFXWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object,
                                            RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwInt32 MatFXWorldSectorStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void GenBumpedTextureName(RwChar *bumpedTexName, const RwTexture *baseTexture, const RwTexture *maskTexture);

void *MatFXMaterialCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject);
RwStream *MatFXMaterialStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject);
RwInt32 MatFXMaterialStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture);
RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags);
RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *bumpTexture);

#define MATFXMATERIALGETCONSTDATA(_material) \
    ((const rpMatFXMaterialData *const *)(((const RwUInt8 *)(_material)) + MatFXMaterialDataOffset))

extern void _rpMatFXSetupEnvMapAlpha(RpMaterial *material);

extern RwBool _rpMatFXSetupDualRenderState(MatFXDualData *dualData, RwRenderState state);
extern void _rpMatFXSetupDualBlendModes(RpMaterial *material);


extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture);
extern RpAtomic *_rpMatFXPipelineAtomicSetup(RpAtomic *atomic);
extern RpWorldSector *_rpMatFXPipelineWorldSectorSetup(RpWorldSector *worldSector);

#define rpWORLDTEXTURED2 ((RwUInt32)0x80)
// MatFX registration IDs selected by the sector setup at 0x0039B2F8.
#define MATFX_WORLD_SECTOR_PIPELINE ((RwUInt32)0x1100F)
#define MATFX_WORLD_SECTOR_UV2_PIPELINE ((RwUInt32)0x11010)

#define MATFX_ATOMIC_PIPELINE ((RwUInt32)0x1100D)
#define MATFX_ATOMIC_UV2_PIPELINE ((RwUInt32)0x1100E)


struct MatFXAtomicData
{
    RwBool enabled;
};
typedef struct MatFXAtomicData MatFXAtomicData;

struct MatFXWorldSectorData
{
    RwBool enabled;
};
typedef struct MatFXWorldSectorData MatFXWorldSectorData;

#define MATFXATOMICGETDATA(atomic) RWPLUGINOFFSET(MatFXAtomicData, atomic, MatFXAtomicDataOffset)
#define MATFXWORLDSECTORGETDATA(sector) RWPLUGINOFFSET(MatFXWorldSectorData, sector, MatFXWorldSectorDataOffset)

#include "../../src/plcore/bamemory.h"

RwMatFXInfo MatFXInfo = { { 0, 0 }, NULL };

/* two words ahead of the plugin offsets in the original's .sdata that nothing refers to: unreferenced small static
 * consts, which ee-gcc keeps (names invented) */
static const RwInt32 matFXUnused0 = 0;
static const RwInt32 matFXUnused1 = 0;

RwInt32 MatFXMaterialDataOffset = 0;
RwInt32 MatFXAtomicDataOffset = 0;
RwInt32 MatFXWorldSectorDataOffset = 0;
extern RwStream *RwStreamWriteInt32(RwStream *stream,const RwInt32 *data,RwUInt32 numBytes);
extern RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size,RwUInt32 pluginID,RwPluginObjectConstructor ctor,
    RwPluginObjectDestructor dtor,RwPluginObjectCopy copy);
extern RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 pluginID,RwPluginDataChunkReadCallBack read,
    RwPluginDataChunkWriteCallBack write,RwPluginDataChunkGetSizeCallBack size);

RwInt32 _rpMatFXMaterialDataFreeListBlockSize = 128;
RwInt32 _rpMatFXMaterialDataFreeListPreallocBlocks = 1;
RwFreeList _rpMatFXMaterialDataFreeList;
extern RwBool _rpMatFXPipelinesCreate(void);
extern RwBool _rpMatFXPipelinesDestroy(void);


void *MatFXMaterialCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
RwStream *MatFXMaterialStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject);
RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                    RwInt32 offsetInObject, RwInt32 sizeInObject);
RwInt32 MatFXMaterialStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);


#define MATFXMATERIALGETDATA(material) RWPLUGINOFFSET(rpMatFXMaterialData *, material, MatFXMaterialDataOffset)
#define MATFXATOMICGETCONSTDATA(atomic) ((const MatFXAtomicData *)(((const RwUInt8 *)(atomic)) + MatFXAtomicDataOffset))
#define MATFXWORLDSECTORGETCONSTDATA(sector) ((const MatFXWorldSectorData *)(((const RwUInt8 *)(sector)) + MatFXWorldSectorDataOffset))

extern void _rpMatFXSetupMaterialRenderState(RpMaterial *material);


extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);
extern const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
extern RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
extern RwTexture *RwTextureStreamRead(RwStream *stream);
extern RwError *RwErrorSet(RwError *error);

enum { rwCHUNKHEADERSIZE = 12 };
enum { E_RW_NOERROR = (int)0x80000000, E_RW_READTEXMASK = 0x16 };

extern RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *data, RwUInt32 numBytes);

#define MATFXMATERIALGETCONSTDATA(mat) ((const rpMatFXMaterialData *const *)(((const RwUInt8 *)(mat)) + MatFXMaterialDataOffset))

RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags);
RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *texture);

extern RwTexture *_rpMatFXSetupBumpMapTexture(const RwTexture *baseTexture, const RwTexture *effectTexture);

static void GenBumpedTextureName(RwChar *bumpedTexName, const RwTexture *baseTexture, const RwTexture *maskTexture)
{
    RwInt32 i, j;
    const RwChar *oldName[2];
    RwChar *newPtr;

    i = 0;
    newPtr = bumpedTexName;

    if (baseTexture)
    {
        oldName[0] = baseTexture->name;
        oldName[1] = maskTexture->name;
    }
    else
    {
        oldName[1] = maskTexture->name;
        oldName[0] = oldName[1];
    }

    /* the bumped texture's name interleaves the two names' characters */
    while (i < rwTEXTUREBASENAMELENGTH - 2)
    {
        if (!*oldName[0] && !*oldName[1])
            break;

        for (j = 0; j < 2; j++)
        {
            if (*oldName[j])
            {
                *newPtr++ = *oldName[j]++;
                i++;
            }
        }
    }

    *newPtr = '\0';
}

RwStream *_rpMatFXStreamWriteTexture(RwStream *stream, const RwTexture *texture)
{
    RwBool present;

    present = (texture != NULL);

    if (!RwStreamWriteInt32(stream, &present, sizeof(RwBool)))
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

    if (!RwStreamReadInt32(stream, &present, sizeof(RwBool)))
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
                RwErrorSet(&err);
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

/* Too big for ee-gcc to hold back for inlining (73 insns of 72), so it's written here, first of the file's functions
   (0x398AA0), as the original's */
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
            if (materialData->data[pass].data.dual.texture)
                RwTextureDestroy(materialData->data[pass].data.dual.texture);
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

void *MatFXMaterialCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpMaterial *srcMaterial;
    const rpMatFXMaterialData *srcMaterialData;
    RpMaterial *dstMaterial;
    rpMatFXMaterialData *dstMaterialData;
    RwUInt8 pass;

    srcMaterial = (const RpMaterial *)srcObject;
    dstMaterial = (RpMaterial *)dstObject;

    srcMaterialData = *MATFXMATERIALGETDATA(srcMaterial);

    if (srcMaterialData == NULL)
        return NULL;

    dstMaterialData = MatFXMaterialGetData(dstMaterial);

    if (dstMaterialData == NULL)
        return NULL;

    RpMatFXMaterialSetEffects(dstMaterial, srcMaterialData->flags);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        switch (srcMaterialData->data[pass].flag)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            const MatFXBumpMapData *srcBumpMapData;
            MatFXBumpMapData *dstBumpMapData;
            RwFrame *frame;
            RwReal coef;

            srcBumpMapData = &srcMaterialData->data[pass].data.bumpMap;
            dstBumpMapData = &dstMaterialData->data[pass].data.bumpMap;

            frame = RpMatFXMaterialGetBumpMapFrame(srcMaterial);
            coef = RpMatFXMaterialGetBumpMapCoefficient(srcMaterial);

            RpMatFXMaterialSetBumpMapFrame(dstMaterial, frame);
            RpMatFXMaterialSetBumpMapCoefficient(dstMaterial, coef);

            dstBumpMapData->texture = srcBumpMapData->texture;
            dstBumpMapData->bumpTexture = srcBumpMapData->bumpTexture;

            if (dstBumpMapData->texture)
                RwTextureAddRef(dstBumpMapData->texture);

            if (dstBumpMapData->bumpTexture)
                RwTextureAddRef(dstBumpMapData->bumpTexture);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            RwTexture *texture;
            RwFrame *frame;
            RwReal coef;
            RwBool useFrameBufferAlpha;

            texture = RpMatFXMaterialGetEnvMapTexture(srcMaterial);
            frame = RpMatFXMaterialGetEnvMapFrame(srcMaterial);
            coef = RpMatFXMaterialGetEnvMapCoefficient(srcMaterial);
            useFrameBufferAlpha = RpMatFXMaterialGetEnvMapFrameBufferAlpha(srcMaterial);

            if (texture)
                RpMatFXMaterialSetEnvMapTexture(dstMaterial, texture);

            RpMatFXMaterialSetEnvMapFrame(dstMaterial, frame);
            RpMatFXMaterialSetEnvMapFrameBufferAlpha(dstMaterial, useFrameBufferAlpha);
            RpMatFXMaterialSetEnvMapCoefficient(dstMaterial, coef);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            RwTexture *texture;
            RwBlendFunction srcBlendMode;
            RwBlendFunction dstBlendMode;

            texture = RpMatFXMaterialGetDualTexture(srcMaterial);
            RpMatFXMaterialGetDualBlendModes(srcMaterial, &srcBlendMode, &dstBlendMode);

            if (texture)
                RpMatFXMaterialSetDualTexture(dstMaterial, texture);

            RpMatFXMaterialSetDualBlendModes(dstMaterial, srcBlendMode, dstBlendMode);
        }
        break;
        case rpMATFXEFFECTUVTRANSFORM:
        {
            RwMatrix *baseTransform;
            RwMatrix *dualTransform;

            srcMaterial = RpMatFXMaterialGetUVTransformMatrices(srcMaterial, &baseTransform, &dualTransform);
            dstMaterial = RpMatFXMaterialSetUVTransformMatrices(dstMaterial, baseTransform, dualTransform);
        }
        break;
        default:
            break;
        }
    }

    return dstObject;
}

RwStream *MatFXMaterialStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject)
{
    const RpMaterial *material;
    const rpMatFXMaterialData *materialData;
    RwUInt8 pass;
    RwInt32 temp;

    material = (const RpMaterial *)object;
    materialData = *MATFXMATERIALGETCONSTDATA(material);

    temp = materialData->flags;
    if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
        return NULL;

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = materialData->data[pass].flag;

        if (!RwStreamWriteInt32(stream, (RwInt32 *)&effect, sizeof(RwInt32)))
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
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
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
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
                return NULL;

            temp = dualData->dstBlendMode;
            if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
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

RwStream *MatFXMaterialStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject)
{
    RpMaterial *material;
    rpMatFXMaterialData *materialData;
    RpMatFXMaterialFlags flags;
    RwUInt8 pass;

    material = (RpMaterial *)object;

    materialData = MatFXMaterialGetData(material);
    if (materialData == NULL)
        return NULL;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&flags, sizeof(RwInt32)))
        return NULL;

    RpMatFXMaterialSetEffects(material, flags);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        if (!RwStreamReadInt32(stream, (RwInt32 *)&effect, sizeof(RwInt32)))
            return NULL;

        switch (effect)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
        {
            RwReal coef;
            RwTexture *texture = NULL;
            RwTexture *bumpTexture = NULL;
            MatFXBumpMapData *bumpMapData;

            bumpMapData = &materialData->data[pass].data.bumpMap;

            if (!RwStreamReadReal(stream, &coef, sizeof(RwReal)))
                return NULL;

            if (!_rpMatFXStreamReadTexture(stream, &texture))
                return NULL;

            if (!_rpMatFXStreamReadTexture(stream, &bumpTexture))
            {
                if (texture)
                    RwTextureDestroy(texture);

                return NULL;
            }

            if (texture)
            {
                RwRaster *raster;
                RwReal width;

                raster = RwTextureGetRaster(texture);
                width = (RwReal)RwRasterGetWidth(raster);

                bumpMapData->bumpTexture = bumpTexture;
                bumpMapData->texture = texture;
                bumpMapData->invBumpWidth = 1.0f / width;
            }
            else if (bumpTexture)
            {
                RpMatFXMaterialSetBumpMapTexture(material, bumpTexture);
                RwTextureDestroy(bumpTexture);
            }
            else
            {
                bumpMapData->texture = NULL;
                bumpMapData->bumpTexture = NULL;
            }

            RpMatFXMaterialSetBumpMapCoefficient(material, coef);
        }
        break;
        case rpMATFXEFFECTENVMAP:
        {
            RwReal coef;
            RwBool useFrameBufferAlpha;
            RwTexture *texture = NULL;

            if (!RwStreamReadReal(stream, &coef, sizeof(RwReal)))
                return NULL;

            if (!RwStreamReadInt32(stream, &useFrameBufferAlpha, sizeof(RwInt32)))
                return NULL;

            if (!_rpMatFXStreamReadTexture(stream, &texture))
                return NULL;

            if (texture)
            {
                RpMatFXMaterialSetEnvMapTexture(material, texture);
                RwTextureDestroy(texture);
            }

            RpMatFXMaterialSetEnvMapCoefficient(material, coef);
            RpMatFXMaterialSetEnvMapFrameBufferAlpha(material, useFrameBufferAlpha);
        }
        break;
        case rpMATFXEFFECTDUAL:
        {
            RwBlendFunction blendFuncs[2];
            RwTexture *texture = NULL;

            if (!RwStreamReadInt32(stream, (RwInt32 *)blendFuncs, sizeof(blendFuncs)))
                return NULL;

            if (!_rpMatFXStreamReadTexture(stream, &texture))
                return NULL;

            if (texture)
            {
                RpMatFXMaterialSetDualTexture(material, texture);
                RwTextureDestroy(texture);
            }

            RpMatFXMaterialSetDualBlendModes(material, blendFuncs[0], blendFuncs[1]);
        }
        break;
        case rpMATFXEFFECTUVTRANSFORM:
            break;
        default:
            break;
        }
    }

    return stream;
}

RwInt32 MatFXMaterialStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpMaterial *material;
    const rpMatFXMaterialData *materialData;
    RwInt32 size;
    RwUInt8 pass;

    material = (const RpMaterial *)object;
    materialData = *MATFXMATERIALGETCONSTDATA(material);

    if (materialData == NULL || materialData->flags == rpMATFXEFFECTNULL)
        return 0;

    size = sizeof(RwInt32);

    for (pass = rpSECONDPASS; pass < rpMAXPASS; pass++)
    {
        RpMatFXMaterialFlags effect;

        effect = materialData->data[pass].flag;

        size += sizeof(RwInt32);

        switch (effect)
        {
        case rpMATFXEFFECTNULL:
            break;
        case rpMATFXEFFECTBUMPMAP:
            size += sizeof(RwReal);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.bumpMap.texture);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.bumpMap.bumpTexture);
            break;
        case rpMATFXEFFECTENVMAP:
            size += sizeof(RwReal);
            size += sizeof(RwInt32);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.envMap.texture);
            break;
        case rpMATFXEFFECTDUAL:
            size += sizeof(RwInt32);
            size += sizeof(RwInt32);
            size += _rpMatFXStreamSizeTexture(materialData->data[pass].data.dual.texture);
            break;
        case rpMATFXEFFECTUVTRANSFORM:
            break;
        default:
            break;
        }
    }

    return size;
}

/* (RwTextureSetAddressing's U and V halves are ORed together before they go into filterAddressing: the game's
   `sll; sll; or; or` at 0x3999cc, see rwcore.h) */
RwTexture *_rpMatFXTextureMaskCreate(const RwTexture *baseTexture, const RwTexture *maskTexture)
{
    RwRaster *baseRaster;
    RwRaster *maskRaster;
    RwRaster *newRaster;
    RwInt32 maskX, maskY;
    RwInt32 baseX, baseY;
    RwImage *maskImage;
    RwImage *baseImage;
    RwTexture *result;
    RwTextureFilterMode filterMode;
    RwTextureAddressMode addrsMode;

    baseRaster = NULL;

    maskRaster = RwTextureGetRaster(maskTexture);
    maskX = RwRasterGetWidth(maskRaster);
    maskY = RwRasterGetHeight(maskRaster);

    maskImage = RwImageCreate(maskX, maskY, 32);
    RwImageAllocatePixels(maskImage);
    RwImageSetFromRaster(maskImage, maskRaster);

    if (baseTexture)
    {
        baseRaster = RwTextureGetRaster(baseTexture);
        baseX = RwRasterGetWidth(baseRaster);
        baseY = RwRasterGetHeight(baseRaster);

        baseImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(baseImage);
        RwImageSetFromRaster(baseImage, baseRaster);
    }
    else
    {
        /* no base texture: the mask is applied to opaque white */
        RwInt32 y, x;

        baseX = RwRasterGetWidth(maskRaster);
        baseY = RwRasterGetHeight(maskRaster);

        baseImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(baseImage);

        for (y = 0; y < baseY; y++)
        {
            for (x = 0; x < baseX; x++)
                ((RwUInt32 *)(baseImage->cpPixels + baseImage->stride * y))[x] = 0xFFFFFFFF;
        }
    }

    if (baseX != maskX || baseY != maskY)
    {
        RwImage *resampleImage;

        resampleImage = RwImageCreate(baseX, baseY, 32);
        RwImageAllocatePixels(resampleImage);
        RwImageResample(resampleImage, maskImage);
        RwImageDestroy(maskImage);
        maskImage = resampleImage;
    }

    RwImageMakeMask(maskImage);
    RwImageApplyMask(baseImage, maskImage);

    {
        RwInt32 rasterWidth, rasterHeight;
        RwInt32 rasterDepth, rasterFlags, rasterBaseFlags;

        RwImageFindRasterFormat(baseImage, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight, &rasterDepth,
                                &rasterFlags);

        if (baseTexture)
            rasterBaseFlags = RwRasterGetFormat(baseRaster);
        else
            rasterBaseFlags = RwRasterGetFormat(maskRaster);

        if (rasterBaseFlags & rwRASTERFORMATMIPMAP)
        {
            rasterFlags |= rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP;
        }

        newRaster = RwRasterCreate(rasterWidth, rasterHeight, rasterDepth, rasterFlags);
        RwRasterSetFromImage(newRaster, baseImage);
    }

    result = RwTextureCreate(newRaster);

    if (baseTexture)
    {
        filterMode = RwTextureGetFilterMode(baseTexture);
        addrsMode = RwTextureGetAddressing(baseTexture);
    }
    else
    {
        filterMode = RwTextureGetFilterMode(maskTexture);
        addrsMode = RwTextureGetAddressing(maskTexture);
    }

    RwTextureSetAddressing(result, addrsMode);
    RwTextureSetFilterMode(result, filterMode);

    RwImageDestroy(baseImage);
    RwImageDestroy(maskImage);

    {
        RwChar newName[rwTEXTUREBASENAMELENGTH] = { 0 };

        GenBumpedTextureName(newName, baseTexture, maskTexture);
        RwTextureSetName(result, newName);
    }

    return result;
}

RwBool RpMatFXPluginAttach(void)
{
    RwInt32 offset;

    offset = RwEngineRegisterPlugin(0, rwID_MATERIALEFFECTSPLUGIN, MatFXOpen, MatFXClose);
    if (offset < 0)
        return FALSE;

    MatFXMaterialDataOffset =
        RpMaterialRegisterPlugin(sizeof(rpMatFXMaterialData *), rwID_MATERIALEFFECTSPLUGIN, MatFXMaterialConstructor,
                                 MatFXMaterialDestructor, MatFXMaterialCopy);
    if (MatFXMaterialDataOffset < 0)
        return FALSE;

    offset = RpMaterialRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXMaterialStreamRead,
                                            MatFXMaterialStreamWrite, MatFXMaterialStreamGetSize);
    if (offset < 0)
        return FALSE;

    MatFXAtomicDataOffset = RpAtomicRegisterPlugin(sizeof(MatFXAtomicData), rwID_MATERIALEFFECTSPLUGIN,
                                                   MatFXAtomicConstructor, MatFXAtomicDestructor, MatFXAtomicCopy);
    if (MatFXAtomicDataOffset < 0)
        return FALSE;

    offset = RpAtomicRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXAtomicStreamRead, MatFXAtomicStreamWrite,
                                          MatFXAtomicStreamGetSize);
    if (offset < 0)
        return FALSE;

    MatFXWorldSectorDataOffset =
        RpWorldSectorRegisterPlugin(sizeof(MatFXWorldSectorData), rwID_MATERIALEFFECTSPLUGIN,
                                    MatFXWorldSectorConstructor, MatFXWorldSectorDestructor, MatFXWorldSectorCopy);
    if (MatFXWorldSectorDataOffset < 0)
        return FALSE;

    offset = RpWorldSectorRegisterPluginStream(rwID_MATERIALEFFECTSPLUGIN, MatFXWorldSectorStreamRead,
                                               MatFXWorldSectorStreamWrite, MatFXWorldSectorStreamGetSize);
    if (offset < 0)
        return FALSE;

    return TRUE;
}


RpMaterial *RpMatFXMaterialSetEffects(RpMaterial *material, RpMatFXMaterialFlags flags)
{
    rpMatFXMaterialData *materialData;

    materialData = MatFXMaterialGetData(material);
    if (materialData == NULL)
        return NULL;

    if (flags == rpMATFXEFFECTNULL || (materialData->flags != rpMATFXEFFECTNULL && materialData->flags != flags))
        MatFXMaterialDataClean(materialData);

    materialData->flags = flags;

    switch (flags)
    {
    case rpMATFXEFFECTBUMPMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTBUMPMAP;
        break;
    case rpMATFXEFFECTENVMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTENVMAP;
        break;
    case rpMATFXEFFECTBUMPENVMAP:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTBUMPMAP;
        materialData->data[rpTHIRDPASS].flag = rpMATFXEFFECTENVMAP;
        break;
    case rpMATFXEFFECTDUAL:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTDUAL;
        RpMatFXMaterialSetDualBlendModes(material, rwBLENDSRCALPHA, rwBLENDINVSRCALPHA);
        break;
    case rpMATFXEFFECTUVTRANSFORM:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTUVTRANSFORM;
        break;
    case rpMATFXEFFECTDUALUVTRANSFORM:
        materialData->data[rpSECONDPASS].flag = rpMATFXEFFECTUVTRANSFORM;
        materialData->data[rpTHIRDPASS].flag = rpMATFXEFFECTDUAL;
        RpMatFXMaterialSetDualBlendModes(material, rwBLENDSRCALPHA, rwBLENDINVSRCALPHA);
        break;
    case rpMATFXEFFECTNULL:
    default:
        break;
    }

    _rpMatFXSetupMaterialRenderState(material);

    return material;
}

RpMaterial *RpMatFXMaterialSetBumpMapTexture(RpMaterial *material, RwTexture *bumpTexture)
{
    MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    if (bumpMapData->bumpTexture)
    {
        RwTextureDestroy(bumpMapData->bumpTexture);
        bumpMapData->bumpTexture = NULL;
    }

    if (bumpMapData->texture)
    {
        RwTextureDestroy(bumpMapData->texture);
        bumpMapData->texture = NULL;
        bumpMapData->invBumpWidth = 0.0f;
    }

    if (bumpTexture)
    {
        RwBool dummyTextures;
        RwRaster *bumpRaster;
        RwTexture *baseTexture;

        bumpMapData->bumpTexture = bumpTexture;
        RwTextureAddRef(bumpMapData->bumpTexture);

        bumpRaster = RwTextureGetRaster(bumpTexture);
        dummyTextures = (RwRasterGetWidth(bumpRaster) == 0);

        baseTexture = RpMaterialGetTexture(material);

        if (!dummyTextures && baseTexture)
        {
            RwRaster *baseRaster;

            baseRaster = RwTextureGetRaster(baseTexture);
            dummyTextures = (RwRasterGetWidth(baseRaster) == 0);
        }

        if (!dummyTextures)
        {
            RwChar bumpedName[rwTEXTUREBASENAMELENGTH] = { 0 };
            RwTexDictionary *dict;
            RwRaster *bumpedRaster;

            GenBumpedTextureName(bumpedName, baseTexture, bumpTexture);

            dict = RwTexDictionaryGetCurrent();
            bumpMapData->texture = NULL;

            if (dict)
            {
                bumpMapData->texture = RwTexDictionaryFindNamedTexture(dict, bumpedName);
            }

            if (bumpMapData->texture == NULL)
            {
                bumpMapData->texture = _rpMatFXSetupBumpMapTexture(baseTexture, bumpTexture);

                if (bumpMapData->texture == NULL)
                {
                    return NULL;
                }

                if (dict)
                {
                    RwTexDictionaryAddTexture(dict, bumpMapData->texture);
                }
            }
            else
            {
                RwTextureAddRef(bumpMapData->texture);
            }

            bumpedRaster = RwTextureGetRaster(bumpMapData->texture);
            bumpMapData->invBumpWidth = 1.0f / (RwReal)RwRasterGetWidth(bumpedRaster);
        }
    }
    else
    {
        RwTexture *baseTexture;
        RwRaster *raster;

        baseTexture = RpMaterialGetTexture(material);
        raster = RwTextureGetRaster(baseTexture);
        bumpMapData->invBumpWidth = 1.0f / (RwReal)RwRasterGetWidth(raster);
    }

    return material;
}


static void *MatFXClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (--MatFXInfo.Module.numInstances == 0)
        _rpMatFXPipelinesDestroy();

    if (MatFXInfo.MaterialData)
    {
        RwFreeListDestroy(MatFXInfo.MaterialData);
        MatFXInfo.MaterialData = NULL;
    }

    return instance;
}

static void *MatFXOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    if (MatFXInfo.Module.numInstances == 0)
    {
        MatFXInfo.MaterialData = RwFreeListCreateAndPreallocateSpace(
            sizeof(rpMatFXMaterialData), _rpMatFXMaterialDataFreeListBlockSize, __alignof__(rpMatFXMaterialData),
            _rpMatFXMaterialDataFreeListPreallocBlocks, &_rpMatFXMaterialDataFreeList,
            rwMEMHINTDUR_GLOBAL | rwID_MATERIALEFFECTSPLUGIN);
        if (MatFXInfo.MaterialData == NULL)
            return NULL;

        if (!_rpMatFXPipelinesCreate())
            return NULL;
    }

    MatFXInfo.Module.numInstances++;

    return instance;
}

static void *MatFXMaterialConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    *MATFXMATERIALGETDATA(object) = NULL;

    return object;
}

static void *MatFXMaterialDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    rpMatFXMaterialData *materialData;

    materialData = *MATFXMATERIALGETDATA(object);

    if (materialData)
    {
        MatFXMaterialDataClean(materialData);
        RWSRCGLOBAL(memoryFree)(MatFXInfo.MaterialData, materialData);
        *MATFXMATERIALGETDATA(object) = NULL;
    }

    return object;
}

static void *MatFXAtomicConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(object);

    atomicData->enabled = FALSE;

    return object;
}

static void *MatFXAtomicDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXAtomicData *atomicData = MATFXATOMICGETDATA(object);

    atomicData->enabled = FALSE;

    return object;
}

static void *MatFXAtomicCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpAtomic *srcAtomic = (const RpAtomic *)srcObject;
    const MatFXAtomicData *srcAtomicData = MATFXATOMICGETCONSTDATA(srcAtomic);

    RpAtomic *dstAtomic = (RpAtomic *)dstObject;
    MatFXAtomicData *dstAtomicData = MATFXATOMICGETDATA(dstAtomic);

    if (srcAtomicData->enabled)
        dstAtomicData->enabled = TRUE;

    return dstObject;
}

static RwStream *MatFXAtomicStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXAtomicData *atomicData = MATFXATOMICGETCONSTDATA(object);
    RwStream *streamOut;
    RwInt32 temp;

    temp = atomicData->enabled;
    streamOut = RwStreamWriteInt32(stream, &temp, sizeof(RwInt32));

    return streamOut;
}

static RwStream *MatFXAtomicStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RwBool enabled;

    if (!RwStreamReadInt32(stream, &enabled, sizeof(RwBool)))
        return NULL;

    if (enabled)
        RpMatFXAtomicEnableEffects(atomic);

    return stream;
}

static RwInt32 MatFXAtomicStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXAtomicData *atomicData = MATFXATOMICGETCONSTDATA(object);

    if (atomicData->enabled)
        return sizeof(RwBool);

    return 0;
}

static void *MatFXWorldSectorConstructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(object);

    worldSectorData->enabled = FALSE;

    return object;
}

static void *MatFXWorldSectorDestructor(void *object, RwInt32 offset, RwInt32 size)
{
    MatFXWorldSectorData *worldSectorData = MATFXWORLDSECTORGETDATA(object);

    worldSectorData->enabled = FALSE;

    return object;
}

static void *MatFXWorldSectorCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *srcWorldSector = (const RpWorldSector *)srcObject;
    const MatFXWorldSectorData *srcWorldSectorData = MATFXWORLDSECTORGETCONSTDATA(srcWorldSector);

    RpWorldSector *dstWorldSector = (RpWorldSector *)dstObject;
    MatFXWorldSectorData *dstWorldSectorData = MATFXWORLDSECTORGETDATA(dstWorldSector);

    if (srcWorldSectorData->enabled)
        dstWorldSectorData->enabled = TRUE;

    return dstObject;
}

static RwStream *MatFXWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object,
                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RwStream *streamOut;
    RwInt32 temp;
    const MatFXWorldSectorData *sectorData = MATFXWORLDSECTORGETCONSTDATA(object);

    temp = sectorData->enabled;
    streamOut = RwStreamWriteInt32(stream, &temp, sizeof(RwInt32));

    return streamOut;
}

static RwStream *MatFXWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object,
                                            RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpWorldSector *worldSector = (RpWorldSector *)object;
    RwBool enabled;

    if (!RwStreamReadInt32(stream, &enabled, sizeof(RwBool)))
        return NULL;

    if (enabled)
        RpMatFXWorldSectorEnableEffects(worldSector);

    return stream;
}

static RwInt32 MatFXWorldSectorStreamGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const MatFXWorldSectorData *sectorData = MATFXWORLDSECTORGETCONSTDATA(object);

    if (sectorData->enabled)
        return sizeof(RwBool);

    return 0;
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

RwTexture *RpMatFXMaterialGetBumpMapTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->bumpTexture;
}

RwTexture *RpMatFXMaterialGetBumpMapBumpedTexture(const RpMaterial *material)
{
    const MatFXBumpMapData *bumpMapData;

    bumpMapData = &MatFXGetConstData(material, rpMATFXEFFECTBUMPMAP)->bumpMap;

    return bumpMapData->texture;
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

RpMaterial *RpMatFXMaterialSetEnvMapTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXEnvMapData *envMapData;
    RwTexture *oldTexture;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;

    oldTexture = envMapData->texture;
    RwTextureAddRef(texture);

    if (oldTexture)
    {
        RwTextureDestroy(oldTexture);
        envMapData->texture = NULL;
    }

    envMapData->texture = texture;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapFrame(RpMaterial *material, RwFrame *frame)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->frame = frame;

    return material;
}

RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha(RpMaterial *material, RwBool useFrameBufferAlpha)
{
    MatFXEnvMapData *envMapData;

    envMapData = &MatFXGetData(material, rpMATFXEFFECTENVMAP)->envMap;
    envMapData->useFrameBufferAlpha = useFrameBufferAlpha;
    _rpMatFXSetupEnvMapAlpha(material);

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

RpMaterial *RpMatFXMaterialSetDualTexture(RpMaterial *material, RwTexture *texture)
{
    MatFXDualData *dualData;
    RwTexture *oldTexture;

    dualData = &MatFXGetData(material, rpMATFXEFFECTDUAL)->dual;

    oldTexture = dualData->texture;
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
