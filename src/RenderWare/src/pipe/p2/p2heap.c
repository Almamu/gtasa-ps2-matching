#include <rwcore.h>

#include <string.h>

#include "../../plcore/baerr.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2heap.c#1 $";

/* The PS2 build of RenderWare's p2heap.c: the heap's internals, built with -funroll-loops (RxHeapCreate and the other
   API functions are in p2heapapi.c) */

enum
{
    rwCOREPLUGINID = 1,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    rwID_PIPEMODULE = 0x409
};
#define rwID_COREPLUGIN rwCOREPLUGINID
#define E_RW_NOMEM 0x80000013u

/* These two error entry points retain address-based linker names. */
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0
extern RwInt32 func_003331D8(RwInt32 error, ...);
extern RwError *func_003332A0(RwError *error);

/* The heap's sizes (all real names unknown):
   - its free block list grows by this many entries;
   - a super block's start is aligned to 128 bytes, and every block's size to 32 (add the mask, then mask it off);
   - a free block is split, or a shrinking block gives up its tail, only when that leaves this much or more;
   - HeapGrow's message buffer. */
#define rxHEAPFREEBLOCKSGROWBY 32 /* real name unknown */
#define rxHEAPSUPERBLOCKALIGNMASK 127 /* real name unknown */
#define rxHEAPBLOCKALIGNMASK 31 /* real name unknown */
#define rxHEAPMINSPLITSIZE 256 /* real name unknown */
#define rxHEAPMESSAGELENGTH 256 /* real name unknown */

typedef struct rxHeapFreeBlock rxHeapFreeBlock;
typedef struct rxHeapSuperBlockDescriptor rxHeapSuperBlockDescriptor;
typedef struct rxHeapBlockHeader rxHeapBlockHeader;
typedef struct RxHeap RxHeap;

struct rxHeapFreeBlock
{
    RwUInt32 size;
    rxHeapBlockHeader *ptr;
};

struct rxHeapSuperBlockDescriptor
{
    void *start;
    RwUInt32 size;
    rxHeapSuperBlockDescriptor *next;
};

struct rxHeapBlockHeader
{
    rxHeapBlockHeader *prev, *next;
    RwUInt32 size;
    rxHeapFreeBlock *freeEntry;
    RwUInt32 pad[4];
};

struct RxHeap
{
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *head;
    rxHeapBlockHeader *headBlock;
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesAlloced;
    RwUInt32 entriesUsed;
    RwBool dirty;
};

void RxHeapFree(RxHeap *heap, void *block);
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);

static rxHeapFreeBlock *HeapFreeBlocksNewEntry(RxHeap *heap)
{
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesUsed;

    freeBlocks = heap->freeBlocks;
    entriesUsed = heap->entriesUsed;

    if (heap->entriesAlloced <= entriesUsed)
    {
        freeBlocks = (rxHeapFreeBlock *)
            RwRealloc(freeBlocks, sizeof(rxHeapFreeBlock) * (heap->entriesAlloced += rxHEAPFREEBLOCKSGROWBY),
                      rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

        if (freeBlocks == NULL)
        {
            RWERRORCORE((E_RW_NOMEM, sizeof(rxHeapFreeBlock) * heap->entriesAlloced));

            heap->entriesAlloced -= rxHEAPFREEBLOCKSGROWBY;
        }
        else
        {
            if ((freeBlocks != heap->freeBlocks) && entriesUsed > 0)
            {
                rxHeapFreeBlock *iter;

                iter = freeBlocks;
                do
                {
                    iter->ptr->freeEntry = iter;
                }
                while (iter++, --entriesUsed);
            }

            heap->freeBlocks = freeBlocks;
        }
    }

    if (freeBlocks) freeBlocks = &freeBlocks[heap->entriesUsed++];

    return freeBlocks;
}

static void HeapFreeBlocksDeleteEntry(RxHeap *heap, rxHeapFreeBlock *freeEntry)
{
    if (&heap->freeBlocks[heap->entriesUsed - 1] != freeEntry)
    {
        *freeEntry = heap->freeBlocks[heap->entriesUsed - 1];

        freeEntry->ptr->freeEntry = freeEntry;
    }

    heap->entriesUsed--;
}

static rxHeapSuperBlockDescriptor *HeapSuperBlockCreate(RwUInt32 size)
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

static void HeapSuperBlockDestroy(rxHeapSuperBlockDescriptor *superBlock)
{
    RwFree(superBlock);
}

/* Static in RenderWare's p2heap.c; p2heapapi.c's _rxHeapReset calls it (0x372430) */
RwBool HeapSuperBlockReset(rxHeapSuperBlockDescriptor *superBlock, rxHeapSuperBlockDescriptor *attach2SuperBlock,
                           RxHeap *heap)
{
    rxHeapFreeBlock *freeEntry;

    freeEntry = HeapFreeBlocksNewEntry(heap);

    if (freeEntry != NULL)
    {
        rxHeapBlockHeader *blockHdrBeg = (rxHeapBlockHeader *)superBlock->start;
        rxHeapBlockHeader *blockHdrPrincipal = blockHdrBeg + 1;
        rxHeapBlockHeader *blockHdrEnd = (rxHeapBlockHeader *)((RwUInt8 *)superBlock->start + superBlock->size) - 1;

        blockHdrBeg->prev = NULL;
        blockHdrBeg->next = NULL;
        blockHdrBeg->size = 0;
        blockHdrBeg->freeEntry = NULL;

        *blockHdrEnd = *blockHdrBeg;

        blockHdrBeg->next = blockHdrPrincipal;
        blockHdrPrincipal->prev = blockHdrBeg;
        blockHdrPrincipal->next = blockHdrEnd;
        blockHdrEnd->prev = blockHdrPrincipal;

        blockHdrPrincipal->size = (RwUInt32)((RwUInt8 *)blockHdrEnd - (RwUInt8 *)(blockHdrPrincipal + 1));
        blockHdrPrincipal->freeEntry = freeEntry;

        freeEntry->ptr = blockHdrPrincipal;
        freeEntry->size = blockHdrPrincipal->size;

        if (attach2SuperBlock != NULL)
        {
            rxHeapBlockHeader *blockHdrAttach2 =
                (rxHeapBlockHeader *)((RwUInt8 *)attach2SuperBlock->start + attach2SuperBlock->size) - 1;

            blockHdrAttach2->next = blockHdrBeg;
            blockHdrBeg->prev = blockHdrAttach2;
        }

        return TRUE;
    }

    return FALSE;
}

static rxHeapBlockHeader *HeapGrow(RxHeap *heap, RwUInt32 toServiceAllocation)
{
    RwChar string[rxHEAPMESSAGELENGTH];
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *superBlock;

    /* room for three block headers besides the allocation */
    superBlockSize = toServiceAllocation + 3 * sizeof(rxHeapBlockHeader);

    if (superBlockSize < heap->superBlockSize)
    {
        superBlockSize = heap->superBlockSize;
    }

    superBlock = HeapSuperBlockCreate(superBlockSize);

    if (superBlock != NULL)
    {
        if (HeapSuperBlockReset(superBlock, heap->head, heap))
        {
            superBlock->next = heap->head;
            heap->head = superBlock;

            {
                RwUInt32 newSize = 0;
                rxHeapSuperBlockDescriptor *tempSuperBlock;

                for (tempSuperBlock = heap->head; tempSuperBlock != NULL; tempSuperBlock = tempSuperBlock->next)
                {
                    newSize += tempSuperBlock->size;
                }

                /* a debug message: nothing reads it in this build */
                rwsprintf(string, "Heap resized from %d to %d bytes", newSize - superBlockSize, newSize);
            }

            return (rxHeapBlockHeader *)superBlock->start + 1;
        }

        HeapSuperBlockDestroy(superBlock);
    }

    return NULL;
}

static void *HeapAllocFrom(RxHeap *heap, rxHeapFreeBlock *freeEntry, RwUInt32 size)
{
    RwUInt32 delta = freeEntry->size - size;

    if (delta < rxHEAPMINSPLITSIZE)
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;

        HeapFreeBlocksDeleteEntry(heap, freeEntry);
        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
    else
    {
        rxHeapBlockHeader *blockHdr = freeEntry->ptr;
        rxHeapBlockHeader *newBlock = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + size);

        newBlock->size = delta - sizeof(rxHeapBlockHeader);
        newBlock->prev = blockHdr;
        newBlock->next = blockHdr->next;
        newBlock->freeEntry = freeEntry;

        blockHdr->size = size;
        blockHdr->next = newBlock;

        if (newBlock->next != NULL)
        {
            newBlock->next->prev = newBlock;
        }

        freeEntry->ptr = newBlock;
        freeEntry->size = newBlock->size;

        blockHdr->freeEntry = NULL;

        return blockHdr + 1;
    }
}

/* Not expanded into HeapRealloc: it's called (0x3719C4) */
static void *HeapReallocLarger(RxHeap *heap, void *block, RwUInt32 newSize, rxHeapBlockHeader *blockHdr, RwInt32 delta)
{
    if (blockHdr->next != NULL && blockHdr->next->freeEntry != NULL &&
        blockHdr->next->size + sizeof(rxHeapBlockHeader) >= (RwUInt32)delta)
    {
        RwUInt32 newBlockSize = blockHdr->size + blockHdr->next->size + sizeof(rxHeapBlockHeader);
        RwUInt32 xs = newBlockSize - newSize;

        if (xs < rxHEAPMINSPLITSIZE)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->size = newBlockSize;
            blockHdr->next = blockHdr->next->next;

            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr;
            }
        }
        else
        {
            rxHeapBlockHeader *shiftedPartition = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + newSize);

            shiftedPartition->freeEntry = blockHdr->next->freeEntry;
            shiftedPartition->size = blockHdr->next->size - delta;
            shiftedPartition->prev = blockHdr;
            shiftedPartition->next = blockHdr->next->next;

            if (shiftedPartition->next != NULL)
            {
                shiftedPartition->next->prev = shiftedPartition;
            }

            blockHdr->size = newSize;
            blockHdr->next = shiftedPartition;

            shiftedPartition->freeEntry->ptr = shiftedPartition;
            shiftedPartition->freeEntry->size = shiftedPartition->size;
        }

        return block;
    }
    else
    {
        void *newBlock = RxHeapAlloc(heap, newSize);

        if (newBlock != NULL)
        {
            memcpy(newBlock, block, blockHdr->size);

            RxHeapFree(heap, block);

            return newBlock;
        }

        RWERRORCORE((E_RW_NOMEM, newSize));
        return NULL;
    }
}

/* Static in RenderWare's p2heap.c; p2heapapi.c's RxHeapRealloc calls it (0x3724B8). The shrinking case is written out
   here: delta is negated in place (0x3718B4). Each way out sets the result, kept in $a1 up to the single return
   (0x371A70). */
void *HeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy)
{
    void *result;
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwInt32 delta;

    newSize = (newSize + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

    delta = newSize - blockHdr->size;

    if (delta > 0)
    {
        result = HeapReallocLarger(heap, block, newSize, blockHdr, delta);
    }
    else
    {
        delta = -delta;

        if (delta < rxHEAPMINSPLITSIZE)
        {
            result = block;
        }
        else
        {
            rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

            if (freeEntry == NULL)
            {
                result = block;
            }
            else
            {
                rxHeapBlockHeader *newBlock = (rxHeapBlockHeader *)((RwUInt8 *)(blockHdr + 1) + newSize);

                newBlock->size = delta - sizeof(rxHeapBlockHeader);
                newBlock->prev = blockHdr;
                newBlock->next = blockHdr->next;
                newBlock->freeEntry = freeEntry;

                blockHdr->size = newSize;
                blockHdr->next = newBlock;

                if (newBlock->next != NULL)
                {
                    newBlock->next->prev = newBlock;
                }

                freeEntry->ptr = newBlock;
                freeEntry->size = newBlock->size;

                result = block;
            }
        }
    }

    return result;
}

void RxHeapFree(RxHeap *heap, void *block)
{
    rxHeapBlockHeader *blockHdr = (rxHeapBlockHeader *)block - 1;
    RwBool mergeBack;
    RwBool mergeFwd;

    mergeBack = (blockHdr->prev != NULL) && (blockHdr->prev->freeEntry != NULL);

    mergeFwd = (blockHdr->next != NULL) && (blockHdr->next->freeEntry != NULL);

    if (mergeBack)
    {
        if (mergeFwd)
        {
            HeapFreeBlocksDeleteEntry(heap, blockHdr->next->freeEntry);

            blockHdr->prev->size += blockHdr->size + blockHdr->next->size + 2 * sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next->next;
            if (blockHdr->next->next != NULL)
            {
                blockHdr->next->next->prev = blockHdr->prev;
            }
        }
        else
        {
            blockHdr->prev->size += blockHdr->size + sizeof(rxHeapBlockHeader);

            blockHdr->prev->freeEntry->size = blockHdr->prev->size;
            blockHdr->prev->next = blockHdr->next;
            if (blockHdr->next != NULL)
            {
                blockHdr->next->prev = blockHdr->prev;
            }
        }
    }
    else if (mergeFwd)
    {
        blockHdr->size += blockHdr->next->size + sizeof(rxHeapBlockHeader);
        blockHdr->freeEntry = blockHdr->next->freeEntry;
        blockHdr->next->freeEntry->ptr = blockHdr;
        blockHdr->next->freeEntry->size = blockHdr->size;
        blockHdr->next = blockHdr->next->next;
        if (blockHdr->next != NULL)
        {
            blockHdr->next->prev = blockHdr;
        }
    }
    else
    {
        rxHeapFreeBlock *freeEntry = HeapFreeBlocksNewEntry(heap);

        if (freeEntry != NULL)
        {
            freeEntry->ptr = blockHdr;
            freeEntry->size = blockHdr->size;

            blockHdr->freeEntry = freeEntry;
        }
    }
}

void *RxHeapAlloc(RxHeap *heap, RwUInt32 size)
{
    size = (size + rxHEAPBLOCKALIGNMASK) & ~rxHEAPBLOCKALIGNMASK;

    {
        /* searches the free blocks newest first; original bug: with none left (entriesUsed 0), it starts at
           freeBlocks[-1] and n wraps */
        RwUInt32 n = heap->entriesUsed;
        rxHeapFreeBlock *freeEntry = &heap->freeBlocks[n - 1];

        do
        {
            if (freeEntry->size >= size)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, freeEntry, size);
            }

            freeEntry--;
        } while (--n != 0);

        {
            rxHeapBlockHeader *blockHdr = HeapGrow(heap, size);

            if (blockHdr != NULL)
            {
                heap->dirty = TRUE;
                return HeapAllocFrom(heap, blockHdr->freeEntry, size);
            }
        }
    }

    RWERRORCORE((E_RW_NOMEM, size));
    return NULL;
}
