#include <rwcore.h>

extern RwRaster *skyCurRas;
extern RwRaster *blitRaster[2];
extern RwInt32 rasterNum;
extern RwRect destClipRect;

extern RwBool _rwSkyRasterClearRect(void *unused, void *rectangle, RwInt32 color);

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
