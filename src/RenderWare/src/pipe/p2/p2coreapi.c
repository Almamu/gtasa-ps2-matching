#include <rwcore.h>
#include <string.h>

#include "pipelineglobals.h"
#include "p2nodetypes.h"
#include "../../plcore/baerr.h"

typedef struct RxHeap RxHeap;
extern RwBool RxPipelineInstanced;
extern RxHeap *_rxHeapGlobal;
extern RwInt32 _rxPipesFreeListBlockSize, _rxPipesFreeListPreallocBlocks;
extern RwInt32 _rxHeapInitialSize;
extern RwInt32 _rxPipelineMaxNodes;
extern RwFreeList _rxPipesFreeList;

extern RxHeap *RxHeapCreate(RwUInt32 size);
extern void RxHeapDestroy(RxHeap *heap);
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 blockSize, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
extern RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *state);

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

enum { rwMEMHINTDUR_EVENT = 0x30000, rwMEMHINTDUR_GLOBAL = 0x40000, rwID_PIPEMODULE = 0x409, rwID_COREPLUGIN = 1 };
#define E_RW_NOMEM 0x80000013u
extern RwInt32 func_003331D8(RwInt32 error, ...);
extern RwError *func_003332A0(RwError *error);

/* These two error entry points retain address-based linker names. */
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

RxPipeline *RxPipelineCreate(void)
{
    RxPipeline *pipeline;

    pipeline = (RxPipeline *)RWSRCGLOBAL(memoryAlloc)(RXPIPELINEGLOBAL(pipesFreeList), rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

    if (pipeline != NULL)
    {
        memset(pipeline, 0, sizeof(RxPipeline));
        pipeline->locked = FALSE;

        return pipeline;
    }

    RWERRORCORE((E_RW_NOMEM, sizeof(RxPipeline)));
    return NULL;
}

extern RxPipelineNode *func_0036B040(RxPipelineNode *node, RxPipeline *pipeline);

void RxPipelineDestroy(RxPipeline *Pipeline)
{
    if (Pipeline != NULL)
    {
        RwUInt32 i, numNodes;
        RxPipelineNode *Node;

        Node = Pipeline->nodes;

        numNodes = Pipeline->numNodes;
        for (i = 0; i < numNodes; i++)
        {
            func_0036B040(Node, Pipeline);
            Node++;
        }

        Pipeline->nodes = NULL;

        if (Pipeline->superBlock != NULL)
        {
            RwFree(Pipeline->superBlock);
            Pipeline->superBlock = NULL;
            Pipeline->superBlockSize = 0;
        }

        RWSRCGLOBAL(memoryFree)(RXPIPELINEGLOBAL(pipesFreeList), Pipeline);
    }
}

RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *dest, RwUInt32 msg, RwUInt32 intparam, void *ptrparam)
{
    if (dest != NULL)
    {
        RxConfigMsgHandlerFn configmsghandler = dest->nodeDef->nodeMethods.configMsgHandler;

        if (configmsghandler != NULL)
        {
            return configmsghandler(dest, msg, intparam, ptrparam);
        }

        return 0;
    }

    return (RwUInt32)-1;
}

RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 clustersOfInterestIndex)
{
    RxPipelineCluster *result = NULL;

    if (node != NULL && clustersOfInterestIndex < node->nodeDef->io.numClustersOfInterest)
    {
        RwUInt32 packetSlotIndex = node->inputToClusterSlot[clustersOfInterestIndex];

        if (packetSlotIndex != (RwUInt32)-1)
        {
            result = node->slotClusterRefs[packetSlotIndex];
        }
    }

    return result;
}

RwBool _rxPipelineOpen(void)
{
    if (!RxPipelineInstanced)
    {
        _rxHeapGlobal = RxHeapCreate(_rxHeapInitialSize);

        if (_rxHeapGlobal != NULL)
        {
            RXPIPELINEGLOBAL(pipesFreeList) =
                func_00335D38(sizeof(RxPipeline), _rxPipesFreeListBlockSize, sizeof(RwUInt32),
                             _rxPipesFreeListPreallocBlocks, &_rxPipesFreeList,
                             rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

            if (RXPIPELINEGLOBAL(pipesFreeList) == NULL)
            {
                RxHeapDestroy(_rxHeapGlobal);
                _rxHeapGlobal = NULL;

                return FALSE;
            }

            RXPIPELINEGLOBAL(maxNodesPerPipe) = _rxPipelineMaxNodes;

            RxRenderStateVectorSetDefaultRenderStateVector(&RXPIPELINEGLOBAL(defaultRenderState));

            RxPipelineInstanced = TRUE;
            RXPIPELINEGLOBAL(allPipelines).link.prev = NULL;
            RXPIPELINEGLOBAL(allPipelines).link.next = NULL;

            return TRUE;
        }
    }

    return FALSE;
}

typedef struct RxPacket
{
    RwUInt16 flags;
    RwUInt16 numClusters;
    RxPipeline *pipeline;
    RwUInt32 *inputToClusterSlot;
    RwUInt32 *slotsContinue;
    RxPipelineCluster **slotClusterRefs;
} RxPacket;

struct RxPipelineNodeParam
{
    void *dataParam;
    RxHeap *heap;
};

typedef struct RxExecutionContext
{
    RxPipeline *pipeline;
    RwUInt32 reserved04;
    RwBool exitCode;
    RwUInt32 reserved0C;
    RxPipelineNodeParam params;
} RxExecutionContext;

enum { rxPKST_PACKETLESS, rxPKST_UNUSED, rxPKST_INUSE, rxPKST_PENDING };

extern RxExecutionContext _rxExecCtxGlobal;

RxPacket *RxPacketCreate(RxPipelineNode *self)
{
    RxPacket *createdPacket;

    _rxExecCtxGlobal.pipeline->embeddedPacketState = rxPKST_INUSE;
    createdPacket = _rxExecCtxGlobal.pipeline->embeddedPacket;

    createdPacket->inputToClusterSlot = self->inputToClusterSlot;
    createdPacket->slotsContinue = self->slotsContinue;
    createdPacket->slotClusterRefs = self->slotClusterRefs;

    return createdPacket;
}
