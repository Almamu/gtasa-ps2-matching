#include "batkreg.h"
#include "bamemory.h"

/* the registry functions, in the original's order: ee-gcc writes the small ones at the end of the file in the order
   of these first declarations */
void RwPluginRegistrySetFreeListCreateParams(RwInt32 entriesPerBlock, RwInt32 numBlocks);
RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *registry, RwInt32 size);
RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);
const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *registry, void *destination, const void *source);

RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID)
{
    const RwPluginRegEntry *entry = registry->firstRegEntry;
    while (entry)
    {
        if (entry->pluginID == pluginID)
            return entry->offset;
        entry = entry->nextRegEntry;
    }
    return -1;
}

RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *registry, RwInt32 size)
{
    if (registry->sizeOfStruct == registry->origSizeOfStruct)
    {
        if (registry->maxSizeOfStruct <= 0 || size < registry->maxSizeOfStruct)
            registry->maxSizeOfStruct = registry->sizeOfStruct + size;
        registry->staticAlloc = TRUE;
        return TRUE;
    }
    return FALSE;
}

const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object)
{
    RwPluginRegEntry *entry;
    for (entry = registry->firstRegEntry; entry; entry = entry->nextRegEntry)
    {
        if (!entry->constructCB(object, entry->offset, entry->size))
        {
            for (entry = entry->prevRegEntry; entry; entry = entry->prevRegEntry)
                entry->destructCB(object, entry->offset, entry->size);
            return NULL;
        }
    }
    return registry;
}

const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object)
{
    RwPluginRegEntry *entry;
    for (entry = registry->lastRegEntry; entry; entry = entry->prevRegEntry)
        entry->destructCB(object, entry->offset, entry->size);
    return registry;
}

const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *registry, void *destination, const void *source)
{
    RwPluginRegEntry *entry;
    for (entry = registry->firstRegEntry; entry; entry = entry->nextRegEntry)
        entry->copyCB(destination, source, entry->offset, entry->size);
    return registry;
}

RwPluginRegistry **toolkitNonFLRegList = NULL;
RwUInt32 numRegToolkits = 0;
RwInt32 _rwPluginRegFreeListBlockSize = 64;
RwInt32 _rwPluginRegListPreallocBlocks = 1;
/* (0x825038) */
RwFreeList toolkitRegEntriesSpace;
RwFreeList *toolkitRegEntries;

void RwPluginRegistrySetFreeListCreateParams(RwInt32 entriesPerBlock, RwInt32 numBlocks)
{
    _rwPluginRegFreeListBlockSize = entriesPerBlock;
    _rwPluginRegListPreallocBlocks = numBlocks;
}

RwBool _rwPluginRegistryOpen(void)
{
    const RwUInt32 globalMemoryHint = 0x40000;
    toolkitRegEntries = RwFreeListCreateAndPreallocateSpace(sizeof(RwPluginRegEntry), _rwPluginRegFreeListBlockSize, sizeof(RwUInt32), _rwPluginRegListPreallocBlocks,
                              &toolkitRegEntriesSpace, globalMemoryHint);
    if (!toolkitRegEntries)
        return FALSE;
    numRegToolkits = 0;
    return TRUE;
}

typedef void (*RegistryEntryCallBack)(void *entry, void *data);
extern RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RegistryEntryCallBack callback, void *data);
extern void *_rwFreeListAllocReal(RwFreeList *freeList, RwUInt32 hint);

static void rwDestroyEntry(void *object, void *freeList)
{
    RwPluginRegEntry *entry = object;
    RwPluginRegistry *registry = entry->parentRegistry;

    if (registry->firstRegEntry)
    {
        registry->sizeOfStruct = registry->origSizeOfStruct;
        registry->firstRegEntry = NULL;
        registry->lastRegEntry = NULL;
    }

    RWSRCGLOBAL(memoryFree)(freeList, object);
}

RwBool _rwPluginRegistryClose(void)
{
    if (toolkitRegEntries)
    {
        RwUInt32 i;

        RwFreeListForAllUsed(toolkitRegEntries, rwDestroyEntry, toolkitRegEntries);

        if (RWSRCGLOBAL(memoryAlloc) != _rwFreeListAllocReal)
        {
            for (i = 0; i < numRegToolkits; i++)
            {
                RwPluginRegEntry *entry = toolkitNonFLRegList[i]->firstRegEntry;
                RwPluginRegistry *registry = NULL;

                if (entry)
                {
                    registry = entry->parentRegistry;
                    while (entry)
                    {
                        RwPluginRegEntry *nextEntry = entry->nextRegEntry;
                        RWSRCGLOBAL(memoryFree)(NULL, entry);
                        entry = nextEntry;
                    }
                }

                if (registry && registry->firstRegEntry)
                {
                    registry->sizeOfStruct = registry->origSizeOfStruct;
                    registry->firstRegEntry = NULL;
                    registry->lastRegEntry = NULL;
                }
            }

            if (toolkitNonFLRegList)
            {
                RwFree(toolkitNonFLRegList);
                toolkitNonFLRegList = NULL;
            }
        }

        RwFreeListDestroy(toolkitRegEntries);
        toolkitRegEntries = NULL;
    }

    return TRUE;
}

extern RwUInt32 _rwGetNumEngineInstances(void);

void *PluginDefaultConstructor(void *object, RwInt32 offset, RwInt32 size);
void *PluginDefaultDestructor(void *object, RwInt32 offset, RwInt32 size);
void *PluginDefaultCopy(void *destination, const void *source, RwInt32 offset, RwInt32 size);

RwInt32 _rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 pluginID,
                                   RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB,
                                   RwPluginObjectCopy copyCB)
{
    RwPluginRegEntry *entry;
    RwInt32 newStructSize;
    /* plugin data is aligned to a pointer's size */
    int unatsize = sizeof(void *);

    if (toolkitRegEntries)
    {
        if (_rwGetNumEngineInstances())
        {
            SetRegistryError(0x80000017);
            return -1;
        }

        if (RWSRCGLOBAL(memoryAlloc) != _rwFreeListAllocReal)
        {
            RwUInt32 i;

            for (i = 0; i < numRegToolkits; i++)
            {
                if (reg == toolkitNonFLRegList[i])
                {
                    break;
                }
            }

            if (numRegToolkits == i)
            {
                RwPluginRegistry **newRegistryList;
                RwUInt32 j;

                newRegistryList = (RwPluginRegistry **)RwMalloc(sizeof(RwPluginRegistry *) * (numRegToolkits + 1),
                                                                0x40000);

                j = 0;

                if (toolkitNonFLRegList)
                {
                    for (j = 0; j < numRegToolkits; j++)
                    {
                        newRegistryList[j] = toolkitNonFLRegList[j];
                    }

                    RwFree(toolkitNonFLRegList);
                    toolkitNonFLRegList = NULL;
                }

                newRegistryList[j] = reg;
                toolkitNonFLRegList = newRegistryList;
                numRegToolkits++;
            }
        }

        entry = reg->firstRegEntry;
        while (entry)
        {
            if (entry->pluginID == pluginID)
            {
                SetRegistryError(0x80000017);
                return entry->offset;
            }

            entry = entry->nextRegEntry;
        }

        newStructSize = reg->sizeOfStruct + ((size + unatsize - 1) & ~(unatsize - 1));
        if (reg->maxSizeOfStruct && newStructSize > reg->maxSizeOfStruct)
        {
            return -1;
        }

        entry = (RwPluginRegEntry *)RWSRCGLOBAL(memoryAlloc)(toolkitRegEntries, 0x40000);
        if (entry)
        {
            entry->offset = reg->sizeOfStruct;
            reg->sizeOfStruct = newStructSize;

            entry->size = size;
            entry->pluginID = pluginID;
            entry->readCB = NULL;
            entry->writeCB = NULL;
            entry->getSizeCB = NULL;
            entry->alwaysCB = NULL;
            entry->rightsCB = NULL;
            entry->constructCB = constructCB ? constructCB : PluginDefaultConstructor;
            entry->destructCB = destructCB ? destructCB : PluginDefaultDestructor;
            entry->copyCB = copyCB ? copyCB : PluginDefaultCopy;
            entry->errStrCB = NULL;
            entry->nextRegEntry = NULL;
            entry->prevRegEntry = NULL;
            entry->parentRegistry = reg;

            if (!reg->firstRegEntry)
            {
                reg->firstRegEntry = entry;
                reg->lastRegEntry = entry;
            }
            else
            {
                reg->lastRegEntry->nextRegEntry = entry;
                entry->prevRegEntry = reg->lastRegEntry;
                reg->lastRegEntry = entry;
            }

            return entry->offset;
        }
    }

    return -1;
}

void *PluginDefaultConstructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

void *PluginDefaultDestructor(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

void *PluginDefaultCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return dstObject;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 toolkitRegUnused0 = 0;
static const RwInt32 toolkitRegUnused1 = 0;
