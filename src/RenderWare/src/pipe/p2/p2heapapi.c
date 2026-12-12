#include <rwcore.h>

typedef struct rxHeapSuperBlockDescriptor
{
    void *start;
    RwUInt32 size;
    struct rxHeapSuperBlockDescriptor *next;
} rxHeapSuperBlockDescriptor;

typedef struct rxHeapBlockHeader rxHeapBlockHeader;

typedef struct RxHeap
{
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *head;
    rxHeapBlockHeader *headBlock;
    struct rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesAlloced;
    RwUInt32 entriesUsed;
    RwBool dirty;
} RxHeap;

static inline void HeapSuperBlockDestroy(rxHeapSuperBlockDescriptor *superBlock)
{
    if (superBlock != NULL)
    {
        RwFree(superBlock);
    }
}

void RxHeapDestroy(RxHeap *heap)
{
    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        if (heap->freeBlocks != NULL)
        {
            RwFree(heap->freeBlocks);
            heap->freeBlocks = NULL;
        }

        superBlock = heap->head;

        while (superBlock != NULL)
        {
            rxHeapSuperBlockDescriptor *const next = superBlock->next;

            HeapSuperBlockDestroy(superBlock);
            superBlock = next;
        }

        RwFree(heap);
    }
}

extern RwBool func_00371460(rxHeapSuperBlockDescriptor *block, rxHeapSuperBlockDescriptor *next, RxHeap *heap);

RwBool _rxHeapReset(RxHeap *heap)
{
    rxHeapSuperBlockDescriptor *prev;
    rxHeapSuperBlockDescriptor *iter;

    prev = NULL;

    heap->entriesUsed = 0;

    for (iter = heap->head->next; iter != NULL; iter = iter->next)
    {
        if (!func_00371460(iter, prev, heap))
        {
            return FALSE;
        }

        if (prev == NULL)
        {
            heap->headBlock = (rxHeapBlockHeader *)iter->start;
        }

        prev = iter;
    }

    iter = heap->head;

    if (!func_00371460(iter, prev, heap))
    {
        return FALSE;
    }

    if (prev == NULL)
    {
        heap->headBlock = (rxHeapBlockHeader *)iter->start;
    }

    heap->dirty = FALSE;

    return TRUE;
}

extern void *func_00371850(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy);

void *RxHeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    return func_00371850(heap, block, newSize, allowCopy);
}
