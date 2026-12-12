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

void _rwResourcesPurge(void)
{
    RwLinkList *freeEntries, *usedEntries;

    usedEntries = RWRESOURCESGLOBAL(res.usedEntries);
    freeEntries = RWRESOURCESGLOBAL(res.freeEntries);

    /* move the free entries to the end of the used list, then swap the lists: everything ends up free again */
    if (!rwLinkListEmpty(freeEntries))
    {
        if (rwLinkListEmpty(usedEntries))
        {
            usedEntries->link.next = freeEntries->link.next;
            usedEntries->link.next->prev = &usedEntries->link;
            usedEntries->link.prev = freeEntries->link.prev;
            usedEntries->link.prev->next = &usedEntries->link;

            rwLinkListInitialize(freeEntries);
        }
        else
        {
            RwLLLink *first, *last;

            last = usedEntries->link.prev;
            first = freeEntries->link.next;

            last->next = first;
            first->prev = last;

            last = freeEntries->link.prev;

            last->next = &usedEntries->link;
            usedEntries->link.prev = last;

            rwLinkListInitialize(freeEntries);
        }
    }

    RWRESOURCESGLOBAL(res.usedEntries) = freeEntries;
    RWRESOURCESGLOBAL(res.freeEntries) = usedEntries;
    RWRESOURCESGLOBAL(res.reusageSize) = 0;
}
RwInt32 RwResourcesGetArenaSize(void)
{
    return RWRESOURCESGLOBAL(res.maxSize);
}
RwInt32 RwResourcesGetArenaUsage(void)
{
    RwLLLink *cur, *end;
    RwInt32 usage = RWRESOURCESGLOBAL(res.reusageSize);

    cur = rwLinkListGetFirstLLLink(RWRESOURCESGLOBAL(res.usedEntries));
    end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.usedEntries));
    while (cur != end)
    {
        RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

        usage += entry->size;
        cur = rwLLLinkGetNext(cur);
    }

    return usage;
}
