#include "baraster.h"

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baraster.c#1 $";

#define RWRASTERGLOBAL(var) (RWPLUGINOFFSET(rwRasterGlobals, RwEngineInstance, rasterModule.globalsOffset)->var)

extern RwPluginRegistry rasterTKList;
extern RwInt32 _rwRasterFreeListBlockSize;
extern RwInt32 _rwRasterFreeListPreallocBlocks;
extern RwModuleInfo rasterModule;

RwRaster *RwRasterPushContext(RwRaster *raster)
{
    if (RWSRCGLOBAL(stdFunc[rwSTANDARDSETRASTERCONTEXT])(NULL, raster, 0))
    {
        RwInt32 top;

        top = ++RWRASTERGLOBAL(rasterSP);
        RWRASTERGLOBAL(rasterStack[top]) = raster;

        return raster;
    }

    return NULL;
}

RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect)
{
    if (subRaster->cFlags & rwRASTERDONTALLOCATE)
    {
        subRaster->width = rect->w;
        subRaster->height = rect->h;
        subRaster->nOffsetX = (RwInt16)(raster->nOffsetX + rect->x);
        subRaster->nOffsetY = (RwInt16)(raster->nOffsetY + rect->y);

        if (RWSRCGLOBAL(stdFunc[rwSTANDARDRASTERSUBRASTER])(subRaster, raster, 0))
        {
            subRaster->parent = raster->parent;

            return subRaster;
        }
    }

    return NULL;
}
