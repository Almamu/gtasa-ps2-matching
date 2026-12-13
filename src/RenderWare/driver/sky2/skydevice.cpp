#include <rwcore.h>

extern "C" RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor construct,
                                           RwPluginObjectDestructor destruct, RwPluginObjectCopy copy);
extern "C" RwInt32 RwTextureRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                                 RwPluginDataChunkWriteCallBack write, RwPluginDataChunkGetSizeCallBack size);

extern "C" RwStream *func_0035B0E0(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
// The names of the Sky mipmap stream callbacks are inferred.
static RwStream *SkyMipmapStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size);
static RwInt32 SkyMipmapStreamGetSize(const void *object, RwInt32 offset, RwInt32 size);

extern RwInt32 skyRasterExt;
extern RwInt32 D_0066C30C;
extern RwInt32 D_0066C338;
extern RwUInt32 D_00667A90;

enum
{
    rwID_SKY = 0x40C,
    rwID_SKYMIPMAP = 0x110,
    skyRasterPluginSize = 0x5C,
    skyCameraPluginSize = 0xD8
};

extern "C" RwBool _rwDeviceRegisterPlugin()
{
    RwBool success = FALSE;
    skyRasterExt = RwRasterRegisterPlugin(skyRasterPluginSize, rwID_SKY, NULL, NULL, NULL);
    if ((success = (skyRasterExt >= 0)))
    {
        D_0066C30C = RwCameraRegisterPlugin(skyCameraPluginSize, rwID_SKY, NULL, NULL, NULL);
        if ((success = (D_0066C30C >= 0)))
        {
            D_0066C338 = RwTextureRegisterPlugin(0, rwID_SKYMIPMAP, NULL, NULL, NULL);
            if ((success = (D_0066C338 >= 0)))
            {
                D_0066C338 = RwTextureRegisterPluginStream(rwID_SKYMIPMAP, func_0035B0E0, SkyMipmapStreamWrite,
                                                           SkyMipmapStreamGetSize);
                success = D_0066C338 >= 0;
            }
        }
    }
    return success;
}

extern "C" RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);

struct SkyRasterMipmapState
{
    RwUInt8 rasterState[0x14];
    RwUInt16 mipmapParameters;
};

static RwStream *SkyMipmapStreamWrite(RwStream *stream, RwInt32, const void *object, RwInt32, RwInt32)
{
    const RwTexture *texture = static_cast<const RwTexture *>(object);
    if (texture && texture->raster)
    {
        const SkyRasterMipmapState *ext = RWPLUGINOFFSETCONST(SkyRasterMipmapState, texture->raster, skyRasterExt);
        RwInt32 mipmapParameters = ext->mipmapParameters;
        if (!func_00332F40(stream, &mipmapParameters, sizeof(mipmapParameters)))
            stream = NULL;

        return stream;
    }
    return NULL;
}

static RwInt32 SkyMipmapStreamGetSize(const void *object, RwInt32, RwInt32)
{
    const RwTexture *texture = static_cast<const RwTexture *>(object);
    return texture && texture->raster ? sizeof(RwInt32) : 0;
}

// The names of these Sky mipmap controls are inferred.
static inline RwInt32 ClampTextureMipmapK(RwReal bias)
{
    RwInt32 k = static_cast<RwInt32>(bias * 16.0f);
    if (k < -0x800)
        k = -0x800;
    else if (k > 0x7FF)
        k = 0x7FF;
    return k;
}

RwReal SetDefaultMipmapK(RwReal bias)
{
    const RwInt32 k = ClampTextureMipmapK(bias);
    D_00667A90 = (D_00667A90 & ~0xFFFu) | (k & 0xFFF);
    return k * (1.0f / 16.0f);
}

RwUInt32 SetDefaultMipmapL(RwUInt32 l)
{
    if (l > 3)
        l = 3;
    D_00667A90 = (D_00667A90 & ~0x3000u) | (l << 12);
    return l;
}

RwReal GetDefaultMipmapK()
{
    RwInt32 k = D_00667A90 & 0xFFF;
    if (D_00667A90 & 0x800)
        k |= ~0xFFF;
    return k * (1.0f / 16.0f);
}

RwUInt32 GetDefaultMipmapL()
{
    return (D_00667A90 & 0x3000) >> 12;
}

RwTexture *SetTextureMipmapK(RwTexture *texture, RwReal bias)
{
    if (texture && texture->raster)
    {
        const RwInt32 k = ClampTextureMipmapK(bias);
        SkyRasterMipmapState *ext = RWPLUGINOFFSET(SkyRasterMipmapState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (ext->mipmapParameters & ~0xFFFu) | (k & 0xFFF);
        return texture;
    }

    return NULL;
}

RwTexture *SetTextureMipmapL(RwTexture *texture, RwUInt32 l)
{
    if (texture && texture->raster)
    {
        if (l > 3)
            l = 3;
        SkyRasterMipmapState *ext = RWPLUGINOFFSET(SkyRasterMipmapState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (ext->mipmapParameters & ~0x3000u) | (l << 12);
        return texture;
    }

    return NULL;
}

RwReal GetTextureMipmapK(const RwTexture *texture)
{
    if (texture && texture->raster)
    {
        const SkyRasterMipmapState *ext = RWPLUGINOFFSETCONST(SkyRasterMipmapState, texture->raster, skyRasterExt);
        RwInt32 k = ext->mipmapParameters & 0xFFF;
        if (k & 0x800)
            k |= ~0xFFF;
        return k * (1.0f / 16.0f);
    }

    return 0.0f;
}

RwInt32 GetTextureMipmapL(const RwTexture *texture)
{
    if (texture && texture->raster)
    {
        const SkyRasterMipmapState *ext = RWPLUGINOFFSETCONST(SkyRasterMipmapState, texture->raster, skyRasterExt);
        return (ext->mipmapParameters & 0x3000) >> 12;
    }

    return 0;
}
