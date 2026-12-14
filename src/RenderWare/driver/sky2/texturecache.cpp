#include <rwcore.h>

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
    RwUInt8 rasterState[0x17];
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
