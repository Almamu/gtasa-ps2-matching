#ifndef BALIGHT_H
#define BALIGHT_H

#include <rwcore.h>

/* the module functions (defined in balight.c). Declared ahead of rpworld.h: ee-gcc writes the small functions it
   holds back for inlining in the order of their first declarations, and the original has these before the public
   ones. */
void *_rpLightOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rpLightClose(void *instance, RwInt32 offset, RwInt32 size);

#include <rpworld.h>

typedef struct rpLightGlobals rpLightGlobals;

struct rpLightGlobals
{
    RwFreeList *lightFreeList;
};

#endif /* BALIGHT_H */
