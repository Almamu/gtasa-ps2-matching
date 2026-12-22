#include <rwcore.h>
#include <string.h>

#include "RenderWare/src/plcore/baerr.h"

// The SDK Sky reader calls _rwStringStreamFindAndRead here (0x00357B08).
extern RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
extern RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 length);
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


struct SkyNativeTextureReadHeader
{
    RwUInt32 platform;
    RwInt32 filterAddressing;
};

enum
{
    skyNativeTexturePlatform = 0x00325350, // The PS2 tag is read as a word at 0x00357AF0.
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwID_COREPLUGIN = 1,
    rwTEXTURESTREAMNAMELENGTH = 128,
    E_RW_BADVERSION = 0x80000004
};

RwBool SkyNativeTextureRead(void *streamIn, void *textureOut, RwInt32 unused)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture **texture = (RwTexture **)textureOut;
    RwUInt32 length, version;
    RwBool success;

    *texture = NULL;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return FALSE;

    success = version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION;
    if (success)
    {
        struct SkyNativeTextureReadHeader header;
        RwChar name[rwTEXTURESTREAMNAMELENGTH];
        RwChar mask[rwTEXTURESTREAMNAMELENGTH];
        RwRaster *raster;
        RwTexture *result;
        RwInt32 u, v;

        memset(&header, 0, sizeof(header));
        if (RwStreamRead(stream, &header, length) != length)
            return FALSE;
        if (header.platform != skyNativeTexturePlatform)
            return FALSE;
        if (!_rwStringStreamFindAndRead(name, stream))
            return FALSE;
        if (!_rwStringStreamFindAndRead(mask, stream))
            return FALSE;
        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
            return FALSE;

        if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
        {
            raster = readTEXFromStream(stream, length);
            if (!raster)
                return FALSE;
        }
        else
        {
            RwError error;
            error.pluginID = rwID_COREPLUGIN;
            error.errorCode = _rwerror(E_RW_BADVERSION);
            RwErrorSet(&error);
            return FALSE;
        }

        *texture = RwTextureCreate(raster);
        if (!*texture)
        {
            RwRasterDestroy(raster);
            return FALSE;
        }

        RwTextureSetName(*texture, name);
        RwTextureSetMaskName(*texture, mask);
        result = *texture;
        RwTextureSetFilterMode(result, header.filterAddressing & rwTEXTUREFILTERMODEMASK);
        u = (header.filterAddressing >> 8) & 0xF;
        v = (header.filterAddressing >> 12) & 0xF;
        if (v == 0)
            v = u;
        RwTextureSetAddressingU(result, u);
        RwTextureSetAddressingV(result, v);
    }
    else
    {
        RWERRORCORE((E_RW_BADVERSION));
    }

    return success;
}

extern RwInt32 skyRasterExt;
extern RwInt32 skyMaxMipLevels; /* the mip levels RwRasterCreate gives a raster (basky.c) */
extern RwInt32 skyReadingOldNativeTexture; /* set while creating the raster of a version 0 or 1 stream */
extern void SyncDCache(void *start, void *end);

/* The Sky raster's plugin data as the stream holds it (names from the SDK's _SkyRasterExt) */
typedef struct SkyRasterExt SkyRasterExt;
struct SkyRasterExt
{
    RwInt32 dmaRefCount;
    RwInt32 dmaClrCount;
    RwUInt32 lsb;
    RwUInt32 msb;
    RwUInt32 palOffset;
    RwUInt16 mipmapKL;
    RwUInt8 maxMipLevel;
    RwUInt8 unused;
    RwUInt32 miptbp1Lsb;
    RwUInt32 miptbp1Msb;
    RwUInt32 miptbp2Lsb;
    RwUInt32 miptbp2Msb;
    RwUInt32 sysMemSize;
    RwUInt32 sysMemPalSize;
    RwUInt32 nTexCacheSize;
    RwUInt8 cpPixelsLocked;
    RwUInt8 lockedMipLevel;
    RwUInt8 flags;
};

#define RASTEREXTFROMRASTER(raster) ((SkyRasterExt *)(((RwUInt8 *)(raster)) + skyRasterExt))

/* The native raster's header in the stream */
typedef struct SkyNativeRasterHeader SkyNativeRasterHeader;
struct SkyNativeRasterHeader
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwUInt16 rasterFormat;
    RwUInt16 version;
    RwUInt32 lsb;
    RwUInt32 msb;
    RwUInt32 palOffset;
    RwUInt32 maxMipLevel;
    RwUInt32 miptbp1Lsb;
    RwUInt32 miptbp1Msb;
    RwUInt32 miptbp2Lsb;
    RwUInt32 miptbp2Msb;
    RwUInt32 sysMemSize;
    RwUInt32 sysMemPalSize;
    RwUInt32 nTexCacheSize;
    RwUInt32 mipmapKL; /* a word in the stream: the raster takes its low half (0x00357754) */
};

/* Reads a native raster: its header, then its pixels (and palette) chunk. Defined after SkyNativeTextureRead, its only
 * caller, which calls it out of line (0x00357B54); the unit's frame layout (each error's RwError in its own slot,
 * 0x003578F8 and 0x00357928) needs -fstrict-aliasing */
RwRaster *readTEXFromStream(RwStream *stream, RwUInt32 unused)
{
    SkyNativeRasterHeader header;
    RwUInt32 length, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        return NULL;

    if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
    {
        RwRaster *raster;
        SkyRasterExt *ext;
        RwInt32 mipLevels;

        memset(&header, 0, sizeof(header));
        if (!RwStreamReadInt32(stream, (RwInt32 *)&header, length))
            return NULL;

        if (header.version < 2)
            skyReadingOldNativeTexture = 1;
        mipLevels = skyMaxMipLevels;
        skyMaxMipLevels = (header.maxMipLevel >> 2) + 1;
        raster = RwRasterCreate(header.width, header.height, header.depth, header.rasterFormat);
        skyMaxMipLevels = mipLevels;
        skyReadingOldNativeTexture = 0;
        if (!raster)
            return NULL;

        ext = RASTEREXTFROMRASTER(raster);
        ext->lsb = header.lsb;
        ext->msb = header.msb;
        ext->palOffset = header.palOffset;
        ext->maxMipLevel = (RwUInt8)header.maxMipLevel;
        ext->miptbp1Lsb = header.miptbp1Lsb;
        ext->miptbp1Msb = header.miptbp1Msb;
        ext->miptbp2Lsb = header.miptbp2Lsb;
        ext->miptbp2Msb = header.miptbp2Msb;
        ext->sysMemSize = header.sysMemSize;
        ext->sysMemPalSize = header.sysMemPalSize;
        ext->nTexCacheSize = header.nTexCacheSize;
        ext->mipmapKL = header.mipmapKL;

        if (header.version < 2)
        {
            raster->palette = raster->cpPixels + ext->sysMemSize;
            if (header.version == 1)
            {
                if (ext->flags & 1)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                ext->flags |= 2;
            }
            else
            {
                if (ext->flags & 1)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                ext->flags &= ~2;
            }
        }

        if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version))
        {
            RwRasterDestroy(raster);
            return NULL;
        }

        if (version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION)
        {
            if (header.version < 2)
            {
                RwUInt32 size = RwStreamRead(stream, raster->cpPixels, length);

                if (size != length)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                SyncDCache(raster->cpPixels, raster->cpPixels + size + 127);
            }
            else if (header.version == 2)
            {
                if (RwStreamRead(stream, ((RwUInt8 **)raster->originalPixels)[1], ext->sysMemSize) != ext->sysMemSize)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                if (ext->sysMemPalSize &&
                    RwStreamRead(stream, raster->palette - 80, ext->sysMemPalSize) != ext->sysMemPalSize)
                {
                    RwRasterDestroy(raster);
                    return NULL;
                }
                SyncDCache(((RwUInt8 **)raster->originalPixels)[1], raster->palette - 80 + ext->sysMemPalSize + 127);
            }
            else
            {
                RwRasterDestroy(raster);
                return NULL;
            }
        }
        else
        {
            RWERRORCORE((E_RW_BADVERSION));
            return NULL;
        }

        return raster;
    }
    else
    {
        RWERRORCORE((E_RW_BADVERSION));
        return NULL;
    }
}

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *data, RwUInt32 numBytes);

/* The DMA packets a raster's originalPixels points to: the first word is the mip level count; each level's packet holds
 * its pixels' address in its second word */
typedef struct SkyRasterPacket SkyRasterPacket;
struct SkyRasterPacket
{
    RwUInt32 numLevels;
    RwUInt8 *pixels;
    RwUInt8 pad[56];
};

/* Writes a native raster: readTEXFromStream's header, then the pixels and palette chunk (name invented after it).
 * SkyNativeTextureWrite calls it (0x00357A34). Its palette copy is unrolled by four (0x003575A8): the unit is built with
 * -funroll-loops -freduce-all-givs */
RwRaster *writeTEXToStream(RwStream *stream, RwRaster *raster, RwUInt32 size)
{
    SkyNativeRasterHeader header;
    SkyRasterExt *ext;
    RwUInt32 dataSize;

    if (raster->privateFlags & 0x1E)
        return NULL;

    ext = RASTEREXTFROMRASTER(raster);
    dataSize = ext->sysMemSize + ext->sysMemPalSize;
    header.width = raster->width;
    header.height = raster->height;
    header.depth = raster->depth;
    header.rasterFormat = raster->cType | (raster->cFormat << 8);
    header.version = 0;
    if (ext->flags == 2 && raster->depth == 8)
        header.version = 1;
    if (ext->flags & 1)
        header.version = 2;
    header.lsb = ext->lsb;
    header.msb = ext->msb;
    header.palOffset = ext->palOffset;
    header.maxMipLevel = ext->maxMipLevel;
    header.miptbp1Lsb = ext->miptbp1Lsb;
    header.miptbp1Msb = ext->miptbp1Msb;
    header.miptbp2Lsb = ext->miptbp2Lsb;
    header.miptbp2Msb = ext->miptbp2Msb;
    header.sysMemSize = ext->sysMemSize;
    header.sysMemPalSize = ext->sysMemPalSize;
    header.nTexCacheSize = ext->nTexCacheSize;
    header.mipmapKL = ext->mipmapKL;

    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, sizeof(header), rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&header, sizeof(header)))
        return NULL;
    if (!_rwStreamWriteVersionedChunkHeader(stream, rwID_STRUCT, dataSize, rwLIBRARYCURRENTVERSION, 0xFFFF))
        return NULL;

    if (header.version < 2)
    {
        if (!RwStreamWrite(stream, raster->cpPixels, dataSize))
            return NULL;
    }
    else if (header.version == 2)
    {
        if (!RwStreamWrite(stream, ((SkyRasterPacket *)raster->originalPixels)->pixels, ext->sysMemSize))
            return NULL;
        if (raster->cFlags & 0x40)
        {
            SkyRasterPacket *packets = (SkyRasterPacket *)raster->originalPixels;
            RwUInt128 *src = (RwUInt128 *)raster->palette;
            RwUInt128 *dst = (RwUInt128 *)packets[packets->numLevels].pixels;

            if (dst != src)
            {
                RwInt32 n;

                for (n = ext->sysMemPalSize - 80; n; n -= sizeof(RwUInt128))
                    *dst++ = *src++;
            }
        }
        if (ext->sysMemPalSize && !RwStreamWrite(stream, raster->palette - 80, ext->sysMemPalSize))
            return NULL;
    }
    else
        return NULL;

    return raster;
}
