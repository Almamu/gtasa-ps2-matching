#include "bamateri.h"
#include "RenderWare/src/plcore/bamemory.h"
#include <string.h>

#include "../src/plcore/batkreg.h"

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwID_WORLDPLUGIN = 2,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000,
    E_RW_BADVERSION = 0x80000004
};

typedef struct RpMaterialChunkInfo
{
    RwUInt32 flags;
    RwRGBA color;
    RwUInt32 unused;
    RwBool textured;
    RwSurfaceProperties surfaceProps;
} RpMaterialChunkInfo;

extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryAddPlgnStrmRightsCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                  RwPluginDataChunkRightsCallBack callback);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                              void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               const void *object);
extern const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *registry, RwUInt32 pluginID,
                                                            void *object, RwUInt32 extraData);

RwPluginRegistry materialTKList = { sizeof(RpMaterial), sizeof(RpMaterial), 0, 0, NULL, NULL };
RwSurfaceProperties defaultSurfaceProperties = { 1.0f, 1.0f, 1.0f };
RwInt32 _rpMaterialFreeListBlockSize = 256;
RwInt32 _rpMaterialFreeListPreallocBlocks = 1;
/* (0x82A9A0) */
RwFreeList _rpMaterialFreeList;
RwModuleInfo materialModule;
RwUInt32 materialRightsPlugin;
RwUInt32 materialRightsValue;

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwBool RwTextureDestroy(RwTexture *texture);
extern RwTexture *RwTextureStreamRead(RwStream *stream);
extern RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
extern const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);

#define SetWorldError(code) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

#define RWMATERIALGLOBAL(var) (RWPLUGINOFFSET(rpMaterialGlobals, RwEngineInstance, materialModule.globalsOffset)->var)
#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

RwStream *_rpReadMaterialRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, &materialRightsPlugin, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, &materialRightsValue, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteMaterialRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpMaterial *material = (const RpMaterial *)obj;

    if (!RwStreamWriteInt32(s, &material->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, &material->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeMaterialRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpMaterial *material = (const RpMaterial *)obj;

    if (material->pipeline && material->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *surfaceProps)
{
    if (!surfaceProps)
    {
        defaultSurfaceProperties.ambient = 1.0f;
        defaultSurfaceProperties.diffuse = 1.0f;
        defaultSurfaceProperties.specular = 1.0f;
    }
    else
    {
        defaultSurfaceProperties = *surfaceProps;
    }
}

void RpMaterialSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpMaterialFreeListBlockSize = blockSize;
    _rpMaterialFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    materialModule.globalsOffset = offset;

    RWMATERIALGLOBAL(matFreeList) =
        RwFreeListCreateAndPreallocateSpace(materialTKList.sizeOfStruct, _rpMaterialFreeListBlockSize, sizeof(RwUInt32),
                                            _rpMaterialFreeListPreallocBlocks, &_rpMaterialFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_MATERIAL);
    if (!RWMATERIALGLOBAL(matFreeList))
    {
        return NULL;
    }

    materialModule.numInstances++;

    return instance;
}

void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATERIALGLOBAL(matFreeList))
    {
        RwFreeListDestroy(RWMATERIALGLOBAL(matFreeList));
        RWMATERIALGLOBAL(matFreeList) = NULL;
    }

    materialModule.numInstances--;

    return instance;
}

RpMaterial *RpMaterialCreate(void)
{
    RpMaterial *material;
    RwRGBA color;

    material = (RpMaterial *)RWSRCGLOBAL(memoryAlloc)(RWMATERIALGLOBAL(matFreeList), rwMEMHINTDUR_EVENT | rwID_MATERIAL);
    if (!material)
        return NULL;

    material->refCount = 1;

    color.red = 255; /* a new material is opaque white */
    color.green = 255;
    color.blue = 255;
    color.alpha = 255;
    material->color = color;
    material->texture = NULL;
    material->pipeline = NULL;

    material->surfaceProps = defaultSurfaceProperties;

    _rwPluginRegistryInitObject(&materialTKList, material);

    return material;
}

RwBool RpMaterialDestroy(RpMaterial *material)
{
    if (material->refCount == 1)
    {
        _rwPluginRegistryDeInitObject(&materialTKList, material);

        RpMaterialSetTexture(material, NULL);

        RWSRCGLOBAL(memoryFree)(RWMATERIALGLOBAL(matFreeList), material);
    }
    else
        material->refCount--;

    return TRUE;
}

/* RpMaterialGetPipeline and RpMaterialSetPipeline as the clone has them, inlined: each gives its material back, and the
 * clone tests the source and then the copy (0x0037D7C4, 0x0037D7CC). Macro names invented */
#define RpMaterialGetPipelineMacro(_material, _pipeline) ((*(_pipeline) = (_material)->pipeline), (_material))
#define RpMaterialSetPipelineMacro(_material, _pipeline) (((_material)->pipeline = (_pipeline)), (_material))

RpMaterial *RpMaterialClone(RpMaterial *material)
{
    RpMaterial *newMaterial;
    RxPipeline *pipeline;
    const RwSurfaceProperties *surfaceProperties;

    newMaterial = RpMaterialCreate();
    if (!newMaterial)
        return NULL;

    if (material->texture && !RpMaterialSetTexture(newMaterial, material->texture))
    {
        RpMaterialDestroy(newMaterial);
        return NULL;
    }

    RpMaterialSetColor(newMaterial, RpMaterialGetColor(material));

    if (!RpMaterialGetPipelineMacro(material, &pipeline) || !RpMaterialSetPipelineMacro(newMaterial, pipeline))
    {
        RpMaterialDestroy(newMaterial);
        return NULL;
    }

    /* a source with no surface properties destroys the clone (0x0037D830) */
    surfaceProperties = &material->surfaceProps;
    if (surfaceProperties)
    {
        newMaterial->surfaceProps = *surfaceProperties;
    }
    else
    {
        RpMaterialDestroy(newMaterial);
        return NULL;
    }

    _rwPluginRegistryCopyObject(&materialTKList, newMaterial, material);

    return newMaterial;
}

RpMaterial *RpMaterialStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;

    if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
    {
        RpMaterial *material;
        RpMaterialChunkInfo mat;

        memset(&mat, 0, sizeof(mat));
        if (RwStreamRead(stream, &mat, size) != size)
            return NULL;

        /* The original passes the chunk's colour through a temporary and back before creating the material
           (0x37d970: lwl/lwr to sp+0x20 and back to sp+4), most likely a byte-order conversion that's the identity
           on the PS2. TODO(#1430): find the conversion it came from. */
        {
            RwRGBA color = mat.color;

            mat.color = color;
        }

        material = RpMaterialCreate();
        if (!material)
            return NULL;

        material->color = mat.color;
        material->surfaceProps = mat.surfaceProps;
        material->texture = NULL;

        if (mat.textured)
        {
            if (!RwStreamFindChunk(stream, rwID_TEXTURE, NULL, &version))
            {
                RpMaterialDestroy(material);
                return NULL;
            }

            if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
                material->texture = RwTextureStreamRead(stream);
            else
            {
                RpMaterialDestroy(material);
                SetWorldError(E_RW_BADVERSION);
                return NULL;
            }
        }

        materialRightsPlugin = 0;
        materialRightsValue = 0;

        if (!_rwPluginRegistryReadDataChunks(&materialTKList, stream, material))
        {
            RpMaterialDestroy(material);
            return NULL;
        }

        if (materialRightsPlugin)
            _rwPluginRegistryInvokeRights(&materialTKList, materialRightsPlugin, material, materialRightsValue);

        return material;
    }
    else
    {
        SetWorldError(E_RW_BADVERSION);
        return NULL;
    }
}

RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture)
{
    if (texture)
        texture->refCount++;

    if (material->texture)
        RwTextureDestroy(material->texture);

    material->texture = texture;

    return material;
}

RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&materialTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB,
                                       RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&materialTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&materialTKList, pluginID, alwaysCB);
}

RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    return _rwPluginRegistryAddPlgnStrmRightsCB(&materialTKList, pluginID, rightsCB);
}

RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&materialTKList, pluginID);
}

RwBool RpMaterialValidatePlugins(const RpMaterial *material)
{
    return TRUE;
}

RpMaterialChunkInfo *_rpMaterialChunkInfoRead(RwStream *stream, RpMaterialChunkInfo *materialChunkInfo,
                                              RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
        return NULL;

    memset(materialChunkInfo, 0, sizeof(RpMaterialChunkInfo));
    readSize = RwStreamRead(stream, materialChunkInfo, size);
    if (readSize != size)
        return NULL;

    *bytesRead = size + rwCHUNKHEADERSIZE;

    /* the colour through a temporary and back, as in RpMaterialStreamRead (0x0037E340). TODO(#1430): find the
       conversion it came from. */
    {
        RwRGBA color = materialChunkInfo->color;

        materialChunkInfo->color = color;
    }

    if (size <= offsetof(RpMaterialChunkInfo, surfaceProps))
    {
        materialChunkInfo->surfaceProps.ambient = 1.0f;
        materialChunkInfo->surfaceProps.diffuse = 1.0f;
        materialChunkInfo->surfaceProps.specular = 1.0f;
    }

    return materialChunkInfo;
}

inline RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material)
{
    RwUInt32 size;

    size = sizeof(RpMaterialChunkInfo) + rwCHUNKHEADERSIZE;
    if (material->texture)
        size += RwTextureStreamGetSize(material->texture) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&materialTKList, material);

    return size;
}

const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream)
{
    RpMaterialChunkInfo matChunk;

    if (!RwStreamWriteChunkHeader(stream, rwID_MATERIAL, RpMaterialStreamGetSize(material)))
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RpMaterialChunkInfo)))
        return NULL;

    matChunk.flags = 0;
    if (material->texture)
        matChunk.textured = TRUE;
    else
        matChunk.textured = FALSE;
    matChunk.surfaceProps = material->surfaceProps;
    matChunk.color = material->color;

    if (!RwStreamWrite(stream, &matChunk, sizeof(matChunk)))
        return NULL;

    if (material->texture)
    {
        if (!RwTextureStreamWrite(material->texture, stream))
            return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&materialTKList, stream, material))
        return NULL;

    return material;
}

/* three words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 materialUnused0 = 0;
static const RwInt32 materialUnused1 = 0;
static const RwInt32 materialUnused2 = 0;
