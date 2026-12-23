#include <rwcore.h>
#include <string.h>
#include "plcore/badevice.h"
#include "plcore/batkreg.h"

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwDEVICESYSTEMGETID = 22,
    E_RW_BADVERSION = 0x80000004,
    rwLIBRARYBUILD = 0xFFFF,
    rwNATEXTURESTREAMFLAG = 0,
    rwTEXTURESTREAMFLAGSUSERMIPMAPS = 1
};

typedef RwUInt32 RwTextureStreamFlags;
typedef struct RwTextureChunkInfo
{
    RwTextureFilterMode filtering;
    RwTextureAddressMode addressingU;
    RwTextureAddressMode addressingV;
} RwTextureChunkInfo;

extern RwPluginRegistry textureTKList;
extern RwPluginRegistry texDictTKList;
extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               const void *object);
extern RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
extern const RwPluginRegistry *_rwPluginRegistrySkipDataChunks(const RwPluginRegistry *registry, RwStream *stream);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                              void *object);
extern RwUInt32 _rwStringStreamGetSize(const RwChar *string);
extern const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);

#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

/* rwStreamTexture's word: the U and V addressing modes' places, under rwTEXTUREADDRESSINGUMASK and
   rwTEXTUREADDRESSINGVMASK (rwcore.h, whose RwTextureSetAddressing macros shift by the same), and the
   RwTextureStreamFlags' (bits 16-23) */
#define rwTEXTUREADDRESSINGUSHIFT 8  /* real name unknown */
#define rwTEXTUREADDRESSINGVSHIFT 12  /* real name unknown */
#define rwTEXTURESTREAMFLAGSSHIFT 16  /* real name unknown */
#define rwTEXTURESTREAMFLAGSMASK 0xFF0000  /* real name unknown */

/* RwTextureStreamRead's buffers for the streamed name and mask (a texture keeps rwTEXTUREBASENAMELENGTH of each) */
#define rwTEXTURESTREAMNAMELENGTH 128  /* real name unknown */

/* a dictionary's texture count is streamed in 16 bits: one with this many or more isn't written */
#define rwTEXDICTIONARYSTREAMMAXTEXTURES 0xFFFF

typedef struct _rwStreamTexture rwStreamTexture;

struct _rwStreamTexture
{
    /* bits 0-7: the RwTextureFilterMode; 8-11 and 12-15: the U and V RwTextureAddressMode; 16-23: the
     * RwTextureStreamFlags */
    RwUInt32 filterAndAddress;
};

/* the module's functions, in the original's order: ee-gcc writes the small ones at the end of the file in the order
   of these first declarations, these before the callbacks */
RwInt32 RwTextureRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                      RwPluginDataChunkWriteCallBack writeCB,
                                      RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                            RwPluginDataChunkWriteCallBack writeCB,
                                            RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict);
RwTextureChunkInfo *_rwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *textureChunkInfo, RwInt32 *bytesRead);

/* All four are static, as in Android and the SDK's babintex.obj */
static RwTexture *addNativeTextureSize(RwTexture *texture, void *data);
static RwTexture *countTexturesInDictionary(RwTexture *texture, void *data);
static RwTexture *writeNativeTexture(RwTexture *texture, void *data);
RwTexture *destroyTexture(RwTexture *texture, void *data);

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    RwUInt16 numTextures;
    RwUInt16 deviceId;
};

typedef union _unionStreamSize unionStreamSize;

union _unionStreamSize
{
    RwStream *stream;
    RwUInt32 size;
};

typedef struct _nativeTextureWriteInfo nativeTextureWriteInfo;

struct _nativeTextureWriteInfo
{
    unionStreamSize u;
    RwBool allOK;
};

RwInt32 RwTextureRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                      RwPluginDataChunkWriteCallBack writeCB,
                                      RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&textureTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&textureTKList, pluginID, alwaysCB);

    return plug;
}

static inline RwUInt32 TextureStreamGetSize(const RwTexture *texture)
{
    RwUInt32 size;

    size = rwCHUNKHEADERSIZE + sizeof(rwStreamTexture);
    size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->name);
    size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->mask);
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    return size;
}

RwUInt32 RwTextureStreamGetSize(const RwTexture *texture)
{
    return TextureStreamGetSize(texture);
}

const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream)
{
    RwTextureStreamFlags flags;
    rwStreamTexture texFiltAddr;

    if (!RwStreamWriteChunkHeader(stream, rwID_TEXTURE, TextureStreamGetSize(texture)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(rwStreamTexture)))
    {
        return NULL;
    }

    if (texture->raster && !(texture->raster->cFormat & (rwRASTERFORMATAUTOMIPMAP >> 8)))
    {
        flags = rwTEXTURESTREAMFLAGSUSERMIPMAPS;
    }
    else
    {
        flags = rwNATEXTURESTREAMFLAG;
    }

    texFiltAddr.filterAndAddress = texture->filterAddressing & (rwTEXTUREFILTERMODEMASK | rwTEXTUREADDRESSINGMASK);

    texFiltAddr.filterAndAddress |= (flags << rwTEXTURESTREAMFLAGSSHIFT) & rwTEXTURESTREAMFLAGSMASK;

    if (!RwStreamWrite(stream, &texFiltAddr, sizeof(rwStreamTexture)))
    {
        return NULL;
    }

    if (!_rwStringStreamWrite(texture->name, stream))
    {
        return NULL;
    }

    if (!_rwStringStreamWrite(texture->mask, stream))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&textureTKList, stream, texture))
    {
        return NULL;
    }

    return texture;
}

RwTexture *RwTextureStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RwTexture *texture;
        RwChar textureName[rwTEXTURESTREAMNAMELENGTH];
        RwChar textureMask[rwTEXTURESTREAMNAMELENGTH];
        RwTextureFilterMode filtering;
        RwTextureAddressMode addressingU;
        RwTextureAddressMode addressingV;
        rwStreamTexture texFiltAddr;
        RwBool mipmapState;
        RwBool autoMipmapState;
        RwTextureStreamFlags flags;

        texFiltAddr.filterAndAddress = 0;
        /* original bug: reads the whole chunk into texFiltAddr, past its end if the chunk is bigger */
        if (RwStreamRead(stream, &texFiltAddr, size) != size)
        {
            return NULL;
        }

        filtering = (RwTextureFilterMode)(texFiltAddr.filterAndAddress & rwTEXTUREFILTERMODEMASK);
        addressingU = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> rwTEXTUREADDRESSINGUSHIFT) &
                                             (rwTEXTUREADDRESSINGUMASK >> rwTEXTUREADDRESSINGUSHIFT));
        addressingV = (RwTextureAddressMode)((texFiltAddr.filterAndAddress >> rwTEXTUREADDRESSINGVSHIFT) &
                                             (rwTEXTUREADDRESSINGVMASK >> rwTEXTUREADDRESSINGVSHIFT));

        /* older streams only stored one addressing mode, for both directions */
        if (addressingV == rwTEXTUREADDRESSNATEXTUREADDRESS)
        {
            addressingV = addressingU;
            texFiltAddr.filterAndAddress |=
                (((RwUInt32)addressingV << rwTEXTUREADDRESSINGVSHIFT) & rwTEXTUREADDRESSINGVMASK);
        }

        flags = (RwTextureStreamFlags)((texFiltAddr.filterAndAddress >> rwTEXTURESTREAMFLAGSSHIFT) & 0xFF);

        mipmapState = RwTextureGetMipmapping();
        autoMipmapState = RwTextureGetAutoMipmapping();

        if ((filtering == rwFILTERMIPNEAREST) || (filtering == rwFILTERMIPLINEAR) ||
            (filtering == rwFILTERLINEARMIPNEAREST) || (filtering == rwFILTERLINEARMIPLINEAR))
        {
            RwTextureSetMipmapping(TRUE);
            if (flags & rwTEXTURESTREAMFLAGSUSERMIPMAPS)
            {
                RwTextureSetAutoMipmapping(FALSE);
            }
            else
            {
                RwTextureSetAutoMipmapping(TRUE);
            }
        }
        else
        {
            RwTextureSetMipmapping(FALSE);
            RwTextureSetAutoMipmapping(FALSE);
        }

        if (!_rwStringStreamFindAndRead(textureName, stream))
        {
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        if (!_rwStringStreamFindAndRead(textureMask, stream))
        {
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        texture = RwTextureRead(textureName, textureMask);
        if (!texture)
        {
            _rwPluginRegistrySkipDataChunks(&textureTKList, stream);
            RwTextureSetMipmapping(mipmapState);
            RwTextureSetAutoMipmapping(autoMipmapState);
            return NULL;
        }

        /* only a texture just created takes the stream's filtering and addressing; one already loaded keeps its own */
        if (texture->refCount == 1)
        {
            texture->filterAddressing =
                texFiltAddr.filterAndAddress & (rwTEXTUREFILTERMODEMASK | rwTEXTUREADDRESSINGMASK);
        }

        RwTextureSetMipmapping(mipmapState);
        RwTextureSetAutoMipmapping(autoMipmapState);

        if (!_rwPluginRegistryReadDataChunks(&textureTKList, stream, texture))
        {
            return NULL;
        }

        return texture;
    }
    else
    {
        SetRegistryError(E_RW_BADVERSION);
        return NULL;
    }
}

RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                            RwPluginDataChunkWriteCallBack writeCB,
                                            RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&texDictTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&texDictTKList, pluginID, alwaysCB);

    return plug;
}

static RwTexture *addNativeTextureSize(RwTexture *texture, void *data)
{
    nativeTextureWriteInfo *info = (nativeTextureWriteInfo *)data;
    RwUInt32 length;

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREGETSIZE])((void *)&length, (void *)texture, 0))
    {
        info->allOK = FALSE;
        return NULL;
    }

    info->u.size += rwCHUNKHEADERSIZE + length;

    info->u.size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    return texture;
}

inline RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict)
{
    nativeTextureWriteInfo info;

    info.u.size = rwCHUNKHEADERSIZE + sizeof(rwStreamTexDictionary);

    info.allOK = TRUE;
    RwTexDictionaryForAllTextures(texDict, addNativeTextureSize, &info);

    if (!info.allOK)
    {
        return 0;
    }

    info.u.size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&texDictTKList, texDict);

    return info.u.size;
}

static RwTexture *countTexturesInDictionary(RwTexture *texture, void *data)
{
    RwInt32 *countPtr = (RwInt32 *)data;
    RwInt32 count = *countPtr;

    *countPtr = count + 1;

    return texture;
}

static RwTexture *writeNativeTexture(RwTexture *texture, void *data)
{
    nativeTextureWriteInfo *info = (nativeTextureWriteInfo *)data;
    RwUInt32 length;

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREGETSIZE])((void *)&length, (void *)texture, 0))
    {
        info->allOK = FALSE;
        return NULL;
    }

    length += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&textureTKList, texture);

    if (!RwStreamWriteChunkHeader(info->u.stream, rwID_TEXTURENATIVE, length))
    {
        info->allOK = FALSE;
        return NULL;
    }

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREWRITE])((void *)info->u.stream, (void *)texture, length))
    {
        info->allOK = FALSE;
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&textureTKList, info->u.stream, texture))
    {
        info->allOK = FALSE;
        return NULL;
    }

    return texture;
}

const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream)
{
    rwStreamTexDictionary binTexDict;
    nativeTextureWriteInfo info;
    RwUInt32 length;
    RwUInt32 count;

    length = RwTexDictionaryStreamGetSize(texDict);
    if (!length)
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_TEXDICTIONARY, length))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(binTexDict)))
    {
        return NULL;
    }

    count = 0;
    binTexDict.numTextures = 0;
    RwTexDictionaryForAllTextures(texDict, countTexturesInDictionary, &count);

    /* The on-disk texture count is 16 bits. */
    if (count > rwTEXDICTIONARYSTREAMMAXTEXTURES)
    {
        return NULL;
    }

    binTexDict.numTextures = (RwUInt16)count;
    binTexDict.deviceId = 0;
    _rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETID, &binTexDict.deviceId, NULL, 0);
    binTexDict.deviceId &= 0xFF;

    if (!RwStreamWrite(stream, &binTexDict, sizeof(binTexDict)))
    {
        return NULL;
    }

    info.allOK = TRUE;
    info.u.stream = stream;
    RwTexDictionaryForAllTextures(texDict, writeNativeTexture, &info);

    if (!_rwPluginRegistryWriteDataChunks(&texDictTKList, stream, texDict))
    {
        info.allOK = FALSE;
    }

    if (!info.allOK)
    {
        return NULL;
    }

    return texDict;
}

/* The dictionary reader passes this cleanup callback to the texture iterator (0x0033BF24). */
RwTexture *destroyTexture(RwTexture *texture, void *data)
{
    RwTextureDestroy(texture);

    return texture;
}

/* The unit's strict aliasing keeps the two version errors in separate stack slots (0x0033BF3C, 0x0033C07C).
   Moving all loop invariants retains the 0xFFFF texture-count sentinel across the loop (0x0033BEF0), rather than
   rebuilding it each iteration. Together these options reproduce the reader and preserve the other functions. */
RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RwTexDictionary *texDict;
        rwStreamTexDictionary binTexDict;
        RwUInt16 deviceId;

        memset(&binTexDict, 0, sizeof(binTexDict));
        /* original bug: reads the whole chunk into binTexDict, past its end if the chunk is bigger */
        if (RwStreamRead(stream, &binTexDict, size) != size)
        {
            return NULL;
        }

        /* not in Android's source, but in this binary: a dictionary for another device isn't read */
        deviceId = 0;
        _rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETID, &deviceId, NULL, 0);
        deviceId &= 0xFF;
        if ((RwUInt16)deviceId && binTexDict.deviceId && (RwUInt16)deviceId != binTexDict.deviceId)
        {
            return NULL;
        }

        texDict = RwTexDictionaryCreate();
        if (!texDict)
        {
            return NULL;
        }

        while (binTexDict.numTextures--)
        {
            RwTexture *newTex;

            if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &size, &version))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                SetRegistryError(E_RW_BADVERSION);
                return NULL;
            }

            if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREREAD])((void *)stream, (void *)&newTex, size))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if (!newTex)
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            if (!_rwPluginRegistryReadDataChunks(&textureTKList, stream, newTex))
            {
                RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
                RwTexDictionaryDestroy(texDict);
                return NULL;
            }

            RwTexDictionaryAddTexture(texDict, newTex);
        }

        if (!_rwPluginRegistryReadDataChunks(&texDictTKList, stream, texDict))
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        return texDict;
    }
    else
    {
        SetRegistryError(E_RW_BADVERSION);
        return NULL;
    }
}

RwTextureChunkInfo *_rwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *textureChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;
    rwStreamTexture texFiltAddr;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(texFiltAddr);
    memset(&texFiltAddr, 0, readSize);
    if (RwStreamRead(stream, &texFiltAddr, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwStreamSkip(stream, size - readSize);

    textureChunkInfo->filtering = (RwTextureFilterMode)(texFiltAddr.filterAndAddress & rwTEXTUREFILTERMODEMASK);
    textureChunkInfo->addressingU =
        (RwTextureAddressMode)((texFiltAddr.filterAndAddress & rwTEXTUREADDRESSINGUMASK) >> rwTEXTUREADDRESSINGUSHIFT);
    textureChunkInfo->addressingV =
        (RwTextureAddressMode)((texFiltAddr.filterAndAddress & rwTEXTUREADDRESSINGVMASK) >> rwTEXTUREADDRESSINGVSHIFT);

    return textureChunkInfo;
}
