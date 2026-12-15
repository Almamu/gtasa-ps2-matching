#include <rwcore.h>
#include <eetypes.h>

typedef void (*SkyRasterCacheUploadCallBack)(RwRaster *raster, RwBool lock);
typedef void (*SkyCacheReleaseCallBack)(RwRaster *raster);

struct SkyTextureCacheEntry
{
    RwRaster *raster;
    RwInt32 base;
    RwInt32 size;
};

struct SkyTextureCache
{
    RwBool enabled;
    RwUInt32 newestEntry;
    RwUInt32 oldestEntry;
    RwUInt32 entryCapacity;
    RwUInt32 lastLockedEntry;
    SkyTextureCacheEntry *entries;
    RwInt32 base;
    RwInt32 size;
    SkyRasterCacheUploadCallBack uploadRaster;
    RwRaster *lastUploadedRaster;
    RwBool useContext2;
    RwUInt32 context1Entry;
    RwUInt32 context2Entry;
    RwInt32 initialBase;
    SkyCacheReleaseCallBack releaseRaster;
};

extern SkyTextureCache D_00601180;

// Sky texture cache names are inferred.
RwBool SetTextureCacheDisabled(RwBool disabled)
{
    if (D_00601180.base == -1)
    {
        D_00601180.enabled = !disabled;
        return TRUE;
    }
    return FALSE;
}

RwInt32 GetTextureCacheBase()
{
    return D_00601180.base;
}

RwInt32 GetTextureCacheSize()
{
    return D_00601180.size;
}

RwBool SetRasterCacheUploadCallBack(SkyRasterCacheUploadCallBack callback)
{
    D_00601180.uploadRaster = callback;
    return TRUE;
}

SkyRasterCacheUploadCallBack GetRasterCacheUploadCallBack()
{
    return D_00601180.uploadRaster;
}

extern RwInt32 skyRasterExt;
extern RwRaster *D_0066C310;

static const RwUInt32 noCacheEntry = 0xFFFFFFFFu;

struct SkyRasterCacheLink
{
    RwUInt8 rasterState[8];
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
    RwUInt32 clutOffset;
    RwUInt8 tex1State[3];
    RwUInt8 cacheLocked;
    RwUInt8 rasterRegistersAndState[0x40];
    SkyTextureCacheEntry *cacheEntry;
};

void FlushTextureCache()
{
    if (!D_00601180.enabled)
        return;

    if (D_00601180.newestEntry != noCacheEntry)
    {
        RwUInt32 index = D_00601180.oldestEntry - 1;
        do
        {
            ++index;
            if (index == D_00601180.lastLockedEntry)
                index = 0;

            RwRaster *raster = D_00601180.entries[index].raster;
            if (raster)
            {
                SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
                ext->cacheEntry = NULL;
                if (D_00601180.entries[index].raster == D_00601180.lastUploadedRaster)
                    D_00601180.lastUploadedRaster = NULL;
                D_00601180.entries[index].raster = NULL;
            }
        } while (index != D_00601180.newestEntry);
    }

    D_0066C310 = NULL;
    D_00601180.newestEntry = noCacheEntry;
    D_00601180.oldestEntry = noCacheEntry;
}

RwBool SetTextureCacheBase(RwInt32 base)
{
    if (D_00601180.base == -1 || !D_00601180.enabled)
        return FALSE;

    // Round up to the texture cache allocation boundary.
    base = (base + 0x7FF) & ~0x7FF;
    const RwInt32 end = D_00601180.lastLockedEntry != D_00601180.entryCapacity
                          ? D_00601180.entries[D_00601180.lastLockedEntry].base
                          : D_00601180.base + D_00601180.size;
    if (base < D_00601180.initialBase || base >= end)
        return FALSE;

    FlushTextureCache();
    D_00601180.size -= base - D_00601180.base;
    D_00601180.base = base;
    return TRUE;
}

void ClearTextureCacheLocks()
{
    if (!D_00601180.enabled)
        return;

    for (RwUInt32 index = D_00601180.lastLockedEntry; index < D_00601180.entryCapacity; ++index)
    {
        RwRaster *raster = D_00601180.entries[index].raster;
        if (raster)
        {
            SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
            ext->cacheLocked = FALSE;
            ext->cacheEntry = NULL;
            if (D_00601180.entries[index].raster == D_00601180.lastUploadedRaster)
                D_00601180.lastUploadedRaster = NULL;
            D_00601180.entries[index].raster = NULL;
        }
    }

    D_00601180.lastLockedEntry = D_00601180.entryCapacity;
}

// Name inferred from the cache-disabled guard and the raster presence flag at 0x00369900.
RwRaster *SetRasterCachePresent(RwRaster *raster, RwBool present)
{
    if (!D_00601180.enabled)
    {
        SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
        // With cache management disabled, the link slot holds a presence sentinel (0x0036992C).
        ext->cacheEntry = reinterpret_cast<SkyTextureCacheEntry *>(static_cast<RwUInt32>(present != FALSE));
        return raster;
    }
    return NULL;
}

// The retail SDK leaves the cache frame-end hook empty (0x00369AC0).
extern "C" void skyTexCacheEndFrame()
{
}

extern "C" RwBool RpSkyTexCacheSetReleaseCallBack(SkyCacheReleaseCallBack callback)
{
    D_00601180.releaseRaster = callback;
    return TRUE;
}

extern "C" SkyCacheReleaseCallBack RpSkyTexCacheGetReleaseCallBack()
{
    return D_00601180.releaseRaster;
}

extern "C" RwBool skyTexCacheCloseCache()
{
    if (D_00601180.enabled)
    {
        RwUInt32 index = D_00601180.oldestEntry;
        while (index != D_00601180.newestEntry)
        {
            RwRaster *raster = D_00601180.entries[index].raster;
            if (raster)
                RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt)->cacheEntry = NULL;
            index = (index + 1) % D_00601180.lastLockedEntry;
        }
        // The locked entries also clear the raster lock flag (0x00368598).
        for (index = D_00601180.lastLockedEntry; index < D_00601180.entryCapacity; ++index)
        {
            RwRaster *raster = D_00601180.entries[index].raster;
            if (raster)
            {
                SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
                ext->cacheLocked = FALSE;
                ext->cacheEntry = NULL;
            }
        }
        RwFree(D_00601180.entries);
    }

    D_00601180.enabled = TRUE;
    D_00601180.releaseRaster = NULL;
    D_00601180.newestEntry = 0;
    D_00601180.oldestEntry = 0;
    D_00601180.entryCapacity = 0;
    D_00601180.lastLockedEntry = 0;
    D_00601180.entries = NULL;
    D_00601180.base = -1;
    D_00601180.initialBase = -1;
    D_00601180.uploadRaster = NULL;
    D_00601180.lastUploadedRaster = NULL;
    D_00601180.size = -1;
    return TRUE;
}

extern "C" RwInt32 RpSkyTexCacheGetStartAddress()
{
    return D_00601180.base;
}

// The SDK installs this callback when the texture cache is disabled (0x00368480).
extern "C" void _skyTexCacheNullUploadRaster(RwRaster *, RwBool)
{
}

extern "C" void RpSkyTexCacheReleaseRaster(RwRaster *raster)
{
    SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
    if (D_00601180.enabled)
    {
        if (ext->cacheEntry)
        {
            RwUInt32 index;
            ext->cacheEntry->raster = NULL;
            index = ext->cacheEntry - D_00601180.entries;

            // Raster access records the entry for each GS context (0x00368B44 and 0x00368B5C).
            if (index == D_00601180.context1Entry)
                D_00601180.context1Entry = noCacheEntry;
            if (index == D_00601180.context2Entry)
                D_00601180.context2Entry = noCacheEntry;

            if (index == D_00601180.newestEntry)
            {
                for (;;)
                {
                    if (D_00601180.newestEntry == D_00601180.oldestEntry ||
                        D_00601180.entries[D_00601180.newestEntry].raster)
                        break;
                    if (D_00601180.newestEntry == 0)
                        D_00601180.newestEntry = D_00601180.lastLockedEntry;
                    --D_00601180.newestEntry;
                }
            }
            else if (index == D_00601180.oldestEntry)
            {
                while (D_00601180.newestEntry != D_00601180.oldestEntry &&
                       !D_00601180.entries[D_00601180.oldestEntry].raster)
                {
                    if (++D_00601180.oldestEntry == D_00601180.lastLockedEntry)
                        D_00601180.oldestEntry = 0;
                }
            }

            if (!D_00601180.entries[D_00601180.newestEntry].raster)
            {
                D_00601180.newestEntry = noCacheEntry;
                D_00601180.oldestEntry = noCacheEntry;
            }
        }
    }
    else if (D_00601180.releaseRaster && ext->cacheEntry)
        D_00601180.releaseRaster(raster);

    ext->cacheEntry = NULL;
    if (raster == D_00601180.lastUploadedRaster)
        D_00601180.lastUploadedRaster = NULL;
}

// Uploads a raster that isn't in the cache yet and points its TEX0 base and CLUT pointers at its cache entry
extern "C" void func_003695B0(RwRaster *raster)
{
    SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);

    if (raster == D_00601180.lastUploadedRaster)
        return;
    if (raster->cType & rwRASTERDONTALLOCATE)
        return;
    if (!raster->cpPixels)
        return;
    if (ext->cacheEntry)
        return;

    D_00601180.uploadRaster(raster, TRUE);
    if (ext->cacheEntry && D_00601180.enabled)
    {
        RwUInt32 basePointer = static_cast<RwUInt32>(ext->cacheEntry->base) >> 6;
        ext->tex0Low = (ext->tex0Low & ~0x3FFFu) | (basePointer & 0x3FFF);
        basePointer += ext->clutOffset;
        ext->tex0High = (ext->tex0High & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
    }
}

// RenderWare's MAKE128: a DMA quadword from its two 64-bit halves (pcpyld, the high half first)
#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))

extern "C" void SyncDCache(void *start, void *end);
extern RwUInt128 D_0082A880;

// Builds the DMA chain that uploads size bytes from address to the GS in IMAGE transfers of at most 0x7FEE quadwords,
// in the 64-byte aligned buffer.
// Not matching yet (the packet layout is the game's): it keeps the per-chunk tag fields unfolded inside the loop
// (EOP and the REF id are shifted at run time, 0x00369B80-0x00369B8C), recomputes the chunk count every iteration, and
// keeps the cnt tag and the IMAGE flag in saved registers
extern "C" void *func_00369AC8(void *buffer, RwUInt32 address, long size, RwUInt8)
{
    RwUInt128 *packet = (RwUInt128 *)(((RwUInt32)buffer + 0x3F) & ~0x3F);
    RwInt32 qwc = (RwInt32)((size + 15) >> 4);
    const RwInt32 total = qwc;
    RwUInt128 cnt;
    RwInt32 i;

    MAKE128(cnt, (u_long)0x50000001 << 32, 0x10000001);

    for (i = 0; i < (total + 0x7FED) / 0x7FEE; i++)
    {
        RwUInt128 qword;
        RwUInt32 n = qwc > 0x7FEE ? 0x7FEE : qwc;

        *packet++ = cnt;
        MAKE128(qword, 0, (u_long)(n | (0 << 15)) | ((u_long)2 << 58));
        *packet++ = qword;
        MAKE128(qword, (u_long)(n | 0x50000000) << 32, (u_long)(n | (3 << 28)) | ((u_long)address << 32));
        *packet++ = qword;

        address += 0x7FEE * 16;
        qwc -= 0x7FEE;
    }

    {
        RwUInt128 qword;

        MAKE128(qword, (u_long)0x50000002 << 32, 0x60000002);
        *packet++ = qword;
        MAKE128(qword, 0xE, ((u_long)1 << 60) | 0x8001);
        *packet++ = qword;
        *packet++ = D_0082A880;
    }

    SyncDCache((void *)(((RwUInt32)buffer + 0x3F) & ~0x3F), (RwUInt8 *)packet + 127);
    return buffer;
}
