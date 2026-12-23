#ifndef SKY2_H
#define SKY2_H

/* The Sky (PS2) driver's functions the game calls: basky.c's and texcache.c's, C functions like the rest of
 * RenderWare */

#include <rwcore.h>

#ifdef __cplusplus
extern "C" {
#endif

extern RwBool RpSkySuspend(void);
extern RwBool RpSkyResume(void);
extern RwRaster *GetGalleryRaster(void);

extern RwBool skyTexCacheRasterLock(RwRaster *raster, RwBool lock);
extern RwUInt32 GetRasterTex0BasePointer(RwRaster *raster);
extern RwRaster *skyTexSetTex0(RwRaster *raster, RwUInt32 high, RwUInt32 low);
extern RwRaster *skyTexGetTex0(RwRaster *raster, RwUInt32 *high, RwUInt32 *low);

#ifdef __cplusplus
}
#endif

#endif /* SKY2_H */
