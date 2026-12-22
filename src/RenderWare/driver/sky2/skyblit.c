#include <string.h>
#include <rwcore.h>
#include <eetypes.h>
#include <libgraph.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/sky2/skyblit.c#1 $";

RwRaster *skyCurRas;
RwRaster *blitRaster[2];
RwInt32 rasterNum;
RwRect destClipRect;

extern RwInt32 skyRasterExt;
extern RwUInt128 *_rwDMAPktPtr;
extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwUInt32 count);
/* The GS register shadows: ZBUF_1, FRAME_1, XYOFFSET_1, TEX1_1 (and the one saved around a blit), ALPHA_1, TEST_1 */
extern u_long skyZbuf_1;
extern u_long skyFrame_1;
extern u_long skyXyoffset_1;
extern u_long skyTex1_1;
u_long skySavedTex1_1;
extern u_long skyAlpha_1;
extern u_long skyTest_1;
extern RwRaster *skyTextureRaster;
extern RwInt32 skyFrameBit;
extern sceGsDBuffDc skyDBuffDc;
/* the DMA's interlace state: whether the field matters, and its parity bits */
extern RwUInt8 _rwDMAFieldMode;
extern RwUInt8 _rwDMAFieldShown;
extern volatile RwUInt8 _rwDMAFlipsQueued;
extern volatile RwUInt8 _rwDMAFlipPending;
extern RwInt32 _rwSkyFindMSB(RwUInt32 value);
extern RwBool _rwSkyRasterClearRect(void *unused, void *rectangle, RwInt32 color);

// The sky driver's raster plugin as the blits use it.
typedef struct SkyBlitRasterExt
{
    RwInt32 dmaRefCount; // DMA chains still referencing the raster, counted with interrupts off
    RwInt32 dmaClearCount;
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
    RwUInt32 paletteOffset;
    RwUInt16 tex1State;
    RwUInt8 maxMipLevel;
    RwUInt8 pad17;
    RwUInt32 mipTbp1Low;
    RwUInt32 mipTbp1High;
    RwUInt32 mipTbp2Low;
    RwUInt32 mipTbp2High;
    RwUInt32 sysMemSize;
    RwUInt32 hasPalette;
    RwUInt32 texCacheSize;
    RwUInt8 pad34[2];
    RwUInt8 flags;
    RwUInt8 pad37;
    void *palette;
    void *mipPixels[7];
} SkyBlitRasterExt;

// A second set of memory functions the driver frees raster palettes with.
extern RwMemoryFunctions D_008251E4;

RwBool _rwSkyRasterFinaliseStart(void)
{
    skyCurRas = NULL;
    blitRaster[0] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
    if (blitRaster[0])
    {
        blitRaster[1] = RwRasterCreate(0, 0, 0, rwRASTERDONTALLOCATE);
        if (blitRaster[1])
        {
            rasterNum = 0;
            return TRUE;
        }
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    return FALSE;
}

void _rwSkyRasterInitiateStop(void)
{
    if (blitRaster[0])
    {
        RwRasterDestroy(blitRaster[0]);
        blitRaster[0] = NULL;
    }
    if (blitRaster[1])
    {
        RwRasterDestroy(blitRaster[1]);
        blitRaster[1] = NULL;
    }
}

RwBool _rwSkyRasterClear(void *unusedOut, void *unusedIn, RwInt32 color)
{
    RwBool success = FALSE;
    if (skyCurRas)
    {
        RwRect rectangle;
        rectangle.y = 0;
        rectangle.x = 0;
        rectangle.w = skyCurRas->width;
        rectangle.h = skyCurRas->height;
        success = _rwSkyRasterClearRect(NULL, &rectangle, color);
    }
    return success;
}

RwBool _rwSkyRasterSetContext(void *unusedOut, void *rasterIn, RwInt32 unused)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    skyCurRas = raster;
    destClipRect.x = raster->nOffsetX;
    destClipRect.y = raster->nOffsetY;
    destClipRect.w = raster->width;
    destClipRect.h = raster->height;
    return TRUE;
}

// Clips an unscaled destination rectangle and offsets the matching source rectangle.
RwBool unScaledSpriteClip(RwRect *source, RwRect *destination)
{
    if (destination->x + destination->w > destClipRect.x &&
        destination->y + destination->h > destClipRect.y &&
        destination->x < destClipRect.x + destClipRect.w &&
        destination->y < destClipRect.y + destClipRect.h)
    {
        if (destination->x < destClipRect.x)
        {
            const RwInt32 clipped = destClipRect.x - destination->x;
            destination->w -= clipped;
            source->x += clipped;
            destination->x = destClipRect.x;
        }

        if (destination->x + destination->w > destClipRect.x + destClipRect.w)
            destination->w = destClipRect.x + destClipRect.w - destination->x;

        if (destination->y < destClipRect.y)
        {
            const RwInt32 clipped = destClipRect.y - destination->y;
            destination->h -= clipped;
            source->y += clipped;
            destination->y = destClipRect.y;
        }

        if (destination->y + destination->h > destClipRect.y + destClipRect.h)
            destination->h = destClipRect.y + destClipRect.h - destination->y;

        if (destination->w > 0 && destination->h > 0)
        {
            source->w = destination->w;
            source->h = destination->h;
            return TRUE;
        }
    }
    return FALSE;
}

// Scale the source crop by the current destination dimensions before each clipped edge.
RwBool scaledSpriteClip(RwRect *source, RwRect *destination)
{
    if (destination->x + destination->w > destClipRect.x &&
        destination->y + destination->h > destClipRect.y &&
        destination->x < destClipRect.x + destClipRect.w &&
        destination->y < destClipRect.y + destClipRect.h)
    {
        if (destination->x < destClipRect.x)
        {
            const RwInt32 clipped = destClipRect.x - destination->x;
            const RwInt32 sourceClip = clipped * source->w / destination->w;
            destination->w -= clipped;
            source->w -= sourceClip;
            destination->x = destClipRect.x;
            source->x += sourceClip;
        }

        if (destination->x + destination->w > destClipRect.x + destClipRect.w)
        {
            const RwInt32 clipped = destination->x + destination->w - (destClipRect.x + destClipRect.w);
            const RwInt32 sourceClip = clipped * source->w / destination->w;
            destination->w -= clipped;
            source->w -= sourceClip;
        }

        if (destination->y < destClipRect.y)
        {
            const RwInt32 clipped = destClipRect.y - destination->y;
            const RwInt32 sourceClip = clipped * source->h / destination->h;
            destination->h -= clipped;
            source->h -= sourceClip;
            destination->y = destClipRect.y;
            source->y += sourceClip;
        }

        if (destination->y + destination->h > destClipRect.y + destClipRect.h)
        {
            const RwInt32 clipped = destination->y + destination->h - (destClipRect.y + destClipRect.h);
            const RwInt32 sourceClip = clipped * source->h / destination->h;
            destination->h -= clipped;
            source->h -= sourceClip;
        }

        if (destination->w > 0 && destination->h > 0 && source->w > 0 && source->h > 0)
            return TRUE;
    }
    return FALSE;
}

// 0x0035C490: name invented. Rebuilds a blit raster's TEX0, MIPTBP and texture cache sizes once the raster
// render functions have made it a sub raster of their source, freeing the palette and mip level copies it had.
// The 32-bit case takes the page rows first (the multiply's operands are the columns then the rows, and the width's
// load, the raster's last use, is the one sched1 issues first); the palettised depths are two complete arms (jump2
// cross-jumps their common tail, so hasPalette's `li` is in the arm's block, ready before the shift: 0x0035C868).
// The mip level array is walked through a pointer taken before the buffer width and the MIPTBP low word: sched1
// then issues the pointer first and the `li $fp, 0x4000` lands in the first test's delay slot (0x0035C520).
void skyBlitRasterSetTexRegs(RwRaster *raster)
{
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwUInt32 width = 1 << (_rwSkyFindMSB(raster->width - 1) + 1);
    RwUInt32 height = 1 << (_rwSkyFindMSB(raster->height - 1) + 1);
    RwInt32 bytesPerPixel = (raster->depth + 7) >> 3;
    RwInt32 i;
    RwUInt32 tbw;
    RwUInt32 size;
    RwUInt32 mipTbp;
    void **mipPixels;

    if (ext->palette)
    {
        D_008251E4.rwfree(ext->palette);
        ext->palette = NULL;
    }
    mipPixels = ext->mipPixels;
    tbw = width >> 6;
    mipTbp = 1 << 14; // MIPTBP1/2's low word: no mip levels, buffer width 1
    for (i = 0; i < 7; i++)
    {
        if (mipPixels[i])
        {
            RwFree(mipPixels[i]);
            mipPixels[i] = NULL;
        }
    }

    ext->tex0Low = (tbw ? tbw : 1) << 14 | (_rwSkyFindMSB(width) & 0xF) << 26 |
                   (_rwSkyFindMSB(height) & 0xF) << 30;
    ext->tex0High = (_rwSkyFindMSB(height) & 0xF) >> 2;
    ext->tex1State = 0;

    switch (raster->cFormat & 0x6F)
    {
    case rwRASTERFORMAT1555 >> 8:
        ext->tex0Low |= 0xA00000;
        ext->tex0High |= 0x2C;
        break;
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT1555) >> 8:
        ext->tex0High |= 0x50002C;
        ext->tex0Low |= 0x1300000;
        ext->tex0High |= 0x20000000;
        break;
    case (rwRASTERFORMATPAL8 | rwRASTERFORMAT8888) >> 8:
        ext->tex0Low |= 0x1300000;
        ext->tex0High |= 0x2000002C;
        break;
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT1555) >> 8:
        ext->tex0High |= 0x50002C;
        ext->tex0Low |= 0x1400000;
        ext->tex0High |= 0x20000000;
        break;
    case (rwRASTERFORMATPAL4 | rwRASTERFORMAT8888) >> 8:
        ext->tex0Low |= 0x1400000;
        ext->tex0High |= 0x2000002C;
        break;
    case rwRASTERFORMAT888 >> 8:
        ext->tex0Low |= 0x100000;
        break;
    case rwRASTERFORMAT8888 >> 8:
        ext->tex0High |= 0x2C;
        break;
    }

    ext->sysMemSize = height * width * bytesPerPixel;

    // GS pages: 64x32 texels at 32 bits, 64x64 at 16, 128x64 at 8 and 128x128 at 4. Below 32 bits the original
    // multiplies the page counts in 64 bits (__muldi3, the row count zero-extended), so an unsigned long operand.

    if (raster->depth > 16)
    {
        RwInt32 rows = (raster->height + 31) / 32;

        ext->texCacheSize = ((raster->width + 63) / 64) * rows << 11;
        ext->hasPalette = 0;
    }
    else if (raster->depth == 16)
    {
        ext->texCacheSize = (RwInt32)(((raster->width + 63) / 64) * (unsigned long)(RwUInt32)((raster->height + 63) / 64)) << 11;
        ext->hasPalette = 0;
    }
    else if (raster->depth == 8)
    {
        size = (RwInt32)(((raster->width + 127) / 128) * (unsigned long)(RwUInt32)((raster->height + 63) / 64));
        ext->hasPalette = 1;
        ext->texCacheSize = (size << 11) + 0x1000;
        ext->paletteOffset = ((size << 11) + 0x800) >> 6;
    }
    else
    {
        size = (RwInt32)(((raster->width + 127) / 128) * (unsigned long)(RwUInt32)((raster->height + 127) / 128));
        ext->hasPalette = 1;
        ext->texCacheSize = (size << 11) + 0x1000;
        ext->paletteOffset = ((size << 11) + 0x800) >> 6;
    }

    ext->mipTbp1Low = mipTbp;
    ext->mipTbp1High = 0x400004;
    ext->mipTbp2Low = mipTbp;
    ext->mipTbp2High = 0x400004;
    ext->maxMipLevel = 0;
}

extern RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);
extern void RpSkyTexCacheReleaseRaster(RwRaster *raster);
// The sky driver's sprite helpers (spriteSetup and spriteUnsetup as GTA III's; spriteRender invented): called once before the strips (with the camera raster type), once
// per strip (screen corners, texel coordinates in 1/16ths, alpha blending on or off) and once after them.
extern void spriteSetup(RwInt32 type);
extern /* One sprite of a blit: the corners on screen and the texel coordinates in 1/16ths, alpha blended or not */
void spriteRender(RwInt32 x0, RwInt32 y0, RwInt32 x1, RwInt32 y1, RwInt32 u0, RwInt32 v0, RwInt32 u1,
                          RwInt32 v1, RwBool blend);
extern void spriteUnsetup(void);
extern RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern void _rwDMAAddPURef(void *header);
extern int DIntr(void);
extern int func_005459B0(void); // EIntr (0x005459B0), unnamed in the SDK symbols

// A 1555 pixel as a GS 8888 one (alpha 0x80 is opaque).
#define SKY1555TO8888(p) \
    ((((p) & 0x8000) << 16) | (((p) & 0x7C00) << 9) | (((p) & 0x3E0) << 6) | (((p) & 0x1F) << 3))

// A GS 8888 pixel as a 1555 one: opaque from half alpha.
#define SKY8888TO1555(p) \
    ((((p) & 0xF80000) >> 9) | ((p) > 0x3FFFFFFF ? 0x8000 : 0) | (((p) & 0xF800) >> 6) | (((p) & 0xF8) >> 3))

// One pixel converted from *src to *dst. These are statement macros: their loop notes keep each pixel's code
// together in the loops gcc unrolls (RwRasterRenderFast's, 0x0035FF7C), where stores and loads of different types
// would otherwise be interleaved.
#define SKYCONVERT1555TO8888(dst, pixel) MACRO_START { *(dst) = SKY1555TO8888(pixel); } MACRO_STOP
#define SKYCONVERT8888TO1555(dst, pixel) MACRO_START { *(dst) = SKY8888TO1555(pixel); } MACRO_STOP

// The GS's 8-bit CLUT order: index bits 3 and 4 swapped.
#define SKYCLUTINDEX(i) (((i) & 0xE7) | (((i) & 0x10) >> 1) | (((i) & 0x08) << 1))

// One 8-bit channel of a blend, times 0x80 (GS alpha runs to 0x80). The blends mask the channel's bits out of it in
// place and shift them once (andi 0x7F80, then sll 17 for alpha: 0x0035CD40), with no shift down first.
#define SKYMIX(s, d, a, ia) ((s) * (a) + (d) * (ia))

// The blends are statement macros (their loop notes order the game's scheduling and weight the register allocation).
// Blends a GS 8888 source pixel over a destination one (GS alpha, 0x80 opaque): from alpha 0x7F the source is copied.
#define SKYBLEND8888(dst, p)                                                                                          \
    MACRO_START                                                                                                       \
    {                                                                                                                 \
        if ((p) > 0x7F000000)                                                                                         \
            *(dst) = (p);                                                                                             \
        else                                                                                                          \
        {                                                                                                             \
            const RwUInt32 d = *(dst);                                                                                \
            const RwUInt32 alpha = ((p) & 0xFF000000) >> 24;                                                          \
            const RwUInt32 invAlpha = 0x80 - alpha;                                                                   \
                                                                                                                      \
            *(dst) = ((SKYMIX(alpha, (d & 0xFF000000) >> 24, alpha, invAlpha) & 0x7F80) << 17) +                      \
                     ((SKYMIX(((p) & 0xFF0000) >> 16, (d & 0xFF0000) >> 16, alpha, invAlpha) & 0x7F80) << 9) +        \
                     ((SKYMIX(((p) & 0xFF00) >> 8, (d & 0xFF00) >> 8, alpha, invAlpha) & 0x7F80) << 1) +              \
                     ((SKYMIX((p) & 0xFF, d & 0xFF, alpha, invAlpha) & 0x7F80) >> 7);                                 \
        }                                                                                                             \
    }                                                                                                                 \
    MACRO_STOP

// A 1555 source pixel over a GS 8888 destination: only opaque ones are drawn. The alpha test is outside the
// statement macro, the store inside: the test's value then counts a loop level less in local-alloc's priorities and
// leaves $v0 to the 8-bit sources' CLUT index (0x0035CF78).
#define SKYBLEND1555TO8888(dst, p)                                                                                    \
    if ((p) & 0x8000)                                                                                                 \
        MACRO_START { *(dst) = 0x80000000 | (((p) & 0x7C00) << 9) | (((p) & 0x3E0) << 6) | (((p) & 0x1F) << 3); } MACRO_STOP

// The same conversion as a statement macro holding the pixel and its test, as SKYCOPY1555 is: the 4-bit sources'
// pixel loads then start the nibble's arm inside the macro, which aligns the arm's label and its join as the game's are
// (8-byte padding at 0x0035EE6C and 0x0035EE7C), and the 1555 palettes' uses count a loop level more.
// TODO(#1583): presumably one macro in the original, with SKYBLEND1555TO8888's test outside the statement only for
// _rwSkyRasterRender's local-alloc (0x0035CF78).
#define SKYCOPY1555TO8888(dst, p)                                                                                     \
    MACRO_START                                                                                                       \
    {                                                                                                                 \
        const RwUInt16 pixel = (p);                                                                                   \
                                                                                                                      \
        if (pixel & 0x8000)                                                                                           \
            *(dst) = 0x80000000 | ((pixel & 0x7C00) << 9) | ((pixel & 0x3E0) << 6) | ((pixel & 0x1F) << 3);           \
    }                                                                                                                 \
    MACRO_STOP

// A 1555 source pixel onto a 1555 destination: only opaque ones are drawn. A CLUT lookup passed as the pixel is then
// inside the statement macro and counts a loop level more: the 4-bit 1555 to 1555 palette then outranks the source
// pointer and takes $a2 (0x0035DD70).
#define SKYCOPY1555(dst, p)                                                                                           \
    MACRO_START                                                                                                       \
    {                                                                                                                 \
        const RwUInt16 pixel = (p);                                                                                   \
                                                                                                                      \
        if (pixel & 0x8000)                                                                                           \
            *(dst) = pixel;                                                                                           \
    }                                                                                                                 \
    MACRO_STOP

// Blends a GS 8888 source pixel over a 1555 destination one. The pixel's loads (a CLUT lookup passed as the pixel)
// are inside the statement macro with the alpha, as SKYBLEND8888's are: the palette's use then counts a loop level
// more (the 1555-destination case's 8888 palette outranks its dstPad << 1 and takes $s7, 0x0035DB9C) and the loads
// start the macro's code, so the alpha's mask and threshold are set up beside them (0x0035DBE4, 0x0035E0EC).
#define SKYBLEND8888TO1555(dst, p)                                                                                    \
    MACRO_START                                                                                                       \
    {                                                                                                                 \
        const RwUInt32 alpha = (p) & 0xFF000000;                                                                      \
                                                                                                                      \
        if (alpha > 0x7F000000)                                                                                       \
            *(dst) = 0x8000 | (((p) & 0xF80000) >> 9) | (((p) & 0xF800) >> 6) | (((p) & 0xF8) >> 3);                  \
        else                                                                                                          \
        {                                                                                                             \
            const RwUInt32 d = *(dst);                                                                                \
            const RwUInt32 a = alpha >> 24;                                                                           \
            const RwUInt32 invAlpha = 0x80 - a;                                                                       \
                                                                                                                      \
            *(dst) = (((a * a + 0x2000 + ((d & 0x8000) >> 8) * invAlpha) & 0x4000) << 1) +                            \
                     (SKYMIX(((p) & 0xFF0000) >> 16, (d & 0x7C00) >> 7, a, invAlpha) & 0x7C00) +                      \
                     ((SKYMIX(((p) & 0xFF00) >> 8, (d & 0x3E0) >> 2, a, invAlpha) & 0x7C00) >> 5) +                   \
                     ((SKYMIX((p) & 0xFF, (d & 0x1F) << 3, a, invAlpha) & 0x7C00) >> 10);                             \
        }                                                                                                             \
    }                                                                                                                 \
    MACRO_STOP

// RwRasterRender: draws a raster at a position, alpha blended. A camera destination draws it on the GS as 64-row
// texture strips through the two blit rasters; a system-memory one is blended pixel by pixel.
// The destination test before the switch is only the source's type (sltiu on cType - 1, 0x0035C97C); a ZBUFFER
// destination is the switch's case.
// As in _rwSkyRasterRenderFast the pixel switch's default comes first (no `return FALSE` falls into the epilogue, and
// the raster type test's copy is kept, 0x0035C98C), the bytes per pixel come before the offsets are taken off and the
// 4-bit pad is taken in two steps.
// The 1555 palette is a variable of the system-memory block, shared by the 8888-destination case's arms and the
// 1555-destination case's 8-bit one (the game has it in $t0 in all three, 0x0035CF38, 0x0035DAD4); the 4-bit
// 1555-destination arm declares its own, which takes $a2 (0x0035DD70). The 8888 palette is a variable of each of the
// two cases, shared by their 8-bit and 4-bit arms ($t8 and $s7, 0x0035D020, 0x0035DB9C): one for both cases conflicts
// with the 1555-destination case's pixels, and it then takes $s7 from the 8888-destination case's dstPad << 2.
// The 16-bit copy breaks to a `return TRUE` after the switch, as in _rwSkyRasterRenderScaled: load_mems then leaves
// dstRect.w to be reloaded into the column counter each row (0x0035D9D8).
// The 8888 palette's lookups are passed to SKYBLEND8888 as its pixel, the 4-bit ones too: as a variable of its own
// the blend's alpha test outranks the index in local-alloc (0x0035CF78, 0x0035D5AC).
// The 8888 to 1555 blends are passed their pixel's load too (the source pixel, the CLUT lookups), so it starts the
// blend's statement macro (0x0035D854, 0x0035DBE4-0x0035E1F0).
RwBool _rwSkyRasterRender(void *rasterIn, void *positionIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *position = (RwRect *)positionIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.x = 0;
    srcRect.y = 0;
    srcRect.w = raster->width;
    srcRect.h = raster->height;
    dstRect.x = position->x + skyCurRas->nOffsetX;
    dstRect.y = position->y + skyCurRas->nOffsetY;
    dstRect.w = raster->width;
    dstRect.h = raster->height;

    if (!unScaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 dstY = dstRect.y;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        spriteSetup(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            skyTexCacheAccessRaster(blitRaster[rasterNum], FALSE);
            spriteRender(dstRect.x, dstY, dstRect.x + dstRect.w, dstY + rows, 8, 8, (srcRect.w << 4) - 8,
                          (srcRect.h << 4) - 8, TRUE);
            dstY += rows;
            rasterNum ^= 1;
        }
        spriteUnsetup();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            _rwDMAAddPURef(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwInt32 srcPad, dstPad;
        RwInt32 x; // one column counter for every case's loops: the game has it in $t9 in all of them (0x0035CC90)
        const RwUInt16 *palette16;

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        if (raster->depth == 4)
        {
            srcPad = raster->stride - dstRect.w / 2;
            srcPad -= (srcRect.x & 1) & (dstRect.w & 1);
        }
        else
            srcPad = raster->stride / srcBpp - dstRect.w;
        dstPad = skyCurRas->stride / dstBpp - dstRect.w;

        switch (dstBpp * 10 + srcBpp)
        {
        default:
            return FALSE;
        case 44:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888(dst, pixel);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 42:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    SKYBLEND1555TO8888(dst, pixel);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 41:
        {
            RwUInt32 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;
            const RwUInt32 *palette32;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYBLEND1555TO8888(dst, palette16[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYBLEND8888(dst, palette32[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            const RwUInt16 pixel = palette16[*src >> 4];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            // TODO(#1580): a statement macro for each pixel, from the game's scheduling: the second
                            // pixel's load then waits for the first one's dst step (0x0035D2B0)
                            MACRO_START
                            {
                                const RwUInt16 pixel = palette16[*src & 0xF];

                                SKYBLEND1555TO8888(dst, pixel);
                            }
                            MACRO_STOP;
                            dst++;
                            MACRO_START
                            {
                                const RwUInt16 pixel = palette16[*src >> 4];

                                SKYBLEND1555TO8888(dst, pixel);
                            }
                            MACRO_STOP;
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            const RwUInt16 pixel = palette16[*src & 0xF];

                            SKYBLEND1555TO8888(dst, pixel);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            SKYBLEND8888(dst, palette32[*src >> 4]);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            SKYBLEND8888(dst, palette32[*src & 0xF]);
                            dst++;
                            SKYBLEND8888(dst, palette32[*src >> 4]);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            SKYBLEND8888(dst, palette32[*src & 0xF]);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    SKYBLEND8888TO1555(dst, *src);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 22:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    SKYCOPY1555(dst, *src);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            break;
        }
        case 21:
        {
            RwUInt16 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;
            const RwUInt32 *palette32;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYCOPY1555(dst, palette16[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYBLEND8888TO1555(dst, palette32[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            SKYCOPY1555(dst, palette16[*src >> 4]);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            SKYCOPY1555(dst, palette16[*src & 0xF]);
                            dst++;
                            SKYCOPY1555(dst, palette16[*src >> 4]);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            SKYCOPY1555(dst, palette16[*src & 0xF]);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            SKYBLEND8888TO1555(dst, palette32[*src >> 4]);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            SKYBLEND8888TO1555(dst, palette32[*src & 0xF]);
                            dst++;
                            SKYBLEND8888TO1555(dst, palette32[*src >> 4]);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x > 0)
                        {
                            SKYBLEND8888TO1555(dst, palette32[*src & 0xF]);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return TRUE;
    }
    }
}

// RwRasterRenderScaled: draws a raster stretched to a rectangle, alpha blended; system-memory destinations step
// through the source with Bresenham-style error terms.
// A 4-bit source's column is unsigned (srl, 0x0035EE58), the even pixel's arm first. Every 4-bit loop draws each
// nibble in its own arm, the pixel's load passed to the arm's macro: the game cross-jumps the arms' identical tails
// (the 8888-palette ones onto a 1555 destination, 0x0035F8B4-0x0035F970; the 8888 destination's, 0x0035EFD0), and the
// macro's statement ahead of each arm's load gives the arm's label and the join the loop alignment the game's have
// (the padding at 0x0035EE6C, 0x0035EE7C, 0x0035F79C, 0x0035F7AC).
// The pixel switch's default comes first and the bytes per pixel before the offsets, as in _rwSkyRasterRenderFast.
// The strips' height is a 16.16 step added to dstY after the corners use it (0x0035E620); one column counter
// serves every case (the game has it in $s2 in all of them) and the row error takes the source rows after the row's
// pixels, before the source row is stepped (the copy to $s0, 0x0035E94C); the 8-bit sources pass their CLUT lookup
// to the blend directly, as in _rwSkyRasterRender. The heights are read before the widths, srcH before dstW: sched1
// then copies srcH to its spill slot before skyCurRas's stride is loaded, through $v0 (0x0035E774), and srcH's slot
// comes before srcW's.
// Each palette is declared in its own arm. The 4-bit loops' source column is the case's variable (one for both arms,
// so the 8888-destination one conflicts with the 8888 arm's destination and takes $t3, 0x0035EE38).
// The 16-bit copy breaks to a `return TRUE` after the switch: its row loop then has no single exit label and load_mems
// leaves dstRect.w to be reloaded each row (0x0035F308), as in _rwSkyRasterRenderFast.
// The 8888 to 1555 blends are passed their pixel's load (the source pixel, the CLUT lookups), as in
// _rwSkyRasterRender.
RwBool _rwSkyRasterRenderScaled(void *rasterIn, void *rectIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *rect = (RwRect *)rectIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.w = raster->width;
    srcRect.h = raster->height;
    srcRect.x = 0;
    srcRect.y = 0;
    dstRect.x = rect->x + skyCurRas->nOffsetX;
    dstRect.y = rect->y + skyCurRas->nOffsetY;
    dstRect.w = rect->w;
    dstRect.h = rect->h;

    if (!scaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 srcH = srcRect.h;
        RwUInt32 dstY = dstRect.y << 16; // 16.16
        RwInt32 dstH = dstRect.h;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        spriteSetup(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;
            RwUInt32 dstRows;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            dstRows = ((rows << 16) * dstH) / srcH;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            skyTexCacheAccessRaster(blitRaster[rasterNum], FALSE);
            spriteRender(dstRect.x, dstY >> 16, dstRect.x + dstRect.w, (dstY + dstRows) >> 16, 8, 8,
                          (srcRect.w << 4) - 8, (srcRect.h << 4) - 8, TRUE);
            dstY += dstRows;
            rasterNum ^= 1;
        }
        spriteUnsetup();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            _rwDMAAddPURef(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwUInt8 *dstRow, *srcRow;
        RwInt32 dstW, dstH, srcH, srcW;
        RwInt32 rowError;
        RwInt32 colError; // one for every case's loops
        RwInt32 x;

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        dstH = dstRect.h;
        srcH = srcRect.h;
        dstW = dstRect.w;
        srcW = srcRect.w;
        rowError = -dstH;
        dstRow = skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x;
        if (raster->depth == 4)
            srcRow = raster->cpPixels + raster->stride * srcRect.y;
        else
            srcRow = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;

        switch (dstBpp * 10 + srcBpp)
        {
        default:
            return FALSE;
        case 44:
        {
            while (dstRect.h--)
            {
                RwUInt32 *dst = (RwUInt32 *)dstRow;
                RwUInt32 *src = (RwUInt32 *)srcRow;
                x = dstRect.w;
                colError = -dstW;

                while (x--)
                {
                    const RwUInt32 pixel = *src;

                    SKYBLEND8888(dst, pixel);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                rowError += srcH;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 42:
        {
            while (dstRect.h--)
            {
                RwUInt32 *dst = (RwUInt32 *)dstRow;
                RwUInt16 *src = (RwUInt16 *)srcRow;
                x = dstRect.w;
                colError = -dstW;

                while (x--)
                {
                    const RwUInt16 pixel = *src;

                    SKYBLEND1555TO8888(dst, pixel);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                rowError += srcH;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 41:
        {
            RwUInt32 srcX;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            if (raster->depth == 8)
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            SKYCOPY1555TO8888(dst, palette16[SKYCLUTINDEX(*src)]);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            SKYBLEND8888(dst, palette32[SKYCLUTINDEX(*src)]);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }
            else
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        srcX = srcRect.x;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            if (!(srcX & 1))
                            {
                                SKYCOPY1555TO8888(dst, palette16[srcRow[srcX >> 1] & 0xF]);
                            }
                            else
                            {
                                SKYCOPY1555TO8888(dst, palette16[srcRow[srcX >> 1] >> 4]);
                            }
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt32 *dst = (RwUInt32 *)dstRow;
                        srcX = srcRect.x;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            // TODO(#1584): the destination and column error stepped in each nibble's arm:
                            // the destination's two more steps rank it ahead of the source column in
                            // global-alloc ($t1, 0x0035EF90), and its step then follows the arms'
                            // cross-jumped store after the srcW reload, as the game's (0x0035F090)
                            if (!(srcX & 1))
                            {
                                SKYBLEND8888(dst, palette32[srcRow[srcX >> 1] & 0xF]);
                                dst++;
                                colError += srcW;
                            }
                            else
                            {
                                SKYBLEND8888(dst, palette32[srcRow[srcX >> 1] >> 4]);
                                dst++;
                                colError += srcW;
                            }
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            while (dstRect.h--)
            {
                RwUInt16 *dst = (RwUInt16 *)dstRow;
                RwUInt32 *src = (RwUInt32 *)srcRow;
                x = dstRect.w;
                colError = -dstW;

                while (x--)
                {
                    SKYBLEND8888TO1555(dst, *src);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                rowError += srcH;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            return TRUE;
        }
        case 22:
        {
            while (dstRect.h--)
            {
                RwUInt16 *dst = (RwUInt16 *)dstRow;
                RwUInt16 *src = (RwUInt16 *)srcRow;
                x = dstRect.w;
                colError = -dstW;

                while (x--)
                {
                    SKYCOPY1555(dst, *src);
                    dst++;
                    colError += srcW;
                    while (colError > 0)
                    {
                        colError -= dstW;
                        src++;
                    }
                }
                dstRow += skyCurRas->stride;
                rowError += srcH;
                while (rowError > 0)
                {
                    rowError -= dstH;
                    srcRow += raster->stride;
                }
            }
            break;
        }
        case 21:
        {
            RwUInt32 srcX;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            if (raster->depth == 8)
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            SKYCOPY1555(dst, palette16[SKYCLUTINDEX(*src)]);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        RwUInt8 *src = (RwUInt8 *)srcRow;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            SKYBLEND8888TO1555(dst, palette32[SKYCLUTINDEX(*src)]);
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                src++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }
            else
            {
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette16 = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        srcX = srcRect.x;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            if (!(srcX & 1))
                            {
                                SKYCOPY1555(dst, palette16[srcRow[srcX >> 1] & 0xF]);
                            }
                            else
                            {
                                SKYCOPY1555(dst, palette16[srcRow[srcX >> 1] >> 4]);
                            }
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
                else
                {
                    const RwUInt32 *palette32 = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        RwUInt16 *dst = (RwUInt16 *)dstRow;
                        srcX = srcRect.x;
                        x = dstRect.w;
                        colError = -dstW;

                        while (x--)
                        {
                            if (!(srcX & 1))
                            {
                                SKYBLEND8888TO1555(dst, palette32[srcRow[srcX >> 1] & 0xF]);
                            }
                            else
                            {
                                SKYBLEND8888TO1555(dst, palette32[srcRow[srcX >> 1] >> 4]);
                            }
                            dst++;
                            colError += srcW;
                            while (colError > 0)
                            {
                                colError -= dstW;
                                srcX++;
                            }
                        }
                        dstRow += skyCurRas->stride;
                        rowError += srcH;
                        while (rowError > 0)
                        {
                            rowError -= dstH;
                            srcRow += raster->stride;
                        }
                    }

                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return TRUE;
    }
    }
}

// RwRasterRenderFast: draws a raster at a position without blending (system-memory blits copy or convert rows).
// The column counters are unsigned: as signed ones gcc 2.95 doesn't unroll the inner loops the way the original does.
// The conversions are SKYCONVERT* statements with the pointers stepped after them: the loops unroll as the game's
// (four times for 32 to 16 bits, 0x00360A1C) and each pixel's code stays in one piece (0x0035FF7C).
// The 8-bit source's 1555 tests mask the format to its low bits as the others do (andi, 0x00360CF4).
// Every `return FALSE` shares the raster type test's copy (0x0035FBA8): the camera/zbuffer test and the target's are
// two statements (that copy follows a jump around it and the next insn loads $v0, so jump2 skips it once something
// has changed), and the pixel switch's default comes first, so no `return FALSE` falls into the epilogue.
// The bytes per pixel come before the offsets are taken off (0x0035FD54), the 4-bit pad is taken in two steps (one
// register, 0x0035FDB0) and the copy's bytes are read before the pointers (0x0035FE68).
// The 32 to 16-bit case breaks to a `return TRUE` after the switch, so the row loop's entry test is threaded to the
// break's target and no label follows the loop: loop.c sees other exits and doesn't hoist dstRect.w out of the rows
// (0x00360A00). With a `return TRUE` in place it does (its 16-bit stores can't alias the int); the others return.
RwBool _rwSkyRasterRenderFast(void *rasterIn, void *positionIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRect *position = (RwRect *)positionIn;
    SkyBlitRasterExt *ext = RWPLUGINOFFSET(SkyBlitRasterExt, raster, skyRasterExt);
    RwRect dstRect;
    RwRect srcRect;

    if (ext->flags & 6)
        return FALSE;

    srcRect.x = 0;
    srcRect.y = 0;
    srcRect.w = raster->width;
    srcRect.h = raster->height;
    dstRect.x = position->x + skyCurRas->nOffsetX;
    dstRect.y = position->y + skyCurRas->nOffsetY;
    dstRect.w = raster->width;
    dstRect.h = raster->height;

    if (!unScaledSpriteClip(&srcRect, &dstRect))
        return TRUE;

    if (raster->cType == rwRASTERTYPEZBUFFER || raster->cType == rwRASTERTYPECAMERA)
        return FALSE;
    if (skyCurRas->cType == rwRASTERTYPEZBUFFER)
        return FALSE;

    switch (skyCurRas->cType)
    {
    default:
        return FALSE;
    case rwRASTERTYPEZBUFFER:
        return FALSE;
    case rwRASTERTYPECAMERA:
    {
        RwInt32 srcY = srcRect.y;
        RwInt32 srcEnd = srcRect.y + srcRect.h;
        RwInt32 dstY = dstRect.y;
        RwUInt32 maxRows = 64;
        RwUInt32 remaining;

        spriteSetup(2);
        while ((remaining = srcEnd - srcY))
        {
            RwUInt32 rows = remaining;

            if (rows > maxRows)
                rows = maxRows;
            srcRect.y = srcY;
            srcRect.h = rows;
            // all but the last strip overlap the next by a row
            if (remaining > maxRows)
                rows--;
            srcY += rows;
            RpSkyTexCacheReleaseRaster(blitRaster[rasterNum]);
            RwRasterSubRaster(blitRaster[rasterNum], raster, &srcRect);
            skyBlitRasterSetTexRegs(blitRaster[rasterNum]);
            skyTexCacheAccessRaster(blitRaster[rasterNum], FALSE);
            spriteRender(dstRect.x, dstY, dstRect.x + dstRect.w, dstY + rows, 8, 8, (srcRect.w << 4) - 8,
                          (srcRect.h << 4) - 8, FALSE);
            dstY += rows;
            rasterNum ^= 1;
        }
        spriteUnsetup();

        DIntr();
        ext->dmaRefCount++;
        func_005459B0();
        ext->dmaClearCount++;
        if (ext->dmaClearCount == 1)
            _rwDMAAddPURef(ext);
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwUInt32 dstBpp, srcBpp;
        RwInt32 srcPad, dstPad;
        RwUInt32 x; // one column counter for every case's loops, as in _rwSkyRasterRender

        if (!skyCurRas->cpPixels)
            return FALSE;
        if (!raster->cpPixels)
            return FALSE;

        dstBpp = (skyCurRas->depth + 7) >> 3;
        srcBpp = (raster->depth + 7) >> 3;
        dstRect.x -= skyCurRas->nOffsetX;
        dstRect.y -= skyCurRas->nOffsetY;
        if (raster->depth == 4)
        {
            srcPad = raster->stride - dstRect.w / 2;
            srcPad -= (srcRect.x & 1) & (dstRect.w & 1);
        }
        else
            srcPad = raster->stride / srcBpp - dstRect.w;
        dstPad = skyCurRas->stride / dstBpp - dstRect.w;

        switch (dstBpp * 10 + srcBpp)
        {
        default:
            return FALSE;
        case 22:
        case 44:
        {
            RwInt32 bytes = (skyCurRas->depth + 7) >> 3;
            RwUInt8 *dst = skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x;
            RwUInt8 *src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;

            while (dstRect.h--)
            {
                memcpy(dst, src, dstRect.w * bytes);
                src += raster->stride;
                dst += skyCurRas->stride;
            }
            return TRUE;
        }
        case 42:
        {
            RwUInt32 *dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt16 *src = (RwUInt16 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    SKYCONVERT1555TO8888(dst, *src);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            return TRUE;
        }
        case 41:
        {
            RwUInt32 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt32 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYCONVERT1555TO8888(dst, palette[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            *dst++ = palette[SKYCLUTINDEX(*src)];
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            SKYCONVERT1555TO8888(dst, palette[*src >> 4]);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            SKYCONVERT1555TO8888(dst, palette[*src & 0xF]);
                            dst++;
                            SKYCONVERT1555TO8888(dst, palette[*src >> 4]);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x)
                        {
                            SKYCONVERT1555TO8888(dst, palette[*src & 0xF]);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            *dst++ = palette[*src++ >> 4];
                            x--;
                        }
                        while (x >= 2)
                        {
                            *dst++ = palette[*src & 0xF];
                            *dst++ = palette[*src >> 4];
                            src++;
                            x -= 2;
                        }
                        if (x)
                            *dst++ = palette[*src & 0xF];
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        case 24:
        {
            RwUInt16 *dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            RwUInt32 *src = (RwUInt32 *)(raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x);

            while (dstRect.h--)
            {
                x = dstRect.w;

                while (x--)
                {
                    SKYCONVERT8888TO1555(dst, *src);
                    dst++;
                    src++;
                }
                src += srcPad;
                dst += dstPad;
            }
            break;
        }
        case 21:
        {
            RwUInt16 *dst;
            RwUInt8 *src;
            RwBool locked = (raster->privateFlags & 2) != 0;

            if (!locked)
                RwRasterLock(raster, 0, rwRASTERLOCKREAD);

            dst = (RwUInt16 *)(skyCurRas->cpPixels + skyCurRas->stride * dstRect.y + dstBpp * dstRect.x);
            if (raster->depth == 8)
            {
                src = raster->cpPixels + raster->stride * srcRect.y + srcBpp * srcRect.x;
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            *dst++ = palette[SKYCLUTINDEX(*src)];
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        while (x--)
                        {
                            SKYCONVERT8888TO1555(dst, palette[SKYCLUTINDEX(*src)]);
                            dst++;
                            src++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }
            else
            {
                src = raster->cpPixels + raster->stride * srcRect.y + (srcRect.x >> 1);
                if ((raster->cFormat & 0xF) == (rwRASTERFORMAT1555 >> 8))
                {
                    const RwUInt16 *palette = (const RwUInt16 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            *dst++ = palette[*src++ >> 4];
                            x--;
                        }
                        while (x >= 2)
                        {
                            *dst++ = palette[*src & 0xF];
                            *dst++ = palette[*src >> 4];
                            src++;
                            x -= 2;
                        }
                        if (x)
                            *dst++ = palette[*src & 0xF];
                        src += srcPad;
                        dst += dstPad;
                    }
                }
                else
                {
                    const RwUInt32 *palette = (const RwUInt32 *)raster->palette;

                    while (dstRect.h--)
                    {
                        x = dstRect.w;

                        if (srcRect.x & 1)
                        {
                            SKYCONVERT8888TO1555(dst, palette[*src >> 4]);
                            dst++;
                            src++;
                            x--;
                        }
                        while (x >= 2)
                        {
                            SKYCONVERT8888TO1555(dst, palette[*src & 0xF]);
                            dst++;
                            SKYCONVERT8888TO1555(dst, palette[*src >> 4]);
                            dst++;
                            src++;
                            x -= 2;
                        }
                        if (x)
                        {
                            SKYCONVERT8888TO1555(dst, palette[*src & 0xF]);
                            dst++;
                        }
                        src += srcPad;
                        dst += dstPad;
                    }
                }
            }

            if (!locked)
                RwRasterUnlock(raster);
            return TRUE;
        }
        }
        return TRUE;
    }
    }
}

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP

/* One sprite of a blit: the corners on screen and the texel coordinates in 1/16ths, alpha blended or not */
void spriteRender(RwInt32 x0, RwInt32 y0, RwInt32 x1, RwInt32 y1, RwInt32 u0, RwInt32 v0, RwInt32 u1, RwInt32 v1,
                   RwBool blend)
{
    RwUInt128 ltmp;
    u_long tmp;

    _rwDMAOpenVIFPkt(0x80000000, 0x20);

    tmp = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    MAKE128(ltmp, SCE_GIF_PACKED_AD, tmp);
    ADD_TO_PKT(ltmp);

    if (blend)
        MAKE128(ltmp, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 1, 0, 1, 0, 0));
    else
        MAKE128(ltmp, SCE_GS_PRIM, SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0, 1, 0, 0, 0, 1, 0, 0));
    ADD_TO_PKT(ltmp);

    tmp = (v0 << 16) | u0;
    MAKE128(ltmp, SCE_GS_UV, tmp);
    ADD_TO_PKT(ltmp);

    tmp = (y0 << 20) | (x0 << 4);
    MAKE128(ltmp, SCE_GS_XYZ2, tmp);
    ADD_TO_PKT(ltmp);

    tmp = 0x80FFFFFF;
    MAKE128(ltmp, SCE_GS_RGBAQ, tmp);
    ADD_TO_PKT(ltmp);

    tmp = (v1 << 16) | u1;
    MAKE128(ltmp, SCE_GS_UV, tmp);
    ADD_TO_PKT(ltmp);

    tmp = (y1 << 20) | (x1 << 4);
    MAKE128(ltmp, SCE_GS_XYZ2, tmp);
    ADD_TO_PKT(ltmp);
}

// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the driver inlines DI's loop and EI (as badma.c)
#undef DI
#undef EI
// TODO(#1496) Here EI is a memory barrier: the packet pointer is read again after it (0x0035BD10, 0x0035BA68), where
// badma.c's plain "ei" lets gcc keep it in a register. The two files' inlined DI/EI should become one shared definition.
#define EI() __asm__ volatile("ei" : : : "memory")
// TODO(#1424, #1488) DI() as one asm loop that reads Status into $v1 without telling the compiler (as badma.c's):
// here too the mask is set up outside it (0x0035BCC0) and Status is read into $v1.
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile(".set push\n\t.set noreorder\n"                                                               \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 $3, $12\n\tand $3, $3, %0\n\tnop\n\tbnez $3, 1b\n\tnop\n"          \
                         ".set pop"                                                                                    \
                         :                                                                                             \
                         : "r"(0x00010000));                                                                           \
    } while (0)

/* Sets the GS up to draw sprites into skyCurRas: a camera raster (type 2) takes colour only (no Z writes, dithered
 * below 24 bits), a Z buffer depth only (no colour writes). The depth test always passes, the alpha test is off, the
 * blend is source over destination, TEX1's filters are bilinear (the old setting kept for spriteUnsetup) and XYOFFSET_1
 * is the raster's offset, moved by the field being drawn when the display is interlaced. */
void spriteSetup(RwInt32 type)
{
    RwUInt128 ltmp;
    u_long tmp;

    if (skyFrameBit & 1)
        skyFrame_1 = *(u_long *)&skyDBuffDc.draw01.frame1;
    else
        skyFrame_1 = *(u_long *)&skyDBuffDc.draw11.frame1;

    _rwDMAOpenVIFPkt(0x80000000, 0x20);

    tmp = SCE_GIF_SET_TAG(6, 1, 0, 0, 0, 1);
    MAKE128(ltmp, SCE_GIF_PACKED_AD, tmp);
    ADD_TO_PKT(ltmp);

    if (type == rwRASTERTYPECAMERA)
    {
        tmp = (RwUInt32)skyFrame_1;
        MAKE128(ltmp, SCE_GS_FRAME_1, tmp);
        ADD_TO_PKT(ltmp);
        tmp = skyZbuf_1;
        tmp |= (u_long)1 << 32;
        MAKE128(ltmp, SCE_GS_ZBUF_1, tmp);
        ADD_TO_PKT(ltmp);
        tmp = skyTest_1;
        tmp &= ~0x54001L;
        tmp |= 0x30000;
        MAKE128(ltmp, SCE_GS_TEST_1, tmp);
        ADD_TO_PKT(ltmp);
        MAKE128(ltmp, SCE_GS_DTHE, (RwUInt32)skyCurRas->depth < 24);
        ADD_TO_PKT(ltmp);
    }
    else
    {
        tmp = skyZbuf_1;
        tmp &= ~((u_long)1 << 32);
        MAKE128(ltmp, SCE_GS_ZBUF_1, tmp);
        ADD_TO_PKT(ltmp);
        tmp = skyFrame_1;
        tmp |= (u_long)0xFFFFFFFF << 32;
        MAKE128(ltmp, SCE_GS_FRAME_1, tmp);
        ADD_TO_PKT(ltmp);
        tmp = skyTest_1;
        tmp &= ~0x44001L;
        tmp |= 0x30000;
        MAKE128(ltmp, SCE_GS_TEST_1, tmp);
        ADD_TO_PKT(ltmp);
        MAKE128(ltmp, SCE_GS_DTHE, 0);
        ADD_TO_PKT(ltmp);
    }

    MAKE128(ltmp, SCE_GS_ALPHA_1, SCE_GS_SET_ALPHA(0, 1, 0, 1, 0));
    ADD_TO_PKT(ltmp);

    skySavedTex1_1 = skyTex1_1;
    skyTex1_1 = (skyTex1_1 & ~0x1E0) | 0x60;

    tmp = ((u_long)(skyCurRas->nOffsetX & 0xFFF) << 4) | ((u_long)(skyCurRas->nOffsetY & 0xFFF) << 36);
    if (_rwDMAFieldMode)
    {
        u_long field;

        DI();
        field = _rwDMAFieldShown ^ (_rwDMAFlipsQueued & 1) ^ _rwDMAFlipPending;
        EI();
        tmp |= field << 35;
    }
    MAKE128(ltmp, SCE_GS_XYOFFSET_1, tmp);
    ADD_TO_PKT(ltmp);
}

/* Puts back what spriteSetup changed: FRAME_1, ZBUF_1, ALPHA_1, TEX1's filters and both XYOFFSETs. TEST_1 is left
 * as it is, and the texture cache forgets the last texture uploaded. */
void spriteUnsetup(void)
{
    RwUInt128 ltmp;
    u_long tmp;

    _rwDMAOpenVIFPkt(0x80000000, 0x20);

    tmp = SCE_GIF_SET_TAG(5, 1, 0, 0, 0, 1);
    MAKE128(ltmp, SCE_GIF_PACKED_AD, tmp);
    ADD_TO_PKT(ltmp);

    tmp = skyFrame_1;
    MAKE128(ltmp, SCE_GS_FRAME_1, tmp);
    ADD_TO_PKT(ltmp);
    tmp = skyZbuf_1;
    MAKE128(ltmp, SCE_GS_ZBUF_1, tmp);
    ADD_TO_PKT(ltmp);
    MAKE128(ltmp, SCE_GS_ALPHA_1, skyAlpha_1);
    ADD_TO_PKT(ltmp);

    skyTex1_1 = (skyTex1_1 & ~0x1E0) | (skySavedTex1_1 & 0x1E0);

    tmp = skyXyoffset_1 & ~((u_long)1 << 35);
    if (_rwDMAFieldMode)
    {
        u_long field;

        DI();
        field = _rwDMAFieldShown ^ (_rwDMAFlipsQueued & 1) ^ _rwDMAFlipPending;
        EI();
        tmp |= field << 35;
    }
    MAKE128(ltmp, SCE_GS_XYOFFSET_1, tmp);
    ADD_TO_PKT(ltmp);
    MAKE128(ltmp, SCE_GS_XYOFFSET_2, tmp);
    ADD_TO_PKT(ltmp);

    skyTextureRaster = NULL;
}

/* Clears a rectangle of skyCurRas. A camera raster or Z buffer is drawn into on the GS as one sprite (the colour is a
 * 1555 or 8888 pixel and is the depth as well); a system-memory raster is filled pixel by pixel, after which the game
 * still returns FALSE (0x0035C0A4, 0x0035C134). */
RwBool _rwSkyRasterClearRect(void *unused, void *rectangle, RwInt32 color)
{
    RwRect *rect = (RwRect *)rectangle;

    switch (skyCurRas->cType)
    {
    case rwRASTERTYPEZBUFFER:
    case rwRASTERTYPECAMERA:
    {
        spriteSetup(skyCurRas->cType);

        if (((skyCurRas->cFormat << 8) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555)
        {
            RwInt32 r = (color & 0x1F) << 3;
            RwInt32 g = (color & 0x3E0) >> 2;
            RwInt32 b = (color & 0x7C00) >> 7;
            RwInt32 a = (color & 0x8000) >> 8;
            RwInt32 x0 = rect->x;
            RwInt32 y0 = rect->y;
            RwInt32 x1 = x0 + rect->w;
            RwInt32 y1 = y0 + rect->h;
            RwUInt128 ltmp;
            u_long tmp;

            _rwDMAOpenVIFPkt(0x80000000, 0x20);

            tmp = SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1);
            MAKE128(ltmp, SCE_GIF_PACKED_AD, tmp);
            ADD_TO_PKT(ltmp);
            MAKE128(ltmp, SCE_GS_PRIM, SCE_GS_PRIM_SPRITE);
            ADD_TO_PKT(ltmp);
            tmp = ((u_long)color << 32) | (y0 << 20) | (x0 << 4);
            MAKE128(ltmp, SCE_GS_XYZ2, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (RwUInt32)((a << 24) | (b << 16) | (g << 8) | r);
            MAKE128(ltmp, SCE_GS_RGBAQ, tmp);
            ADD_TO_PKT(ltmp);
            tmp = ((u_long)color << 32) | (y1 << 20) | (x1 << 4);
            MAKE128(ltmp, SCE_GS_XYZ2, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            RwInt32 r = color & 0xFF;
            RwInt32 g = (color & 0xFF00) >> 8;
            RwInt32 b = (color & 0xFF0000) >> 16;
            RwInt32 a = (color & 0xFF000000) >> 24;
            RwInt32 x0 = rect->x;
            RwInt32 y0 = rect->y;
            RwInt32 x1 = x0 + rect->w;
            RwInt32 y1 = y0 + rect->h;
            RwUInt128 ltmp;
            u_long tmp;

            _rwDMAOpenVIFPkt(0x80000000, 0x20);

            tmp = SCE_GIF_SET_TAG(4, 1, 0, 0, 0, 1);
            MAKE128(ltmp, SCE_GIF_PACKED_AD, tmp);
            ADD_TO_PKT(ltmp);
            MAKE128(ltmp, SCE_GS_PRIM, SCE_GS_PRIM_SPRITE);
            ADD_TO_PKT(ltmp);
            tmp = ((u_long)color << 32) | (y0 << 20) | (x0 << 4);
            MAKE128(ltmp, SCE_GS_XYZ2, tmp);
            ADD_TO_PKT(ltmp);
            tmp = (RwUInt32)((a << 24) | (b << 16) | (g << 8) | r);
            MAKE128(ltmp, SCE_GS_RGBAQ, tmp);
            ADD_TO_PKT(ltmp);
            tmp = ((u_long)color << 32) | (y1 << 20) | (x1 << 4);
            MAKE128(ltmp, SCE_GS_XYZ2, tmp);
            ADD_TO_PKT(ltmp);
        }

        spriteUnsetup();
        return TRUE;
    }
    case rwRASTERTYPENORMAL:
    case rwRASTERTYPETEXTURE:
    {
        RwRaster *raster = skyCurRas;

        if (raster->cpPixels)
        {
            switch ((raster->depth + 7) >> 3)
            {
            case 4:
            {
                RwUInt32 *pixels = (RwUInt32 *)(raster->cpPixels + raster->stride * rect->y + rect->x * 4);
                RwInt32 pad = ((RwUInt32)raster->stride >> 2) - rect->w;
                RwInt32 y = rect->h;

                while (y--)
                {
                    RwInt32 x = rect->w;

                    while (x--)
                        *pixels++ = color;
                    pixels += pad;
                }
                break;
            }
            case 2:
            {
                RwUInt16 *pixels = (RwUInt16 *)(raster->cpPixels + raster->stride * rect->y + rect->x * 2);
                RwInt32 pad = ((RwUInt32)raster->stride >> 1) - rect->w;
                RwInt32 y = rect->h;

                while (y--)
                {
                    RwInt32 x = rect->w;

                    while (x--)
                        *pixels++ = color;
                    pixels += pad;
                }
                break;
            }
            }
        }
        break;
    }
    }

    return FALSE;
}
