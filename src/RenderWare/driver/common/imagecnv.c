#include <rwcore.h>

/* The image format helpers shared by the drivers (file name invented: the object sits between src/batypehf.c and
   driver/common/palquant.c, from _rwImageFindAlphaType at 0x00346C28 to 0x0034A2D0, and keeps no RCS id) */

enum
{
    imageAlphaOpaque = 1,     /* every pixel's alpha is (nearly) 0xFF */
    imageAlphaMask = 2,       /* some pixels are (nearly) transparent, none in between */
    imageAlphaFractional = 3  /* some pixel's alpha is in between (skyconv.c picks 8888 for it) */
};

RwInt32 _rwImageFindAlphaType(const RwImage *image)
{
    RwBool masked = FALSE;
    const RwInt32 width = image->width;
    const RwInt32 height = image->height;
    const RwInt32 stride = image->stride;
    RwInt32 x, y;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        const RwUInt8 *row = image->cpPixels;
        const RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            const RwUInt8 *pixel = row;

            for (x = 0; x < width; x++)
            {
                const RwUInt8 alpha = palette[*pixel].alpha;

                if (alpha < 0xF0)
                {
                    if (alpha >= 0x10)
                        return imageAlphaFractional;
                    masked = TRUE;
                }
                pixel++;
            }
            row += stride;
        }
        break;
    }
    case 32:
    {
        const RwUInt8 *row = image->cpPixels;

        for (y = 0; y < height; y++)
        {
            const RwRGBA *pixels = (const RwRGBA *)row;

            for (x = 0; x < width; x++)
            {
                const RwUInt8 alpha = pixels[x].alpha;

                if (alpha != 0xFF)
                {
                    if (alpha >= 0x10)
                        return imageAlphaFractional;
                    masked = TRUE;
                }
            }
            row += stride;
        }
        break;
    }
    }

    if (masked)
        return imageAlphaMask;
    return imageAlphaOpaque;
}

/* An image's pixels in the four pixel formats the drivers convert to: 8888 and 888 as words (alpha in the top byte),
   4444, 1555 and 565 as halfwords */
#define RwRGBATo8888(c)                                                                                                \
    (((RwUInt32)(c)->alpha << 24) | ((RwUInt32)(c)->red << 16) | ((RwUInt32)(c)->green << 8) | (c)->blue)
#define RwRGBATo888(c) (0xFF000000 | ((RwUInt32)(c)->red << 16) | ((RwUInt32)(c)->green << 8) | (c)->blue)
#define RwRGBATo4444(c)                                                                                                \
    ((((RwUInt32)(c)->alpha << 8) & 0xF000) | (((RwUInt32)(c)->red << 4) & 0x0F00) | ((RwUInt32)(c)->green & 0x00F0) | \
     ((RwUInt32)(c)->blue >> 4))
#define RwRGBATo1555(c)                                                                                                \
    ((((RwUInt32)(c)->alpha << 8) & 0x8000) | (((RwUInt32)(c)->red << 7) & 0x7C00) |                                   \
     (((RwUInt32)(c)->green << 2) & 0x03E0) | ((RwUInt32)(c)->blue >> 3))
#define RwRGBATo565(c)                                                                                                 \
    ((((RwUInt32)(c)->red << 8) & 0xF800) | (((RwUInt32)(c)->green << 3) & 0x07E0) | ((RwUInt32)(c)->blue >> 3))

/* The converters from an image (4 or 8 bit palettised, or 32 bit) to a pixel format, a row of dstStride bytes at a
   time (RenderWare's names, as GTA III's and the Android build's: nothing in the game calls them) */
#define IMAGECONVERT(_name, _type, _convert)                                                                           \
    RwBool _name(RwUInt8 *dst, RwInt32 dstStride, const RwImage *image)                                                \
    {                                                                                                                  \
        RwInt32 x, y;                                                                                                  \
        const RwInt32 width = image->width;                                                                            \
        const RwInt32 height = image->height;                                                                          \
        const RwInt32 stride = image->stride;                                                                          \
        const RwUInt8 *row = image->cpPixels;                                                                          \
                                                                                                                       \
        switch (image->depth)                                                                                          \
        {                                                                                                              \
        case 4:                                                                                                        \
        case 8:                                                                                                        \
        {                                                                                                              \
            const RwRGBA *palette = image->palette;                                                                    \
                                                                                                                       \
            for (y = 0; y < height; y++)                                                                               \
            {                                                                                                          \
                const RwUInt8 *src = row;                                                                              \
                _type *pixel = (_type *)dst;                                                                           \
                                                                                                                       \
                for (x = 0; x < width; x++)                                                                            \
                {                                                                                                      \
                    const RwRGBA *color = &palette[src[x]];                                                            \
                                                                                                                       \
                    pixel[x] = (_type)_convert(color);                                                                 \
                }                                                                                                      \
                dst += dstStride;                                                                                      \
                row += stride;                                                                                         \
            }                                                                                                          \
            break;                                                                                                     \
        }                                                                                                              \
        case 32:                                                                                                       \
            for (y = 0; y < height; y++)                                                                               \
            {                                                                                                          \
                const RwRGBA *color = (const RwRGBA *)row;                                                             \
                _type *pixel = (_type *)dst;                                                                           \
                                                                                                                       \
                for (x = 0; x < width; x++)                                                                            \
                {                                                                                                      \
                    *pixel = (_type)_convert(color);                                                                   \
                    pixel++;                                                                                           \
                    color++;                                                                                           \
                }                                                                                                      \
                dst += dstStride;                                                                                      \
                row += stride;                                                                                         \
            }                                                                                                          \
            break;                                                                                                     \
        default:                                                                                                       \
            return FALSE;                                                                                              \
        }                                                                                                              \
                                                                                                                       \
        return TRUE;                                                                                                   \
    }

IMAGECONVERT(_rwRasterSetFromImage8888, RwUInt32, RwRGBATo8888)
/* Written out rather than through IMAGECONVERT: the game's row loop gives the next row's destination the first of
   its three registers ($t7 at 0x0034744C, before y's and the source row's), which gcc does when the destination
   stride is a local copied from the argument after x and y are declared; the macro's other converters are the game's
   only without the copy. TODO(#1507): a copy of an argument made only for gcc's register order; the original's form of
   this function is unknown */
RwBool _rwRasterSetFromImage888(RwUInt8 *dst, RwInt32 dstRowStride, const RwImage *image)
{
    RwInt32 x, y;
    const RwInt32 dstStride = dstRowStride;
    const RwInt32 width = image->width;
    const RwInt32 height = image->height;
    const RwInt32 stride = image->stride;
    const RwUInt8 *row = image->cpPixels;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        const RwRGBA *palette = image->palette;

        for (y = 0; y < height; y++)
        {
            const RwUInt8 *src = row;
            RwUInt32 *pixel = (RwUInt32 *)dst;

            for (x = 0; x < width; x++)
            {
                const RwRGBA *color = &palette[src[x]];

                pixel[x] = (RwUInt32)RwRGBATo888(color);
            }
            dst += dstStride;
            row += stride;
        }
        break;
    }
    case 32:
        for (y = 0; y < height; y++)
        {
            const RwRGBA *color = (const RwRGBA *)row;
            RwUInt32 *pixel = (RwUInt32 *)dst;

            for (x = 0; x < width; x++)
            {
                *pixel = (RwUInt32)RwRGBATo888(color);
                pixel++;
                color++;
            }
            dst += dstStride;
            row += stride;
        }
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

IMAGECONVERT(_rwRasterSetFromImage4444, RwUInt16, RwRGBATo4444)
IMAGECONVERT(_rwRasterSetFromImage1555, RwUInt16, RwRGBATo1555)
IMAGECONVERT(_rwRasterSetFromImage565, RwUInt16, RwRGBATo565)

/* The average colour of the (1 << shift) by (1 << shift) block of an image's pixels from src, for the mipmap
   converters below */
typedef void (*mipmapPixFn)(RwRGBA *color, const RwUInt8 *src, const RwImage *image, RwInt32 shift);

void _rwRGBAFromImage8(RwRGBA *color, const RwUInt8 *src, const RwImage *image, RwInt32 shift)
{
    const RwRGBA *palette = image->palette;
    const RwInt32 size = 1 << shift;
    RwInt32 red, green, blue, alpha;
    RwInt32 x, y;

    red = green = blue = alpha = 0;
    for (y = 0; y < size; y++)
    {
        const RwUInt8 *in = src;

        for (x = 0; x < size; x++)
        {
            const RwRGBA *c = &palette[*in];

            red += c->red;
            green += c->green;
            blue += c->blue;
            alpha += c->alpha;
            in++;
        }
        src += image->stride;
    }

    shift *= 2;
    color->red = (RwUInt8)(red >> shift);
    color->green = (RwUInt8)(green >> shift);
    color->blue = (RwUInt8)(blue >> shift);
    color->alpha = (RwUInt8)(alpha >> shift);
}

void _rwRGBAFromImage32(RwRGBA *color, const RwUInt8 *src, const RwImage *image, RwInt32 shift)
{
    const RwInt32 size = 1 << shift;
    RwInt32 red, green, blue, alpha;
    RwInt32 x, y;

    red = green = blue = alpha = 0;
    for (y = 0; y < size; y++)
    {
        const RwRGBA *c = (const RwRGBA *)src;

        for (x = 0; x < size; x++)
        {
            red += c->red;
            green += c->green;
            blue += c->blue;
            alpha += c->alpha;
            c++;
        }
        src += image->stride;
    }

    shift *= 2;
    color->red = (RwUInt8)(red >> shift);
    color->green = (RwUInt8)(green >> shift);
    color->blue = (RwUInt8)(blue >> shift);
    color->alpha = (RwUInt8)(alpha >> shift);
}

/* The index of the palette entry nearest a colour, weighing the channels 30:59:11 and alpha 50.
   The channel differences are stored as bytes in an RwRGBA before being squared. */
RwInt32 _rwImageFindNearestPaletteColor(const RwRGBA *palette, const RwRGBA *color, RwInt32 numColors)
{
    RwInt32 best = 0x7FFFFFFF;
    RwInt32 bestIndex = 0;
    RwInt32 i;

    for (i = 0; i < numColors; i++)
    {
        RwRGBA delta;
        RwInt32 distance;

        delta.red = color->red - palette->red;
        delta.green = color->green - palette->green;
        delta.blue = color->blue - palette->blue;
        delta.alpha = color->alpha - palette->alpha;
        distance = delta.red * delta.red * 30 + delta.green * delta.green * 59 + delta.blue * delta.blue * 11 +
                   delta.alpha * delta.alpha * 50;

        if (distance < best)
        {
            bestIndex = i;
            best = distance;
        }
        palette++;
    }

    return bestIndex;
}

/* An image's 32 bit pixels set from other formats' (RenderWare's names, as GTA III's and the Android build's). The game's loops keep each pixel's stores in
   source order, before the pointers move on: a statement macro (do-while (0)) for the stores does that, gcc's
   scheduler not moving code across its loop notes. The next row's pointer takes its register before the next
   source's ($t8/$t9 at 0x00348B6C and 0x00348D1C, $t7/$t8 at 0x00348EB4), which gcc does when the source stride is a
   local copied from the argument after x and y are declared (_rwRasterSetFromImage888 has the same for its destination stride).
   TODO(#1507): the copies are there only for gcc's register order.
   Name invented */
#define IMAGESETPIXEL(_out, _red, _green, _blue, _alpha)                                                               \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (_out)->alpha = (RwUInt8)(_alpha);                                                                             \
        (_out)->red = (RwUInt8)(_red);                                                                                 \
        (_out)->green = (RwUInt8)(_green);                                                                             \
        (_out)->blue = (RwUInt8)(_blue);                                                                               \
    }                                                                                                                  \
    MACRO_STOP

RwImage *_rwImageSetFromRaster8888(RwImage *image, const RwUInt8 *src, RwInt32 srcRowStride)
{
    RwInt32 x, y;
    const RwInt32 srcStride = srcRowStride;
    const RwInt32 stride = image->stride;
    const RwInt32 height = image->height;
    const RwInt32 width = image->width;
    RwUInt8 *row = image->cpPixels;

    for (y = 0; y < height; y++)
    {
        const RwUInt32 *in = (const RwUInt32 *)src;
        RwRGBA *out = (RwRGBA *)row;

        for (x = 0; x < width; x++)
        {
            const RwUInt32 pixel = *in;

            IMAGESETPIXEL(out, pixel >> 8, pixel >> 8, pixel, pixel >> 16);
            out++;
            in++;
        }
        row += stride;
        src += srcStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster888(RwImage *image, const RwUInt8 *src, RwInt32 srcRowStride)
{
    RwInt32 x, y;
    const RwInt32 srcStride = srcRowStride;
    const RwInt32 stride = image->stride;
    const RwInt32 height = image->height;
    const RwInt32 width = image->width;
    RwUInt8 *row = image->cpPixels;

    for (y = 0; y < height; y++)
    {
        const RwUInt32 *in = (const RwUInt32 *)src;
        RwRGBA *out = (RwRGBA *)row;

        for (x = 0; x < width; x++)
        {
            const RwUInt32 pixel = *in;

            IMAGESETPIXEL(out, pixel >> 8, pixel >> 8, pixel, 0xFF);
            out++;
            in++;
        }
        row += stride;
        src += srcStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster4444(RwImage *image, const RwUInt8 *src, RwInt32 srcRowStride)
{
    RwInt32 x, y;
    const RwInt32 srcStride = srcRowStride;
    const RwInt32 stride = image->stride;
    const RwInt32 height = image->height;
    const RwInt32 width = image->width;
    RwUInt8 *row = image->cpPixels;

    for (y = 0; y < height; y++)
    {
        const RwUInt16 *in = (const RwUInt16 *)src;
        RwRGBA *out = (RwRGBA *)row;

        for (x = 0; x < width; x++)
        {
            const RwUInt32 pixel = *in;

            IMAGESETPIXEL(out, pixel >> 8, pixel >> 8, pixel, 0);
            out++;
            in++;
        }
        row += stride;
        src += srcStride;
    }

    return image;
}

RwImage *_rwImageSetFromRaster1555(RwImage *image, const RwUInt8 *src, RwInt32 srcRowStride)
{
    RwInt32 x, y;
    /* TODO(#1507): this argument copy only gives gcc the original row-induction register order.
       The original source form remains unknown; see the issue for allocation evidence and alternatives tried. */
    const RwInt32 srcStride = srcRowStride;
    const RwInt32 stride = image->stride;
    const RwInt32 height = image->height;
    const RwInt32 width = image->width;
    RwUInt8 *row = image->cpPixels;

    for (y = 0; y < height; y++)
    {
        const RwUInt16 *in = (const RwUInt16 *)src;
        RwRGBA *out = (RwRGBA *)row;

        for (x = 0; x < width; x++)
        {
            const RwUInt16 pixel = *in;

            IMAGESETPIXEL(out, (pixel >> 7) & 0xF8, (pixel >> 2) & 0xF8, (pixel << 3) & 0xF8,
                          (pixel & 0x8000) ? 0xFF : 0);
            out++;
            in++;
        }
        row += stride;
        src += srcStride;
    }

    return image;
}

/* RGB565 expands from a halfword: its signed integer promotion keeps the blue mask's AND at 0x00349358.
   The same pixel-store macro as the other converters keeps each pixel together before advancing the pointers. */
RwImage *_rwImageSetFromRaster565(RwImage *image, const RwUInt8 *src, RwInt32 srcStride)
{
    RwInt32 x, y;
    const RwInt32 stride = image->stride;
    const RwInt32 height = image->height;
    const RwInt32 width = image->width;
    RwUInt8 *row = image->cpPixels;

    for (y = 0; y < height; y++)
    {
        const RwUInt16 *in = (const RwUInt16 *)src;
        RwRGBA *out = (RwRGBA *)row;

        for (x = 0; x < width; x++)
        {
            const RwUInt16 pixel = *in;

            IMAGESETPIXEL(out, (pixel >> 8) & 0xF8, (pixel >> 3) & 0xFC, (pixel << 3) & 0xF8, 0xFF);
            out++;
            in++;
        }
        row += stride;
        src += srcStride;
    }

    return image;
}

/* The samplers by image depth less one (the Android build's name) */
static mipmapPixFn mipmapPixFns[32] = {
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, _rwRGBAFromImage8, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,          NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,          NULL, _rwRGBAFromImage32};

/* The mipmap converters: the image reduced by 1 << shift each way, its blocks averaged by the depth's sampler */
#define IMAGEMIPCONVERT(_name, _type, _convert)                                                                        \
    RwBool _name(RwUInt8 *dst, RwInt32 dstStride, const RwImage *image, RwInt32 shift)                                 \
    {                                                                                                                  \
        RwInt32 x, y;                                                                                                  \
        const mipmapPixFn sample = mipmapPixFns[image->depth - 1];                                                  \
        const RwInt32 height = image->height >> shift;                                                                 \
        const RwInt32 width = image->width >> shift;                                                                   \
        const RwInt32 stride = image->stride << shift;                                                                 \
        const RwInt32 step = 1 << shift;                                                                               \
        const RwUInt8 *row = image->cpPixels;                                                                          \
                                                                                                                       \
        for (y = 0; y < height; y++)                                                                                   \
        {                                                                                                              \
            const RwUInt8 *src = row;                                                                                  \
            _type *pixel = (_type *)dst;                                                                               \
                                                                                                                       \
            for (x = 0; x < width; x++)                                                                                \
            {                                                                                                          \
                RwRGBA color;                                                                                          \
                                                                                                                       \
                sample(&color, src, image, shift);                                                                     \
                *pixel = (_type)_convert(&color);                                                                      \
                src += step;                                                                                           \
                pixel++;                                                                                               \
            }                                                                                                          \
            row += stride;                                                                                             \
            dst += dstStride;                                                                                          \
        }                                                                                                              \
                                                                                                                       \
        return TRUE;                                                                                                   \
    }

IMAGEMIPCONVERT(_rwMipmapRasterSetFromImage8888, RwUInt32, RwRGBATo8888)
IMAGEMIPCONVERT(_rwMipmapRasterSetFromImage888, RwUInt32, RwRGBATo888)
IMAGEMIPCONVERT(_rwMipmapRasterSetFromImage4444, RwUInt16, RwRGBATo4444)
IMAGEMIPCONVERT(_rwMipmapRasterSetFromImage1555, RwUInt16, RwRGBATo1555)
IMAGEMIPCONVERT(_rwMipmapRasterSetFromImage565, RwUInt16, RwRGBATo565)
