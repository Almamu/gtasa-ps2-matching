#include <rwcore.h>
#include "RenderWare/src/plcore/bamemory.h"
#include <string.h>

#include "pipelineglobals.h"
#include "p2nodetypes.h"
#include "../../plcore/baerr.h"

typedef struct RxHeap
{
    RwUInt32 superBlockSize;
    struct rxHeapSuperBlockDescriptor *head;
    struct rxHeapBlockHeader *headBlock;
    struct rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesAlloced;
    RwUInt32 entriesUsed;
    RwBool dirty;
} RxHeap;

extern RwBool RxPipelineInstanced;
extern RxHeap *_rxHeapGlobal;
extern RwInt32 _rxPipesFreeListBlockSize, _rxPipesFreeListPreallocBlocks;
extern RwInt32 _rxHeapInitialSize;
extern RwInt32 _rxPipelineMaxNodes;
/* (0x82A8D8) */
RwFreeList _rxPipesFreeList;

extern RxHeap *RxHeapCreate(RwUInt32 size);
extern void RxHeapDestroy(RxHeap *heap);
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

#define RXNODEMAXOUTPUTS 32

struct RxPipelineNodeTopSortData
{
    RwUInt32 numIns;
    RwUInt32 numInsVisited;
    struct rxReq *req;
};

/* TODO(#1041): not matched yet (214/262 words): the outputs' shuffle copies with the destination in a copy of `output`
   and checks only its alignment, where the original copies from a separate next-output pointer (an `or` of both
   addresses' low bits) and moves `output` itself; the registers of the loops after it differ from there on. Written as
   the PC version's (output = nextOutput) it gets the `or` but still copies the destination (184/262). With the copy
   first and `output = nextOutput; nextOutput = output + RXNODEMAXOUTPUTS;` after it, the destination is `output`
   itself as in the game, but gcse then reuses the copy's end pointer for nextOutput (two extra moves, 264 words). */
RxPipelineNode *PipelineNodeDestroy(RxPipelineNode *node, RxPipeline *pipeline)
{
    if (pipeline->locked == FALSE)
    {
        if (node->nodeDef->nodeMethods.pipelineNodeTerm != NULL)
        {
            node->nodeDef->nodeMethods.pipelineNodeTerm(node);
        }

        node->nodeDef->InputPipesCnt--;

        if (node->nodeDef->InputPipesCnt == 0)
        {
            if (node->nodeDef->nodeMethods.nodeTerm != NULL)
            {
                node->nodeDef->nodeMethods.nodeTerm(node->nodeDef);
            }

            if (node->nodeDef->editable)
            {
                RwFree(node->nodeDef);
                node->nodeDef = NULL;
            }
        }

        if (node->initializationData != NULL)
        {
            RwFree(node->initializationData);
            node->initializationData = NULL;
            node->initializationDataSize = 0;
        }

        memset(node, 0, sizeof(RxPipelineNode));
    }
    else
    {
        RwUInt32 nodeIndex;

        if (node->initializationData != NULL)
        {
            RwFree(node->initializationData);
            node->initializationData = NULL;
            node->initializationDataSize = 0;
        }

        if (node->nodeDef->InputPipesCnt == 0)
        {
            if (node->nodeDef->editable)
            {
                RwFree(node->nodeDef);
                node->nodeDef = NULL;
            }
        }

        nodeIndex = node - pipeline->nodes;

        if (nodeIndex < pipeline->numNodes - 1)
        {
            RxPipelineNodeTopSortData *topSortData, *nextTopSortData;
            RwUInt32 *output;
            RwUInt32 i, j;

            output = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] + nodeIndex * RXNODEMAXOUTPUTS;
            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                memcpy(output, output + RXNODEMAXOUTPUTS, RXNODEMAXOUTPUTS * sizeof(RwUInt32));
                output += RXNODEMAXOUTPUTS;
            }

            /* The original starts at the first node's sort data, not nodeIndex's */
            topSortData =
                (RxPipelineNodeTopSortData *)((RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] +
                                              RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS);
            nextTopSortData = topSortData + 1;
            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                *topSortData = *nextTopSortData;

                topSortData = nextTopSortData;
                nextTopSortData++;
            }

            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                memcpy(&(pipeline->nodes[i]), &(pipeline->nodes[i + 1]), sizeof(RxPipelineNode));

                pipeline->nodes[i].outputs -= RXNODEMAXOUTPUTS;
                pipeline->nodes[i].topSortData -= 1;
            }

            for (i = 0; i < pipeline->numNodes - 1; i++)
            {
                for (j = 0; j < pipeline->nodes[i].numOutputs; j++)
                {
                    if (pipeline->nodes[i].outputs[j] >= nodeIndex)
                    {
                        if (pipeline->nodes[i].outputs[j] == nodeIndex)
                        {
                            pipeline->nodes[i].outputs[j] = (RwUInt32)-1;
                        }
                        else
                        {
                            pipeline->nodes[i].outputs[j]--;
                        }
                    }
                }
            }
        }
    }

    pipeline->numNodes--;

    return node;
}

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
            PipelineNodeDestroy(Node, Pipeline);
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

typedef RxPipelineNode *(*RxPipelineNodeOutputCallBack)(RxPipelineNode *node, RxPipelineNode *outputnode,
                                                         void *callbackdata);

RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node, RxPipeline *pipeline,
                                                     RxPipelineNodeOutputCallBack callbackfn, void *callbackdata)
{
    if (node != NULL && pipeline != NULL)
    {
        if (node >= pipeline->nodes && node < &pipeline->nodes[pipeline->numNodes] && callbackfn != NULL)
        {
            RwUInt32 n;

            for (n = 0; n < node->numOutputs; n++)
            {
                RwUInt32 outputindex = node->outputs[n];

                if (outputindex < pipeline->numNodes)
                {
                    if (callbackfn(node, &pipeline->nodes[outputindex], callbackdata) == NULL)
                    {
                        break;
                    }
                }
            }

            return node;
        }
    }

    return NULL;
}

/* The release build's checks: the loop over the nodes is left with nothing in it (0x36bd80) */
void _rwPipelineCheckForTramplingOfNodePrivateSpace(RxPipeline *pipeline)
{
    if (pipeline != NULL)
    {
        RwUInt32 i;

        for (i = 0; i < pipeline->numNodes; i++)
        {
        }
    }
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
                RwFreeListCreateAndPreallocateSpace(sizeof(RxPipeline), _rxPipesFreeListBlockSize, sizeof(RwUInt32),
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

typedef struct RxCluster
{
    RwUInt16 flags;
    RwUInt16 stride;
    void *data;
    void *currentData;
    RwUInt32 numAlloced;
    RwUInt32 numUsed;
    RxPipelineCluster *clusterRef;
    RwUInt32 attributes;
} RxCluster;

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

enum
{
    rxCLFLAGS_NULL = 0x00,
    rxCLFLAGS_CLUSTERVALID = 0x01,
    rxCLFLAGS_EXTERNAL = 0x02,
    rxCLFLAGS_EXTERNALMODIFIABLE = 0x04 | rxCLFLAGS_EXTERNAL,
    rxCLFLAGS_MODIFIED = 0x08
};

typedef struct RxPacket
{
    RwUInt16 flags;
    RwUInt16 numClusters;
    RxPipeline *pipeline;
    RwUInt32 *inputToClusterSlot;
    RwUInt32 *slotsContinue;
    RxPipelineCluster **slotClusterRefs;
    RxCluster clusters[1];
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

extern void RxHeapFree(RxHeap *heap, void *memory);
extern void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);

/* RxClusterInitializeData (p2clusterapi.c), which the original expands in place in RxClusterLockWrite: the release
   build's inline form of it, which gcc can expand here */
static inline RxCluster *ClusterInitializeData(RxCluster *cluster, RwUInt32 numElements, RwUInt16 stride)
{
    void *allocResult;

    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL))
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
    }

    allocResult = RxHeapAlloc(_rxHeapGlobal, numElements * stride);

    cluster->data = allocResult;
    cluster->currentData = allocResult;

    cluster->numAlloced = numElements;
    cluster->numUsed = 0;

    cluster->flags |= rxCLFLAGS_CLUSTERVALID;
    cluster->stride = stride;

    return cluster;
}

RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 clusterIndex, RxPipelineNode *node)
{
    RwUInt32 slot = packet->inputToClusterSlot[clusterIndex];

    if (slot != (RwUInt32)-1)
    {
        RxCluster *cluster = &packet->clusters[slot];

        if (cluster->clusterRef == NULL)
        {
            RxPipelineCluster *pipelineClusterRef = packet->slotClusterRefs[slot];

            cluster->clusterRef = pipelineClusterRef;
            cluster->attributes = pipelineClusterRef->creationAttributes;
        }

        cluster->flags |= rxCLFLAGS_MODIFIED;

        if ((cluster->flags & rxCLFLAGS_EXTERNALMODIFIABLE) == rxCLFLAGS_EXTERNAL)
        {
            void *p = cluster->data;
            RwUInt32 numAlloced = cluster->numAlloced;
            RwUInt32 numUsed = cluster->numUsed;

            cluster->flags &= ~rxCLFLAGS_EXTERNAL;
            cluster->data = NULL;

            if (ClusterInitializeData(cluster, numAlloced, cluster->stride) == NULL)
            {
                cluster->flags |= rxCLFLAGS_EXTERNAL;
                cluster->data = p;

                return NULL;
            }

            cluster->numUsed = numUsed;

            memcpy(cluster->data, p, numUsed * cluster->stride);
        }

        cluster->currentData = cluster->data;

        return cluster;
    }

    return NULL;
}

extern void _rxHeapReset(RxHeap *heap);
extern void _rxPacketDestroy(RxPacket *packet);

/* Runs a pipeline from its first node, then destroys the packet a node left behind (real name unknown). Written as a
   statement macro, RenderWare's MACRO_START/MACRO_STOP form (do { } while (0)): gcc 2.95's scheduler doesn't move
   insns across the loop notes that form leaves, and reorg predicts a branch to the label at its end as not taken; as
   plain statements node->nodeDef is loaded above the stores to _rxExecCtxGlobal, the exit code's branch loses the nop
   after it and the packet state test becomes a branch-likely (0x36B7D8). TODO(#1423): RenderWare's own macro, if it
   had one */
#define rxPipelineRunFirstNode(_pipeline, _node)                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(_node)->nodeDef->nodeMethods.nodeBody((_node), &_rxExecCtxGlobal.params))                                \
        {                                                                                                              \
            _rxExecCtxGlobal.exitCode = FALSE;                                                                         \
        }                                                                                                              \
                                                                                                                       \
        if ((_pipeline)->embeddedPacketState > rxPKST_UNUSED)                                                          \
        {                                                                                                              \
            (_pipeline)->embeddedPacketState = rxPKST_INUSE;                                                           \
            _rxPacketDestroy((_pipeline)->embeddedPacket);                                                             \
        }                                                                                                              \
    } while (0)

RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset)
{
    RxPipelineNode *node;

    if (heapReset)
    {
        if (_rxHeapGlobal->dirty)
        {
            _rxHeapReset(_rxHeapGlobal);
        }
    }

    _rxExecCtxGlobal.pipeline = pipeline;
    _rxExecCtxGlobal.exitCode = TRUE;
    _rxExecCtxGlobal.params.dataParam = data;
    _rxExecCtxGlobal.params.heap = _rxHeapGlobal;

    pipeline->embeddedPacketState = rxPKST_PACKETLESS;

    node = pipeline->nodes;

    rxPipelineRunFirstNode(pipeline, node);

    _rxExecCtxGlobal.pipeline = NULL;
    _rxExecCtxGlobal.params.dataParam = NULL;
    _rxExecCtxGlobal.params.heap = NULL;

    if (!_rxExecCtxGlobal.exitCode)
    {
        return NULL;
    }

    return pipeline;
}
