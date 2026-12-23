#ifndef BAMATERI_H
#define BAMATERI_H

#include <rwcore.h>

/* functions (defined in bamateri.c) that other files use, not in the SDK's headers. Declared ahead of rpworld.h:
   ee-gcc writes the small functions it holds back for inlining in the order of their first declarations, and the
   original has these before the public ones. */
void *_rpMaterialClose(void *instance, RwInt32 offset, RwInt32 size);
void *_rpMaterialOpen(void *instance, RwInt32 offset, RwInt32 size);
RwStream *_rpReadMaterialRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size);
RwStream *_rpWriteMaterialRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size);
RwInt32 _rpSizeMaterialRights(const void *obj, RwInt32 off, RwInt32 size);
void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *surfaceProps);

#include <rpworld.h>

/* the module's engine globals (Android's, and libGTASA's DWARF declares them here): not in the SDK's headers */
typedef struct rpMaterialGlobals rpMaterialGlobals;

struct rpMaterialGlobals
{
    RwFreeList *matFreeList;
};

#endif /* BAMATERI_H */
