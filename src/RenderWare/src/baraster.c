#include "baraster.h"

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baraster.c#1 $";

#define RWRASTERGLOBAL(var) (RWPLUGINOFFSET(rwRasterGlobals, RwEngineInstance, rasterModule.globalsOffset)->var)

extern RwPluginRegistry rasterTKList;
extern RwInt32 _rwRasterFreeListBlockSize;
extern RwInt32 _rwRasterFreeListPreallocBlocks;
extern RwModuleInfo rasterModule;
static RwFreeList _rwRasterFreeList;

RwRaster *RwRasterUnlockPalette(RwRaster *raster)
{
    RwStandardFunc RasterUnlockPaletteFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDRASTERUNLOCKPALETTE]);

    RasterUnlockPaletteFunc(NULL, raster, 0);

    /* PC also clears the palette's lock flags, which Android doesn't */
    raster->privateFlags &= ~rwRASTERPALETTELOCKED;

    return raster;
}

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

/* VC6 keeps palettePtr in lockMode's argument slot */
RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode)
{
    RwUInt8 *palettePtr;

    if (RWSRCGLOBAL(stdFunc[rwSTANDARDRASTERLOCKPALETTE])(&palettePtr, raster, lockMode))
    {
        return palettePtr;
    }

    return NULL;
}

RwRaster *RwRasterPopContext(void)
{
    RwInt32 top;
    RwRaster *raster;
    RwStandardFunc SetRasterContextFunc;
    RwRaster *StackTop;

    top = RWRASTERGLOBAL(rasterSP);
    RWRASTERGLOBAL(rasterSP)--;

    raster = RWRASTERGLOBAL(rasterStack[top]);
    SetRasterContextFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDSETRASTERCONTEXT]);
    StackTop = RWRASTERGLOBAL(rasterStack[RWRASTERGLOBAL(rasterSP)]);

    if (SetRasterContextFunc(NULL, StackTop, 0))
    {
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

void *_rwRasterOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rasterModule.globalsOffset = offset;

    memset(&RWRASTERGLOBAL(dummyRaster), 0, sizeof(RwRaster));
    RWRASTERGLOBAL(dummyRaster).width = 0;
    RWRASTERGLOBAL(dummyRaster).height = 0;
    RWRASTERGLOBAL(dummyRaster).depth = 0;
    RWRASTERGLOBAL(dummyRaster).cFlags = rwRASTERDONTALLOCATE;
    RWRASTERGLOBAL(dummyRaster).cpPixels = NULL;
    RWRASTERGLOBAL(dummyRaster).palette = NULL;
    RWRASTERGLOBAL(dummyRaster).cType = rwRASTERTYPENORMAL;

    RWRASTERGLOBAL(rasterSP) = 0;
    RWRASTERGLOBAL(rasterStack[0]) = &RWRASTERGLOBAL(dummyRaster);

    RWRASTERGLOBAL(rasterFreeList) =
        RwFreeListCreateAndPreallocateSpace(rasterTKList.sizeOfStruct, _rwRasterFreeListBlockSize, sizeof(RwUInt32),
                                            _rwRasterFreeListPreallocBlocks, &_rwRasterFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_RASTERMODULE);
    if (!RWRASTERGLOBAL(rasterFreeList))
    {
        return NULL;
    }

    rasterModule.numInstances++;

    return instance;
}
