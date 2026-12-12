#include <rwcore.h>

#include "pipelineglobals.h"

typedef struct RxHeap RxHeap;
extern RwBool RxPipelineInstanced;
extern RxHeap *_rxHeapGlobal;
extern RwInt32 _rxPipesFreeListBlockSize, _rxPipesFreeListPreallocBlocks;
extern void RxHeapDestroy(RxHeap *heap);

RwBool _rxPipelineClose(void)
{
    if (RxPipelineInstanced)
    {
        RwFreeListDestroy(RXPIPELINEGLOBAL(pipesFreeList));
        RXPIPELINEGLOBAL(pipesFreeList) = NULL;

        RxHeapDestroy(_rxHeapGlobal);
        _rxHeapGlobal = NULL;

        RxPipelineInstanced = FALSE;
    }

    return TRUE;
}

void RxPipelineSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rxPipesFreeListBlockSize = blockSize;
    _rxPipesFreeListPreallocBlocks = numBlocksToPrealloc;
}

RxHeap *RxHeapGetGlobalHeap(void)
{
    return _rxHeapGlobal;
}
