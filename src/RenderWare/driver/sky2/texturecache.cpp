#include <rwcore.h>
#include <eetypes.h>
#include <libgraph.h>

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
    RwUInt16 mipmapKL;      // TEX1's K (12 bits) and L (2 bits)
    RwUInt8 mipmapSettings; // TEX1's MXL and MTBA bits, in place
    RwUInt8 cacheLocked;
    RwUInt32 mipTbp1Low;
    RwUInt32 mipTbp1High;
    RwUInt32 mipTbp2Low;
    RwUInt32 mipTbp2High;
    RwUInt32 sysMemSize;
    RwUInt32 hasPalette;
    RwUInt32 texCacheSize; // the GS memory the raster takes in the cache
    RwUInt8 rasterState2[0x24];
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

extern "C" int D_00667AF0; // the texture cache's entry count (skeleton.cpp)
extern "C" void func_003675B8(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

// Locks a raster into the top of the texture cache (uploading it there) or releases it. The cache below the locked
// entries is flushed first, as FlushTextureCache does (without forgetting the last raster set, D_0066C310).
// Near miss: the game's flush loop addresses the cache through a copy of its address (daddu $a3, $t1 before the loop,
// rebuilt from its %hi after it), which also leaves the loop label unpadded; the unlock path's index and entry count
// sit in $a2/$a3 rather than $v1/$a2. Not matched yet (#1109):
RwBool SetRasterCacheLock(RwRaster *raster, RwBool lock)
{
    SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster->parent, skyRasterExt);

    if (D_00601180.enabled)
    {
        if (lock)
        {
            RwUInt32 index;
            SkyTextureCacheEntry *entry;
            RwUInt32 size;
            RwInt32 base;

            if (ext->cacheLocked)
                return TRUE;
            if (D_00601180.lastLockedEntry < 7)
                return FALSE;
            if (static_cast<RwUInt32>(D_00601180.entries[D_00601180.lastLockedEntry].base - D_00601180.base) <
                ext->texCacheSize)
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
                        RWPLUGINOFFSET(SkyRasterCacheLink, cached, skyRasterExt)->cacheEntry = NULL;
                        if (D_00601180.entries[index].raster == D_00601180.lastUploadedRaster)
                            D_00601180.lastUploadedRaster = NULL;
                        D_00601180.entries[index].raster = NULL;
                    }
                } while (index != D_00601180.newestEntry);
            }
            D_00601180.newestEntry = noCacheEntry;
            D_00601180.oldestEntry = noCacheEntry;

            index = D_00601180.lastLockedEntry - 1;
            entry = &D_00601180.entries[index];
            entry->raster = raster;
            size = ext->texCacheSize;
            if (D_00601180.lastLockedEntry == static_cast<RwUInt32>(D_00667AF0))
                base = D_00601180.base + D_00601180.size;
            else
                base = D_00601180.entries[D_00601180.lastLockedEntry].base;
            entry->base = base - size;
            D_00601180.entries[index].size = ext->texCacheSize;
            D_00601180.lastLockedEntry = index;
            ext->cacheEntry = &D_00601180.entries[index];
            ext->cacheLocked = TRUE;

            if (!(raster->cType & rwRASTERDONTALLOCATE) && raster->cpPixels)
                func_003675B8(raster, D_00601180.entries[index].base, 0);

            RwUInt32 basePointer = static_cast<RwUInt32>(ext->cacheEntry->base) >> 6;
            ext->tex0Low = (ext->tex0Low & ~0x3FFFu) | (basePointer & 0x3FFF);
            basePointer += ext->clutOffset;
            ext->tex0High = (ext->tex0High & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
        }
        else
        {
            RwUInt32 index;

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

extern "C" void _skyTexCacheNullUploadRaster(RwRaster *, RwBool);
extern "C" void func_00367EC8(RwRaster *raster, RwBool lock);
extern RwInt32 D_00667AF4;

// The upload packet's fixed qwords: TEXFLUSH, TRXPOS, TRXDIR and its GIF tag (A+D, five registers).
extern RwUInt128 D_0082A880[4];

// Name inferred, as skyTexCacheCloseCache's counterpart: the cache takes the GS memory from base to base + size.
// Near miss (47/64 words): the game stores the entry fields as here, but builds the packet's qwords in other registers
// and stores them in another order (0x003684A4-0x003684D4), which no order of the statements reproduces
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

        MAKE128(texflush, SCE_GS_TEXFLUSH, 0);
        MAKE128(trxpos, SCE_GS_TRXPOS, 0);
        MAKE128(trxdir, SCE_GS_TRXDIR, 0);
        MAKE128(giftag, SCE_GIF_PACKED_AD, SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1));
        D_0082A880[0] = texflush;
        D_0082A880[1] = trxpos;
        D_0082A880[2] = trxdir;
        D_0082A880[3] = giftag;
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

extern "C" RwBool func_0034E968(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *D_0066C270;
extern u_long D_00667A50; // the GS TEX1 register shadow
extern RwInt32 D_00667A7C;
extern sceGsDBuffDc D_008299A0; // the double buffer at the start of skygraphics.cpp's flip data

#define ADD_TO_PKT(q) MACRO_START { *D_0066C270++ = (q); } MACRO_STOP

// Sends the last uploaded raster's TEX0, TEX1 and MIPTBP registers again (when skyTexCacheRestoreRequired is set,
// 0x00351020). A camera raster's TEX0 points at the frame buffer being drawn.
// Near miss (104/145 words): the code and its schedule are the game's, the registers of the per-statement
// temporaries aren't (the GIF tag's NREG 0xE in $a0, the TEX1 value in $a2 and the MIPTBP sums in $a1 in the game).
// Not matched yet (#1109):
extern "C" void func_00369368()
{
    RwRaster *raster = D_00601180.lastUploadedRaster;

    if (raster)
    {
        SkyRasterCacheLink *ext = RWPLUGINOFFSET(SkyRasterCacheLink, raster, skyRasterExt);
        RwBool context2 = D_00601180.useContext2;
        u_long tmp;
        RwUInt128 ltmp;

        func_0034E968(0x80000000, 0x20);

        tmp = ((u_long)0x10000000 << 32) | 0x8004;
        MAKE128(ltmp, 0xE, tmp);
        ADD_TO_PKT(ltmp);

        tmp = (u_long)ext->tex0Low | ((u_long)ext->tex0High << 32);
        if ((raster->cType & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA)
        {
            u_long frame = (D_00667A7C & 1) ? *(u_long *)&D_008299A0.draw11.frame1
                                            : *(u_long *)&D_008299A0.draw01.frame1;
            tmp = (tmp & ~(u_long)0x3FFF) | ((ext->tex0Low & 0x3FFF) + ((frame & 0x1FF) << 5));
        }
        MAKE128(ltmp, context2 ? 7 : 6, tmp);
        ADD_TO_PKT(ltmp);

        D_00667A50 &= ~(((u_long)0xFFF << 32) | (3 << 19) | 0x21C);
        D_00667A50 |= ext->mipmapSettings | ((u_long)(ext->mipmapKL & 0xFFF) << 32) |
                      ((u_long)((ext->mipmapKL >> 12) & 3) << 19);
        tmp = D_00667A50;
        MAKE128(ltmp, context2 ? 0x15 : 0x14, tmp);
        ADD_TO_PKT(ltmp);

        // the MIPTBP registers hold offsets from the level 0 base while the cache manages the GS memory
        tmp = ext->tex0Low & 0x3FFF;
        tmp = tmp | (tmp << 20) | (tmp << 40);
        if (D_00601180.enabled)
        {
            {
                u_long mipTbp1 = ((u_long)ext->mipTbp1Low | ((u_long)ext->mipTbp1High << 32)) + tmp;
                MAKE128(ltmp, context2 ? 0x35 : 0x34, mipTbp1);
                ADD_TO_PKT(ltmp);
            }
            {
                u_long mipTbp2 = ((u_long)ext->mipTbp2Low | ((u_long)ext->mipTbp2High << 32)) + tmp;
                MAKE128(ltmp, context2 ? 0x37 : 0x36, mipTbp2);
                ADD_TO_PKT(ltmp);
            }
        }
        else
        {
            tmp = (u_long)ext->mipTbp1Low | ((u_long)ext->mipTbp1High << 32);
            MAKE128(ltmp, context2 ? 0x35 : 0x34, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (u_long)ext->mipTbp2Low | ((u_long)ext->mipTbp2High << 32);
            MAKE128(ltmp, context2 ? 0x37 : 0x36, tmp);
            ADD_TO_PKT(ltmp);
        }
    }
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

extern "C" void SyncDCache(void *start, void *end);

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
// TODO(#1109): draft (158 instructions, this 144). The allocation is the game's; the chain is func_00369AC8's, with its
// differences (constants the game shifts at run time, the chunk count it divides out every iteration), and the game
// keeps the persistent flag in a saved register to the end (0x00366BD4, as func_00369AC8 its last argument) though
// nothing after the allocation reads it.
extern "C" void *func_00366BB0(RwUInt32 width, RwUInt32 height, RwUInt32 address, RwUInt32 depth, RwUInt8 persistent)
{
    u_long size = (width * height * depth) >> 3;
    void *buffer;
    RwUInt128 *packet;
    RwInt32 qwc;
    RwInt32 total;
    RwUInt128 cnt;
    RwInt32 i;

    if (persistent)
        buffer = RwMalloc((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0x30411);
    else
    {
        func_0034E468(10);
        buffer = func_0034EF80((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0);
    }

    packet = (RwUInt128 *)(((RwUInt32)buffer + 0x3F) & ~0x3F);
    qwc = (RwInt32)((size + 15) >> 4);
    total = qwc;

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
        *packet++ = D_0082A880[0];
    }

    SyncDCache((void *)(((RwUInt32)buffer + 0x3F) & ~0x3F), (RwUInt8 *)packet + 127);
    return buffer;
}
