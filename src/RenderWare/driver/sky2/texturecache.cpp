#include <rwcore.h>
#include <eetypes.h>
#include <libgraph.h>
#include <eekernel.h>

// RenderWare's MAKE128: a DMA quadword from its two 64-bit halves (pcpyld, the high half first)
#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))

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

// The texture cache (name unknown): off until the device starts it
SkyTextureCache D_00601180 = {TRUE, 0, 0, 0, 0, NULL, -1, -1, NULL, NULL, FALSE, (RwUInt32)-1, (RwUInt32)-1, -1, NULL};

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

// The Sky raster's plugin data (basky.c's SkyRasterExt)
struct SkyRasterExt
{
    RwInt32 dmaRefCount; // DMA chains still referencing the raster
    RwInt32 dmaClrCount;
    RwUInt32 lsb; // TEX0
    RwUInt32 msb;
    RwUInt32 palOffset;
    RwUInt16 mipmapKL;   // TEX1's K (12 bits) and L (2 bits)
    RwUInt8 maxMipLevel; // TEX1's MXL and MTBA bits, in place
    RwUInt8 cacheLocked;
    RwUInt32 miptbp1Lsb;
    RwUInt32 miptbp1Msb;
    RwUInt32 miptbp2Lsb;
    RwUInt32 miptbp2Msb;
    RwUInt32 sysMemSize;
    RwUInt32 sysMemPalSize;
    RwUInt32 nTexCacheSize; // the GS memory the raster takes in the cache
    RwUInt8 cpPixelsLocked; // the raster keeps its pixels, and its upload chains with them
    RwUInt8 lockedMipLevel;
    RwUInt8 flags; // 1: the pixels are a DMA chain (originalPixels); 2, 4: PSMT8 and PSMT4 sent as PSMCT32 and PSMCT16
    RwUInt8 pad37;
    void *palette;      // the palette's upload chain
    void *mipPixels[7]; // and each level's
    SkyTextureCacheEntry *cacheEntry;
};

#define EXTFROMRASTER(raster) RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt)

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
                SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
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
            SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
            ext->cacheLocked = FALSE;
            ext->cacheEntry = NULL;
            if (D_00601180.entries[index].raster == D_00601180.lastUploadedRaster)
                D_00601180.lastUploadedRaster = NULL;
            D_00601180.entries[index].raster = NULL;
        }
    }

    D_00601180.lastLockedEntry = D_00601180.entryCapacity;
}

extern "C" int D_00667AF0 = 196; // the texture cache's entry count (skeleton.cpp)
extern "C" void func_003675B8(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

// Locks a raster into the top of the texture cache (uploading it there) or releases it. The cache below the locked
// entries is flushed first, as FlushTextureCache does (without forgetting the last raster set, D_0066C310).
// The locked entry's base is worked out in each arm (0x00369120, the subtraction in both, the store shared).
// The lock and unlock paths share the entry index; the flush uses a separate cache-address copy (0x00369064).
RwBool SetRasterCacheLock(RwRaster *raster, RwBool lock)
{
    RwUInt32 index;
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster->parent, skyRasterExt);

    if (D_00601180.enabled)
    {
        if (lock)
        {
            SkyTextureCacheEntry *entry;
            RwUInt32 size;
            RwInt32 base;

            if (ext->cacheLocked)
                return TRUE;
            if (D_00601180.lastLockedEntry < 7)
                return FALSE;
            if (static_cast<RwUInt32>(D_00601180.entries[D_00601180.lastLockedEntry].base - D_00601180.base) <
                ext->nTexCacheSize)
                return FALSE;

            if (D_00601180.newestEntry != noCacheEntry)
            {
                index = D_00601180.oldestEntry - 1;
                do
                {
                    ++index;
                    if (index == D_00601180.lastLockedEntry)
                        index = 0;

                    RwRaster *cached = D_00601180.entries[index].raster;
                    if (cached)
                    {
                        RWPLUGINOFFSET(SkyRasterExt, cached, skyRasterExt)->cacheEntry = NULL;
                        if (D_00601180.entries[index].raster == D_00601180.lastUploadedRaster)
                            D_00601180.lastUploadedRaster = NULL;
                        D_00601180.entries[index].raster = NULL;
                    }
                } while (index != D_00601180.newestEntry);
            }
            D_00601180.newestEntry = noCacheEntry;
            D_00601180.oldestEntry = noCacheEntry;

            index = D_00601180.lastLockedEntry - 1;
            D_00601180.entries[index].raster = raster;
            entry = &D_00601180.entries[index];
            size = ext->nTexCacheSize;
            if (D_00601180.lastLockedEntry == static_cast<RwUInt32>(D_00667AF0))
                base = D_00601180.base + D_00601180.size - size;
            else
                base = D_00601180.entries[D_00601180.lastLockedEntry].base - size;
            entry->base = base;
            D_00601180.entries[index].size = ext->nTexCacheSize;
            D_00601180.lastLockedEntry = index;
            ext->cacheEntry = &D_00601180.entries[index];
            ext->cacheLocked = TRUE;

            if (!(raster->cType & rwRASTERDONTALLOCATE) && raster->cpPixels)
                func_003675B8(raster, D_00601180.entries[index].base, 0);

            RwUInt32 basePointer = static_cast<RwUInt32>(ext->cacheEntry->base) >> 6;
            ext->lsb = (ext->lsb & ~0x3FFFu) | (basePointer & 0x3FFF);
            basePointer += ext->palOffset;
            ext->msb = (ext->msb & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
        }
        else
        {
            if (!ext->cacheLocked)
                return TRUE;

            ext->cacheLocked = FALSE;
            ext->cacheEntry->raster = NULL;
            index = ext->cacheEntry - D_00601180.entries;
            ext->cacheEntry = NULL;
            if (D_00601180.lastUploadedRaster == raster)
                D_00601180.lastUploadedRaster = NULL;

            // Unlocking the lowest locked entry gives back the free entries above it
            if (index == D_00601180.lastLockedEntry)
            {
                while (D_00601180.lastLockedEntry < static_cast<RwUInt32>(D_00667AF0) &&
                       !D_00601180.entries[D_00601180.lastLockedEntry].raster)
                    ++D_00601180.lastLockedEntry;
            }
        }
        return TRUE;
    }

    return FALSE;
}

// Name inferred from the cache-disabled guard and the raster presence flag at 0x00369900.
RwRaster *SetRasterCachePresent(RwRaster *raster, RwBool present)
{
    if (!D_00601180.enabled)
    {
        SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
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
                RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt)->cacheEntry = NULL;
            index = (index + 1) % D_00601180.lastLockedEntry;
        }
        // The locked entries also clear the raster lock flag (0x00368598).
        for (index = D_00601180.lastLockedEntry; index < D_00601180.entryCapacity; ++index)
        {
            RwRaster *raster = D_00601180.entries[index].raster;
            if (raster)
            {
                SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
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

extern "C" void _skyTexCacheNullUploadRaster(RwRaster *, RwBool);
extern "C" void func_00367EC8(RwRaster *raster, RwBool lock);
RwInt32 D_00667AF4 = 0;
// two words after it that nothing refers to, both 1 (names unknown)
RwInt32 D_00667AF8 = 1;
RwInt32 D_00667AFC = 1;

// The upload packet's fixed qwords: TEXFLUSH, TRXPOS, TRXDIR and its GIF tag (A+D, five registers).
RwUInt128 D_0082A880[4];

// Name inferred, as skyTexCacheCloseCache's counterpart: the cache takes the GS memory from base to base + size.
// The upload packet's fixed qwords are stored as each is made, the GIF tag first, its halves set up beforehand
// (0x00368490).
extern "C" RwBool skyTexCacheOpenCache(RwInt32 base, RwInt32 size)
{
    D_00601180.base = base;
    D_00601180.initialBase = base;
    D_00601180.size = size;
    D_00667AF4 = 0;

    if (D_00601180.enabled)
    {
        D_00601180.entries =
            static_cast<SkyTextureCacheEntry *>(RwMalloc(D_00667AF0 * sizeof(SkyTextureCacheEntry), 0x40411));
        if (!D_00601180.entries)
            return FALSE;

        D_00601180.newestEntry = noCacheEntry;
        D_00601180.oldestEntry = noCacheEntry;
        D_00601180.entryCapacity = D_00667AF0;
        D_00601180.lastLockedEntry = D_00667AF0;
        D_00601180.uploadRaster = func_00367EC8;
        D_00601180.lastUploadedRaster = NULL;
        D_00601180.context1Entry = noCacheEntry;
        D_00601180.context2Entry = noCacheEntry;
    }
    else
        D_00601180.uploadRaster = _skyTexCacheNullUploadRaster;

    {
        RwUInt128 texflush, trxpos, trxdir, giftag;
        u_long tmp, tmp1;

        tmp = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
        tmp1 = SCE_GIF_PACKED_AD;
        MAKE128(giftag, tmp1, tmp);
        D_0082A880[3] = giftag;
        MAKE128(texflush, SCE_GS_TEXFLUSH, 0);
        D_0082A880[0] = texflush;
        MAKE128(trxpos, SCE_GS_TRXPOS, 0);
        D_0082A880[1] = trxpos;
        MAKE128(trxdir, SCE_GS_TRXDIR, 0);
        D_0082A880[2] = trxdir;
    }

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
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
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

extern "C" RwBool func_0034E968(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *D_0066C270;
extern u_long D_00667A50; // the GS TEX1 register shadow
extern RwInt32 D_00667A7C;
extern sceGsDBuffDc D_008299A0; // the double buffer at the start of skygraphics.cpp's flip data

#define ADD_TO_PKT(q) MACRO_START { *D_0066C270++ = (q); } MACRO_STOP

// Sends the last uploaded raster's TEX0, TEX1 and MIPTBP registers again (when skyTexCacheRestoreRequired is set,
// 0x00351020). A camera raster's TEX0 points at the frame buffer being drawn.
// Each quadword up to TEX1 is a block with its own ltmp: the registers of the TEX1 value and the MIPTBP base are the
// game's then (0x003694A0, 0x003694BC).
// The GIF tag's NREG and TEX0's register number go through tmp1, as the bridges' macros do: the game makes them in
// $a0 (0x003693B8, 0x00369434), apart from the quadword's register.
// The MIPTBP quadwords share one ltmp across both arms and the base is a variable of its own, so that ltmp conflicts
// with nothing of tmp's: global.c's expand_preferences then merges tmp's preferences into it where tmp dies (the else
// arm's pcpyld) and it takes $v1 as the game has it in both arms (0x003694F8); the cache-enabled values are one
// variable, LSB first and offset in a statement of their own, in their LSB's $a1 (0x003694F0).
extern "C" void func_00369368()
{
    RwRaster *raster = D_00601180.lastUploadedRaster;

    if (raster)
    {
        SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
        RwBool context2 = D_00601180.useContext2;
        u_long tmp, tmp1;

        func_0034E968(0x80000000, 0x20);

        {
            RwUInt128 ltmp;
            tmp = ((u_long)0x10000000 << 32) | 0x8004;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }

        tmp = (u_long)ext->lsb | ((u_long)ext->msb << 32);
        if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA)
        {
            u_long frame = (D_00667A7C & 1) ? *(u_long *)&D_008299A0.draw11.frame1
                                            : *(u_long *)&D_008299A0.draw01.frame1;
            tmp = (tmp & ~(u_long)0x3FFF) | ((ext->lsb & 0x3FFF) + ((frame & 0x1FF) << 5));
        }
        {
            RwUInt128 ltmp;
            tmp1 = context2 ? 7 : 6;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }

        D_00667A50 &= ~(((u_long)0xFFF << 32) | (3 << 19) | 0x21C);
        D_00667A50 |= ext->maxMipLevel | ((u_long)(ext->mipmapKL & 0xFFF) << 32) |
                      ((u_long)((ext->mipmapKL >> 12) & 3) << 19);
        {
            RwUInt128 ltmp;
            tmp = D_00667A50;
            MAKE128(ltmp, context2 ? 0x15 : 0x14, tmp);
            ADD_TO_PKT(ltmp);
        }

        // the MIPTBP registers hold offsets from the level 0 base while the cache manages the GS memory
        u_long base;
        {
            u_long tbp = ext->lsb & 0x3FFF;
            base = tbp | (tbp << 20) | (tbp << 40);
        }
        RwUInt128 ltmp;
        if (D_00601180.enabled)
        {
            u_long mipTbp;

            mipTbp = (u_long)ext->miptbp1Lsb | ((u_long)ext->miptbp1Msb << 32);
            mipTbp += base;
            MAKE128(ltmp, context2 ? 0x35 : 0x34, mipTbp);
            ADD_TO_PKT(ltmp);
            mipTbp = (u_long)ext->miptbp2Lsb | ((u_long)ext->miptbp2Msb << 32);
            mipTbp += base;
            MAKE128(ltmp, context2 ? 0x37 : 0x36, mipTbp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            tmp = (u_long)ext->miptbp1Lsb | ((u_long)ext->miptbp1Msb << 32);
            MAKE128(ltmp, context2 ? 0x35 : 0x34, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (u_long)ext->miptbp2Lsb | ((u_long)ext->miptbp2Msb << 32);
            MAKE128(ltmp, context2 ? 0x37 : 0x36, tmp);
            ADD_TO_PKT(ltmp);
        }
    }
}

extern RwUInt128 *D_0066C278; // the last DMA tag written (badma.c)

// Makes a raster the texture of the next primitives (context 2's if asked to): uploads it into the cache if it isn't
// there yet and sends its TEX0, MIPTBP1 and MIPTBP2 registers (and TEX1, in context 1) unless they're set already
// (name invented).
extern "C" RwBool func_003689C8(RwRaster *raster, RwBool context2)
{
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
    u_long tmp, tmp1;
    RwUInt128 ltmp;

    if (raster != D_00601180.lastUploadedRaster && !(raster->cType & rwRASTERDONTALLOCATE) && raster->cpPixels &&
        !ext->cacheEntry)
        D_00601180.uploadRaster(raster, FALSE);

    if (ext->cacheEntry && D_00601180.enabled)
    {
        RwUInt32 basePointer = static_cast<RwUInt32>(ext->cacheEntry->base) >> 6;
        ext->lsb = (ext->lsb & ~0x3FFFu) | (basePointer & 0x3FFF);
        basePointer += ext->palOffset;
        ext->msb = (ext->msb & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
    }

    if ((raster->cType & rwRASTERTYPEMASK) != rwRASTERTYPECAMERA && !ext->cacheEntry)
        return FALSE;

    if (D_00601180.lastUploadedRaster == raster && D_0066C310 != (RwRaster *)noCacheEntry &&
        D_00601180.useContext2 == context2)
    {
        if ((raster->cType & rwRASTERTYPEMASK) != rwRASTERTYPECAMERA)
            return TRUE;
        if (raster->parent == raster)
            return TRUE;
    }

    D_00601180.lastUploadedRaster = raster;
    D_00601180.useContext2 = context2;
    if (ext->cacheEntry && D_00601180.enabled)
    {
        if (!context2)
            D_00601180.context1Entry = ext->cacheEntry - D_00601180.entries;
        else
            D_00601180.context2Entry = ext->cacheEntry - D_00601180.entries;
    }

    if (!ext->cacheLocked && !D_00667AF4 && D_00601180.enabled)
        D_0066C278 = NULL;

    func_0034E968(0x80000000, context2 ? 0x1F : 0x20);

    {
        tmp = ((u_long)0x10000000 << 32) | (context2 ? 0x8004 : 0x8005);
        tmp1 = 0xE;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }
    {
        MAKE128(ltmp, 0x3F, 0);
        ADD_TO_PKT(ltmp);
    }

    tmp = (u_long)ext->lsb | ((u_long)ext->msb << 32);
    if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA)
    {
        u_long frame = (D_00667A7C & 1) ? *(u_long *)&D_008299A0.draw11.frame1
                                        : *(u_long *)&D_008299A0.draw01.frame1;
        tmp = (tmp & ~(u_long)0x3FFF) | ((ext->lsb & 0x3FFF) + ((frame & 0x1FF) << 5));
    }
    {
        tmp1 = context2 ? 7 : 6;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    if (!context2)
    {
        D_00667A50 &= ~(((u_long)0xFFF << 32) | (3 << 19) | 0x21C);
        D_00667A50 |= ext->maxMipLevel | ((u_long)(ext->mipmapKL & 0xFFF) << 32) |
                      ((u_long)((ext->mipmapKL >> 12) & 3) << 19);
        {
                tmp = D_00667A50;
            MAKE128(ltmp, 0x14, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    {
        u_long tbp = ext->lsb & 0x3FFF;
        u_long base = tbp | (tbp << 20) | (tbp << 40);

        if (D_00601180.enabled)
        {
    
            tmp = (u_long)ext->miptbp1Lsb | ((u_long)ext->miptbp1Msb << 32);
            tmp += base;
            MAKE128(ltmp, context2 ? 0x35 : 0x34, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (u_long)ext->miptbp2Lsb | ((u_long)ext->miptbp2Msb << 32);
            tmp += base;
            MAKE128(ltmp, context2 ? 0x37 : 0x36, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
    
            tmp = (u_long)ext->miptbp1Lsb | ((u_long)ext->miptbp1Msb << 32);
            MAKE128(ltmp, context2 ? 0x35 : 0x34, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (u_long)ext->miptbp2Lsb | ((u_long)ext->miptbp2Msb << 32);
            MAKE128(ltmp, context2 ? 0x37 : 0x36, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    D_00667AF4 = 0;
    return TRUE;
}

// Uploads a raster that isn't in the cache yet and points its TEX0 base and CLUT pointers at its cache entry
extern "C" void func_003695B0(RwRaster *raster)
{
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);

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
        ext->lsb = (ext->lsb & ~0x3FFFu) | (basePointer & 0x3FFF);
        basePointer += ext->palOffset;
        ext->msb = (ext->msb & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
    }
}

extern "C" void SyncDCache(void *start, void *end);

// Builds the DMA chain that uploads size bytes from address to the GS in IMAGE transfers of at most 0x7FEE quadwords,
// in the 64-byte aligned buffer. The CNT quadword's halves are set up beforehand, its tag first (0x00369AF8).
// TODO(#1109): near-miss (the same loop, 106 instructions to the original's 109). EOP and the REF id are shifted at run
// time (0x00369B80-0x00369B8C), so they are set per chunk (the identical arms, as func_00367258's, TODO(#1502)). Left:
// the game keeps persistent in $s3 across the loop (0x00369B2C) though nothing reads it, and with it the cnt tag in
// $s0 and the 0x50000000 in $a3 (ours $t9 and $s1); an unused use of persistent that the jump pass removes after
// register allocation would explain it (a test around the return gives a movn instead). An `else if (persistent)`
// arm identical to the else gives that (45/109), but gcc 2.95 only inlines a function of fewer than 8 * (8 + its
// arguments) insns as expanded (96 here; 3 times that in insn uids): this is 94, that 99, so func_00366BB0 would stop
// inlining it. -finline-limit-N doesn't move that threshold; a fifth (unused) parameter does (8 * 13 = 104 insns,
// 312 uids), and nothing of one would show (the copy never reads $t0, the caller's argument is dead once inlined).
// The use is after the loop: one there (identical SyncDCache arms) gives persistent a priority below the loop's
// constants, so it lands in $s3 and the 0x50000000 in $a3, and the loop is then the game's register for register; a
// use inside the loop gets $a3 for persistent instead. The tail's MAKE128s take their low half first in the game
// (0x00369BF8), as tmp and tmp1 statements give, but each line costs an insn uid. (A source line's statements share
// one line note, so a statement macro costs one uid for all of them.) The game's tail is one block for the scheduler
// (the copy's address is loaded before the first end quadword's store, 0x00369C10), so the use of persistent is gone
// by then (sched2 runs before jump2's cross-jumping): identical arms around the tail merge only on one source line
// (an asm's operands carry its line) and with a return in each (flow.c puts a (use (const_int 0)) after a call that
// ends a block falling into a label, which stops the SyncDCache arms' cross-jump), and then are 133 insns, too many
// to inline. An arm that only flow finds dead after the call (`if (persistent) qwc *= 2;`, five parameters) gives
// func_00366BB0 15 differ (its persistent the game's $s5 to the end: 2 refs, the lowest priority), but here the
// branch, left around nothing, goes before sched2 and takes the zero extension with it (the game keeps it,
// 0x00369B2C: its arm still held something until jump2, e.g. a move that only becomes a no-op after allocation), and
// the loop's temporaries move (59 differ).
extern "C" void *func_00369AC8(void *buffer, RwUInt32 address, long size, RwUInt8 persistent)
{
    RwUInt128 *packet = (RwUInt128 *)(((RwUInt32)buffer + 0x3F) & ~0x3F);
    RwInt32 qwc = (RwInt32)((size + 15) >> 4);
    const RwInt32 total = qwc;
    u_long tmp, tmp1;
    RwUInt128 cnt;
    RwInt32 i;

    tmp = 0x10000001;
    tmp1 = (u_long)0x50000001 << 32;
    MAKE128(cnt, tmp1, tmp);

    for (i = 0; i < (total + 0x7FED) / 0x7FEE; i++)
    {
        RwUInt128 qword;
        RwUInt32 n, eop, id;

        *packet++ = cnt;
        if (qwc > 0x7FEE)
        {
            n = 0x7FEE;
            eop = 0;
            id = 3;
        }
        else
        {
            n = qwc;
            eop = 0;
            id = 3;
        }
        tmp = n | (RwUInt32)(eop << 15) | ((u_long)2 << 58);
        MAKE128(qword, 0, tmp);
        *packet++ = qword;
        tmp = (n | (id << 28)) | ((u_long)address << 32);
        tmp1 = (u_long)(n | 0x50000000) << 32;
        MAKE128(qword, tmp1, tmp);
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
        *packet++ = D_0082A880[0];
    }

    SyncDCache((void *)(((RwUInt32)buffer + 0x3F) & ~0x3F), (RwUInt8 *)packet + 127);
    return buffer;
}

extern "C" void func_0034E468(RwUInt32 count);
extern "C" void *func_0034EF80(RwUInt32 size, RwUInt32 flags);

// Builds the DMA chain that uploads a width by height image of the given depth from address (name invented): the
// buffer is RenderWare's memory when it is kept (persistent), or the DMA's own for this frame, sized for the transfers
// of at most 0x7FEE quadwords the image takes; the chain is func_00369AC8's.
// TODO(#1109): draft (158 instructions, this 155): the allocation, then func_00369AC8 inlined (-O3), which brings
// that function's differences (the game keeps persistent in $s5 to the end, 0x00366BD4, and the aligned buffer in
// $s4).
extern "C" void *func_00366BB0(RwUInt32 width, RwUInt32 height, RwUInt32 address, RwUInt32 depth, RwUInt8 persistent)
{
    u_long size = (width * height * depth) >> 3;
    void *buffer;

    if (persistent)
        buffer = RwMalloc((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0x30411);
    else
    {
        func_0034E468(10);
        buffer = func_0034EF80((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0);
    }

    return func_00369AC8(buffer, address, size, persistent);
}

extern const RwInt32 D_0064F488[8] = {8, 8, 8, 8, 16, 16, 16, 16}; // a palette's width in the upload by depth - 1
extern const RwInt32 D_0064F4A8[8] = {2, 2, 2, 2, 16, 16, 16, 16}; // and its height

// Builds the upload chains of a raster's pixels, one per mip level, and of its palette, which a persistent raster
// keeps; a level whose pixels aren't 16-byte aligned or not packed is left without one (name invented).
extern "C" void func_00366E28(RwRaster *raster)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);
    RwInt32 depth = raster->depth;
    RwBool packed = raster->stride == (raster->width * depth) >> 3;
    RwUInt8 *pixels = raster->cpPixels;
    RwInt32 level;

    for (level = 0; level <= (ext->maxMipLevel >> 2); level++)
    {
        RwInt32 width = raster->width >> level;
        RwInt32 height = raster->height >> level;
        RwInt32 stride = raster->stride >> level;

        if (!((RwUInt32)pixels & 0xF) && packed)
        {
            if (!ext->mipPixels[level] && ext->cpPixelsLocked)
                ext->mipPixels[level] = func_00366BB0(width, height, (RwUInt32)pixels, depth, ext->cpPixelsLocked);
            if (!ext->cpPixelsLocked)
                ext->mipPixels[level] = NULL;
        }
        pixels += stride * height;
        if ((RwUInt32)pixels & 0xF)
            pixels = (RwUInt8 *)(((RwUInt32)pixels + 0xF) & ~0xF);
    }

    if (ext->sysMemPalSize && raster->depth <= 8)
    {
        RwUInt32 psm = (ext->msb >> 19) & 0xF;
        RwInt32 palWidth = D_0064F488[raster->depth - 1];
        RwInt32 palHeight = D_0064F4A8[raster->depth - 1];
        RwInt32 palDepth;

        switch (psm)
        {
            case SCE_GS_PSMCT32:
                palDepth = 32;
                break;
            case SCE_GS_PSMCT16:
            case SCE_GS_PSMCT16S:
            default:
                palDepth = 16;
                break;
        }
        if (!ext->palette && ext->cpPixelsLocked)
            ext->palette = func_00366BB0(palWidth, palHeight,
                                         (RwUInt32)raster->palette, palDepth, ext->cpPixelsLocked);
        if (!ext->cpPixelsLocked)
            ext->palette = NULL;
    }
}

// Sends a width by height block to the GS at basePointer through an upload chain (func_00366BB0's) (name invented).
// The game has the same code in both arms (0x00367060 and 0x00367140), with only the trailing TRXDIR qword merged.
// TODO(#1502): the two identical arms reproduce that; the original's arms must have differed in something that
// compiled away (the cross-jump stops at the last MAKE128, whose asm carries its source line).
extern "C" void func_00367020(RwUInt32 width, RwUInt32 height, RwUInt32 basePointer, RwUInt32 bufferWidth,
                              RwUInt32 pixelStorageMode, void *chain, RwUInt8 persistent)
{
    u_long tmp;
    RwUInt128 ltmp;

    if (persistent)
    {
        func_0034E468(10);
        MAKE128(ltmp, 0, ((u_long)(((RwUInt32)chain + 0x3F) & ~0x3F) << 32) | 0x50000006);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[3]);
        ADD_TO_PKT(D_0082A880[0]);
        tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) |
              ((u_long)(basePointer & 0x3FFF) << 32) | ((u_long)pixelStorageMode << 24) | (10 << 16);
        MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[1]);
        tmp = ((u_long)height << 32) | width;
        MAKE128(ltmp, SCE_GS_TRXREG, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[2]);
    }
    else
    {
        func_0034E468(10);
        MAKE128(ltmp, 0, ((u_long)(((RwUInt32)chain + 0x3F) & ~0x3F) << 32) | 0x50000006);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[3]);
        ADD_TO_PKT(D_0082A880[0]);
        tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) |
              ((u_long)(basePointer & 0x3FFF) << 32) | ((u_long)pixelStorageMode << 24) | (10 << 16);
        MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[1]);
        tmp = ((u_long)height << 32) | width;
        MAKE128(ltmp, SCE_GS_TRXREG, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(D_0082A880[2]);
    }
}

// Uploads a width by height image row by row (each row stride bytes after the last) through a chain built in this
// frame's DMA memory (name invented). The loop is unrolled with a second induction variable for the chain's end
// (0x00367430), which needs -funroll-loops -freduce-all-givs as basky.c has.
// The BITBLTBUF and TRXREG quadwords have their own variables: built in the shared ltmp (live across the loop, so
// given its register by the global allocator) the BITBLTBUF word lands in $v0 and the 0x50 in $a1, not the game's
// $v1 and $v0 (0x00367368).
extern "C" void func_00367258(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                              RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride)
{
    u_long qwc = ((((RwUInt32)(width * bitsPerPixel)) >> 3) + 15) >> 4;
    u_long tmp, tmp1;
    RwUInt128 cnt;
    RwUInt32 rowWidth;
    RwUInt128 *chain;
    RwUInt128 *packet;
    RwUInt128 ltmp;
    RwUInt128 bitbltbuf, trxreg;
    RwUInt32 i;

    tmp = 0x10000001;
    tmp1 = (u_long)0x50000001 << 32;
    MAKE128(cnt, tmp1, tmp);
    rowWidth = (qwc << 7) / bitsPerPixel;

    func_0034E468(10);
    chain = (RwUInt128 *)func_0034EF80(height * 3 * sizeof(RwUInt128) + 0x30, 0);

    func_0034E468(10);
    tmp = ((u_long)(RwUInt32)chain << 32) | 0x50000006;
    MAKE128(ltmp, 0, tmp);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(D_0082A880[3]);
    ADD_TO_PKT(D_0082A880[0]);
    tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) | ((u_long)(basePointer & 0x3FFF) << 32) |
          ((u_long)pixelStorageMode << 24) | (10 << 16);
    MAKE128(bitbltbuf, SCE_GS_BITBLTBUF, tmp);
    ADD_TO_PKT(bitbltbuf);
    ADD_TO_PKT(D_0082A880[1]);
    tmp = ((u_long)height << 32) | rowWidth;
    MAKE128(trxreg, SCE_GS_TRXREG, tmp);
    ADD_TO_PKT(trxreg);
    ADD_TO_PKT(D_0082A880[2]);

    packet = chain;
    for (i = 0; i < (RwUInt32)height; i++)
    {
        RwUInt32 eop, id;

        *packet++ = cnt;

        // TODO(#1502): the game compares the row with the last (sltu at 0x0036742C) and throws the result away, the
        // EOP bit and REF id staying 0 and 3 for every row; identical arms leave that comparison as the jump pass
        // merges them. The original likely set something else per arm that compiled away.
        if (i < (RwUInt32)height - 1)
        {
            eop = 0;
            id = 3;
        }
        else
        {
            eop = 0;
            id = 3;
        }
        tmp = qwc | (RwUInt32)(eop << 15) | ((u_long)2 << 58);
        MAKE128(ltmp, 0, tmp);
        *packet++ = ltmp;
        tmp = (qwc | (id << 28)) | ((u_long)(RwUInt32)pixels << 32);
        tmp1 = (u_long)(qwc | 0x50000000) << 32;
        MAKE128(ltmp, tmp1, tmp);
        *packet++ = ltmp;
        pixels = (const RwUInt8 *)pixels + stride;
    }

    tmp = 0x10000002;
    tmp1 = (u_long)0x50000002 << 32;
    MAKE128(ltmp, tmp1, tmp);
    *packet++ = ltmp;
    tmp = ((u_long)1 << 60) | 0x8001;
    tmp1 = 0xE;
    MAKE128(ltmp, tmp1, tmp);
    *packet++ = ltmp;
    *packet++ = D_0082A880[0];

    SyncDCache(chain, (RwUInt8 *)packet + 127);
}

extern "C" void func_0034FA68(void *header);
extern "C" void func_0034F1E8(RwUInt32 flags, RwUInt32 qwc);
extern RwUInt128 *D_0066C274;
extern const RwInt32 D_0064F4C8[8] = {8, 8, 8, 8, 16, 16, 16, 16}; // a palette's width in the CLUT by depth - 1
extern const RwInt32 D_0064F4E8[8] = {2, 2, 2, 2, 16, 16, 16, 16}; // and its height

// A quadword's parts (the SDK samples' QWdata): the prebuilt chain's address fixes read the quadword's halves through
// it, which (an access through a union aliasing anything) keeps them behind the copies before them (0x003676E8).
typedef union
{
    u_long128 ul128;
    u_long ul64[2];
    u_int ui32[4];
} QWdata;

// One quadword added to a packet built through a local pointer (name invented): a statement macro, as ADD_TO_PKT, so
// each copy's load, store and steps stay in order (0x003686B4, 0x00367668).
#define ADD_TO_LOCAL_PKT(_pkt, _q) MACRO_START { *(_pkt)++ = (_q); } MACRO_STOP
// The packet opened with its first quadword and closed again, as skyinst.c's OPEN_LOCAL_PKT_CNT and CLOSE_LOCAL_PKT
// (names invented): statement macros, so the pointer's load waits for the code before it (0x003686B0) and the loop
// depth weights the pointer's references (func_00368618's pointer then gets $a3, the palette loop's source $t0)
#define OPEN_LOCAL_PKT(_pkt, _q)                                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (_pkt) = D_0066C274;                                                                                           \
        ADD_TO_LOCAL_PKT(_pkt, _q);                                                                                    \
    }                                                                                                                  \
    MACRO_STOP
#define CLOSE_LOCAL_PKT(_pkt) MACRO_START { D_0066C274 = (_pkt); } MACRO_STOP

// Uploads a raster to the GS memory at address: through the DMA chain the raster brings (a native texture's), or level
// by level through upload chains (kept with the raster when its pixels are, func_00366BB0) or copied row by row
// (name invented). The copy loops are unrolled (-funroll-loops, 0x00367668); the palette's copies load their
// quadwords before storing them (0x00367860).
// The level's upload chain is tested, allocated and handed to the first swizzled upload through a pointer to its slot
// (the game's 0x64($sp) and 0x60($sp), 0x00367B44 and 0x00367B9C); with ext->mipPixels[level] in all of them the
// slot's reduced address takes $fp, which the game gives the raster, and the raster is spilled. The other two uploads
// and the NULL store keep ext->mipPixels[level] (through *mip as well, their call tails cross-jump into one).
// TODO(#1121): draft (558 instructions to the original's 580, the same flow; the prebuilt chain's copies are
// ADD_TO_LOCAL_PKT statements, 0x00367668). Left: the game reaches the other two uploads' and the NULL store's chain
// as ext + 0x3C made in the loop ($s5, 0x00367B50) plus level * 4 kept on the stack (0x5C($sp)), its frame 0x110 to
// our 0x100; a mipPixels local for those gives that shape but spills the raster again. The three unswizzled
// func_00367258 calls share one call in the game (0x00367D0C), two here; the prebuilt chain's loop schedule (the game
// keeps its pointer increments and the unrolled loop's counter after the copies, 0x003676B8).
extern "C" void func_003675B8(RwRaster *raster, RwUInt32 address, RwUInt32 flags)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);

    if (ext->flags & 1)
    {
        RwUInt128 *chain = (RwUInt128 *)raster->originalPixels;
        RwUInt32 numTransfers = *(RwUInt32 *)chain;
        RwUInt128 *src = chain + 1;
        RwUInt32 qwc;
        u_long offset;
        RwUInt128 *pkt;
        RwUInt32 i;

        D_00667AF4 = flags;
        qwc = numTransfers * 4 + 4;
        if (raster->cFlags & 0x40)
            qwc += ext->sysMemPalSize >> 4;
        func_0034F1E8(flags, qwc);

        // the chain's addresses are relative to the raster's base pointer
        offset = (u_long)(address & ~0x3F) << 32 >> 6;
        pkt = D_0066C274;
        for (i = 0; i < numTransfers; i++)
        {
            RwUInt128 ltmp;

            ADD_TO_LOCAL_PKT(pkt, *src);

            src++;
            ADD_TO_LOCAL_PKT(pkt, *src);
            src++;
            MAKE128(ltmp, ((QWdata *)src)->ul64[1], ((QWdata *)src)->ul64[0] + offset);
            ADD_TO_LOCAL_PKT(pkt, ltmp);
            src++;
            ADD_TO_LOCAL_PKT(pkt, *src);
            src++;
        }

        if (raster->cFlags & 0x40)
        {
            RwInt32 palSize = ext->sysMemPalSize;
            RwUInt128 *palette = (RwUInt128 *)((RwUInt32 *)src)[-3];

            ADD_TO_LOCAL_PKT(pkt, *palette++);
            ADD_TO_LOCAL_PKT(pkt, *palette++);
            ADD_TO_LOCAL_PKT(pkt, *palette++);
            ADD_TO_LOCAL_PKT(pkt, *palette);
            ADD_TO_LOCAL_PKT(pkt, palette[1]);
            palSize -= 0x50;

            palette = (RwUInt128 *)raster->palette;
            if ((RwUInt32)palSize >= 0x40)
            {
                while (palSize)
                {
                    RwUInt128 q0 = *palette++;
                    RwUInt128 q1 = *palette++;
                    RwUInt128 q2 = *palette++;
                    RwUInt128 q3 = *palette++;

                    ADD_TO_LOCAL_PKT(pkt, q0);
                    ADD_TO_LOCAL_PKT(pkt, q1);
                    ADD_TO_LOCAL_PKT(pkt, q2);
                    ADD_TO_LOCAL_PKT(pkt, q3);
                    palSize -= 0x40;
                }
            }
            else
            {
                RwUInt128 q0 = palette[0];
                RwUInt128 q1 = palette[1];

                ADD_TO_LOCAL_PKT(pkt, q0);
                ADD_TO_LOCAL_PKT(pkt, q1);
            }
        }

        {
            RwUInt128 ltmp;
            u_long tmp, tmp1;

            tmp = 0x10000002;
            tmp1 = (u_long)0x50000002 << 32;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_LOCAL_PKT(pkt, ltmp);
            tmp = ((u_long)0x10000000 << 32) | 0x8001;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_LOCAL_PKT(pkt, ltmp);
            tmp = 0;
            tmp1 = 0x7F;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_LOCAL_PKT(pkt, ltmp);
        }
        D_0066C274 = pkt;
    }
    else
    {
        RwInt32 depth = raster->depth;
        RwUInt32 pixelStorageMode;
        RwBool packed;
        RwUInt8 *pixels;
        RwInt32 basePointers[7];
        RwUInt32 bufferWidths[7];
        RwInt32 level;

        D_00667AF4 = 0;
        pixelStorageMode = (ext->lsb >> 20) & 0x3F;
        packed = raster->stride == (raster->width * depth) >> 3;
        pixels = raster->cpPixels;

        // the levels' base pointers (relative to level 0's) and buffer widths from the MIPTBP registers
        switch (ext->maxMipLevel >> 2)
        {
            default:
            case 6:
            case 5:
            case 4:
            {
                u_long miptbp = (u_long)ext->miptbp2Lsb | ((u_long)ext->miptbp2Msb << 32);

                basePointers[4] = miptbp & 0x3FFF;
                basePointers[5] = (miptbp >> 20) & 0x3FFF;
                basePointers[6] = (miptbp >> 40) & 0x3FFF;
                bufferWidths[4] = (miptbp >> 14) & 0x3F;
                bufferWidths[5] = (miptbp >> 34) & 0x3F;
                bufferWidths[6] = (miptbp >> 54) & 0x3F;
            }
            case 3:
            case 2:
            case 1:
            {
                u_long miptbp = (u_long)ext->miptbp1Lsb | ((u_long)ext->miptbp1Msb << 32);

                basePointers[1] = miptbp & 0x3FFF;
                basePointers[2] = (miptbp >> 20) & 0x3FFF;
                basePointers[3] = (miptbp >> 40) & 0x3FFF;
                bufferWidths[1] = (miptbp >> 14) & 0x3F;
                bufferWidths[2] = (miptbp >> 34) & 0x3F;
                bufferWidths[3] = (miptbp >> 54) & 0x3F;
            }
            case 0:
                basePointers[0] = 0;
                bufferWidths[0] = (ext->lsb >> 14) & 0x3F;
        }

        for (level = 0; level <= (ext->maxMipLevel >> 2); level++)
        {
            RwUInt32 width = raster->width >> level;
            RwUInt32 height = raster->height >> level;
            RwUInt32 stride = raster->stride >> level;
            RwUInt32 basePointer = (address >> 6) + basePointers[level];

            if (!((RwUInt32)pixels & 0xF))
            {
                if (packed)
                {
                    void **mip = &ext->mipPixels[level];

                    if (!*mip)
                        *mip = func_00366BB0(width, height, (RwUInt32)pixels, depth, ext->cpPixelsLocked);

                    // PSMT8 and PSMT4 textures swizzled to PSMCT32 and PSMCT16
                    if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                        func_00367020(width >> 1, height >> 1, basePointer, bufferWidths[level] >> 1, SCE_GS_PSMCT32,
                                      *mip, ext->cpPixelsLocked);
                    else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                        func_00367020(width >> 1, height >> 1, basePointer, bufferWidths[level] >> 1, SCE_GS_PSMCT16,
                                      ext->mipPixels[level], ext->cpPixelsLocked);
                    else
                        func_00367020(width, height, basePointer, bufferWidths[level], pixelStorageMode,
                                      ext->mipPixels[level], ext->cpPixelsLocked);

                    if (!ext->cpPixelsLocked)
                        ext->mipPixels[level] = NULL;
                }
                else
                {
                    if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                        func_00367258(width >> 1, height >> 1, pixels, basePointer, bufferWidths[level] >> 1, 32,
                                      SCE_GS_PSMCT32, stride);
                    else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                        func_00367258(width >> 1, height >> 1, pixels, basePointer, bufferWidths[level] >> 1, 16,
                                      SCE_GS_PSMCT16, stride);
                    else
                        func_00367258(width, height, pixels, basePointer, bufferWidths[level], depth,
                                      pixelStorageMode, stride);
                }
            }
            else
            {
                // An unaligned level isn't uploaded: the game still tests for a swizzled PSMT8 level (0x00367D1C).
                // TODO(#1502): the game keeps the flags test's branch and the PSM's computation, with 0x13 loaded
                // into $a0, but not the compare's branch: a body that only went dead in flow (after cse2's jump
                // pass), the branch then deleted by jump2 without its computation. Not reproduced: the empty if
                // below only marks the place, cse2's jump pass removes all of it (the function compiles the same
                // without it); dead assignments here (width >>= 1; basePointer >>= 1;) keep the flags test only
                // (jump2's delete_computation takes the PSM too) and one alone is if-converted away.
                if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                {
                }
            }

            pixels += stride * height;
            if ((RwUInt32)pixels & 0xF)
                pixels = (RwUInt8 *)(((RwUInt32)pixels + 0xF) & ~0xF);
        }

        if (ext->sysMemPalSize && raster->depth <= 8)
        {
            RwInt32 palWidth = D_0064F4C8[raster->depth - 1];
            RwInt32 palHeight = D_0064F4E8[raster->depth - 1];
            RwUInt32 clutPointer = (address >> 6) + ext->palOffset;
            RwUInt32 clutStorageMode = (ext->msb >> 19) & 0xF;
            RwInt32 palDepth;

            switch (clutStorageMode)
            {
                case SCE_GS_PSMCT32:
                    palDepth = 32;
                    break;
                case SCE_GS_PSMCT16:
                case SCE_GS_PSMCT16S:
                default:
                    palDepth = 16;
                    break;
            }
            if (!ext->palette)
                ext->palette = func_00366BB0(palWidth, palHeight, (RwUInt32)raster->palette, palDepth,
                                             ext->cpPixelsLocked);
            func_00367020(palWidth, palHeight, clutPointer, 1, clutStorageMode, ext->palette, ext->cpPixelsLocked);
            if (!ext->cpPixelsLocked)
                ext->palette = NULL;
        }
    }

    DI();
    ext->dmaRefCount++;
    EI();
    if (++ext->dmaClrCount == 1)
        func_0034FA68(ext);
}

// Uploads a cached raster's palette again, through the end of the DMA chain the raster brings, after it was
// unlocked (SkyRasterUnlockPalette, 0x0035B4B8), and sends TEX0 again if the raster is the one set (name invented).
// One source pointer walks the chain, the palette's header and the palette (the game's $s0 throughout), and each copy
// is an ADD_TO_LOCAL_PKT with the source stepped after it (0x003686B4).
// The TEX0 test reads the entries pointer and the extension's entry once (the game's mtlo ahead of both arms' madd and
// the entry's load in the branch's slot, 0x003688E4).
// Not matched yet (#1109): 12 of 235 instructions differ (92 before 2026-12-22, then 16). The packet is opened and
// closed through statement macros (OPEN_LOCAL_PKT, CLOSE_LOCAL_PKT): the pointer's load then follows the offset
// (0x003686B0) and its 122 loop-weighted refs outrank the palette loop's source (pseudo 121 over 258), which gives the
// game's $a3/$t0. The relocated quadword's halves go through tmp and tmp1 as the trailer's do: tmp1's longer life
// puts the trailer's first two high halves in the game's $a0 (0x00368880). Left: the early returns' layout (the
// game's first failure is a block of its own the flags test branches back to, 0x00368648: jump2 folds this one return
// block's copies into the last one; every `||`/separate-if/nested-if split tried gives the same) and the trailer's
// 0x7F, now in tmp1's $a0 where the game has $v1 (0x003688B4).
extern "C" RwBool func_00368618(RwRaster *raster)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);
    RwUInt128 *chain;
    RwUInt128 *src;
    RwUInt128 *pkt;
    RwInt32 palSize;
    u_long offset;
    u_long tmp, tmp1;
    RwUInt128 ltmp;
    SkyTextureCacheEntry *entries;
    SkyTextureCacheEntry *cacheEntry;

    if (!ext->cacheEntry || !(raster->cFlags & 0x40) || (ext->flags & 1) == 0)
        return FALSE;

    // the palette's transfer is the chain's last
    chain = (RwUInt128 *)raster->originalPixels;
    src = chain + 1;
    src += (*(RwUInt32 *)chain - 1) * 4;
    func_0034F1E8(0, (ext->sysMemPalSize >> 4) + 8);

    offset = (u_long)((RwUInt32)ext->cacheEntry->base & ~0x3F) << 32 >> 6;
    OPEN_LOCAL_PKT(pkt, *src);
    src++;
    ADD_TO_LOCAL_PKT(pkt, *src);
    src++;
    tmp = ((QWdata *)src)->ul64[0] + offset;
    tmp1 = ((QWdata *)src)->ul64[1];
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_LOCAL_PKT(pkt, ltmp);
    src++;
    ADD_TO_LOCAL_PKT(pkt, *src);

    palSize = ext->sysMemPalSize;
    src = (RwUInt128 *)((RwUInt32 *)src)[1];
    ADD_TO_LOCAL_PKT(pkt, *src);
    src++;
    ADD_TO_LOCAL_PKT(pkt, *src);
    src++;
    ADD_TO_LOCAL_PKT(pkt, *src);
    src++;
    ADD_TO_LOCAL_PKT(pkt, *src);
    ADD_TO_LOCAL_PKT(pkt, src[1]);
    palSize -= 0x50;

    src = (RwUInt128 *)raster->palette;
    if ((RwUInt32)palSize >= 0x40)
    {
        while (palSize)
        {
            RwUInt128 q0 = *src++;
            RwUInt128 q1 = *src++;
            RwUInt128 q2 = *src++;
            RwUInt128 q3 = *src++;

            ADD_TO_LOCAL_PKT(pkt, q0);
            ADD_TO_LOCAL_PKT(pkt, q1);
            ADD_TO_LOCAL_PKT(pkt, q2);
            ADD_TO_LOCAL_PKT(pkt, q3);
            palSize -= 0x40;
        }
    }
    else
    {
        RwUInt128 q0 = src[0];
        RwUInt128 q1 = src[1];

        ADD_TO_LOCAL_PKT(pkt, q0);
        ADD_TO_LOCAL_PKT(pkt, q1);
    }

    tmp = 0x10000002;
    tmp1 = (u_long)0x50000002 << 32;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_LOCAL_PKT(pkt, ltmp);
    tmp = ((u_long)0x10000000 << 32) | 0x8001;
    tmp1 = 0xE;
    MAKE128(ltmp, tmp1, tmp);
    ADD_TO_LOCAL_PKT(pkt, ltmp);
    // TODO(#1577): the game's 0x7F is a pseudo of its own in $v1, its 0 in $v0 (0x003688B4); every form tried misses
    // (a constant or block-local high half: local-alloc's hand-sorted three quantities give the 0x7F $v0, 13 differ;
    // tmp = 0 with tmp1 = 0x7F in a block of their own gets the registers but issues the 0 first). This one (12) was
    // found by trying each half as a constant, tmp or tmp1, not a known original form
    tmp1 = 0x7F;
    MAKE128(ltmp, tmp1, 0);
    ADD_TO_LOCAL_PKT(pkt, ltmp);
    CLOSE_LOCAL_PKT(pkt);

    if (D_00601180.lastUploadedRaster != raster)
        return TRUE;
    entries = D_00601180.entries;
    cacheEntry = ext->cacheEntry;
    if (D_00601180.useContext2)
    {
        if (cacheEntry != &entries[D_00601180.context2Entry])
            return TRUE;
    }
    else if (cacheEntry != &entries[D_00601180.context1Entry])
        return TRUE;

    // TODO(#1577): TEX0 is sent with variables of its own (the game's $a2/$t0 quadwords where the packet's are in $v0,
    // 0x00368930): maybe an inlined helper's, not a known original form
    {
        u_long tmp, tmp1;
        RwUInt128 ltmp;

        func_0034E968(0x80000000, 3);
        tmp = ((u_long)0x10000000 << 32) | 0x8002;
        tmp1 = 0xE;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        MAKE128(ltmp, 0x3F, 0);
        ADD_TO_PKT(ltmp);
        tmp = (u_long)ext->lsb | ((u_long)ext->msb << 32);
        tmp1 = D_00601180.useContext2 ? 7 : 6;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }
    return TRUE;
}


// Whether an entry at base lies in the GS memory from start to end, the newest entry ending at newestEnd
#define CACHEENTRYOVERLAPS(base, start, end, newestBase, newestEnd)                                                  \
    ((base) <= (newestBase) ? ((base) < (end) && (base) >= (start))                                                \
                            : (((start) >= (newestEnd) && (base) < (end)) || (start) <= (newestBase)))

// The cache's upload callback (installed by skyTexCacheOpenCache): finds the raster GS memory after the newest entry
// (or at the cache's base), evicting the oldest entries it overlaps, and uploads it there. With lock set, a raster
// another GS context still draws from isn't overwritten: the upload is left for later (name invented).
// TODO(#1121): draft (84 of 328 instructions differ, 328 to the original's 328). The two locked-cache blocks have
// variables of their own (the game's newest base is $a2 in the first loop, $a3 in the second). The eviction loop
// works out its next entry at the bottom, after the step (the step's cache address is the entry's, 0x00368328, and the
// newest entry test reads the index again, 0x00368360) and is the game's block for block: the loop's exit test
// (expand_end_loop's, 0x00368354-0x0036838C) holds the raster and newest entry tests and the first arm of the overlap
// test only, so the second arm's break has to come more than 30 insns from the loop's start; a label in the test
// (the raster test in two ifs) keeps the first jump pass from copying it ahead of the loop, which would make the loop
// one of several entries and lose loop.c's hoisting ($t3-$t8, 0x0036826C-0x003682E0), and the jump pass after loop.c
// copies it instead (0x003682DC). Left: the game keeps the extension in $s0 and the address in $s1, ours the other way
// round: the game works the address out in a register of its own and copies it to $s1 where both ways meet
// (0x00368020), which gives the address 2 references less (gcc-regalloc.py --game: --refs 122=16 then gives the
// game's registers). A variable for it isn't enough: gcse's copy propagation replaces the address by it, so the
// game's has to be set again later on some path (a stand-in set after the copy gives 64 differ).
extern "C" void func_00367EC8(RwRaster *raster, RwBool lock)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);
    RwUInt32 top, size, address;

    if ((ext->flags & 1) == 0 && lock != FALSE)
        return;

    if (ext->cacheEntry)
    {
        if (D_00601180.newestEntry == (RwUInt32)(ext->cacheEntry - D_00601180.entries))
        {
            if (lock)
                return;

            DI();
            ext->dmaRefCount++;
            EI();
            if (++ext->dmaClrCount == 1)
                func_0034FA68(ext);
            D_00601180.lastUploadedRaster = raster;
            return;
        }
    }

    if (ext->cacheLocked)
        return;

    if (D_00601180.lastLockedEntry != D_00601180.entryCapacity)
        top = D_00601180.entries[D_00601180.lastLockedEntry].base;
    else
        top = D_00601180.base + D_00601180.size;

    size = ext->nTexCacheSize;
    if (D_00601180.newestEntry == noCacheEntry ||
        top - (address = D_00601180.entries[D_00601180.newestEntry].base +
                         D_00601180.entries[D_00601180.newestEntry].size) < size)
    {
        address = D_00601180.base;
        if (top - address < size)
            return;
    }

    if (lock && D_00601180.newestEntry != noCacheEntry)
    {
        if (D_00601180.context1Entry != noCacheEntry && !D_00601180.entries[D_00601180.context1Entry].raster)
            D_00601180.context1Entry = noCacheEntry;
        if (D_00601180.context2Entry != noCacheEntry && !D_00601180.entries[D_00601180.context2Entry].raster)
            D_00601180.context2Entry = noCacheEntry;
    }

    // Nothing another context draws from may be overwritten
    if (lock && D_00601180.newestEntry != noCacheEntry)
    {
        RwUInt32 next, index, end, newestBase, newestEnd;
        SkyTextureCacheEntry *entry;

        next = D_00601180.newestEntry + 1;
        if (next == D_00601180.lastLockedEntry)
            next = 0;
        index = D_00601180.oldestEntry;
        if (next == index)
        {
            if (next == D_00601180.context1Entry || next == D_00601180.context2Entry)
                return;
            if (++index == D_00601180.lastLockedEntry)
                index = 0;
        }

        end = address + ((ext->nTexCacheSize + 0x7FF) & ~0x7FF);
        newestBase = D_00601180.entries[D_00601180.newestEntry].base;
        newestEnd = newestBase + D_00601180.entries[D_00601180.newestEntry].size;
        entry = &D_00601180.entries[index];
        while (index != next &&
               (!entry->raster ||
                CACHEENTRYOVERLAPS((RwUInt32)entry->base, address, end, newestBase, newestEnd)))
        {
            if (entry->raster && (index == D_00601180.context1Entry || index == D_00601180.context2Entry))
                return;
            if (++index == D_00601180.lastLockedEntry)
                index = 0;
            entry = &D_00601180.entries[index];
        }
    }

    if (ext->cacheEntry)
    {
        ext->cacheEntry->raster = NULL;
        ext->cacheEntry = NULL;
    }

    func_003675B8(raster, address, lock);

    if (D_00601180.newestEntry != noCacheEntry)
    {
        RwUInt32 next, end, newestBase, newestEnd;
        SkyTextureCacheEntry *entry;

        next = D_00601180.newestEntry + 1;
        if (next == D_00601180.lastLockedEntry)
            next = 0;
        if (next == D_00601180.oldestEntry)
        {
            // The cache is full: the oldest entry goes
            entry = &D_00601180.entries[next];
            if (entry->raster)
            {
                SkyRasterExt *oldExt = EXTFROMRASTER(entry->raster);
                oldExt->cacheEntry->raster = NULL;
                oldExt->cacheEntry = NULL;
            }
            if (++D_00601180.oldestEntry == D_00601180.lastLockedEntry)
                D_00601180.oldestEntry = 0;
        }

        ext->cacheEntry = &D_00601180.entries[next];
        ext->cacheEntry->raster = raster;
        D_00601180.entries[next].base = address;
        D_00601180.entries[next].size = (ext->nTexCacheSize + 0x7FF) & ~0x7FF;
        end = address + D_00601180.entries[next].size;

        // and so do the older entries the raster overlaps
        newestBase = D_00601180.entries[D_00601180.newestEntry].base;
        newestEnd = newestBase + D_00601180.entries[D_00601180.newestEntry].size;
        entry = &D_00601180.entries[D_00601180.oldestEntry];
        for (;;)
        {
            if (entry->raster && next == D_00601180.oldestEntry)
                break;
            if (entry->raster)
            {
                // TODO(#1581): the second arm's test of base > newestBase again is a stand-in for whatever takes
                // its break past the exit test's 30 insns in the original (cse drops it)
                if ((RwUInt32)entry->base <= newestBase)
                {
                    if ((RwUInt32)entry->base >= end || (RwUInt32)entry->base < address)
                        break;
                }
                else if ((RwUInt32)entry->base > newestBase &&
                         (address < newestEnd || (RwUInt32)entry->base >= end) && address > newestBase)
                    break;
                if (entry->raster)
                {
                    SkyRasterExt *oldExt = EXTFROMRASTER(entry->raster);
                    oldExt->cacheEntry->raster = NULL;
                    oldExt->cacheEntry = NULL;
                }
            }
            if (++D_00601180.oldestEntry == D_00601180.lastLockedEntry)
                D_00601180.oldestEntry = 0;
            entry = &D_00601180.entries[D_00601180.oldestEntry];
        }
        D_00601180.newestEntry = next;
    }
    else
    {
        D_00601180.newestEntry = 0;
        ext->cacheEntry = D_00601180.entries;
        D_00601180.oldestEntry = 0;
        ext->cacheEntry->raster = raster;
        D_00601180.entries[0].base = address;
        D_00601180.entries[0].size = (ext->nTexCacheSize + 0x7FF) & ~0x7FF;
    }
}
