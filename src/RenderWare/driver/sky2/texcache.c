/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/sky2/texcache.c#1 $";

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
typedef struct SkyTextureCacheEntry SkyTextureCacheEntry;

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
typedef struct SkyTextureCache SkyTextureCache;

// The texture cache (name invented): off until the device starts it. 64-aligned (0x00601180, 0x20 zeros after
// skyinst.c's data that nothing refers to), as sky2's other 64-aligned data (skyDefaultVifPrograms, skyStoreImage)
SkyTextureCache gTextureCache __attribute__((aligned(64))) = {TRUE, 0, 0, 0, 0, NULL, -1, -1, NULL, NULL, FALSE, (RwUInt32)-1, (RwUInt32)-1, -1, NULL};

extern RwInt32 skyRasterExt;
extern RwRaster *skyTextureRaster;

#define noCacheEntry ((RwUInt32)0xFFFFFFFF)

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
typedef struct SkyRasterExt SkyRasterExt;

#define EXTFROMRASTER(raster) RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt)

int gTextureCacheNumEntries = 196; // the texture cache's entry count (skeleton.cpp)
void skyUploadRaster(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

void _skyTexCacheNullUploadRaster(RwRaster *, RwBool);
void _skyTexCacheUploadRaster(RwRaster *raster, RwBool lock);
RwInt32 gTextureCacheUploadFlags = 0;
// two words after it that nothing refers to, both 1 (names invented)
RwInt32 gTextureCacheUnused1 = 1;
RwInt32 gTextureCacheUnused2 = 1;

// The upload packet's fixed qwords: TEXFLUSH, TRXPOS, TRXDIR and its GIF tag (A+D, five registers).
RwUInt128 gTextureUploadQWs[4];

RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwUInt128 *_rwDMAPktPtr;
extern u_long skyTex1_1; // the GS TEX1 register shadow
extern RwInt32 skyFrameBit;
extern sceGsDBuffDc skyDBuffDc; // the double buffer at the start of basky.c's skyDBuffDc

#define ADD_TO_PKT(q) MACRO_START { *_rwDMAPktPtr++ = (q); } MACRO_STOP

extern RwUInt128 *_rwDMALastTag; // the last DMA tag written (badma.c)

void SyncDCache(void *start, void *end);

// Builds the DMA chain that uploads size bytes from address to the GS in IMAGE transfers of at most 0x7FEE quadwords,
// in the 64-byte aligned buffer (name invented). The CNT quadword's halves are set up beforehand, its tag first
// (0x00369AF8). An inline helper that _SkyBuildPktForUpLoadAlignedContiguousRectangle and skyBuildUploadChain share: the file's functions are in address order
// elsewhere (as every driver unit's are), and skyBuildUploadChain comes after skyTexCacheEndFrame (0x00369AC0), near the end,
// while _SkyBuildPktForUpLoadAlignedContiguousRectangle (0x00366BB0, the file's first) has its code inlined; gcc 2.95 inlines only what it has already
// compiled, so the code was defined before both. As an `inline` function it is also past the -O3 size limit
// (8 * (8 + arguments) insns, 3 times that in insn uids) that a plain skyBuildUploadChain only just fits under (286 of 288
// uids), which left no room for the persistent test below.
// EOP and the REF id are shifted at run time (0x00369B80-0x00369B8C), so they are set per chunk (the identical arms,
// as skyUploadImageRows's, TODO(#1502)). The tail's MAKE128s take their low half first (0x00369BF8), as tmp and tmp1
// statements give.
// The game keeps persistent in $s3 across the loop (0x00369B2C, _SkyBuildPktForUpLoadAlignedContiguousRectangle's $s5) though nothing reads it: a test
// of it whose two arms are identical until jump2 cross-jumps them and deletes the branch. Here it is the tail's DMA tag
// set in both arms (presumably the RET tag of a kept chain and of this frame's, under two names): a u_long set escapes
// jump's conditional-move conversion, which turns the same test on a pointer or an int into a movn/movz that stays
// (`if (persistent) result = buffer; else result = buffer;`, `return` in each arm), and an arm that is a no-op in the
// source (`cnt = cnt`, a store of what is there) goes in cse or flow before the register allocators see persistent.
// The quadwords are kept in a variable per kind, GIF tags in giftag and the REF tags in dmatag (one pseudo each across
// the loop and the tail, so global-alloc gives the tail's GIF tag the loop's register, 0x00369C2C), the end's RET tag
// in one of its own (local to the tail: with it the tail's block has four local-alloc quantities, not three, whose
// hand sort gives _SkyBuildPktForUpLoadAlignedContiguousRectangle's TEXFLUSH address $v0, 0x00366DB8); the packet pointer is set just before the loop
// (the prologue's constants come before the mask, 0x00369B08-0x00369B20).
// TODO(#1109): the persistent test's identical arms are a stand-in for what the original's two arms set.
static inline void *MakeUploadChain(void *buffer, RwUInt32 address, long size, RwUInt8 persistent)
{
    RwUInt128 *packet;
    RwInt32 qwc = (RwInt32)((size + 15) >> 4);
    const RwInt32 total = qwc;
    u_long tmp, tmp1;
    RwUInt128 cnt, giftag, dmatag, ret;
    RwInt32 i;

    tmp = 0x10000001;
    tmp1 = (u_long)0x50000001 << 32;
    MAKE128(cnt, tmp1, tmp);

    packet = (RwUInt128 *)(((RwUInt32)buffer + 0x3F) & ~0x3F);
    for (i = 0; i < (total + 0x7FED) / 0x7FEE; i++)
    {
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
        MAKE128(giftag, 0, tmp);
        *packet++ = giftag;
        tmp = (n | (id << 28)) | ((u_long)address << 32);
        tmp1 = (u_long)(n | 0x50000000) << 32;
        MAKE128(dmatag, tmp1, tmp);
        *packet++ = dmatag;

        address += 0x7FEE * 16;
        qwc -= 0x7FEE;
    }

    // TODO(#1109): the end tag of a kept chain and of this frame's, the same RET (see above)
    if (persistent)
        tmp = 0x60000002;
    else
        tmp = 0x60000002;
    tmp1 = (u_long)0x50000002 << 32;
    MAKE128(ret, tmp1, tmp);
    *packet++ = ret;
    tmp = ((u_long)1 << 60) | 0x8001;
    tmp1 = 0xE;
    MAKE128(giftag, tmp1, tmp);
    *packet++ = giftag;
    *packet++ = gTextureUploadQWs[0];

    SyncDCache((void *)(((RwUInt32)buffer + 0x3F) & ~0x3F), (RwUInt8 *)packet + 127);
    return buffer;
}

void _rwDMAOpenGIFPkt(RwUInt32 count);
void *_rwDMAAllocPktData(RwUInt32 size, RwUInt32 flags);

const RwInt32 palWidths[8] = {8, 8, 8, 8, 16, 16, 16, 16}; // a palette's width in the upload by depth - 1 (GTA III's name: skyPrepareUploadRaster's static)
const RwInt32 palHeights[8] = {2, 2, 2, 2, 16, 16, 16, 16}; // and its height

void _rwDMAAddPURef(void *header);
RwBool _rwDMAOpenPath3Pkt(RwUInt32 flags, RwUInt32 qwc);
extern RwUInt128 *_rwDMAGIFTagPtr;
const RwInt32 gPaletteUploadWidths[8] = {8, 8, 8, 8, 16, 16, 16, 16}; // a palette's width in the CLUT by depth - 1
const RwInt32 gPaletteUploadHeights[8] = {2, 2, 2, 2, 16, 16, 16, 16}; // and its height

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
// depth weights the pointer's references (skyTexCacheReuploadPalette's pointer then gets $a3, the palette loop's source $t0)
#define OPEN_LOCAL_PKT(_pkt, _q)                                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (_pkt) = _rwDMAGIFTagPtr;                                                                                           \
        ADD_TO_LOCAL_PKT(_pkt, _q);                                                                                    \
    }                                                                                                                  \
    MACRO_STOP
#define CLOSE_LOCAL_PKT(_pkt) MACRO_START { _rwDMAGIFTagPtr = (_pkt); } MACRO_STOP

// The local packet opened with a prebuilt chain's numTransfers transfers of four quadwords from src, each one's image
// address (the third quadword's low half) relocated by offset (name invented; i, tmp, tmp1 and ltmp are the caller's):
// a statement macro, so the packet pointer's load waits for the offset's shifts (0x00367654), and the loop one level
// deeper weights its exit test's refs over the copy's source pointer's (the game's $a2 and $a3, 0x00367674-0x00367764)
#define OPEN_LOCAL_PKT_CHAIN(_pkt, _src, _num, _offset)                                                                \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (_pkt) = _rwDMAGIFTagPtr;                                                                                           \
        for (i = 0; i < (_num); i++)                                                                                   \
        {                                                                                                              \
            ADD_TO_LOCAL_PKT(_pkt, *(_src));                                                                           \
            (_src)++;                                                                                                  \
            ADD_TO_LOCAL_PKT(_pkt, *(_src));                                                                           \
            (_src)++;                                                                                                  \
            tmp = ((QWdata *)(_src))->ul64[0];                                                                         \
            tmp1 = ((QWdata *)(_src))->ul64[1];                                                                        \
            tmp += (_offset);                                                                                          \
            MAKE128(ltmp, tmp1, tmp);                                                                                  \
            ADD_TO_LOCAL_PKT(_pkt, ltmp);                                                                              \
            (_src)++;                                                                                                  \
            ADD_TO_LOCAL_PKT(_pkt, *(_src));                                                                           \
            (_src)++;                                                                                                  \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP


// Whether an entry at base lies in the GS memory from start to end, the newest entry ending at newestEnd
#define CACHEENTRYOVERLAPS(base, start, end, newestBase, newestEnd)                                                  \
    ((base) <= (newestBase) ? ((base) < (end) && (base) >= (start))                                                \
                            : (((start) >= (newestEnd) && (base) < (end)) || (start) <= (newestBase)))


extern RwInt32 skyRasterExt;
void skyUploadRaster(RwRaster *raster, RwUInt32 basePointer, RwUInt32 flags);

struct SkyRasterRegisters
{
    RwUInt8 rasterState[8];
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
    RwUInt32 clutOffset;
    RwUInt8 tex1State[4];
    RwUInt32 mipTbp1Low;
    RwUInt32 mipTbp1High;
    RwUInt32 mipTbp2Low;
    RwUInt32 mipTbp2High;
};
typedef struct SkyRasterRegisters SkyRasterRegisters;

// Name inferred. Builds the raster's GS TEX1 register: K (bits 32-43) and L (bits 19-20) from the mipmap parameters at
// 0x14, LCM and MXL from the byte at 0x16, and MMAG/MMIN from the filter mode.
void GetRasterTex1(RwRaster *raster, RwUInt64 *tex1, RwTextureFilterMode filtering);

void skyUploadImageRows(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                              RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride);

// Builds the DMA chain that uploads a width by height image of the given depth from address (GTA III's name): the
// buffer is RenderWare's memory when it is kept (persistent), or the DMA's own for this frame, sized for the transfers
// of at most 0x7FEE quadwords the image takes; the chain is MakeUploadChain's.
void *_SkyBuildPktForUpLoadAlignedContiguousRectangle(RwUInt32 width, RwUInt32 height, RwUInt32 address, RwUInt32 depth, RwUInt8 persistent)
{
    u_long size = (width * height * depth) >> 3;
    void *buffer;

    if (persistent)
        buffer = RwMalloc((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0x30411);
    else
    {
        _rwDMAOpenGIFPkt(10);
        buffer = _rwDMAAllocPktData((RwInt32)(((size + 15) / (0x7FEE * 16) + 1) * 3 * sizeof(RwUInt128) + 0xB0), 0);
    }

    return MakeUploadChain(buffer, address, size, persistent);
}

// Builds the upload chains of a raster's pixels, one per mip level, and of its palette, which a persistent raster
// keeps; a level whose pixels aren't 16-byte aligned or not packed is left without one (GTA III's name).
void skyPrepareUploadRaster(RwRaster *raster)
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
                ext->mipPixels[level] = _SkyBuildPktForUpLoadAlignedContiguousRectangle(width, height, (RwUInt32)pixels, depth, ext->cpPixelsLocked);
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
        RwInt32 palWidth = palWidths[raster->depth - 1];
        RwInt32 palHeight = palHeights[raster->depth - 1];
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
            ext->palette = _SkyBuildPktForUpLoadAlignedContiguousRectangle(palWidth, palHeight,
                                         (RwUInt32)raster->palette, palDepth, ext->cpPixelsLocked);
        if (!ext->cpPixelsLocked)
            ext->palette = NULL;
    }
}

// Sends a width by height block to the GS at basePointer through an upload chain (_SkyBuildPktForUpLoadAlignedContiguousRectangle's) (name invented).
// The game has the same code in both arms (0x00367060 and 0x00367140), with only the trailing TRXDIR qword merged.
// TODO(#1502): the two identical arms reproduce that; the original's arms must have differed in something that
// compiled away (the cross-jump stops at the last MAKE128, whose asm carries its source line).
void skySendUploadChain(RwUInt32 width, RwUInt32 height, RwUInt32 basePointer, RwUInt32 bufferWidth,
                              RwUInt32 pixelStorageMode, void *chain, RwUInt8 persistent)
{
    u_long tmp;
    RwUInt128 ltmp;

    if (persistent)
    {
        _rwDMAOpenGIFPkt(10);
        MAKE128(ltmp, 0, ((u_long)(((RwUInt32)chain + 0x3F) & ~0x3F) << 32) | 0x50000006);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[3]);
        ADD_TO_PKT(gTextureUploadQWs[0]);
        tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) |
              ((u_long)(basePointer & 0x3FFF) << 32) | ((u_long)pixelStorageMode << 24) | (10 << 16);
        MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[1]);
        tmp = ((u_long)height << 32) | width;
        MAKE128(ltmp, SCE_GS_TRXREG, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[2]);
    }
    else
    {
        _rwDMAOpenGIFPkt(10);
        MAKE128(ltmp, 0, ((u_long)(((RwUInt32)chain + 0x3F) & ~0x3F) << 32) | 0x50000006);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[3]);
        ADD_TO_PKT(gTextureUploadQWs[0]);
        tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) |
              ((u_long)(basePointer & 0x3FFF) << 32) | ((u_long)pixelStorageMode << 24) | (10 << 16);
        MAKE128(ltmp, SCE_GS_BITBLTBUF, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[1]);
        tmp = ((u_long)height << 32) | width;
        MAKE128(ltmp, SCE_GS_TRXREG, tmp);
        ADD_TO_PKT(ltmp);
        ADD_TO_PKT(gTextureUploadQWs[2]);
    }
}

// Uploads a width by height image row by row (each row stride bytes after the last) through a chain built in this
// frame's DMA memory (name invented). The loop is unrolled with a second induction variable for the chain's end
// (0x00367430), which needs -funroll-loops -freduce-all-givs as basky.c has.
// The BITBLTBUF and TRXREG quadwords have their own variables: built in the shared ltmp (live across the loop, so
// given its register by the global allocator) the BITBLTBUF word lands in $v0 and the 0x50 in $a1, not the game's
// $v1 and $v0 (0x00367368).
void skyUploadImageRows(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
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

    _rwDMAOpenGIFPkt(10);
    chain = (RwUInt128 *)_rwDMAAllocPktData(height * 3 * sizeof(RwUInt128) + 0x30, 0);

    _rwDMAOpenGIFPkt(10);
    tmp = ((u_long)(RwUInt32)chain << 32) | 0x50000006;
    MAKE128(ltmp, 0, tmp);
    ADD_TO_PKT(ltmp);
    ADD_TO_PKT(gTextureUploadQWs[3]);
    ADD_TO_PKT(gTextureUploadQWs[0]);
    tmp = ((u_long)pixelStorageMode << 56) | ((u_long)bufferWidth << 48) | ((u_long)(basePointer & 0x3FFF) << 32) |
          ((u_long)pixelStorageMode << 24) | (10 << 16);
    MAKE128(bitbltbuf, SCE_GS_BITBLTBUF, tmp);
    ADD_TO_PKT(bitbltbuf);
    ADD_TO_PKT(gTextureUploadQWs[1]);
    tmp = ((u_long)height << 32) | rowWidth;
    MAKE128(trxreg, SCE_GS_TRXREG, tmp);
    ADD_TO_PKT(trxreg);
    ADD_TO_PKT(gTextureUploadQWs[2]);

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
    *packet++ = gTextureUploadQWs[0];

    SyncDCache(chain, (RwUInt8 *)packet + 127);
}

// Uploads a raster to the GS memory at address: through the DMA chain the raster brings (a native texture's), or level
// by level through upload chains (kept with the raster when its pixels are, _SkyBuildPktForUpLoadAlignedContiguousRectangle) or copied row by row
// (name invented). The copy loops are unrolled (-funroll-loops, 0x00367668); the palette's copies load their
// quadwords before storing them (0x00367860), and its first five step the source after each copy (the packet's
// increment first, 0x00367790). The relocated quadword's halves and the trailer's go through the same tmp
// and tmp1 (as skyTexCacheReuploadPalette's), the low half relocated once both are read (0x00367690), and the last quadword is
// made from its constants: with that the trailer's halves take the game's $v0/$v1 (0x003678F0-0x00367934). One
// counter serves as the chain's quadword count, the transfer loop's index and the palette's remaining size (the
// game's $t2 for all three, 0x00367624, 0x0036765C, 0x00367780; an unsigned size, hence the >= 0x40 test).
// The level's upload chain is tested, allocated and handed to the first swizzled upload through a pointer to its slot
// (the game's 0x64($sp) and 0x60($sp), 0x00367B44 and 0x00367B9C); the other two uploads and the NULL store reach it
// through a byte pointer to the slots, ext + 0x3C made in the loop ($s5, 0x00367B50) plus level << 2 kept on the stack
// (0x5C($sp)): a shifted index is added to the base, $s5 first (0x00367BFC, 0x00367C30, 0x00367C58), where
// mipPixels[level]'s multiply comes first. With that layout the raster gets $fp only by a narrow margin over the slot
// pointer's reduced address (global-alloc priorities 1865 to 1928 without the unaligned block's raster->depth read,
// TODO(#1502)). The palette upload's CLUT mode and pointer come before the palette's size (with them reload's registers
// rotate through the game's $t0 in the level loop and the palette block, 0x00367B44-0x00367DBC).
// The prebuilt chain is copied by a statement macro (OPEN_LOCAL_PKT_CHAIN): its loop note on the packet pointer's
// load keeps that load after the offset's shifts and gives the address's reload one more dependent than the mask's
// lui, which sched2 then issues after it (0x0036763C-0x00367654); and the copy loop one loop level deeper gives its
// exit test's pseudo the refs to take $a2 ahead of the source pointer ($a3, 0x00367674-0x00367764).
// _rwDMAOpenPath3Pkt returns its RwBool: the call's unused $v0 keeps the mask out of $v0 (0x00367640).
void skyUploadRaster(RwRaster *raster, RwUInt32 address, RwUInt32 flags)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);

    if (ext->flags & 1)
    {
        RwUInt128 *chain = (RwUInt128 *)raster->originalPixels;
        RwUInt32 numTransfers = *(RwUInt32 *)chain;
        RwUInt128 *src = chain + 1;
        u_long offset;
        RwUInt128 *pkt;
        RwUInt32 i;
        u_long tmp, tmp1;
        RwUInt128 ltmp;

        gTextureCacheUploadFlags = flags;
        i = numTransfers * 4 + 4;
        if (raster->cFlags & 0x40)
            i += ext->sysMemPalSize >> 4;
        _rwDMAOpenPath3Pkt(flags, i);

        // the chain's addresses are relative to the raster's base pointer
        offset = (u_long)(address & ~0x3F) << 32 >> 6;
        OPEN_LOCAL_PKT_CHAIN(pkt, src, numTransfers, offset);

        if (raster->cFlags & 0x40)
        {
            RwUInt128 *palette = (RwUInt128 *)((RwUInt32 *)src)[-3];

            i = ext->sysMemPalSize;

            ADD_TO_LOCAL_PKT(pkt, *palette);
            palette++;
            ADD_TO_LOCAL_PKT(pkt, *palette);
            palette++;
            ADD_TO_LOCAL_PKT(pkt, *palette);
            palette++;
            ADD_TO_LOCAL_PKT(pkt, *palette);
            palette++;
            ADD_TO_LOCAL_PKT(pkt, *palette);
            i -= 0x50;

            palette = (RwUInt128 *)raster->palette;
            if (i >= 0x40)
            {
                while (i)
                {
                    RwUInt128 q0 = *palette++;
                    RwUInt128 q1 = *palette++;
                    RwUInt128 q2 = *palette++;
                    RwUInt128 q3 = *palette++;

                    ADD_TO_LOCAL_PKT(pkt, q0);
                    ADD_TO_LOCAL_PKT(pkt, q1);
                    ADD_TO_LOCAL_PKT(pkt, q2);
                    ADD_TO_LOCAL_PKT(pkt, q3);
                    i -= 0x40;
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

        tmp = 0x10000002;
        tmp1 = (u_long)0x50000002 << 32;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_LOCAL_PKT(pkt, ltmp);
        tmp = ((u_long)0x10000000 << 32) | 0x8001;
        tmp1 = 0xE;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_LOCAL_PKT(pkt, ltmp);
        MAKE128(ltmp, 0x7F, 0);
        ADD_TO_LOCAL_PKT(pkt, ltmp);
        _rwDMAGIFTagPtr = pkt;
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

        gTextureCacheUploadFlags = 0;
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
                    RwUInt8 *mipBase = (RwUInt8 *)ext->mipPixels;
                    void **mip = &ext->mipPixels[level];

                    if (!*mip)
                        *mip = _SkyBuildPktForUpLoadAlignedContiguousRectangle(width, height, (RwUInt32)pixels, depth, ext->cpPixelsLocked);

                    // PSMT8 and PSMT4 textures swizzled to PSMCT32 and PSMCT16
                    if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                        skySendUploadChain(width >> 1, height >> 1, basePointer, bufferWidths[level] >> 1, SCE_GS_PSMCT32,
                                      *mip, ext->cpPixelsLocked);
                    else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                        skySendUploadChain(width >> 1, height >> 1, basePointer, bufferWidths[level] >> 1, SCE_GS_PSMCT16,
                                      *(void **)(mipBase + (level << 2)), ext->cpPixelsLocked);
                    else
                        skySendUploadChain(width, height, basePointer, bufferWidths[level], pixelStorageMode,
                                      *(void **)(mipBase + (level << 2)), ext->cpPixelsLocked);

                    if (!ext->cpPixelsLocked)
                        *(void **)(mipBase + (level << 2)) = NULL;
                }
                else
                {
                    if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                        skyUploadImageRows(width >> 1, height >> 1, pixels, basePointer, bufferWidths[level] >> 1, 32,
                                      SCE_GS_PSMCT32, stride);
                    else if ((ext->flags & 4) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT4)
                        skyUploadImageRows(width >> 1, height >> 1, pixels, basePointer, bufferWidths[level] >> 1, 16,
                                      SCE_GS_PSMCT16, stride);
                    else
                        skyUploadImageRows(width, height, pixels, basePointer, bufferWidths[level], depth,
                                      pixelStorageMode, stride);
                }
            }
            else
            {
                // An unaligned level isn't uploaded: the game still tests for a swizzled PSMT8 level (0x00367D1C)
                // and keeps the flags test's branch and the PSM's computation, but not the compare's branch.
                // TODO(#1502): a stand-in that writes the raster's depth back: reload_cse deletes the store of the
                // register it knows holds that memory, flow2 (after building its blocks, so the branch stays) deletes
                // the read, then dead, and jump2 deletes the branch to the next insn alone. That
                // leaves the game's block, and the read's two loop-weighted refs give the raster $fp (see above); the
                // three skyUploadImageRows calls end in jumps and cross-jump into the game's one call (0x00367D0C). The
                // compare's 0x13 is reloaded into the first register free across the branch, $a0 in the game
                // (0x00367D28), so something lives in $v1 there: here the upload flags, read before the test and
                // written back in the arm (a global, so no pseudo's refs change; a value read from the raster or ext
                // adds refs that reorder the saved registers). Tried: a body that
                // dies in flow1 goes with its PSM before sched2, an empty one in cse2's jump pass; an int or pointer
                // set in the arm (`packed = FALSE`, the PSM it holds) is if-converted to a movn and a store; a load
                // into a variable (`depth = raster->depth`) stays as a load and a spill store; the read before the
                // test leaves the arm empty at flow2, whose block tidying then takes the branch and the PSM; a copy
                // of the level's pixel step ending in `continue` cross-jumps away in jump2 but promotes pixels over
                // the other saved registers; a use that combine folds away (nonzero bits) still leaves the arm's set.
                RwUInt32 uploadFlags = gTextureCacheUploadFlags;

                if ((ext->flags & 2) && ((ext->lsb >> 20) & 0x3F) == SCE_GS_PSMT8)
                {
                    RwInt32 rasterDepth = raster->depth;

                    raster->depth = rasterDepth;
                    gTextureCacheUploadFlags = uploadFlags;
                }
            }

            pixels += stride * height;
            if ((RwUInt32)pixels & 0xF)
                pixels = (RwUInt8 *)(((RwUInt32)pixels + 0xF) & ~0xF);
        }

        if (ext->sysMemPalSize && raster->depth <= 8)
        {
            RwUInt32 clutStorageMode = (ext->msb >> 19) & 0xF;
            RwUInt32 clutPointer = (address >> 6) + ext->palOffset;
            RwInt32 palWidth = gPaletteUploadWidths[raster->depth - 1];
            RwInt32 palHeight = gPaletteUploadHeights[raster->depth - 1];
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
                ext->palette = _SkyBuildPktForUpLoadAlignedContiguousRectangle(palWidth, palHeight, (RwUInt32)raster->palette, palDepth,
                                             ext->cpPixelsLocked);
            skySendUploadChain(palWidth, palHeight, clutPointer, 1, clutStorageMode, ext->palette, ext->cpPixelsLocked);
            if (!ext->cpPixelsLocked)
                ext->palette = NULL;
        }
    }

    DI();
    ext->dmaRefCount++;
    EI();
    if (++ext->dmaClrCount == 1)
        _rwDMAAddPURef(ext);
}

// The cache's upload callback (installed by skyTexCacheOpenCache): finds the raster GS memory after the newest entry
// (or at the cache's base), evicting the oldest entries it overlaps, and uploads it there. With lock set, a raster
// another GS context still draws from isn't overwritten: the upload is left for later (name invented).
// The address is set in each arm from the value its test worked out (cse's copies of the newest entry's end and of the
// cache's base, the game's $a1, which jump2 cross-jumps into one copy to $s1, 0x00368020): neither copy reaches the
// join on both ways, so gcse's copy propagation leaves the address a register of its own. The locked-cache tests sit
// in one `if (lock)` (no second test of lock, 0x00368034), the oldest entry is read in the first (the game's $a3 in
// the context test's slot, 0x00368044), and the two blocks after the upload share oldExt (a pseudo across blocks,
// so local-alloc doesn't tie it to the plugin offset: $a0, 0x00368234 and 0x00368318). The eviction loop works out its
// next entry at the bottom, after the step (the step's cache address is the entry's, 0x00368328, and the newest entry
// test reads the index again, 0x00368360): the loop's exit test (expand_end_loop's, 0x00368354-0x0036838C) holds the
// raster and newest entry tests and the first arm of the overlap test only, so the second arm's break has to come more
// than 30 insns from the loop's start; a label in the test (the raster test in two ifs) keeps the first jump pass from
// copying it ahead of the loop, which would make the loop one of several entries and lose loop.c's hoisting ($t3-$t8,
// 0x0036826C-0x003682E0), and the jump pass after loop.c copies it instead (0x003682DC).
void _skyTexCacheUploadRaster(RwRaster *raster, RwBool lock)
{
    SkyRasterExt *ext = EXTFROMRASTER(raster);
    RwUInt32 top, size, address, index;

    if ((ext->flags & 1) == 0 && lock != FALSE)
        return;

    if (ext->cacheEntry)
    {
        if (gTextureCache.newestEntry == (RwUInt32)(ext->cacheEntry - gTextureCache.entries))
        {
            if (lock)
                return;

            DI();
            ext->dmaRefCount++;
            EI();
            if (++ext->dmaClrCount == 1)
                _rwDMAAddPURef(ext);
            gTextureCache.lastUploadedRaster = raster;
            return;
        }
    }

    if (ext->cacheLocked)
        return;

    if (gTextureCache.lastLockedEntry != gTextureCache.entryCapacity)
        top = gTextureCache.entries[gTextureCache.lastLockedEntry].base;
    else
        top = gTextureCache.base + gTextureCache.size;

    size = ext->nTexCacheSize;
    if (gTextureCache.newestEntry != noCacheEntry &&
        top - (gTextureCache.entries[gTextureCache.newestEntry].base + gTextureCache.entries[gTextureCache.newestEntry].size) >=
            size)
        address = gTextureCache.entries[gTextureCache.newestEntry].base + gTextureCache.entries[gTextureCache.newestEntry].size;
    else
    {
        if (top - gTextureCache.base < size)
            return;
        address = gTextureCache.base;
    }

    if (lock)
    {
        if (gTextureCache.newestEntry != noCacheEntry)
        {
            index = gTextureCache.oldestEntry;
            if (gTextureCache.context1Entry != noCacheEntry && !gTextureCache.entries[gTextureCache.context1Entry].raster)
                gTextureCache.context1Entry = noCacheEntry;
            if (gTextureCache.context2Entry != noCacheEntry && !gTextureCache.entries[gTextureCache.context2Entry].raster)
                gTextureCache.context2Entry = noCacheEntry;
        }

        // Nothing another context draws from may be overwritten
        if (gTextureCache.newestEntry != noCacheEntry)
        {
            RwUInt32 next, end, newestBase, newestEnd;
            SkyTextureCacheEntry *entry;

            next = gTextureCache.newestEntry + 1;
            if (next == gTextureCache.lastLockedEntry)
                next = 0;
            if (next == index)
            {
                if (next == gTextureCache.context1Entry || next == gTextureCache.context2Entry)
                    return;
                if (++index == gTextureCache.lastLockedEntry)
                    index = 0;
            }

            end = address + ((ext->nTexCacheSize + 0x7FF) & ~0x7FF);
            newestBase = gTextureCache.entries[gTextureCache.newestEntry].base;
            newestEnd = newestBase + gTextureCache.entries[gTextureCache.newestEntry].size;
            entry = &gTextureCache.entries[index];
            while (next != index &&
                   (!entry->raster ||
                    CACHEENTRYOVERLAPS((RwUInt32)entry->base, address, end, newestBase, newestEnd)))
            {
                if (entry->raster && (index == gTextureCache.context1Entry || index == gTextureCache.context2Entry))
                    return;
                if (++index == gTextureCache.lastLockedEntry)
                    index = 0;
                entry = &gTextureCache.entries[index];
            }
        }
    }

    if (ext->cacheEntry)
    {
        ext->cacheEntry->raster = NULL;
        ext->cacheEntry = NULL;
    }

    skyUploadRaster(raster, address, lock);

    if (gTextureCache.newestEntry != noCacheEntry)
    {
        RwUInt32 next, end, newestBase, newestEnd;
        SkyTextureCacheEntry *entry;
        SkyRasterExt *oldExt;

        next = gTextureCache.newestEntry + 1;
        if (next == gTextureCache.lastLockedEntry)
            next = 0;
        if (next == gTextureCache.oldestEntry)
        {
            // The cache is full: the oldest entry goes
            if (gTextureCache.entries[next].raster)
            {
                oldExt = EXTFROMRASTER(gTextureCache.entries[next].raster);
                oldExt->cacheEntry->raster = NULL;
                oldExt->cacheEntry = NULL;
            }
            if (++gTextureCache.oldestEntry == gTextureCache.lastLockedEntry)
                gTextureCache.oldestEntry = 0;
        }

        gTextureCache.entries[next].raster = raster;
        ext->cacheEntry = &gTextureCache.entries[next];
        gTextureCache.entries[next].base = address;
        gTextureCache.entries[next].size = (ext->nTexCacheSize + 0x7FF) & ~0x7FF;
        end = address + gTextureCache.entries[next].size;

        // and so do the older entries the raster overlaps
        newestBase = gTextureCache.entries[gTextureCache.newestEntry].base;
        newestEnd = newestBase + gTextureCache.entries[gTextureCache.newestEntry].size;
        entry = &gTextureCache.entries[gTextureCache.oldestEntry];
        for (;;)
        {
            if (entry->raster && next == gTextureCache.oldestEntry)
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
                    oldExt = EXTFROMRASTER(entry->raster);
                    oldExt->cacheEntry->raster = NULL;
                    oldExt->cacheEntry = NULL;
                }
            }
            if (++gTextureCache.oldestEntry == gTextureCache.lastLockedEntry)
                gTextureCache.oldestEntry = 0;
            entry = &gTextureCache.entries[gTextureCache.oldestEntry];
        }
        gTextureCache.newestEntry = next;
    }
    else
    {
        gTextureCache.newestEntry = 0;
        ext->cacheEntry = gTextureCache.entries;
        gTextureCache.oldestEntry = 0;
        ext->cacheEntry->raster = raster;
        gTextureCache.entries[0].base = address;
        gTextureCache.entries[0].size = (ext->nTexCacheSize + 0x7FF) & ~0x7FF;
    }
}

// Name inferred, as skyTexCacheCloseCache's counterpart: the cache takes the GS memory from base to base + size.
// The upload packet's fixed qwords are stored as each is made, the GIF tag first, its halves set up beforehand
// (0x00368490).
RwBool skyTexCacheOpenCache(RwInt32 base, RwInt32 size)
{
    gTextureCache.base = base;
    gTextureCache.initialBase = base;
    gTextureCache.size = size;
    gTextureCacheUploadFlags = 0;

    if (gTextureCache.enabled)
    {
        gTextureCache.entries =
            (SkyTextureCacheEntry *)(RwMalloc(gTextureCacheNumEntries * sizeof(SkyTextureCacheEntry), 0x40411));
        if (!gTextureCache.entries)
            return FALSE;

        gTextureCache.newestEntry = noCacheEntry;
        gTextureCache.oldestEntry = noCacheEntry;
        gTextureCache.entryCapacity = gTextureCacheNumEntries;
        gTextureCache.lastLockedEntry = gTextureCacheNumEntries;
        gTextureCache.uploadRaster = _skyTexCacheUploadRaster;
        gTextureCache.lastUploadedRaster = NULL;
        gTextureCache.context1Entry = noCacheEntry;
        gTextureCache.context2Entry = noCacheEntry;
    }
    else
        gTextureCache.uploadRaster = _skyTexCacheNullUploadRaster;

    {
        RwUInt128 texflush, trxpos, trxdir, giftag;
        u_long tmp, tmp1;

        tmp = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
        tmp1 = SCE_GIF_PACKED_AD;
        MAKE128(giftag, tmp1, tmp);
        gTextureUploadQWs[3] = giftag;
        MAKE128(texflush, SCE_GS_TEXFLUSH, 0);
        gTextureUploadQWs[0] = texflush;
        MAKE128(trxpos, SCE_GS_TRXPOS, 0);
        gTextureUploadQWs[1] = trxpos;
        MAKE128(trxdir, SCE_GS_TRXDIR, 0);
        gTextureUploadQWs[2] = trxdir;
    }

    return TRUE;
}

RwBool skyTexCacheCloseCache(void)
{
    if (gTextureCache.enabled)
    {
        RwUInt32 index = gTextureCache.oldestEntry;
        while (index != gTextureCache.newestEntry)
        {
            RwRaster *raster = gTextureCache.entries[index].raster;
            if (raster)
                RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt)->cacheEntry = NULL;
            index = (index + 1) % gTextureCache.lastLockedEntry;
        }
        // The locked entries also clear the raster lock flag (0x00368598).
        for (index = gTextureCache.lastLockedEntry; index < gTextureCache.entryCapacity; ++index)
        {
            RwRaster *raster = gTextureCache.entries[index].raster;
            if (raster)
            {
                SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
                ext->cacheLocked = FALSE;
                ext->cacheEntry = NULL;
            }
        }
        RwFree(gTextureCache.entries);
    }

    gTextureCache.enabled = TRUE;
    gTextureCache.releaseRaster = NULL;
    gTextureCache.newestEntry = 0;
    gTextureCache.oldestEntry = 0;
    gTextureCache.entryCapacity = 0;
    gTextureCache.lastLockedEntry = 0;
    gTextureCache.entries = NULL;
    gTextureCache.base = -1;
    gTextureCache.initialBase = -1;
    gTextureCache.uploadRaster = NULL;
    gTextureCache.lastUploadedRaster = NULL;
    gTextureCache.size = -1;
    return TRUE;
}

// Uploads a cached raster's palette again, through the end of the DMA chain the raster brings, after it was
// unlocked (SkyRasterUnlockPalette, 0x0035B4B8), and sends TEX0 again if the raster is the one set (name invented).
// One source pointer walks the chain, the palette's header and the palette (the game's $s0 throughout), and each copy
// is an ADD_TO_LOCAL_PKT with the source stepped after it (0x003686B4).
// The TEX0 test reads the entries pointer and the extension's entry once (the game's mtlo ahead of both arms' madd and
// the entry's load in the branch's slot, 0x003688E4).
// The packet is opened and closed through statement macros (OPEN_LOCAL_PKT, CLOSE_LOCAL_PKT): the pointer's load then
// follows the offset (0x003686B0) and its 122 loop-weighted refs outrank the palette loop's source (pseudo 121 over
// 258), which gives the game's $a3/$t0. The relocated quadword's halves go through tmp and tmp1 as the trailer's do:
// tmp1's longer life puts the trailer's first two high halves in the game's $a0 (0x00368880). The upload is the then
// arm of an if whose else returns FALSE: that copy of the return follows the arm's jump to the TEX0 test (a barrier),
// so jump2 can't cross-jump the first return into it and keeps the first one's block, which the tests after it
// branch back to (0x00368648).
RwBool skyTexCacheReuploadPalette(RwRaster *raster)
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

    if (!ext->cacheEntry)
        return FALSE;

    if ((raster->cFlags & 0x40) && (ext->flags & 1))
    {
        // the palette's transfer is the chain's last
        chain = (RwUInt128 *)raster->originalPixels;
        src = chain + 1;
        src += (*(RwUInt32 *)chain - 1) * 4;
        _rwDMAOpenPath3Pkt(0, (ext->sysMemPalSize >> 4) + 8);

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
        MAKE128(ltmp, 0x7F, 0);
        ADD_TO_LOCAL_PKT(pkt, ltmp);
        CLOSE_LOCAL_PKT(pkt);
    }
    else
        return FALSE;

    if (gTextureCache.lastUploadedRaster != raster)
        return TRUE;
    entries = gTextureCache.entries;
    cacheEntry = ext->cacheEntry;
    if (gTextureCache.useContext2)
    {
        if (cacheEntry != &entries[gTextureCache.context2Entry])
            return TRUE;
    }
    else if (cacheEntry != &entries[gTextureCache.context1Entry])
        return TRUE;

    // TODO(#1577): TEX0 is sent with variables of its own (the game's $a2/$t0 quadwords where the packet's are in $v0,
    // 0x00368930): maybe an inlined helper's, not a known original form
    {
        u_long tmp, tmp1;
        RwUInt128 ltmp;

        _rwDMAOpenVIFPkt(0x80000000, 3);
        tmp = ((u_long)0x10000000 << 32) | 0x8002;
        tmp1 = 0xE;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
        MAKE128(ltmp, 0x3F, 0);
        ADD_TO_PKT(ltmp);
        tmp = (u_long)ext->lsb | ((u_long)ext->msb << 32);
        tmp1 = gTextureCache.useContext2 ? 7 : 6;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }
    return TRUE;
}

// Makes a raster the texture of the next primitives (context 2's if asked to): uploads it into the cache if it isn't
// there yet and sends its TEX0, MIPTBP1 and MIPTBP2 registers (and TEX1, in context 1) unless they're set already
// (name invented).
RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool context2)
{
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
    u_long tmp, tmp1;
    RwUInt128 ltmp;

    if (raster != gTextureCache.lastUploadedRaster && !(raster->cType & rwRASTERDONTALLOCATE) && raster->cpPixels &&
        !ext->cacheEntry)
        gTextureCache.uploadRaster(raster, FALSE);

    if (ext->cacheEntry && gTextureCache.enabled)
    {
        RwUInt32 basePointer = (RwUInt32)ext->cacheEntry->base >> 6;
        ext->lsb = (ext->lsb & ~0x3FFFu) | (basePointer & 0x3FFF);
        basePointer += ext->palOffset;
        ext->msb = (ext->msb & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
    }

    if ((raster->cType & rwRASTERTYPEMASK) != rwRASTERTYPECAMERA && !ext->cacheEntry)
        return FALSE;

    if (gTextureCache.lastUploadedRaster == raster && skyTextureRaster != (RwRaster *)noCacheEntry &&
        gTextureCache.useContext2 == context2)
    {
        if ((raster->cType & rwRASTERTYPEMASK) != rwRASTERTYPECAMERA)
            return TRUE;
        if (raster->parent == raster)
            return TRUE;
    }

    gTextureCache.lastUploadedRaster = raster;
    gTextureCache.useContext2 = context2;
    if (ext->cacheEntry && gTextureCache.enabled)
    {
        if (!context2)
            gTextureCache.context1Entry = ext->cacheEntry - gTextureCache.entries;
        else
            gTextureCache.context2Entry = ext->cacheEntry - gTextureCache.entries;
    }

    if (!ext->cacheLocked && !gTextureCacheUploadFlags && gTextureCache.enabled)
        _rwDMALastTag = NULL;

    _rwDMAOpenVIFPkt(0x80000000, context2 ? 0x1F : 0x20);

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
        u_long frame = (skyFrameBit & 1) ? *(u_long *)&skyDBuffDc.draw11.frame1
                                        : *(u_long *)&skyDBuffDc.draw01.frame1;
        tmp = (tmp & ~(u_long)0x3FFF) | ((ext->lsb & 0x3FFF) + ((frame & 0x1FF) << 5));
    }
    {
        tmp1 = context2 ? 7 : 6;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    if (!context2)
    {
        skyTex1_1 &= ~(((u_long)0xFFF << 32) | (3 << 19) | 0x21C);
        skyTex1_1 |= ext->maxMipLevel | ((u_long)(ext->mipmapKL & 0xFFF) << 32) |
                      ((u_long)((ext->mipmapKL >> 12) & 3) << 19);
        {
                tmp = skyTex1_1;
            MAKE128(ltmp, 0x14, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    {
        u_long tbp = ext->lsb & 0x3FFF;
        u_long base = tbp | (tbp << 20) | (tbp << 40);

        if (gTextureCache.enabled)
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

    gTextureCacheUploadFlags = 0;
    return TRUE;
}

void RpSkyTexCacheReleaseRaster(RwRaster *raster)
{
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
    if (gTextureCache.enabled)
    {
        if (ext->cacheEntry)
        {
            RwUInt32 index;
            ext->cacheEntry->raster = NULL;
            index = ext->cacheEntry - gTextureCache.entries;

            // Raster access records the entry for each GS context (0x00368B44 and 0x00368B5C).
            if (index == gTextureCache.context1Entry)
                gTextureCache.context1Entry = noCacheEntry;
            if (index == gTextureCache.context2Entry)
                gTextureCache.context2Entry = noCacheEntry;

            if (index == gTextureCache.newestEntry)
            {
                for (;;)
                {
                    if (gTextureCache.newestEntry == gTextureCache.oldestEntry ||
                        gTextureCache.entries[gTextureCache.newestEntry].raster)
                        break;
                    if (gTextureCache.newestEntry == 0)
                        gTextureCache.newestEntry = gTextureCache.lastLockedEntry;
                    --gTextureCache.newestEntry;
                }
            }
            else if (index == gTextureCache.oldestEntry)
            {
                while (gTextureCache.newestEntry != gTextureCache.oldestEntry &&
                       !gTextureCache.entries[gTextureCache.oldestEntry].raster)
                {
                    if (++gTextureCache.oldestEntry == gTextureCache.lastLockedEntry)
                        gTextureCache.oldestEntry = 0;
                }
            }

            if (!gTextureCache.entries[gTextureCache.newestEntry].raster)
            {
                gTextureCache.newestEntry = noCacheEntry;
                gTextureCache.oldestEntry = noCacheEntry;
            }
        }
    }
    else if (gTextureCache.releaseRaster && ext->cacheEntry)
        gTextureCache.releaseRaster(raster);

    ext->cacheEntry = NULL;
    if (raster == gTextureCache.lastUploadedRaster)
        gTextureCache.lastUploadedRaster = NULL;
}

// Locks a raster into the top of the texture cache (uploading it there) or releases it. The cache below the locked
// entries is flushed first, as skyTexCacheFlush does (without forgetting the last raster set, skyTextureRaster).
// The locked entry's base is worked out in each arm (0x00369120, the subtraction in both, the store shared).
// The lock and unlock paths share the entry index; the flush uses a separate cache-address copy (0x00369064).
RwBool skyTexCacheRasterLock(RwRaster *raster, RwBool lock)
{
    RwUInt32 index;
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster->parent, skyRasterExt);

    if (gTextureCache.enabled)
    {
        if (lock)
        {
            SkyTextureCacheEntry *entry;
            RwUInt32 size;
            RwInt32 base;
            RwUInt32 basePointer;

            if (ext->cacheLocked)
                return TRUE;
            if (gTextureCache.lastLockedEntry < 7)
                return FALSE;
            if ((RwUInt32)(gTextureCache.entries[gTextureCache.lastLockedEntry].base - gTextureCache.base) <
                ext->nTexCacheSize)
                return FALSE;

            if (gTextureCache.newestEntry != noCacheEntry)
            {
                index = gTextureCache.oldestEntry - 1;
                do
                {
                    RwRaster *cached;

                    ++index;
                    if (index == gTextureCache.lastLockedEntry)
                        index = 0;

                    cached = gTextureCache.entries[index].raster;
                    if (cached)
                    {
                        RWPLUGINOFFSET(SkyRasterExt, cached, skyRasterExt)->cacheEntry = NULL;
                        if (gTextureCache.entries[index].raster == gTextureCache.lastUploadedRaster)
                            gTextureCache.lastUploadedRaster = NULL;
                        gTextureCache.entries[index].raster = NULL;
                    }
                } while (index != gTextureCache.newestEntry);
            }
            gTextureCache.newestEntry = noCacheEntry;
            gTextureCache.oldestEntry = noCacheEntry;

            index = gTextureCache.lastLockedEntry - 1;
            gTextureCache.entries[index].raster = raster;
            entry = &gTextureCache.entries[index];
            size = ext->nTexCacheSize;
            if (gTextureCache.lastLockedEntry == (RwUInt32)gTextureCacheNumEntries)
                base = gTextureCache.base + gTextureCache.size - size;
            else
                base = gTextureCache.entries[gTextureCache.lastLockedEntry].base - size;
            entry->base = base;
            gTextureCache.entries[index].size = ext->nTexCacheSize;
            gTextureCache.lastLockedEntry = index;
            ext->cacheEntry = &gTextureCache.entries[index];
            ext->cacheLocked = TRUE;

            if (!(raster->cType & rwRASTERDONTALLOCATE) && raster->cpPixels)
                skyUploadRaster(raster, gTextureCache.entries[index].base, 0);

            basePointer = (RwUInt32)ext->cacheEntry->base >> 6;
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
            index = ext->cacheEntry - gTextureCache.entries;
            ext->cacheEntry = NULL;
            if (gTextureCache.lastUploadedRaster == raster)
                gTextureCache.lastUploadedRaster = NULL;

            // Unlocking the lowest locked entry gives back the free entries above it
            if (index == gTextureCache.lastLockedEntry)
            {
                while (gTextureCache.lastLockedEntry < (RwUInt32)gTextureCacheNumEntries &&
                       !gTextureCache.entries[gTextureCache.lastLockedEntry].raster)
                    ++gTextureCache.lastLockedEntry;
            }
        }
        return TRUE;
    }

    return FALSE;
}

void skyTexCacheFlush(void)
{
    if (!gTextureCache.enabled)
        return;

    if (gTextureCache.newestEntry != noCacheEntry)
    {
        RwUInt32 index = gTextureCache.oldestEntry - 1;
        do
        {
            RwRaster *raster;

            ++index;
            if (index == gTextureCache.lastLockedEntry)
                index = 0;

            raster = gTextureCache.entries[index].raster;
            if (raster)
            {
                SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
                ext->cacheEntry = NULL;
                if (gTextureCache.entries[index].raster == gTextureCache.lastUploadedRaster)
                    gTextureCache.lastUploadedRaster = NULL;
                gTextureCache.entries[index].raster = NULL;
            }
        } while (index != gTextureCache.newestEntry);
    }

    skyTextureRaster = NULL;
    gTextureCache.newestEntry = noCacheEntry;
    gTextureCache.oldestEntry = noCacheEntry;
}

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
void skyTexCacheRestoreRaster(void)
{
    RwRaster *raster = gTextureCache.lastUploadedRaster;

    if (raster)
    {
        SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
        RwBool context2 = gTextureCache.useContext2;
        u_long tmp, tmp1;

        _rwDMAOpenVIFPkt(0x80000000, 0x20);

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
            u_long frame = (skyFrameBit & 1) ? *(u_long *)&skyDBuffDc.draw11.frame1
                                            : *(u_long *)&skyDBuffDc.draw01.frame1;
            tmp = (tmp & ~(u_long)0x3FFF) | ((ext->lsb & 0x3FFF) + ((frame & 0x1FF) << 5));
        }
        {
            RwUInt128 ltmp;
            tmp1 = context2 ? 7 : 6;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }

        skyTex1_1 &= ~(((u_long)0xFFF << 32) | (3 << 19) | 0x21C);
        skyTex1_1 |= ext->maxMipLevel | ((u_long)(ext->mipmapKL & 0xFFF) << 32) |
                      ((u_long)((ext->mipmapKL >> 12) & 3) << 19);
        {
            RwUInt128 ltmp;
            tmp = skyTex1_1;
            MAKE128(ltmp, context2 ? 0x15 : 0x14, tmp);
            ADD_TO_PKT(ltmp);
        }

        // the MIPTBP registers hold offsets from the level 0 base while the cache manages the GS memory
        {
        u_long base;
        {
            u_long tbp = ext->lsb & 0x3FFF;
            base = tbp | (tbp << 20) | (tbp << 40);
        }
        {
        RwUInt128 ltmp;
        if (gTextureCache.enabled)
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
    }
}

// Uploads a raster that isn't in the cache yet and points its TEX0 base and CLUT pointers at its cache entry
void skyTexCachePrefetchRaster(RwRaster *raster)
{
    SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);

    if (raster == gTextureCache.lastUploadedRaster)
        return;
    if (raster->cType & rwRASTERDONTALLOCATE)
        return;
    if (!raster->cpPixels)
        return;
    if (ext->cacheEntry)
        return;

    gTextureCache.uploadRaster(raster, TRUE);
    if (ext->cacheEntry && gTextureCache.enabled)
    {
        RwUInt32 basePointer = (RwUInt32)ext->cacheEntry->base >> 6;
        ext->lsb = (ext->lsb & ~0x3FFFu) | (basePointer & 0x3FFF);
        basePointer += ext->palOffset;
        ext->msb = (ext->msb & ~(0x3FFFu << 5)) | ((basePointer & 0x3FFF) << 5);
    }
}

void ClearTextureCacheLocks(void)
{
    RwUInt32 index;

    if (!gTextureCache.enabled)
        return;

    for (index = gTextureCache.lastLockedEntry; index < gTextureCache.entryCapacity; ++index)
    {
        RwRaster *raster = gTextureCache.entries[index].raster;
        if (raster)
        {
            SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
            ext->cacheLocked = FALSE;
            ext->cacheEntry = NULL;
            if (gTextureCache.entries[index].raster == gTextureCache.lastUploadedRaster)
                gTextureCache.lastUploadedRaster = NULL;
            gTextureCache.entries[index].raster = NULL;
        }
    }

    gTextureCache.lastLockedEntry = gTextureCache.entryCapacity;
}

// Sky texture cache names are inferred.
RwBool SetTextureCacheDisabled(RwBool disabled)
{
    if (gTextureCache.base == -1)
    {
        gTextureCache.enabled = !disabled;
        return TRUE;
    }
    return FALSE;
}

RwInt32 GetTextureCacheBase(void)
{
    return gTextureCache.base;
}

RwInt32 GetTextureCacheSize(void)
{
    return gTextureCache.size;
}

RwBool SetRasterCacheUploadCallBack(SkyRasterCacheUploadCallBack callback)
{
    gTextureCache.uploadRaster = callback;
    return TRUE;
}

SkyRasterCacheUploadCallBack GetRasterCacheUploadCallBack(void)
{
    return gTextureCache.uploadRaster;
}

RwBool RpSkyTexCacheSetReleaseCallBack(SkyCacheReleaseCallBack callback)
{
    gTextureCache.releaseRaster = callback;
    return TRUE;
}

SkyCacheReleaseCallBack RpSkyTexCacheGetReleaseCallBack(void)
{
    return gTextureCache.releaseRaster;
}

// The names of these texture base pointer helpers are inferred.
RwUInt32 GetRasterTex0BasePointer(RwRaster *raster)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    return ext->tex0Low & 0x3FFF;
}

RwRaster *skyTexSetTex0(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->tex0Low = low;
    ext->tex0High = high;

    return raster;
}

RwRaster *skyTexGetTex0(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low = ext->tex0Low;
    *high = ext->tex0High;

    return raster;
}

// Handwritten: the filter mode is decoded by repeated `addi $at, ..., -2` (0x00369830, 0x00369844, 0x00369858),
// an instruction on $at that ee-gcc never emits (spimdisasm flags the function as handwritten), so it stays assembly
__asm__(
    ".section .text.GetRasterTex1, \"ax\", @progbits\n"
    ".align 3\n"
    ".globl GetRasterTex1\n"
    ".type GetRasterTex1, @function\n"
    ".ent GetRasterTex1\n"
    "GetRasterTex1:\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    ".extern skyRasterExt, 4\n"
    "    lw      $7, skyRasterExt\n"
    "    daddu   $2, $4, $0\n"
    "    addu    $7, $2, $7\n"
    "    lhu     $4, 0x14($7)\n"           // K | L << 12
    "    lbu     $3, 0x16($7)\n"           // LCM | MXL << 2
    "    srl     $8, $4, 12\n"
    "    andi    $4, $4, 0xFFF\n"
    "    andi    $8, $8, 0x3\n"
    "    dsll32  $4, $4, 0\n"
    "    dsll    $8, $8, 19\n"
    "    or      $3, $3, $4\n"
    "    or      $3, $3, $8\n"
    "    addi    $1, $6, -2\n"             // rwFILTERLINEAR: MMAG and MMIN linear
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x60\n"
    "    bltzl   $1, 1f\n"                 // rwFILTERNEAREST
    "     ori    $3, $3, 0x0\n"
    "    addi    $1, $1, -2\n"             // rwFILTERMIPLINEAR
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x120\n"
    "    bltzl   $1, 1f\n"                 // rwFILTERMIPNEAREST
    "     ori    $3, $3, 0x80\n"
    "    addi    $1, $1, -2\n"             // rwFILTERLINEARMIPLINEAR
    "    beql    $1, $0, 1f\n"
    "     ori    $3, $3, 0x160\n"
    "    ori     $3, $3, 0xC0\n"           // rwFILTERLINEARMIPNEAREST
    "1:\n"
    "    nop\n"
    "    jr      $31\n"
    "     sd     $3, 0($5)\n"
    ".set pop\n"
    ".end GetRasterTex1\n"
    ".size GetRasterTex1, . - GetRasterTex1\n"
    ".previous\n");

RwRaster *skyTexSetMiptbp1(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->mipTbp1Low = low;
    ext->mipTbp1High = high;
    return raster;
}

RwRaster *skyTexGetMiptbp1(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low = ext->mipTbp1Low;
    *high = ext->mipTbp1High;
    return raster;
}

RwRaster *SetRasterMipTbp(RwRaster *raster, RwUInt32 high1, RwUInt32 low1, RwUInt32 high2, RwUInt32 low2)
{
    SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
    ext->mipTbp1Low = low1;
    ext->mipTbp1High = high1;
    ext->mipTbp2Low = low2;
    ext->mipTbp2High = high2;
    return raster;
}

RwRaster *GetRasterMipTbp(RwRaster *raster, RwUInt32 *high1, RwUInt32 *low1, RwUInt32 *high2, RwUInt32 *low2)
{
    const SkyRasterRegisters *ext = RWPLUGINOFFSETCONST(SkyRasterRegisters, raster, skyRasterExt);
    *low1 = ext->mipTbp1Low;
    *high1 = ext->mipTbp1High;
    *low2 = ext->mipTbp2Low;
    *high2 = ext->mipTbp2High;
    return raster;
}

// Name inferred from the cache-disabled guard and the raster presence flag at 0x00369900.
RwRaster *SetRasterCachePresent(RwRaster *raster, RwBool present)
{
    if (!gTextureCache.enabled)
    {
        SkyRasterExt *ext = RWPLUGINOFFSET(SkyRasterExt, raster, skyRasterExt);
        // With cache management disabled, the link slot holds a presence sentinel (0x0036992C).
        ext->cacheEntry = (SkyTextureCacheEntry *)((RwUInt32)(present != FALSE));
        return raster;
    }
    return NULL;
}

// The DMA upload at 0x00369940 requires a 16-byte source address. Name inferred.
RwBool skyUploadPixelData(RwInt32 width, RwInt32 height, const void *pixels, RwUInt32 basePointer,
                                   RwUInt32 bufferWidth, RwUInt32 bitsPerPixel, RwUInt32 pixelStorageMode, RwInt32 stride)
{
    if (((RwUInt32)pixels & 0xF) == 0)
        skyUploadImageRows(width, height, pixels, basePointer, bufferWidth, bitsPerPixel, pixelStorageMode, stride);
    return TRUE;
}

RwRaster *SetRasterTex0BasePointer(RwRaster *raster, RwUInt32 basePointer)
{
    skyUploadRaster(raster, basePointer, 0);
    {
        SkyRasterRegisters *ext = RWPLUGINOFFSET(SkyRasterRegisters, raster, skyRasterExt);
        const RwUInt32 clutBasePointer = (basePointer + ext->clutOffset) & 0x3FFF;
        const RwUInt32 rasterBasePointer = basePointer & 0x3FFF;
        const RwUInt32 tex0Low = ext->tex0Low & ~0x3FFFu;
        const RwUInt32 tex0High = ext->tex0High & ~(0x3FFFu << 5);
        ext->tex0Low = tex0Low | rasterBasePointer;
        ext->tex0High = tex0High | (clutBasePointer << 5);
    }
    return raster;
}

RwInt32 RpSkyTexCacheGetStartAddress(void)
{
    return gTextureCache.base;
}

RwBool SetTextureCacheBase(RwInt32 base)
{
    RwInt32 end;

    if (gTextureCache.base == -1 || !gTextureCache.enabled)
        return FALSE;

    // Round up to the texture cache allocation boundary.
    base = (base + 0x7FF) & ~0x7FF;
    end = gTextureCache.lastLockedEntry != gTextureCache.entryCapacity
                          ? gTextureCache.entries[gTextureCache.lastLockedEntry].base
                          : gTextureCache.base + gTextureCache.size;
    if (base < gTextureCache.initialBase || base >= end)
        return FALSE;

    skyTexCacheFlush();
    gTextureCache.size -= base - gTextureCache.base;
    gTextureCache.base = base;
    return TRUE;
}

// The retail SDK leaves the cache frame-end hook empty (0x00369AC0).
void skyTexCacheEndFrame(void)
{
}

// The chain builder on its own (name invented; nothing in the game calls it).
void *skyBuildUploadChain(void *buffer, RwUInt32 address, long size, RwUInt8 persistent)
{
    return MakeUploadChain(buffer, address, size, persistent);
}

// The SDK installs this callback when the texture cache is disabled (0x00368480).
void _skyTexCacheNullUploadRaster(RwRaster *raster, RwBool lock)
{
}
