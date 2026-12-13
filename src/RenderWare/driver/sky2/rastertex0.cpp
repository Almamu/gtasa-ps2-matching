#include <rwcore.h>

extern RwInt32 skyRasterExt;

struct SkyRasterTex0
{
    RwUInt8 rasterState[8];
    RwUInt32 tex0Low;
    RwUInt32 tex0High;
};

RwRaster *SetRasterTex0(RwRaster *raster, RwUInt32 high, RwUInt32 low)
{
    SkyRasterTex0 *ext = RWPLUGINOFFSET(SkyRasterTex0, raster, skyRasterExt);
    ext->tex0Low = low;
    ext->tex0High = high;

    return raster;
}

RwRaster *GetRasterTex0(RwRaster *raster, RwUInt32 *high, RwUInt32 *low)
{
    const SkyRasterTex0 *ext = RWPLUGINOFFSETCONST(SkyRasterTex0, raster, skyRasterExt);
    *low = ext->tex0Low;
    *high = ext->tex0High;

    return raster;
}
