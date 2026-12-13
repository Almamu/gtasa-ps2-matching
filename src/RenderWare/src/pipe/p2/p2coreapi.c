#include <rwcore.h>
#include <string.h>

#include "pipelineglobals.h"
#include "../../plcore/baerr.h"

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

enum { rwMEMHINTDUR_EVENT = 0x30000, rwID_PIPEMODULE = 0x409, rwID_COREPLUGIN = 1 };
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

typedef struct RxNodeDefinition RxNodeDefinition;
typedef struct RxPipelineNode RxPipelineNode;
typedef struct RxPipelineCluster RxPipelineCluster;
typedef struct RxPipelineNodeTopSortData RxPipelineNodeTopSortData;

struct RxPipelineNode
{
    RxNodeDefinition *nodeDef;
    RwUInt32 numOutputs;
    RwUInt32 *outputs;
    RxPipelineCluster **slotClusterRefs;
    RwUInt32 *slotsContinue;
    void *privateData;
    RwUInt32 *inputToClusterSlot;
    RxPipelineNodeTopSortData *topSortData;
    void *initializationData;
    RwUInt32 initializationDataSize;
};

typedef struct RxPipelineNodeParam RxPipelineNodeParam;
typedef RwUInt32 (*RxConfigMsgHandlerFn)(RxPipelineNode *, RwUInt32, RwUInt32, void *);

typedef struct RxNodeMethods
{
    RwBool (*nodeBody)(RxPipelineNode *, const RxPipelineNodeParam *);
    RwBool (*nodeInit)(RxNodeDefinition *);
    void (*nodeTerm)(RxNodeDefinition *);
    RwBool (*pipelineNodeInit)(RxPipelineNode *);
    void (*pipelineNodeTerm)(RxPipelineNode *);
    RwBool (*pipelineNodeConfig)(RxPipelineNode *, RxPipeline *);
    RxConfigMsgHandlerFn configMsgHandler;
} RxNodeMethods;

/* The cluster count is the first I/O specification field at offset 0x20 in the node definition. */
typedef struct RxIoSpec
{
    RwUInt32 numClustersOfInterest;
} RxIoSpec;

struct RxNodeDefinition
{
    const RwChar *name;
    RxNodeMethods nodeMethods;
    RxIoSpec io;
};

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
