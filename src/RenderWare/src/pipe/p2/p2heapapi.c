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

/* in p2heap.c */
extern RwBool HeapSuperBlockReset(rxHeapSuperBlockDescriptor *superBlock, rxHeapSuperBlockDescriptor *attach2SuperBlock,
                                  RxHeap *heap);

inline RwBool _rxHeapReset(RxHeap *heap)
{
    rxHeapSuperBlockDescriptor *prev;
    rxHeapSuperBlockDescriptor *iter;

    prev = NULL;

    heap->entriesUsed = 0;

    for (iter = heap->head->next; iter != NULL; iter = iter->next)
    {
        if (!HeapSuperBlockReset(iter, prev, heap))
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

    if (!HeapSuperBlockReset(iter, prev, heap))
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

enum
{
    rxHEAPSUPERBLOCKALIGNMASK = 127,
    rxHEAPBLOCKALIGNMASK = 31,
    rxHEAPMINBLOCKSIZE = 32,
    rxHEAPMINSIZE = 1024,
    rxHEAPBLOCKHEADERSIZE = 32,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwID_PIPEMODULE = 0x409
};

static inline rxHeapSuperBlockDescriptor *HeapSuperBlockCreate(RwUInt32 size)
{
    rxHeapSuperBlockDescriptor *superBlock;

    superBlock = (rxHeapSuperBlockDescriptor *)RwMalloc(
        sizeof(rxHeapSuperBlockDescriptor) + size + rxHEAPSUPERBLOCKALIGNMASK,
        rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

    if (superBlock != NULL)
    {
        superBlock->start =
            (void *)(((RwUInt32)(superBlock + 1) + rxHEAPSUPERBLOCKALIGNMASK) & ~rxHEAPSUPERBLOCKALIGNMASK);
        superBlock->size = size;
        superBlock->next = NULL;
    }

    return superBlock;
}


RxHeap *RxHeapCreate(RwUInt32 size)
{
    RxHeap *heap;

    if (size < rxHEAPMINSIZE)
    {
        size = rxHEAPMINSIZE;
    }

    heap = (RxHeap *)RwMalloc(sizeof(RxHeap), rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

    if (heap != NULL)
    {
        rxHeapSuperBlockDescriptor *superBlock;

        size = (size + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

        /* three block headers (HeapSuperBlockReset's begin, principal and end) and the smallest allocation */
        if (size < 3 * rxHEAPBLOCKHEADERSIZE + rxHEAPMINBLOCKSIZE)
        {
            size = 3 * rxHEAPBLOCKHEADERSIZE + rxHEAPMINBLOCKSIZE;
        }

        superBlock = HeapSuperBlockCreate(size);

        if (superBlock != NULL)
        {
            heap->superBlockSize = size;
            heap->head = superBlock;

            heap->freeBlocks = NULL;
            heap->entriesAlloced = 0;

            heap->dirty = TRUE;

            if (_rxHeapReset(heap))
            {
                return heap;
            }

            HeapSuperBlockDestroy(superBlock);
        }

        RwFree(heap);
    }

    return NULL;
}
