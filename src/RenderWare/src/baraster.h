#ifndef BARASTER_H
#define BARASTER_H

#include <rwcore.h>

#define rwRASTERCONTEXTSTACKSIZE 10

typedef struct rwRasterGlobals rwRasterGlobals;

struct rwRasterGlobals
{
    RwRaster *rasterStack[rwRASTERCONTEXTSTACKSIZE];
    RwInt32 rasterSP;
    RwRaster dummyRaster;
    RwFreeList *rasterFreeList;
};

/* functions (defined in baraster.c) */
void *_rwRasterClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rwRasterOpen(void *instance, RwInt32 offset, RwInt32 size);

#endif /* BARASTER_H */
