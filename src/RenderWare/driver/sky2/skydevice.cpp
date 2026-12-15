#include <rwcore.h>
#include <string.h>

#include "RenderWare/src/plcore/baerr.h"

extern "C" RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor construct,
                                           RwPluginObjectDestructor destruct, RwPluginObjectCopy copy);
extern "C" RwInt32 RwTextureRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                                 RwPluginDataChunkWriteCallBack write, RwPluginDataChunkGetSizeCallBack size);

// The names of the Sky mipmap stream callbacks are inferred.
static RwStream *SkyMipmapStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size);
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
                D_0066C338 = RwTextureRegisterPluginStream(rwID_SKYMIPMAP, SkyMipmapStreamRead, SkyMipmapStreamWrite,
                                                           SkyMipmapStreamGetSize);
                success = D_0066C338 >= 0;
            }
        }
    }
    return success;
}

extern "C" RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern "C" RwStream *func_00332F40(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);

struct SkyTextureCacheEntry;

struct SkyRasterStreamState
{
    RwUInt8 rasterState[0x14];
    RwUInt16 mipmapParameters;
    RwUInt8 maxMipLevel; // the low byte of TEX1: the MXL field is bits 2-4
    RwUInt8 rasterState17[0x28 - 0x17];
    RwUInt32 pixelDataSize;
    RwUInt32 paletteDataSize;
    RwUInt8 rasterState30[0x36 - 0x30];
    RwUInt8 twiddlingFlags;
    RwUInt8 rasterState37[0x58 - 0x37];
    SkyTextureCacheEntry *cacheEntry;
};

static RwStream *SkyMipmapStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32, RwInt32)
{
    RwTexture *texture = static_cast<RwTexture *>(object);
    RwInt32 mipmapParameters;
    if (binaryLength == sizeof(mipmapParameters) && texture && texture->raster &&
        func_00332FE0(stream, &mipmapParameters, sizeof(mipmapParameters)))
    {
        SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
        ext->mipmapParameters = static_cast<RwUInt16>(mipmapParameters);
        return stream;
    }
    return NULL;
}

static RwStream *SkyMipmapStreamWrite(RwStream *stream, RwInt32, const void *object, RwInt32, RwInt32)
{
    const RwTexture *texture = static_cast<const RwTexture *>(object);
    if (texture && texture->raster)
    {
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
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
        SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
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
        SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, texture->raster, skyRasterExt);
        ext->mipmapParameters = (ext->mipmapParameters & ~0x3000u) | (l << 12);
        return texture;
    }

    return NULL;
}

RwReal GetTextureMipmapK(const RwTexture *texture)
{
    if (texture && texture->raster)
    {
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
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
        const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, texture->raster, skyRasterExt);
        return (ext->mipmapParameters & 0x3000) >> 12;
    }

    return 0;
}

// Sky SDK standard callbacks. The texture setter and the render-order hint are registered at 0x00600DFC and 0x00600E54.
extern "C" RwBool SkyTextureSetRaster(void *out, void *inOut, RwInt32)
{
    RwTexture *texture = static_cast<RwTexture *>(out);
    texture->raster = static_cast<RwRaster *>(inOut);
    return TRUE;
}

extern "C" void RpSkyTexCacheReleaseRaster(RwRaster *raster);

enum
{
    skyRASTER_RETAIN_PALETTE_CACHE = 0x40, // Inferred from the invalidation guard at 0x0035B37C.
    rwRASTERPALETTELOCKEDREAD = 0x08,
    rwRASTERPALETTELOCKEDWRITE = 0x10
};

extern "C" RwBool SkyRasterLockPalette(void *paletteOut, void *rasterIn, RwInt32 lockMode)
{
    RwRaster *raster = static_cast<RwRaster *>(rasterIn);
    RwUInt8 **palette = static_cast<RwUInt8 **>(paletteOut);
    if (raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8))
    {
        if (raster->cFlags & rwRASTERDONTALLOCATE)
            return FALSE;

        const RwInt32 writing = lockMode & rwRASTERLOCKWRITE;
        if (writing && !(raster->cFlags & skyRASTER_RETAIN_PALETTE_CACHE))
            RpSkyTexCacheReleaseRaster(raster);

        *palette = raster->palette;
        if (writing)
            raster->privateFlags |= rwRASTERPALETTELOCKEDWRITE;
        if (lockMode & rwRASTERLOCKREAD)
            raster->privateFlags |= rwRASTERPALETTELOCKEDREAD;
        return TRUE;
    }
    return FALSE;
}

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0
extern "C" RwInt32 func_003331D8(RwInt32 code, ...);
extern "C" RwError *func_003332A0(RwError *error);
extern "C" RwBool func_00368618(RwRaster *raster);
extern "C" void SyncDCache(void *start, void *end);

enum
{
    rwID_COREPLUGIN = 1,
    rwRASTERGAMMACORRECTED = 1,
    E_RW_INVRASTERFORMAT = 0x8000000D,
    skyCACHE_LINE_SIZE = 128
};

extern "C" RwBool SkyRasterUnlockPalette(void *, void *rasterIn, RwInt32)
{
    RwRaster *raster = static_cast<RwRaster *>(rasterIn);
    const RwUInt32 format = RwRasterGetFormat(raster);
    if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        RwUInt8 *palette = raster->palette;
        if (palette)
        {
            RwInt32 numColors;
            RwInt32 bytes;

            if (format & rwRASTERFORMATPAL4)
                numColors = 16;
            else
                numColors = 256;

            switch (format & rwRASTERFORMATPIXELFORMATMASK)
            {
            case rwRASTERFORMAT1555:
                bytes = numColors * 2;
                break;
            case rwRASTERFORMAT8888:
                bytes = numColors * 4;
                break;
            default:
                RWERRORCORE((E_RW_INVRASTERFORMAT));
                return FALSE;
            }

            if (raster->cFlags & skyRASTER_RETAIN_PALETTE_CACHE)
            {
                if ((raster->privateFlags & rwRASTERGAMMACORRECTED) != 0 &&
                    RWPLUGINOFFSET(SkyRasterStreamState, raster, skyRasterExt)->cacheEntry)
                    func_00368618(raster);
            }
            else
                SyncDCache(palette, palette + bytes + skyCACHE_LINE_SIZE - 1);

            raster->privateFlags &= ~(rwRASTERPALETTELOCKEDREAD | rwRASTERPALETTELOCKEDWRITE);
        }
        return TRUE;
    }
    return FALSE;
}

extern "C" RwBool SkyHintRenderFront2Back(void *, void *, RwInt32)
{
    return TRUE;
}

extern "C" RwBool SkyNoStandard(void *, void *, RwInt32)
{
    return FALSE;
}

extern "C" RwUInt32 _rwStringStreamGetSize(const RwChar *string);

enum
{
    rwCHUNKHEADERSIZE = 12,
    skyNATIVE_TEXTURE_HEADER_SIZE = 8,
    skyNATIVE_RASTER_HEADER_SIZE = 0x40
};

// Name inferred: the device's rwSTANDARDRASTERGETMIPLEVELS query.
// Near-miss: the game places the missing-extension case last (0x0035B53C), storing the count of 1 it already has in
// $v0 and returning; here it shares the other paths' store
extern "C" RwBool SkyRasterGetMipLevels(void *out, void *rasterIn, RwInt32)
{
    RwInt32 *numMipLevels = static_cast<RwInt32 *>(out);
    RwRaster *raster = static_cast<RwRaster *>(rasterIn);
    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);

    if (raster->cpPixels)
    {
        RwInt32 levels;

        if (raster->cFormat & (rwRASTERFORMATMIPMAP >> 8))
        {
            levels = 1;
            if (ext)
                levels = (ext->maxMipLevel >> 2) + 1;
        }
        else
            levels = 1;

        *numMipLevels = levels;
        return TRUE;
    }

    return FALSE;
}

// The texture and raster chunks are written at 0x003579A0, 0x00357A20, 0x00357464 and 0x00357498.
extern "C" RwBool SkyNativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32)
{
    const RwTexture *texture = static_cast<RwTexture *>(textureIn);
    RwUInt32 *size = static_cast<RwUInt32 *>(sizeOut);

    *size = rwCHUNKHEADERSIZE + skyNATIVE_TEXTURE_HEADER_SIZE;
    *size += rwCHUNKHEADERSIZE + _rwStringStreamGetSize(texture->name);
    const RwUInt32 maskSize = _rwStringStreamGetSize(texture->mask);
    const RwRaster *raster = texture->raster;
    *size += rwCHUNKHEADERSIZE + maskSize;

    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    *size = ext->pixelDataSize + ext->paletteDataSize + *size + 3 * rwCHUNKHEADERSIZE + skyNATIVE_RASTER_HEADER_SIZE;
    return TRUE;
}

extern "C" RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern "C" const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
extern "C" RwRaster *func_00357340(RwStream *stream, RwRaster *raster, RwUInt32 size);

struct SkyNativeTextureHeader
{
    RwChar platform[4];
    RwUInt32 filterAddressing;
};

enum { rwLIBRARYCURRENTVERSION = 0x36003, rwLIBRARYBUILD = 0xFFFF };

// The native texture chunk starts with the four-byte platform tag (0x003579B4).
extern "C" RwBool SkyNativeTextureWrite(void *streamIn, void *textureIn, RwInt32)
{
    RwStream *stream = static_cast<RwStream *>(streamIn);
    RwTexture *texture = static_cast<RwTexture *>(textureIn);
    RwRaster *raster = texture->raster;
    if (!func_00332E50(stream, rwID_STRUCT, sizeof(SkyNativeTextureHeader), rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD))
        return FALSE;

    SkyNativeTextureHeader header;
    memcpy(header.platform, "PS2", sizeof(header.platform));
    header.filterAddressing = texture->filterAddressing & 0xFFFF;
    if (!RwStreamWrite(stream, &header, sizeof(header)))
        return FALSE;
    if (!_rwStringStreamWrite(texture->name, stream))
        return FALSE;
    if (!_rwStringStreamWrite(texture->mask, stream))
        return FALSE;

    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    const RwUInt32 rasterSize = ext->pixelDataSize + ext->paletteDataSize + 2 * rwCHUNKHEADERSIZE + skyNATIVE_RASTER_HEADER_SIZE;
    if (!func_00332E50(stream, rwID_STRUCT, rasterSize, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD))
        return FALSE;

    return func_00357340(stream, raster, rasterSize) != NULL;
}

enum
{
    skyRASTERTWIDDLED8 = 0x2,
    skyRASTERTWIDDLED4 = 0x4
};

extern "C" RwBool _skyRasterGetTwiddling(const RwRaster *raster)
{
    const SkyRasterStreamState *ext = RWPLUGINOFFSETCONST(SkyRasterStreamState, raster, skyRasterExt);
    return (ext->twiddlingFlags & (skyRASTERTWIDDLED8 | skyRASTERTWIDDLED4)) != 0;
}

// The driver sets the palette format bit before applying the disable request (0x0035AC98, 0x0035ACC0).
extern "C" RwRaster *_skyRasterSetTwiddling(RwRaster *raster, RwBool enabled)
{
    SkyRasterStreamState *ext = RWPLUGINOFFSET(SkyRasterStreamState, raster, skyRasterExt);
    const RwUInt32 format = RwRasterGetFormat(raster);
    if (format & rwRASTERFORMATPAL8)
    {
        ext->twiddlingFlags |= skyRASTERTWIDDLED8;
        if (!enabled)
            ext->twiddlingFlags &= ~skyRASTERTWIDDLED8;
        return raster;
    }
    else if (format & rwRASTERFORMATPAL4)
    {
        ext->twiddlingFlags |= skyRASTERTWIDDLED4;
        if (!enabled)
            ext->twiddlingFlags &= ~skyRASTERTWIDDLED4;
        return raster;
    }
    return NULL;
}
