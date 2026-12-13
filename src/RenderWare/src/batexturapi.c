#include <rpworld.h>

#include "batextur.h"
#include "plcore/batkreg.h"

enum { rwID_COREPLUGIN = 1, E_RW_READTEXMASK = 0x16, rwMEMHINTDUR_EVENT = 0x30000 };

extern const RwChar nullTextureMaskName[];
extern RwModuleInfo textureModule;
extern RwInt32 _rwTextureFreeListBlockSize;
extern RwInt32 _rwTextureFreeListPreallocBlocks;
extern RwInt32 _rwTexDictionaryFreeListBlockSize;
extern RwInt32 _rwTexDictionaryFreeListPreallocBlocks;

extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 id);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);

#define SetTextureError(args) \
    do \
    { \
        RegistryError error; \
        error.pluginID = rwID_COREPLUGIN; \
        error.errorCode = func_003331D8 args; \
        func_003332A0(&error); \
    } while (0)

#define RWTEXTUREGLOBAL(var) (RWPLUGINOFFSET(rwTextureGlobals, RwEngineInstance, textureModule.globalsOffset)->var)

RwBool RwTextureSetMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(mipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetMipmapping(void)
{
    return RWTEXTUREGLOBAL(mipmapping);
}

RwBool RwTextureSetAutoMipmapping(RwBool enable)
{
    RWTEXTUREGLOBAL(autoMipmapping) = enable;

    return TRUE;
}

RwBool RwTextureGetAutoMipmapping(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback)
{
    RWTEXTUREGLOBAL(mipmapGenerationFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc);
}

RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback)
{
    RWTEXTUREGLOBAL(mipmapNameFunc) = callback;

    return TRUE;
}

RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void)
{
    return RWTEXTUREGLOBAL(mipmapNameFunc);
}

RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format)
{
    if (RWTEXTUREGLOBAL(mipmapNameFunc))
    {
        return RWTEXTUREGLOBAL(mipmapNameFunc)(name, maskName, mipLevel, format);
    }

    return FALSE;
}

RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image)
{
    return RWTEXTUREGLOBAL(mipmapGenerationFunc)(raster, image) != NULL;
}

RwBool _rwTextureGetAutoMipMapState(void)
{
    return RWTEXTUREGLOBAL(autoMipmapping);
}

RwTextureCallBackRead RwTextureGetReadCallBack(void)
{
    return RWTEXTUREGLOBAL(textureReadFunc);
}

void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTexDictionaryFreeListBlockSize = blockSize;
    _rwTexDictionaryFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwTextureFreeListBlockSize = blockSize;
    _rwTextureFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwTexture *RwTextureCreate(RwRaster *raster)
{
    RwTexture *texture;

    texture = (RwTexture *)RWSRCGLOBAL(memoryAlloc)(RWTEXTUREGLOBAL(textureFreeList), rwMEMHINTDUR_EVENT | rwID_TEXTURE);
    if (texture)
    {
        texture->dict = NULL;
        texture->name[0] = '\0';
        texture->mask[0] = '\0';
        texture->raster = raster;
        texture->refCount = 1;
        texture->filterAddressing = 0;
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        _rwPluginRegistryInitObject(&textureTKList, texture);
    }

    return texture;
}

RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster)
{
    if (raster)
    {
        if (RWSRCGLOBAL(stdFunc[rwSTANDARDTEXTURESETRASTER])(texture, raster, 0))
        {
            return texture;
        }

        return NULL;
    }

    texture->raster = NULL;

    return texture;
}

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
    if (texture->dict)
    {
        texture->dict = NULL;
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    return texture;
}

RwTexDictionary *RwTexDictionaryGetCurrent(void)
{
    return RWTEXTUREGLOBAL(currentTexDict);
}

RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict)
{
    RWTEXTUREGLOBAL(currentTexDict) = dict;

    return dict;
}

const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack, void *pData)
{
    const RwLLLink *cur;
    const RwLLLink *end;

    end = rwLinkListGetTerminator(&dict->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&dict->texturesInDict);

    while (cur != end)
    {
        const RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexture *texture = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (!fpCallBack(texture, pData))
        {
            break;
        }

        cur = next;
    }

    return dict;
}

RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData)
{
    RwLLLink *cur;
    RwLLLink *end;

    end = rwLinkListGetTerminator(&RWTEXTUREGLOBAL(texDictList));
    cur = rwLinkListGetFirstLLLink(&RWTEXTUREGLOBAL(texDictList));

    while (cur != end)
    {
        RwLLLink *next = rwLLLinkGetNext(cur);
        RwTexDictionary *dict = rwLLLinkGetData(cur, RwTexDictionary, lInInstance);

        if (!fpCallBack(dict, pData))
        {
            break;
        }

        cur = next;
    }

    return TRUE;
}

RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&textureTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&texDictTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&textureTKList, pluginID);
}

RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&texDictTKList, pluginID);
}

RwBool RwTextureValidatePlugins(const RwTexture *texture)
{
    return TRUE;
}

RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict)
{
    return TRUE;
}

RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack)
{
    RWTEXTUREGLOBAL(textureFindFunc) = fpCallBack;

    return TRUE;
}

RwTextureCallBackFind RwTextureGetFindCallBack(void)
{
    return RWTEXTUREGLOBAL(textureFindFunc);
}

RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack)
{
    RWTEXTUREGLOBAL(textureReadFunc) = fpCallBack;

    return TRUE;
}

RwBool _rwTextureSetAutoMipMapState(RwBool enable)
{
    RWTEXTUREGLOBAL(mipmapping) = enable;
    RWTEXTUREGLOBAL(autoMipmapping) = enable;

    return TRUE;
}

RwTexDictionary *RwTexDictionaryCreate(void)
{
    RwTexDictionary *dict;

    dict = (RwTexDictionary *)RWSRCGLOBAL(memoryAlloc)(RWTEXTUREGLOBAL(texDictFreeList), rwMEMHINTDUR_EVENT | rwID_TEXDICTIONARY);
    if (!dict)
    {
        return NULL;
    }

    rwObjectInitialize(dict, rwTEXDICTIONARY, 0);
    rwLinkListAddLLLink(&RWTEXTUREGLOBAL(texDictList), &dict->lInInstance);
    rwLinkListInitialize(&dict->texturesInDict);
    _rwPluginRegistryInitObject(&texDictTKList, dict);

    return dict;
}

RwBool RwTexDictionaryDestroy(RwTexDictionary *dict)
{
    if (RWTEXTUREGLOBAL(currentTexDict) == dict)
    {
        RWTEXTUREGLOBAL(currentTexDict) = NULL;
    }

    RwTexDictionaryForAllTextures(dict, (RwTextureCallBack)RwTextureDestroy, NULL);

    _rwPluginRegistryDeInitObject(&texDictTKList, dict);

    rwLinkListRemoveLLLink(&dict->lInInstance);

    RWSRCGLOBAL(memoryFree)(RWTEXTUREGLOBAL(texDictFreeList), dict);

    return TRUE;
}

RwBool RwTextureDestroy(RwTexture *texture)
{
    if (--texture->refCount <= 0)
    {
        texture->refCount++;
        _rwPluginRegistryDeInitObject(&textureTKList, texture);

        if (texture->dict)
        {
            rwLinkListRemoveLLLink(&texture->lInDictionary);
        }

        if (texture->raster)
        {
            RwRasterDestroy(texture->raster);
            texture->raster = NULL;
        }

        texture->refCount--;
        RWSRCGLOBAL(memoryFree)(RWTEXTUREGLOBAL(textureFreeList), texture);
    }

    return TRUE;
}

static inline RwTexture *TextureDictionaryAdd(RwTexDictionary *dict, RwTexture *texture)
{
    if (texture->dict)
    {
        rwLinkListRemoveLLLink(&texture->lInDictionary);
    }

    texture->dict = dict;
    rwLinkListAddLLLink(&dict->texturesInDict, &texture->lInDictionary);

    return texture;
}

RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture)
{
    return TextureDictionaryAdd(dict, texture);
}

RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName)
{
    RwTexture *texture;

    texture = RWTEXTUREGLOBAL(textureFindFunc)(name);
    if (texture)
    {
        texture->refCount++;
        return texture;
    }

    texture = RWTEXTUREGLOBAL(textureReadFunc)(name, maskName);
    if (!texture)
    {
        if (maskName)
        {
            SetTextureError((E_RW_READTEXMASK, name, maskName));
        }
        else
        {
            SetTextureError((E_RW_READTEXMASK, name, nullTextureMaskName));
        }

        return NULL;
    }

    if (RWTEXTUREGLOBAL(currentTexDict))
    {
        TextureDictionaryAdd(RWTEXTUREGLOBAL(currentTexDict), texture);
    }

    return texture;
}
