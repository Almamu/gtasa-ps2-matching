#include "bamemory.h"

#include <stdlib.h>
#include <string.h>

enum
{
    rwFREELISTFLAG_STATIC = 1,
    rwFREELISTFLAG_FREEBLOCKS = 2,
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwMEMHINTDUR_GLOBAL = 0x40000
};


#define RwMemoryHintGetDuration(hint) ((hint) & 0xFF0000)

RwBool FreeListsEnabled = TRUE;
RwLinkList _freeListList;
/* the free list of free lists (0x824FE8) */
RwFreeList _masterFreeList;
RwBool _freeListModuleOpen = FALSE;
RwFreeList *_masterFreeListPtr = NULL;

/* defined after FreeListCreate, which calls it rather than inlining it (0x335a64) */
void _RwFreeListFree(RwFreeList *freeList);

/* defined below _rwMemoryOpen, which calls it out of line (0x336c04): gcc only inlines what is defined before the
   call, and emits the referenced static copy last (0x336d90) */
static RwFreeList *FreeListCreate(RwUInt32 entrySize, RwUInt32 entriesPerBlock, RwUInt32 alignment,
                                  RwUInt32 blocks, RwFreeList *freeList, RwUInt32 hint);


/* the master free list (of the free lists themselves): entries per block */
#define rwMASTERFREELISTBLOCKSIZE 16  /* real name unknown */

void _rwFreeListEnable(RwBool enabled)
{
    FreeListsEnabled = enabled;
}

static inline RwBool _rwFreeListModuleOpen(void)
{
    rwLinkListInitialize(&_freeListList);
    _freeListModuleOpen = TRUE;

    _masterFreeListPtr =
        FreeListCreate(sizeof(RwFreeList), rwMASTERFREELISTBLOCKSIZE, sizeof(RwUInt128), 0, &_masterFreeList,
                        rwMEMHINTDUR_GLOBAL);
    if (!_masterFreeListPtr)
    {
        _freeListModuleOpen = FALSE;
        return FALSE;
    }

    rwLinkListRemoveLLLink(&_masterFreeListPtr->link);

    return TRUE;
}

static void *HMalloc(size_t size, RwUInt32 hint)
{
    return malloc(size);
}

static void *HRealloc(void *mem, size_t newSize, RwUInt32 hint)
{
    return realloc(mem, newSize);
}

static void *HCalloc(size_t numObj, size_t sizeObj, RwUInt32 hint)
{
    return calloc(numObj, sizeObj);
}

RwBool _rwMemoryOpen(const RwMemoryFunctions *memFuncs)
{
    if (!_rwFreeListModuleOpen())
    {
        return FALSE;
    }

    if (memFuncs)
    {
        RWSRCGLOBAL(memoryFuncs) = *memFuncs;
    }
    else
    {
        RWSRCGLOBAL(memoryFuncs).rwmalloc = HMalloc;
        RWSRCGLOBAL(memoryFuncs).rwfree = free;
        RWSRCGLOBAL(memoryFuncs).rwrealloc = HRealloc;
        RWSRCGLOBAL(memoryFuncs).rwcalloc = HCalloc;
    }

    return TRUE;
}

/* defined before RwFreeListDestroy, which it calls rather than inlining (0x336b90) */
void _rwMemoryClose(void)
{
    RwLLLink *link;

    while ((link = rwLinkListGetFirstLLLink(&_freeListList)) != rwLinkListGetTerminator(&_freeListList))
        RwFreeListDestroy(rwLLLinkGetData(link, RwFreeList, link));

    RwFreeListDestroy(_masterFreeListPtr);
    _masterFreeListPtr = NULL;
    _freeListModuleOpen = FALSE;
}

/* inlined into RwFreeListCreate and RwFreeListCreateAndPreallocateSpace; _rwMemoryOpen, defined above, calls the
   out-of-line copy at 0x336d90 (invented name) */
static inline RwFreeList *FreeListCreate(RwUInt32 entrySize, RwUInt32 entriesPerBlock, RwUInt32 alignment,
                                         RwUInt32 blocks, RwFreeList *freeList, RwUInt32 hint)
{
    RwUInt32 alignedBlockSize;
    RwUInt32 heapSize;

    if (!FreeListsEnabled)
    {
        blocks = 0;
    }

    if (!alignment)
    {
        alignment = sizeof(RwUInt128);
    }

    if (!freeList)
    {
        freeList = _masterFreeListPtr
                       ? (RwFreeList *)RWSRCGLOBAL(memoryAlloc)(_masterFreeListPtr, RwMemoryHintGetDuration(hint))
                       : (RwFreeList *)RwMalloc(sizeof(RwFreeList), RwMemoryHintGetDuration(hint));

        if (!freeList)
        {
            return NULL;
        }

        freeList->flags = rwFREELISTFLAG_FREEBLOCKS;
    }
    else
    {
        freeList->flags = rwFREELISTFLAG_STATIC | rwFREELISTFLAG_FREEBLOCKS;
    }

    alignedBlockSize = (entrySize + (alignment - 1)) & ~(alignment - 1);
    heapSize = (entriesPerBlock + 7) >> 3;

    freeList->entrySize = alignedBlockSize;
    freeList->entriesPerBlock = entriesPerBlock;
    freeList->alignment = alignment;
    freeList->heapSize = heapSize;
    rwLinkListInitialize(&freeList->blockList);

    while (blocks > 0)
    {
        RwLLLink *link =
            (RwLLLink *)RwMalloc(sizeof(RwLLLink) + heapSize + (entriesPerBlock * alignedBlockSize) + alignment - 1, hint);

        if (!link)
        {
            _RwFreeListFree(freeList);
            return NULL;
        }

        rwLLLinkInitialize(link);
        rwLinkListAddLLLink(&freeList->blockList, link);
        memset(((RwUInt8 *)link) + sizeof(RwLLLink), 0, heapSize);

        blocks--;
    }

    rwLinkListAddLLLink(&_freeListList, &freeList->link);

    return freeList;
}

inline void _RwFreeListFree(RwFreeList *freeList)
{
    RwLLLink *link;
    RwLLLink *lastLink;

    lastLink = rwLinkListGetTerminator(&freeList->blockList);
    link = rwLinkListGetFirstLLLink(&freeList->blockList);

    while (link != lastLink)
    {
        void (*release)(void *) = RWSRCGLOBAL(memoryFuncs).rwfree;
        rwLinkListRemoveLLLink(link);
        release(link);
        link = rwLinkListGetFirstLLLink(&freeList->blockList);
    }

    if (!(freeList->flags & rwFREELISTFLAG_STATIC))
    {
        if (_masterFreeListPtr == freeList || !_masterFreeListPtr)
        {
            RwFree(freeList);
        }
        else
        {
            RWSRCGLOBAL(memoryFree)(_masterFreeListPtr, freeList);
        }
    }
}

RwFreeList *RwFreeListCreate(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment, RwUInt32 hint)
{
    return FreeListCreate(entrySize, entriesPerBlock, alignment, 1, NULL, hint);
}

/* The original has this right after RwFreeListCreate (0x335D38), written where it's defined: with FreeListCreate
   expanded in it, its source was just too big for ee-gcc to hold back for inlining. TODO(#1599): the RWASSERTs are
   what makes ours as big (see rwplcore.h), not evidenced */
RwFreeList *RwFreeListCreateAndPreallocateSpace(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                                                RwInt32 numBlocksToPreallocate,
                                                RwFreeList *inPlaceSpaceForFreeListStruct, RwUInt32 hint)
{
    RWASSERT(entrySize > 0);
    RWASSERT(entriesPerBlock > 0);

    return FreeListCreate(entrySize, entriesPerBlock, alignment, numBlocksToPreallocate, inPlaceSpaceForFreeListStruct,
                          hint);
}

RwBool RwFreeListDestroy(RwFreeList *freeList)
{
    rwLinkListRemoveLLLink(&freeList->link);
    _RwFreeListFree(freeList);

    return TRUE;
}

void RwFreeListSetFlags(RwFreeList *freeList, RwUInt32 flags)
{
    freeList->flags |= flags & ~rwFREELISTFLAG_STATIC;
}

RwUInt32 RwFreeListGetFlags(RwFreeList *freeList)
{
    return freeList->flags;
}

void *_rwFreeListAllocReal(RwFreeList *freeList, RwUInt32 hint)
{
    RwUInt8 heapElement, mask;
    void *freeEntry = NULL;
    RwUInt32 i, j;
    RwUInt32 heapEntries;
    RwLLLink *link, *lastLink;
    RwUInt32 checkEntries;

    heapEntries = freeList->heapSize;
    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    lastLink = rwLinkListGetTerminator(&freeList->blockList);

    while (link != lastLink && !freeEntry)
    {
        RwUInt8 *heap = ((RwUInt8 *)link) + sizeof(RwLLLink);

        checkEntries = freeList->entriesPerBlock;

        for (i = 0; i < heapEntries; i++)
        {
            heapElement = heap[i];

            if (heapElement != 0xff)
            {
                for (j = 0; (j < 8) && (checkEntries > 0); j++, checkEntries--)
                {
                    mask = (RwUInt8)(0x80 >> j);

                    if (!(heapElement & mask))
                    {
                        heap[i] |= mask;
                        freeEntry = (RwUInt8 *)(((RwUInt32)link + sizeof(RwLLLink) + heapEntries + freeList->alignment - 1) &
                                                ~(freeList->alignment - 1)) +
                                    ((i << 3) + j) * freeList->entrySize;
                        break;
                    }
                }
            }
            else
            {
                checkEntries -= 8;
            }

            if (freeEntry)
            {
                break;
            }
        }

        link = rwLLLinkGetNext(link);
    }

    if (!freeEntry)
    {
        RwLLLink *newBlock;

        newBlock = (RwLLLink *)RwMalloc(sizeof(RwLLLink) + heapEntries +
                                            (freeList->entriesPerBlock * freeList->entrySize) + freeList->alignment - 1,
                                        hint);
        if (!newBlock)
        {
            return NULL;
        }

        memset(((RwUInt8 *)newBlock) + sizeof(RwLLLink), 0, heapEntries);
        rwLinkListAddLLLink(&freeList->blockList, newBlock);
        ((RwUInt8 *)newBlock)[sizeof(RwLLLink)] = 0x80;

        freeEntry = (void *)(((RwUInt32)newBlock + sizeof(RwLLLink) + heapEntries + freeList->alignment - 1) &
                             ~(freeList->alignment - 1));
    }

    return freeEntry;
}

static inline RwBool FreeListBlockIsEmpty(RwUInt8 *heap, RwUInt32 heapEntries)
{
    RwUInt32 i;
    RwUInt32 sum;

    sum = 0;
    for (i = 0; i < heapEntries; i++)
    {
        sum += heap[i];
    }

    return sum == 0;
}

RwFreeList *_rwFreeListFreeReal(RwFreeList *freeList, void *entry)
{
    RwUInt32 heapEntries;
    RwUInt8 *dataBlock;
    RwLLLink *link, *lastLink;

    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    heapEntries = freeList->heapSize;
    lastLink = rwLinkListGetTerminator(&freeList->blockList);

    while (link != lastLink)
    {
        dataBlock = ((RwUInt8 *)link) + sizeof(RwLLLink) + heapEntries;

        if ((RwUInt8 *)entry >= dataBlock &&
            (RwUInt8 *)entry <= dataBlock + (freeList->entriesPerBlock * freeList->entrySize))
        {
            RwUInt32 entryIndex = (RwUInt32)(((RwUInt8 *)entry - dataBlock) / freeList->entrySize);
            RwUInt32 heapElement = entryIndex >> 3;
            /* after heapElement, which is what makes it [link + index + 8] and not [index + link + 8] */
            RwUInt8 *heap = ((RwUInt8 *)link) + sizeof(RwLLLink);
            RwUInt8 mask = (RwUInt8)(0x80 >> (entryIndex - (heapElement << 3)));

            heap[heapElement] &= ~mask;

            if (freeList->flags & rwFREELISTFLAG_FREEBLOCKS)
            {
                if (FreeListBlockIsEmpty(heap, heapEntries))
                {
                    rwLinkListRemoveLLLink(link);
                    RwFree(link);
                }
            }

            return freeList;
        }

        link = rwLLLinkGetNext(link);
    }

    return NULL;
}

/* RwFreeListPurge's body, inlined into RwFreeListPurgeAllFreeLists too (0x336350) (invented name) */
static inline RwInt32 FreeListPurge(RwFreeList *freeList)
{
    RwUInt32 heapEntries;
    RwLLLink *link, *lastLink, *nextLink;
    RwInt32 blocksFreed = 0;

    heapEntries = freeList->heapSize;
    link = rwLinkListGetFirstLLLink(&freeList->blockList);
    lastLink = rwLinkListGetTerminator(&freeList->blockList);

    while (link != lastLink)
    {
        RwUInt8 *heap = ((RwUInt8 *)link) + sizeof(RwLLLink);

        rwLinkListRemoveLLLink(link);
        nextLink = rwLLLinkGetNext(link);

        if (FreeListBlockIsEmpty(heap, heapEntries))
        {
            RwFree(link);
            blocksFreed++;
        }
        else
        {
            rwLinkListAddLLLink(&freeList->blockList, link);
        }

        link = nextLink;
    }

    return blocksFreed * freeList->entrySize;
}

RwInt32 RwFreeListPurge(RwFreeList *freeList)
{
    return FreeListPurge(freeList);
}

RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RwFreeListCallBack fpCallBack, void *pData)
{
    RwUInt32 heapEntries;
    RwLLLink *link, *end;

    heapEntries = freeList->heapSize;
    end = rwLinkListGetTerminator(&freeList->blockList);
    link = rwLinkListGetFirstLLLink(&freeList->blockList);

    while (link != end)
    {
        const RwUInt8 *heap = (const RwUInt8 *)link + sizeof(RwLLLink);
        RwLLLink *nextLink;
        RwUInt8 *heapCopy;
        RwUInt32 heapElement;
        RwUInt8 mask;
        RwUInt32 i, j;

        heapCopy = (RwUInt8 *)RwMalloc(heapEntries, rwMEMHINTDUR_FUNCTION);
        if (!heapCopy)
        {
            return NULL;
        }

        memcpy(heapCopy, heap, heapEntries);
        nextLink = rwLLLinkGetNext(link);

        for (i = 0; i < heapEntries; i++)
        {
            heapElement = heapCopy[i];

            if (heapElement)
            {
                RwUInt32 entryIndex = i << 3;
                const RwUInt32 entriesOffset = sizeof(RwLLLink) + heapEntries;
                for (j = 0; j < 8; j++, entryIndex++)
                {
                    mask = (RwUInt8)(0x80 >> j);

                    if (heapElement & mask)
                    {
                        fpCallBack((RwUInt8 *)(((RwUInt32)link + entriesOffset + freeList->alignment - 1) &
                                               ~(freeList->alignment - 1)) +
                                       entryIndex * freeList->entrySize,
                                   pData);
                    }
                }
            }
        }

        RwFree(heapCopy);
        link = nextLink;
    }

    return freeList;
}


RwInt32 RwFreeListPurgeAllFreeLists(void)
{
    RwInt32 memoryFreed = 0;
    RwLLLink *cur;

    cur = rwLinkListGetFirstLLLink(&_freeListList);

    while (cur != rwLinkListGetTerminator(&_freeListList))
    {
        RwFreeList *freeList = rwLLLinkGetData(cur, RwFreeList, link);
        RwInt32 thisMemoryFreed = FreeListPurge(freeList);

        if (thisMemoryFreed > 0)
        {
            memoryFreed += thisMemoryFreed;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return memoryFreed;
}

RwMemoryFunctions *RwOsGetMemoryInterface(void)
{
    return &RWSRCGLOBAL(memoryFuncs);
}
