#ifndef RW_BAMEMORY_H
#define RW_BAMEMORY_H

#include <rwcore.h>

struct RwFreeList
{
    RwUInt32 entrySize;
    RwUInt32 entriesPerBlock;
    RwUInt32 heapSize;
    RwUInt32 alignment;
    RwLinkList blockList;
    RwUInt32 flags;
    RwLLLink link;
};

/* functions (defined in bamemory.c); the rest are declared in rwplcore.h */
void _rwMemoryClose(void);

RwBool _rwMemoryOpen(const RwMemoryFunctions *memFuncs);

void _rwFreeListEnable(RwBool enabled);

#endif
