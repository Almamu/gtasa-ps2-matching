#ifndef BACLUMP_H
#define BACLUMP_H

#include <rwcore.h>

/* functions (defined in baclump.c) that other files use, not in the SDK's headers (Android's baclump.h has the
   rights ones). Declared ahead of rpworld.h: ee-gcc emits the small functions it holds back for inlining in the
   order of their first declarations, and the original has these before the public ones. */
void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size);
RwStream *_rpReadAtomicRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size);
RwStream *_rpWriteAtomicRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size);
RwInt32 _rpSizeAtomicRights(const void *obj, RwInt32 off, RwInt32 size);
RwBool _rpClumpRegisterExtensions(void);

#include <rpworld.h>

/* The clump module's globals: libGTASA's DWARF declares the type here (baclump.h, decl_lines 110-111) */
typedef struct rpClumpGlobals rpClumpGlobals;

struct rpClumpGlobals
{
    RwFreeList *atomicFreeList;
    RwFreeList *clumpFreeList;
};

#endif
