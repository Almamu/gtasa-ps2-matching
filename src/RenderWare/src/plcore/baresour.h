#ifndef RW_BARESOUR_H
#define RW_BARESOUR_H

#include <rwcore.h>

typedef struct rwResources
{
    RwUInt32 maxSize;
    RwInt32 currentSize;
    RwInt32 reusageSize;
    void *memHeap;
    RwLinkList entriesA;
    RwLinkList entriesB;
    RwLinkList *freeEntries;
    RwLinkList *usedEntries;
} rwResources;

typedef struct rwResourcesGlobals
{
    rwResources res;
} rwResourcesGlobals;

extern RwModuleInfo resourcesModule;
#define RWRESOURCESGLOBAL(var) (RWPLUGINOFFSET(rwResourcesGlobals, RwEngineInstance, resourcesModule.globalsOffset)->var)

#ifdef __cplusplus
extern "C" {
#endif

void *_rwResourcesOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwResourcesClose(void *instance, RwInt32 offset, RwInt32 size);
RwBool RwResourcesFreeResEntry(RwResEntry *entry);
RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                       RwResEntryDestroyNotify destroyNotify);

#ifdef __cplusplus
}
#endif

#endif /* RW_BARESOUR_H */
