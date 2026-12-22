#include <rwcore.h>

/* The number left in this file is the 32 bits a pixel of the images it resamples in (PC #4452) */

/* The PS2's executable has no RCS id for this file (it has bacamera.c's and badevice.c's), so none here */

/* Built for the PS2 with the sky2 driver files' flags (-funroll-loops unrolls RwImageResample's row loop by two).
   GetSpan (0x003435C0) and GetAvgPixel (0x003438C0) keep their own copies: gcc inlines neither. The fixed point
   conversions are rwplcore.h's RwFixedToInt, RwIntToFixed, RwFixedToReal and RwRealToFixed, and a span's first whole
   pixel is RwIntToFixed(RwFixedToInt(start) + 1) (0x00343680, 0x00343960: the add comes before the shift) */

/* rwplcore.h's fixed point and colour macros */
#define RwFixedToInt(a) ((a) >> 16)
#define RwIntToFixed(a) ((a) << 16)
#define RwRealToFixed(a) ((RwFixed)((a) * (RwReal)65536.0))
#define RwFixedToReal(a) ((RwReal)(a) * (RwReal)(1.0 / 65536.0))

#define RwInt32FromRealMacro(x) ((RwInt32)(x))

#define RwRGBARealAdd(o, a, b)                                                                                         \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((a)->red) + ((b)->red));                                                                          \
        (o)->green = (((a)->green) + ((b)->green));                                                                    \
        (o)->blue = (((a)->blue) + ((b)->blue));                                                                       \
        (o)->alpha = (((a)->alpha) + ((b)->alpha));                                                                    \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealScale(o, a, scale)                                                                                   \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((a)->red) * (scale));                                                                             \
        (o)->green = (((a)->green) * (scale));                                                                         \
        (o)->blue = (((a)->blue) * (scale));                                                                           \
        (o)->alpha = (((a)->alpha) * (scale));                                                                         \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBARealFromRwRGBA(o, i)                                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        (o)->red = (((RwReal)(((i)->red))) * ((RwReal)((1.0 / 255.0))));                                               \
        (o)->green = (((RwReal)(((i)->green))) * ((RwReal)((1.0 / 255.0))));                                           \
        (o)->blue = (((RwReal)(((i)->blue))) * ((RwReal)((1.0 / 255.0))));                                             \
        (o)->alpha = (((RwReal)(((i)->alpha))) * ((RwReal)((1.0 / 255.0))));                                           \
    }                                                                                                                  \
    MACRO_STOP

#define RwRGBAFromRwRGBAReal(o, i)                                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwInt32 quantize;                                                                                              \
                                                                                                                       \
        quantize = RwInt32FromRealMacro(((i)->red * (RwReal)255.0) + (RwReal)0.5);                                     \
        (o)->red = (RwUInt8)quantize;                                                                                  \
        quantize = RwInt32FromRealMacro(((i)->green * (RwReal)255.0) + (RwReal)0.5);                                   \
        (o)->green = (RwUInt8)quantize;                                                                                \
        quantize = RwInt32FromRealMacro(((i)->blue * (RwReal)255.0) + (RwReal)0.5);                                    \
        (o)->blue = (RwUInt8)quantize;                                                                                 \
        quantize = RwInt32FromRealMacro(((i)->alpha * (RwReal)255.0) + (RwReal)0.5);                                   \
        (o)->alpha = (RwUInt8)quantize;                                                                                \
    }                                                                                                                  \
    MACRO_STOP

enum
{
    rwIMAGEGAMMACORRECTED = 2
};

static void ImageResampleGetSpan(const RwImage *_image, RwFixed _nStartX, RwFixed _nEndX, RwFixed _nY,
                                 RwRGBAReal *_rrpCol)
{
    RwReal nArea;
    RwReal nScale;
    RwRGBA *rpSpan;

    nArea = RwFixedToReal(_nEndX - _nStartX);
    rpSpan = ((RwRGBA *)(_image->cpPixels + (RwFixedToInt(_nY) * _image->stride))) + RwFixedToInt(_nStartX);

    if (RwFixedToInt(_nStartX) == RwFixedToInt(_nEndX))
    {
        RwRGBARealFromRwRGBA(_rrpCol, rpSpan);
        nScale = RwFixedToReal(_nEndX - _nStartX);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);
    }
    else
    {
        RwRGBAReal rrAdd;
        RwFixed nPos = RwIntToFixed(RwFixedToInt(_nStartX) + 1);

        RwRGBARealFromRwRGBA(_rrpCol, rpSpan);
        nScale = RwFixedToReal(nPos - _nStartX);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);

        rpSpan++;
        while (RwFixedToInt(nPos) != RwFixedToInt(_nEndX))
        {
            RwRGBARealFromRwRGBA(&rrAdd, rpSpan);
            RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
            rpSpan++;
            nPos += RwIntToFixed(1);
        }

        RwRGBARealFromRwRGBA(&rrAdd, rpSpan);
        nScale = RwFixedToReal(_nEndX - nPos);
        RwRGBARealScale(&rrAdd, &rrAdd, nScale);
        RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
    }

    nScale = ((RwReal)1) / nArea;
    RwRGBARealScale(_rrpCol, _rrpCol, nScale);
}

static void ImageResampleGetAvgPixel(const RwImage *_image, RwFixed _nXStart, RwFixed _nXEnd, RwFixed _nYStart,
                                     RwFixed __nYEnd, RwRGBAReal *_rrpCol)
{
    RwReal nArea;
    RwReal nScale;

    nArea = RwFixedToReal(__nYEnd - _nYStart);

    if (RwFixedToInt(_nYStart) == RwFixedToInt(__nYEnd))
    {
        ImageResampleGetSpan(_image, _nXStart, _nXEnd, _nYStart, _rrpCol);
        nScale = RwFixedToReal(__nYEnd - _nYStart);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);
    }
    else
    {
        RwRGBAReal rrAdd;
        RwFixed nPos = RwIntToFixed(RwFixedToInt(_nYStart) + 1);

        ImageResampleGetSpan(_image, _nXStart, _nXEnd, _nYStart, _rrpCol);
        nScale = RwFixedToReal(nPos - _nYStart);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);

        while (RwFixedToInt(nPos) != RwFixedToInt(__nYEnd))
        {
            ImageResampleGetSpan(_image, _nXStart, _nXEnd, nPos, &rrAdd);
            RwRGBARealAdd(_rrpCol, &rrAdd, _rrpCol);

            nPos += RwIntToFixed(1);
        }

        ImageResampleGetSpan(_image, _nXStart, _nXEnd, nPos, &rrAdd);
        nScale = RwFixedToReal(__nYEnd - nPos);
        RwRGBARealScale(&rrAdd, &rrAdd, nScale);
        RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
    }

    nScale = ((RwReal)1) / nArea;
    RwRGBARealScale(_rrpCol, _rrpCol, nScale);
}

RwImage *RwImageResample(RwImage *dstImage, const RwImage *srcImage)
{
    RwInt32 nX, nY;
    RwFixed nXPos;
    RwFixed nXDelta;
    RwFixed nYPos;
    RwFixed nYDelta;
    RwInt32 dstWidth, dstHeight;
    RwInt32 srcWidth, srcHeight;

    dstWidth = dstImage->width;
    dstHeight = dstImage->height;
    srcWidth = srcImage->width;
    srcHeight = srcImage->height;

    dstImage->flags |= (srcImage->flags & rwIMAGEGAMMACORRECTED);

    /* rwplcore.h's RwRealToFixed (int32fromreal), where Android casts */
    nXDelta = RwRealToFixed((RwReal)srcWidth / (RwReal)dstWidth);
    nYDelta = RwRealToFixed((RwReal)srcHeight / (RwReal)dstHeight);

    nYPos = 0;
    for (nY = 0; nY < dstHeight; nY++)
    {
        RwRGBA *const rpDstSpan = (RwRGBA *)((dstImage->stride * nY) + dstImage->cpPixels);

        nXPos = 0;
        for (nX = 0; nX < dstWidth; nX++)
        {
            RwRGBAReal rrCol;

            ImageResampleGetAvgPixel(srcImage, nXPos, nXPos + nXDelta - 1, nYPos, nYPos + nYDelta - 1, &rrCol);

            /* rwplcore.h's macro, whose RwInt32FromRealMacro is int32fromreal's fistp, where Android casts */
            RwRGBAFromRwRGBAReal(&rpDstSpan[nX], &rrCol);

            nXPos += nXDelta;
        }

        nYPos += nYDelta;
    }

    return dstImage;
}
