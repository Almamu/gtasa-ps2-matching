#include <rwcore.h>

#include <stdarg.h>
#include <string.h>

#include "../../plcore/baerr.h"
#include "p2nodetypes.h"
#include "pipelineglobals.h"

/* The PS2 build of RenderWare's p2define.c: pipeline locking, editing and unlocking */

enum
{
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    rwID_PIPEMODULE = 0x409,
    rwID_COREPLUGIN = 1
};
#define E_RW_NOMEM 0x80000013u
#define E_RW_NULLP 0x80000016u

/* RenderWare's rx error codes */
enum
{
    E_RX_CYCLICPIPELINE = 0x1C,
    E_RX_FRAGMENTEDPIPELINE = 0x22,
    E_RX_INVALIDENTRYPOINT = 0x24,
    E_RX_NODETOOMANYCLUSTERSOFINTEREST = 0x28,
    E_RX_NODETOOMANYOUTPUTS = 0x29,
    E_RX_PIPELINETOOMANYNODES = 0x2A,
    E_RX_UNLOCKEDPIPE = 0x34
};
extern RwInt32 _rwerror(RwInt32 error, ...);
extern RwError *RwErrorSet(RwError *error);

#define RXNODEMAXCLUSTERSOFINTEREST 32
#define RXNODEMAXOUTPUTS 32

#define rxSTALACUNIT sizeof(void *)
#define rxSTALACMASK (rxSTALACUNIT - 1)
#define rxP2ALIGN(_size) (((_size) + rxSTALACMASK) & ~rxSTALACMASK)

typedef RxPipeline RxLockedPipe;

typedef enum RxClusterValid
{
    rxCLVALID_NOCHANGE = 0,
    rxCLVALID_VALID = 1,
    rxCLVALID_INVALID = 2,
    rxCLUSTERVALIDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
} RxClusterValid;


struct RxOutputSpec
{
    RwChar *name;
    RxClusterValid *outputClusters;
    RxClusterValid allOtherClusters;
};

struct RxClusterDefinition
{
    RwChar *name;
    RwUInt32 defaultStride;
    RwUInt32 defaultAttributes;
    const RwChar *attributeSet;
};

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

typedef struct RxPipelineRequiresCluster
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq rqdOrOpt;
    RwUInt32 slotIndex;
} RxPipelineRequiresCluster;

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

typedef struct rxReq rxReq;

struct RxPipelineNodeTopSortData
{
    RwUInt32 numIns;
    RwUInt32 numInsVisited;
    rxReq *req;
};

/* the dependency chase's (p2dep.c), for its block's size */
struct rxReq
{
    RwUInt32 numused;
    RwUInt32 numalloced;
    RwUInt32 unavailslots;
    void *reqentries;
    RxPipelineNode *node;
};

typedef struct RwReqEntry
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq required;
    RwUInt32 inputs;
    void *st;
    void *next;
    rxReq *req;
    RwUInt32 outbf;
    RwUInt32 assignedslot;
    RxPipelineNode *originatingNode;
} RwReqEntry;

typedef struct RwScopeTrace
{
    RwReqEntry *head;
    void *continuation;
    void *next;
    void *parent;
} RwScopeTrace;

typedef struct P2MemoryLimits P2MemoryLimits;

struct P2MemoryLimits
{
    RwUInt8 *StalacTiteBase;
    RwUInt8 *StalacMiteBase;
};

typedef struct tagTopSortData TopSortData;

struct tagTopSortData
{
    RxPipeline *pipeline;
    RwUInt32 nodesArraySlot;
};

/* In .sdata, so initialised (both members zero) */
static P2MemoryLimits gMemoryLimits = { NULL, NULL };

extern RxPipeline *RxPipelineCreate(void);
extern void RxPipelineDestroy(RxPipeline *pipeline);
extern RxPipelineNode *PipelineNodeDestroy(RxPipelineNode *node, RxPipeline *pipeline);
extern RwUInt32 _rxChaseDependencies(RxPipeline *pipeline);

RxPipeline *RxPipelineLock(RxPipeline *pipeline);
RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);
RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...);
RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline);
void *StalacTiteAlloc(RwUInt32 size);
void *StalacMiteAlloc(RwUInt32 size);
RwUInt32 *RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname);
RwUInt32 *RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex);
RxPipelineNode *RxPipelineNodeFindInput(RxPipelineNode *node);
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add);
RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef);
RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef,
                                         RxClusterDefinition *newClusterDef);
void *RxPipelineNodeGetInitData(RxPipelineNode *node);
void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size);
RxPipeline *RxPipelineClone(RxPipeline *pipeline);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start,
                                         RwInt32 *nodeIndex);
RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex);
RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node);
RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in);
RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline);
RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);
RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);

void *StalacTiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacTiteBase -= size;

    if (gMemoryLimits.StalacTiteBase < gMemoryLimits.StalacMiteBase)
    {
        gMemoryLimits.StalacTiteBase += size;

        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacTiteBase;
}

void *StalacMiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacMiteBase += size;

    if (gMemoryLimits.StalacMiteBase > gMemoryLimits.StalacTiteBase)
    {
        gMemoryLimits.StalacMiteBase -= size;

        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacMiteBase - size;
}

RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline)
{
    RxClusterDefinition *newAddress, *lastAddress;
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j;

    numUniqueClusters = 0;
    newAddress = NULL;

    for (;;)
    {
        lastAddress = newAddress;
        newAddress = (RxClusterDefinition *)0xFFFFFFFF;

        for (i = 0; i < pipeline->numNodes; i++)
        {
            RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;

            for (j = 0; j < nodeDef->io.numClustersOfInterest; j++)
            {
                RxClusterDefinition *address = nodeDef->io.clustersOfInterest[j].clusterDef;

                if (address > lastAddress && address < newAddress)
                {
                    newAddress = address;
                }
            }
        }

        if (newAddress == (RxClusterDefinition *)0xFFFFFFFF)
        {
            break;
        }

        numUniqueClusters++;
    }

    return numUniqueClusters;
}

static RwBool ReallocAndFixupSuperBlock(RxPipeline *pipeline, RwUInt32 newSize)
{
    void *oldBlock, *newBlock;
    RwUInt32 i;

    oldBlock = pipeline->superBlock;
    newBlock = RwRealloc(oldBlock, newSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);
    if (newBlock != NULL)
    {
        const RwUInt32 numNodes = pipeline->numNodes;
        RwInt32 diff;

        diff = (RwUInt8 *)newBlock - (RwUInt8 *)oldBlock;

        pipeline->superBlock = newBlock;
        pipeline->superBlockSize = newSize;

        pipeline->nodes = (RxPipelineNode *)newBlock;
        if (pipeline->embeddedPacket != NULL)
            pipeline->embeddedPacket = (RxPacket *)((RwUInt8 *)pipeline->embeddedPacket + diff);
        if (pipeline->inputRequirements != NULL)
            pipeline->inputRequirements = (RxPipelineRequiresCluster *)((RwUInt8 *)pipeline->inputRequirements + diff);

        for (i = 0; i < numNodes; i++)
        {
            if (pipeline->nodes[i].outputs != NULL)
                pipeline->nodes[i].outputs = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].outputs + diff);
            if (pipeline->nodes[i].slotClusterRefs != NULL)
                pipeline->nodes[i].slotClusterRefs =
                    (RxPipelineCluster **)((RwUInt8 *)pipeline->nodes[i].slotClusterRefs + diff);
            if (pipeline->nodes[i].slotsContinue != NULL)
                pipeline->nodes[i].slotsContinue = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].slotsContinue + diff);
            if (pipeline->nodes[i].privateData != NULL)
                pipeline->nodes[i].privateData = (void *)((RwUInt8 *)pipeline->nodes[i].privateData + diff);
            if (pipeline->nodes[i].inputToClusterSlot != NULL)
                pipeline->nodes[i].inputToClusterSlot =
                    (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].inputToClusterSlot + diff);
            if (pipeline->nodes[i].topSortData != NULL)
                pipeline->nodes[i].topSortData =
                    (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->nodes[i].topSortData + diff);
        }
    }
    else
    {
        RWERRORCORE((E_RW_NOMEM, newSize));
        return FALSE;
    }

    return TRUE;
}

static RwBool LockPipelineExpandData(RxPipeline *dstPipe, RxPipeline *srcPipe)
{
    RwInt32 i;
    RwUInt32 *outputs;
    RxPipelineNodeTopSortData *topSortArray;

    if (dstPipe != srcPipe)
    {
        for (i = srcPipe->numNodes - 1; i >= 0; i--)
        {
            memcpy(&dstPipe->nodes[i], &srcPipe->nodes[i], sizeof(RxPipelineNode));

            dstPipe->nodes[i].slotClusterRefs = NULL;
            dstPipe->nodes[i].slotsContinue = NULL;
            dstPipe->nodes[i].privateData = NULL;
            dstPipe->nodes[i].inputToClusterSlot = NULL;

            if (dstPipe->nodes[i].initializationDataSize > 0)
            {
                dstPipe->nodes[i].initializationData =
                    RwMalloc(dstPipe->nodes[i].initializationDataSize, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
                if (dstPipe->nodes[i].initializationData == NULL)
                {
                    RWERRORCORE((E_RW_NOMEM, dstPipe->nodes[i].initializationDataSize));
                    return FALSE;
                }

                memcpy(dstPipe->nodes[i].initializationData, srcPipe->nodes[i].initializationData,
                       dstPipe->nodes[i].initializationDataSize);
            }
        }

        dstPipe->numNodes = srcPipe->numNodes;
    }

    outputs = (RwUInt32 *)&dstPipe->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];

    for (i = srcPipe->numNodes - 1; i >= 0; i--)
    {
        dstPipe->nodes[i].outputs = &outputs[i * RXNODEMAXOUTPUTS];
        if (srcPipe->nodes[i].outputs != NULL)
        {
            memcpy(dstPipe->nodes[i].outputs, srcPipe->nodes[i].outputs, RXNODEMAXOUTPUTS * sizeof(RwUInt32));
        }
    }

    topSortArray = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];

    for (i = 0; (RwUInt32)i < srcPipe->numNodes; i++)
    {
        topSortArray[i].numIns = 0;
        topSortArray[i].numInsVisited = 0;
        topSortArray[i].req = NULL;
        dstPipe->nodes[i].topSortData = &topSortArray[i];
    }

    return TRUE;
}

static RwUInt32 CalcNodesOutputsCompactedMemSize(RxPipeline *pipeline)
{
    RwUInt32 i, size;

    size = pipeline->numNodes * sizeof(RxPipelineNode);
    for (i = 0; i < pipeline->numNodes; i++)
    {
        /* original bug: every pass adds the first node's output count, not node i's */
        size += pipeline->nodes->numOutputs * sizeof(RwUInt32);
    }

    return size;
}

static RwUInt32 CalcUnlockPersistentMemSize(RxPipeline *pipeline, RwUInt32 numClusters)
{
    RwUInt32 i;
    RwUInt32 blockSize;

    blockSize = 0;

    blockSize += numClusters * sizeof(RxPipelineCluster);

    blockSize += numClusters * sizeof(RxPipelineRequiresCluster);

    blockSize += pipeline->numNodes * numClusters * sizeof(RxPipelineCluster *);

    blockSize += pipeline->numNodes * (numClusters + 1) * sizeof(RwUInt32);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (pipeline->nodes[i].nodeDef->pipelineNodePrivateDataSize)
        {
            blockSize += pipeline->nodes[i].nodeDef->pipelineNodePrivateDataSize;
        }

        blockSize += pipeline->nodes[i].nodeDef->io.numClustersOfInterest * sizeof(RwUInt32);
    }

    blockSize += sizeof(RxPacket) + (numClusters - 1) * sizeof(RxCluster);

    return blockSize;
}

/* The size loop takes each output's address once (0x36c5c8 adds the offset to the outputs, addu v0,v0,s4) */
RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result = NULL;
    RxNodeDefinition *source;
    RwUInt32 destnumcli, size, i;
    RwUInt8 *block;

    source = node->nodeDef;

    destnumcli = source->io.numClustersOfInterest + ((cluster2add != NULL) ? 1 : 0);

    size = (RwUInt32)(sizeof(RxNodeDefinition) + rxP2ALIGN(strlen(source->name) + 1) +
                      rxP2ALIGN(destnumcli * sizeof(RxClusterRef)));

    size += (rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq)) +
             rxP2ALIGN(source->io.numOutputs * sizeof(RxOutputSpec)));

    for (i = 0; i < source->io.numOutputs; i++)
    {
        const RxOutputSpec *output = &source->io.outputs[i];

        size += rxP2ALIGN(strlen(output->name) + 1);
        size += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
    }

    block = (RwUInt8 *)RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

    if (block != NULL)
    {
        result = (RxNodeDefinition *)block;
        block += sizeof(RxNodeDefinition);

        result->name = (RwChar *)block;
        block += rxP2ALIGN(strlen(source->name) + 1);
        strcpy(result->name, source->name);

        result->nodeMethods = source->nodeMethods;

        result->io.numClustersOfInterest = destnumcli;
        result->io.clustersOfInterest = (RxClusterRef *)block;
        block += rxP2ALIGN(destnumcli * sizeof(RxClusterRef));

        for (i = 0; i < source->io.numClustersOfInterest; i++)
        {
            result->io.clustersOfInterest[i].forcePresent = source->io.clustersOfInterest[i].forcePresent;
            result->io.clustersOfInterest[i].clusterDef = source->io.clustersOfInterest[i].clusterDef;
            result->io.clustersOfInterest[i].reserved = source->io.clustersOfInterest[i].reserved;
        }

        if (cluster2add != NULL)
        {
            result->io.clustersOfInterest[i].forcePresent = rxCLALLOWABSENT;

            result->io.clustersOfInterest[i].clusterDef = cluster2add;

            result->io.clustersOfInterest[i].reserved = 0;
        }

        result->io.inputRequirements = (RxClusterValidityReq *)block;
        block += rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq));
        memcpy(result->io.inputRequirements, source->io.inputRequirements,
               source->io.numClustersOfInterest * sizeof(RxClusterValidityReq));

        if (cluster2add != NULL)
        {
            result->io.inputRequirements[destnumcli - 1] = rxCLREQ_DONTWANT;
        }

        result->io.numOutputs = source->io.numOutputs;
        result->io.outputs = (RxOutputSpec *)block;
        block += rxP2ALIGN(source->io.numOutputs * sizeof(RxOutputSpec));

        for (i = 0; i < source->io.numOutputs; i++)
        {
            result->io.outputs[i].name = (RwChar *)block;
            block += rxP2ALIGN(strlen(source->io.outputs[i].name) + 1);
            strcpy(result->io.outputs[i].name, source->io.outputs[i].name);

            result->io.outputs[i].outputClusters = (RxClusterValid *)block;
            block += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
            memcpy(result->io.outputs[i].outputClusters, source->io.outputs[i].outputClusters,
                   source->io.numClustersOfInterest * sizeof(RxClusterValid));

            if (cluster2add != NULL)
            {
                result->io.outputs[i].outputClusters[destnumcli - 1] = source->io.outputs[i].allOtherClusters;
            }

            result->io.outputs[i].allOtherClusters = source->io.outputs[i].allOtherClusters;
        }

        result->pipelineNodePrivateDataSize = source->pipelineNodePrivateDataSize;
        result->editable = rxNODEDEFEDITABLE;

        result->InputPipesCnt = 0;

        if (source->InputPipesCnt == 0 && source->editable)
        {
            RwFree(source);
        }

        node->nodeDef = result;
    }
    else
    {
        RWERRORCORE((E_RW_NOMEM, size));
    }

    return result;
}

/* PC's p2define.c form: the outputs built in two steps (the game's registers for their arithmetic,
   0x0036C9D8-0x0036CA0C), and `outputs` set again for the top sort data's address, as PipelineNodeDestroy does: the
   loop's pointer then gets a register of its own ($v1, the -1 in $a0, 0x0036CA14) and the sort data's address the
   game's order (0x0036CA44-0x0036CA74) */
static RwBool _NodeCreate(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodespec)
{
    RxPipelineNodeTopSortData *topSortData;
    RwUInt32 *outputs;
    RwBool result = TRUE;
    RwUInt32 n;

    n = nodespec->io.numOutputs;

    memset(node, 0, sizeof(RxPipelineNode));

    if (n > RXNODEMAXOUTPUTS)
    {
        RWERRORCORE((E_RX_NODETOOMANYOUTPUTS));
        result = FALSE;
    }

    if (nodespec->io.numClustersOfInterest > RXNODEMAXCLUSTERSOFINTEREST)
    {
        RWERRORCORE((E_RX_NODETOOMANYCLUSTERSOFINTEREST));
        result = FALSE;
    }

    /* original bug: tests the new node's output count against the node limit, not pipeline->numNodes */
    if (n >= RXPIPELINEGLOBAL(maxNodesPerPipe))
    {
        RWERRORCORE((E_RX_PIPELINETOOMANYNODES));
        result = FALSE;
    }

    if (result)
    {
        outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
        outputs += pipeline->numNodes * RXNODEMAXOUTPUTS;

        node->outputs = outputs;
        node->numOutputs = n;

        for (n = 0; n < node->numOutputs; n++)
        {
            *outputs++ = (RwUInt32)-1;
        }

        outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
        topSortData = (RxPipelineNodeTopSortData *)(outputs + RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS);
        topSortData += pipeline->numNodes;

        topSortData->numIns = 0;
        topSortData->numInsVisited = 0;
        topSortData->req = NULL;

        node->topSortData = topSortData;
        node->initializationData = NULL;
        node->initializationDataSize = 0;

        node->nodeDef = nodespec;

        pipeline->numNodes++;
    }

    return result;
}

static void PipelineTallyInputs(RxPipeline *pipeline)
{
    RxPipelineNode *nodes;
    RwUInt32 i;

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            nodes->topSortData->numInsVisited = 0;

            nodes->topSortData->numIns = 0;
        }
        nodes++;
    }

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            if (nodes->numOutputs != 0)
            {
                int j;
                /* TODO(#1483): read as signed: the original compares with -1 from an addiu (0x36cf34) */
                RwInt32 *outputs = (RwInt32 *)nodes->outputs;

                j = nodes->numOutputs;
                do
                {
                    if (*outputs != -1)
                    {
                        pipeline->nodes[*outputs].topSortData->numIns++;
                    }
                    outputs++;
                } while (--j);
            }
        }
        nodes++;
    }
}

static void PipelineTopSort(TopSortData *data, RwUInt32 nodeIndex)
{
    RxPipelineNode *curNode;
    RwUInt32 i, j;

    i = data->nodesArraySlot;
    j = nodeIndex;

    if (i != j)
    {
        RwUInt32 tmpOutput;
        RwUInt32 *outputsI, *outputsJ;
        RxPipelineNodeTopSortData tempTopSortData;
        RxPipelineNodeTopSortData *topSortDataI, *topSortDataJ;
        RxPipelineNode tmpNode;
        RwUInt32 k, l;

        outputsI = data->pipeline->nodes[i].outputs;
        outputsJ = data->pipeline->nodes[j].outputs;
        for (k = 0; k < RXNODEMAXOUTPUTS; k++)
        {
            tmpOutput = outputsI[k];
            outputsI[k] = outputsJ[k];
            outputsJ[k] = tmpOutput;
        }

        data->pipeline->nodes[i].outputs = outputsJ;
        data->pipeline->nodes[j].outputs = outputsI;

        topSortDataI = data->pipeline->nodes[i].topSortData;
        topSortDataJ = data->pipeline->nodes[j].topSortData;
        tempTopSortData = *topSortDataI;
        *topSortDataI = *topSortDataJ;
        *topSortDataJ = tempTopSortData;

        data->pipeline->nodes[i].topSortData = topSortDataJ;
        data->pipeline->nodes[j].topSortData = topSortDataI;

        tmpNode = data->pipeline->nodes[i];
        data->pipeline->nodes[i] = data->pipeline->nodes[j];
        data->pipeline->nodes[j] = tmpNode;

        for (k = 0; k < data->pipeline->numNodes; k++)
        {
            RxPipelineNode *node = &data->pipeline->nodes[k];

            for (l = 0; l < node->numOutputs; l++)
            {
                if (node->outputs[l] == i)
                {
                    node->outputs[l] = j;
                }
                else if (node->outputs[l] == j)
                {
                    node->outputs[l] = i;
                }
            }
        }
    }

    curNode = &data->pipeline->nodes[data->nodesArraySlot];
    data->nodesArraySlot++;

    if (curNode->numOutputs != 0)
    {
        for (i = 0; i < curNode->numOutputs; i++)
        {
            RwUInt32 outIndex = curNode->outputs[i];

            if (outIndex != (RwUInt32)-1)
            {
                RxPipelineNode *outNode = &data->pipeline->nodes[outIndex];

                outNode->topSortData->numInsVisited++;
                if (outNode->topSortData->numIns == outNode->topSortData->numInsVisited)
                {
                    PipelineTopSort(data, outIndex);
                }
            }
        }
    }
}

static RwUInt32 PipelineNode2Index(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwUInt32 nodeIndex = (RwUInt32)(node - pipeline->nodes);

    if (&pipeline->nodes[nodeIndex] == node && nodeIndex < pipeline->numNodes)
    {
        return nodeIndex;
    }

    return (RwUInt32)-1;
}

static RxPipeline *PipelineUnlockTopSort(RxPipeline *pipeline)
{
    RwUInt32 i;
    TopSortData data;

    data.pipeline = pipeline;
    data.nodesArraySlot = 0;

    PipelineTallyInputs(pipeline);

    if (pipeline->nodes[pipeline->entryPoint].topSortData->numIns != 0)
    {
        RWERRORCORE((E_RX_INVALIDENTRYPOINT));
        return NULL;
    }

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (i != pipeline->entryPoint && pipeline->nodes[i].topSortData->numIns == 0)
        {
            RWERRORCORE((E_RX_FRAGMENTEDPIPELINE));
            return NULL;
        }
    }

    PipelineTopSort(&data, pipeline->entryPoint);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (pipeline->nodes[i].topSortData->numIns != pipeline->nodes[i].topSortData->numInsVisited)
        {
            RWERRORCORE((E_RX_CYCLICPIPELINE));
            return NULL;
        }
    }

    pipeline->entryPoint = 0;

    return pipeline;
}

static inline RwUInt32 IoSpecSearchForCluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;
    RwUInt32 result = (RwUInt32)-1;

    for (i = 0; i < iospec->numClustersOfInterest; i++)
    {
        if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
        {
            result = i;
            break;
        }
    }

    return result;
}

RwUInt32 *RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex)
{
    if (node != NULL && node->nodeDef != NULL && outputindex < node->numOutputs)
    {
        return &node->outputs[outputindex];
    }

    return NULL;
}

RxPipelineNode *RxPipelineNodeFindInput(RxPipelineNode *node)
{
    if (node != NULL && node->nodeDef != NULL)
    {
        return node;
    }

    return NULL;
}

void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size)
{
    if (node->initializationData != NULL)
    {
        RwFree(node->initializationData);
        node->initializationData = NULL;
        node->initializationDataSize = 0;
    }

    node->initializationData = RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
    if (node->initializationData == NULL)
    {
        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    node->initializationDataSize = size;

    return node->initializationData;
}

void *RxPipelineNodeGetInitData(RxPipelineNode *node)
{
    return node->initializationData;
}

RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result = NULL;

    if (node != NULL)
    {
        /* Clone unless the cluster is already one of the node's: the search gives the not-found index, (RwUInt32)-1, whose
           complement is zero. The original tests that complement (a nor, 0x0036EF34); written as == (RwUInt32)-1, gcc
           loads the -1 and branches on the two registers instead. TODO(#1412) */
        if (cluster2add == NULL || !~IoSpecSearchForCluster(&node->nodeDef->io, cluster2add))
        {
            result = _NodeClone(node, cluster2add);
        }
    }

    return result;
}

RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && clusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RxNodeDefinition *nodespec;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
            {
                return NULL;
            }
        }

        nodespec = _NodeClone(node, clusterDef);

        if (nodespec == NULL)
        {
            return NULL;
        }

        nodespec->io.inputRequirements[nodespec->io.numClustersOfInterest - 1] = rxCLREQ_OPTIONAL;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef,
                                         RxClusterDefinition *newClusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && oldClusterDef != NULL &&
        newClusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == oldClusterDef)
            {
                break;
            }
        }

        if (i != iospec->numClustersOfInterest)
        {
            RxNodeDefinition *nodespec = _NodeClone(node, NULL);

            if (nodespec != NULL)
            {
                nodespec->io.clustersOfInterest[i].clusterDef = newClusterDef;

                return pipeline;
            }
        }
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start,
                                         RwInt32 *nodeIndex)
{
    RwBool searchable = (pipeline != NULL && name != NULL && pipeline->numNodes != 0);

    if (searchable)
    {
        RxPipelineNode *node = pipeline->nodes;
        RwInt32 n = pipeline->numNodes;

        if (start != NULL)
        {
            while (node != start && n > 0)
            {
                node++;
                n--;
            }

            node++;
            n--;
        }

        for (; n > 0; n--)
        {
            if (node->nodeDef != NULL)
            {
                if (!rwstrcmp(node->nodeDef->name, name))
                {
                    if (nodeIndex != NULL)
                    {
                        *nodeIndex = pipeline->numNodes - n;
                    }

                    return node;
                }
            }

            node++;
        }
    }

    if (nodeIndex != NULL)
    {
        *nodeIndex = -1;
    }

    return NULL;
}

RxPipeline *RxPipelineClone(RxPipeline *pipeline)
{
    if (pipeline != NULL && !pipeline->locked)
    {
        RxPipeline *clonePipe;
        RxPipeline *result;

        clonePipe = RxPipelineCreate();

        if (clonePipe != NULL)
        {
            clonePipe->pluginId = pipeline->pluginId;
            clonePipe->pluginData = pipeline->pluginData;

            if (pipeline->numNodes == 0)
            {
                return clonePipe;
            }

            result = RxPipelineLock(clonePipe);

            if (result != NULL)
            {
                if (LockPipelineExpandData(clonePipe, pipeline))
                {
                    result = RxLockedPipeUnlock(clonePipe);

                    if (result != NULL)
                    {
                        return clonePipe;
                    }
                }
            }

            RxPipelineDestroy(clonePipe);
        }
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex)
{
    return (pipeline != NULL && nodeindex < pipeline->numNodes) ? &pipeline->nodes[nodeindex] : NULL;
}

RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwBool deletable = FALSE;

    if (pipeline != NULL && pipeline->locked && node != NULL)
    {
        deletable = (node->nodeDef != NULL);
    }

    if (deletable)
    {
        PipelineNodeDestroy(node, pipeline);
        return pipeline;
    }

    return NULL;
}

RwUInt32 *RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname)
{
    if (node != NULL && node->nodeDef != NULL && outputname != NULL)
    {
        int n;
        int numouts = node->nodeDef->io.numOutputs;
        RxOutputSpec *out;

        for (n = 0, out = node->nodeDef->io.outputs; n < numouts; n++, out++)
        {
            if (!rwstrcmp(out->name, outputname))
            {
                return &node->outputs[n];
            }
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline)
{
    if (pipeline != NULL && pipeline->locked)
    {
        if (pipeline->numNodes != 0)
        {
            RxPipelineNodeTopSortData *newTopSortData;
            RxPipelineNodeTopSortData *topSortData;
            RwUInt32 numUniqueClusters;
            RwUInt32 unlockStartBlockSize;
            RwUInt32 unlockEndBlockSize;
            RwUInt32 topSortBlockSize;
            RwUInt32 depChaseBlockSize;
            RwUInt32 totalOutputs = 0;
            RwUInt32 *newOutputs;
            RwUInt32 *outputs;
            RwBool error = FALSE;
            RwUInt32 doneNodes = 0;
            RwInt32 i;

            if (pipeline->entryPoint >= pipeline->numNodes || pipeline->nodes[pipeline->entryPoint].nodeDef == NULL)
            {
                RWERRORCORE((E_RX_INVALIDENTRYPOINT));
                return NULL;
            }

            numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);

            topSortBlockSize =
                RXPIPELINEGLOBAL(maxNodesPerPipe) *
                (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32) + sizeof(RxPipelineNodeTopSortData));
            depChaseBlockSize = RXPIPELINEGLOBAL(maxNodesPerPipe) * sizeof(RxPipelineNodeTopSortData);

            depChaseBlockSize += CalcNodesOutputsCompactedMemSize(pipeline);
            depChaseBlockSize += pipeline->numNodes * sizeof(rxReq) +
                                 pipeline->numNodes * numUniqueClusters * sizeof(RwReqEntry) +
                                 pipeline->numNodes * numUniqueClusters * sizeof(RwScopeTrace);
            depChaseBlockSize += CalcUnlockPersistentMemSize(pipeline, numUniqueClusters);

            unlockStartBlockSize = topSortBlockSize;
            if (depChaseBlockSize > unlockStartBlockSize)
            {
                unlockStartBlockSize = depChaseBlockSize;
            }

            if (unlockStartBlockSize > pipeline->superBlockSize)
            {
                if (!ReallocAndFixupSuperBlock(pipeline, unlockStartBlockSize))
                {
                    return NULL;
                }
            }

            gMemoryLimits.StalacTiteBase = (RwUInt8 *)pipeline->superBlock + unlockStartBlockSize;
            gMemoryLimits.StalacMiteBase = NULL;

            pipeline = PipelineUnlockTopSort(pipeline);
            if (pipeline == NULL)
            {
                return NULL;
            }

            /* Move the nodes' top-sort data to the end of the block, then pack their outputs right after the nodes */
            outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
            topSortData = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];
            topSortData += pipeline->numNodes - 1;

            newTopSortData = (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->superBlock + unlockStartBlockSize);
            newTopSortData -= 1;

            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                *newTopSortData = *topSortData;

                pipeline->nodes[i].topSortData = newTopSortData;

                topSortData--;
                newTopSortData--;
            }

            newOutputs = (RwUInt32 *)&pipeline->nodes[pipeline->numNodes];
            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                if (0 == pipeline->nodes[i].numOutputs)
                {
                    pipeline->nodes[i].outputs = NULL;
                }
                else
                {
                    memcpy(newOutputs, outputs, pipeline->nodes[i].numOutputs * sizeof(RwUInt32));
                    pipeline->nodes[i].outputs = newOutputs;
                }

                outputs += RXNODEMAXOUTPUTS;
                newOutputs += pipeline->nodes[i].numOutputs;
                totalOutputs += pipeline->nodes[i].numOutputs;
            }

            /* The dependency chase's stalagmites (the data the unlocked pipeline keeps) start at &outputs[totalOutputs],
             * past the old outputs' slots rather than after the packed outputs (newOutputs): the final block keeps the
             * space between unused. Its stalactites (scratch) grow down from below the moved top-sort data. */
            gMemoryLimits.StalacMiteBase = (RwUInt8 *)&outputs[totalOutputs];
            gMemoryLimits.StalacTiteBase = (RwUInt8 *)topSortData;

            if (_rxChaseDependencies(pipeline))
            {
                return NULL;
            }

            unlockEndBlockSize = (RwUInt32)(gMemoryLimits.StalacMiteBase - (RwUInt8 *)pipeline->superBlock);

            if (!ReallocAndFixupSuperBlock(pipeline, unlockEndBlockSize))
            {
                goto failed;
            }

            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                pipeline->nodes[i].topSortData = NULL;
            }

            /* Initialise the nodes, last to first: a definition's nodeInit runs when its first pipeline unlocks
             * (InputPipesCnt counts the unlocked pipelines using it), then the node's pipelineNodeInit. On a failure,
             * doneNodes counts the nodes after this one, which the clean-up below terminates again. */
            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                RxPipelineNode *node = &pipeline->nodes[i];

                if (nodeDef->InputPipesCnt++ == 0)
                {
                    if (NULL != nodeDef->nodeMethods.nodeInit)
                    {
                        if (!nodeDef->nodeMethods.nodeInit(nodeDef))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes - 1 - i;
                            break;
                        }
                    }
                }

                if (nodeDef->nodeMethods.pipelineNodeInit != NULL)
                {
                    if (!nodeDef->nodeMethods.pipelineNodeInit(node))
                    {
                        nodeDef->InputPipesCnt--;
                        if (nodeDef->InputPipesCnt == 0)
                        {
                            if (NULL != nodeDef->nodeMethods.nodeTerm)
                            {
                                nodeDef->nodeMethods.nodeTerm(nodeDef);
                            }
                        }

                        error = TRUE;
                        doneNodes = pipeline->numNodes - 1 - i;
                        break;
                    }
                }
            }

            if (!error)
            {
                for (i = pipeline->numNodes - 1; i >= 0; i--)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeConfig != NULL)
                    {
                        if (!nodeDef->nodeMethods.pipelineNodeConfig(node, pipeline))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes;
                            break;
                        }
                    }
                }
            }

            if (error)
            {
                for (i = pipeline->numNodes - doneNodes; (RwUInt32)i < pipeline->numNodes; i++)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeTerm != NULL)
                    {
                        nodeDef->nodeMethods.pipelineNodeTerm(node);
                    }

                    nodeDef->InputPipesCnt--;
                    if (nodeDef->InputPipesCnt == 0)
                    {
                        if (NULL != nodeDef->nodeMethods.nodeTerm)
                        {
                            nodeDef->nodeMethods.nodeTerm(nodeDef);
                        }
                    }
                }
                goto failed;
            }
        }

        pipeline->locked = FALSE;

        return pipeline;
    }

    if (pipeline == NULL)
    {
        RWERRORCORE((E_RW_NULLP));
    }
    else
    {
        RWERRORCORE((E_RX_UNLOCKEDPIPE));
    }

    return NULL;

failed:
    /* The pipeline stays locked: give its nodes their locked layout back */
    LockPipelineExpandData(pipeline, pipeline);

    return NULL;
}

RxPipeline *RxPipelineLock(RxPipeline *pipeline)
{
    if (!pipeline->locked)
    {
        RwUInt32 lockedBlockSize;

        lockedBlockSize =
            RXPIPELINEGLOBAL(maxNodesPerPipe) *
            (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32) + sizeof(RxPipelineNodeTopSortData));

        if (pipeline->nodes != NULL)
        {
            if (lockedBlockSize > pipeline->superBlockSize)
            {
                if (!ReallocAndFixupSuperBlock(pipeline, lockedBlockSize))
                {
                    return NULL;
                }
            }

            if (!LockPipelineExpandData(pipeline, pipeline))
            {
                return NULL;
            }
        }
        else
        {
            pipeline->superBlock = RwMalloc(lockedBlockSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
            if (pipeline->superBlock == NULL)
            {
                RWERRORCORE((E_RW_NOMEM, lockedBlockSize));
                return NULL;
            }

            pipeline->superBlockSize = lockedBlockSize;

            pipeline->nodes = (RxPipelineNode *)pipeline->superBlock;
        }

        pipeline->locked = TRUE;

        /* Terminate the nodes, undoing RxLockedPipeUnlock's initialisation */
        if (pipeline->nodes != NULL)
        {
            RwUInt32 n;

            for (n = 0; n < pipeline->numNodes; n++)
            {
                RxNodeMethods *nodeMethods = &pipeline->nodes[n].nodeDef->nodeMethods;

                if (nodeMethods->pipelineNodeTerm != NULL)
                {
                    nodeMethods->pipelineNodeTerm(&pipeline->nodes[n]);
                }

                pipeline->nodes[n].nodeDef->InputPipesCnt--;
                if (pipeline->nodes[n].nodeDef->InputPipesCnt == 0)
                {
                    if (nodeMethods->nodeTerm != NULL)
                    {
                        nodeMethods->nodeTerm(pipeline->nodes[n].nodeDef);
                    }
                }

                pipeline->nodes[n].slotClusterRefs = NULL;
            }
        }
    }

    return pipeline;
}

RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...)
{
    if (pipeline != NULL && pipeline->locked)
    {
        va_list va;
        RxNodeDefinition *nodeDef;
        RwUInt32 fragLength;

        va_start(va, nodeDef0);
        fragLength = 0;
        for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
        {
            fragLength++;
        }
        va_end(va);

        if (fragLength != 0)
        {
            RwUInt32 oldnumnodes, n;
            RxPipelineNode *prevnode = NULL;

            oldnumnodes = pipeline->numNodes;

            if (pipeline->numNodes + fragLength > RXPIPELINEGLOBAL(maxNodesPerPipe))
            {
                RWERRORCORE((E_RX_PIPELINETOOMANYNODES));
                return NULL;
            }

            va_start(va, nodeDef0);
            n = 0;
            for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
            {
                RxPipelineNode *node = &pipeline->nodes[oldnumnodes + n];

                if (!_NodeCreate(pipeline, node, nodeDef))
                {
                    break;
                }

                if (prevnode != NULL)
                {
                    if (!RxLockedPipeAddPath(pipeline, RxPipelineNodeFindOutputByIndex(prevnode, 0),
                                             RxPipelineNodeFindInput(node)))
                    {
                        PipelineNodeDestroy(node, pipeline);
                        break;
                    }
                }

                prevnode = node;
                n++;
            }
            va_end(va);

            if (n == fragLength)
            {
                if (firstIndex != NULL)
                {
                    *firstIndex = oldnumnodes;
                }

                return pipeline;
            }
            else
            {
                while (n--)
                {
                    PipelineNodeDestroy(&pipeline->nodes[oldnumnodes + n], pipeline);
                }
            }
        }
    }
    else
    {
        if (pipeline == NULL)
        {
            RWERRORCORE((E_RW_NULLP));
        }
        else
        {
            RWERRORCORE((E_RX_UNLOCKEDPIPE));
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeReplaceNode(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodeDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && nodeDef != NULL)
    {
        RwUInt32 commonOuts, oldIndex, newIndex;
        RxPipelineNode *newNode;
        RwUInt32 i, j;

        newNode = &pipeline->nodes[pipeline->numNodes];
        if (!_NodeCreate(pipeline, newNode, nodeDef))
        {
            return NULL;
        }

        commonOuts = (newNode->numOutputs < node->numOutputs) ? newNode->numOutputs : node->numOutputs;

        if (commonOuts > 0)
        {
            memcpy(newNode->outputs, node->outputs, commonOuts * sizeof(RwUInt32));
        }

        /* original bug: clears the old node's surplus outputs, not newNode's (_NodeCreate already set those to -1) */
        if (commonOuts < newNode->numOutputs)
        {
            memset(&node->outputs[commonOuts], -1, (newNode->numOutputs - commonOuts) * sizeof(RwUInt32));
        }

        newIndex = (RwUInt32)(newNode - pipeline->nodes);
        oldIndex = (RwUInt32)(node - pipeline->nodes);
        for (i = 0; i < pipeline->numNodes; i++)
        {
            for (j = 0; j < pipeline->nodes[i].numOutputs; j++)
            {
                if (pipeline->nodes[i].outputs[j] == oldIndex)
                {
                    pipeline->nodes[i].outputs[j] = newIndex;
                }
            }
        }

        PipelineNodeDestroy(node, pipeline);

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && in != NULL && in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            pipeline->entryPoint = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline)
{
    RxPipelineNode *entryNode = NULL;

    if (pipeline != NULL && pipeline->locked && pipeline->entryPoint != (RwUInt32)-1)
    {
        entryNode = RxPipelineFindNodeByIndex(pipeline, pipeline->entryPoint);
    }

    return entryNode;
}

RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && *out == (RwUInt32)-1 && in != NULL &&
        in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            *out = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && in != NULL && &pipeline->nodes[*out] == in)
    {
        *out = (RwUInt32)-1;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipeline, RxPipelineNode *before, RxPipelineNode *after,
                                      RxNodeDefinition *debugNodeDef)
{
    if (pipeline != NULL && (before != NULL || after != NULL) && debugNodeDef != NULL)
    {
        RxLockedPipe *lpipe;
        RxPipelineNode *debugNode;
        RxClusterDefinition **clusterRefs;
        RwUInt32 i, j, numClustersToRequest;
        RwUInt32 outputNum = (RwUInt32)-1;
        RwUInt32 afterNum = (RwUInt32)-1;
        RwUInt32 debugNum = (RwUInt32)-1;

        if (before == NULL)
        {
            if (after != &pipeline->nodes[0])
            {
                return NULL;
            }
        }
        else
        {
            if (PipelineNode2Index(pipeline, before) == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (after == NULL)
        {
            if (before->numOutputs != 0)
            {
                return NULL;
            }
        }
        else
        {
            afterNum = PipelineNode2Index(pipeline, after);
            if (afterNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (before != NULL && after != NULL)
        {
            for (i = 0; i < before->numOutputs; i++)
            {
                if (before->outputs[i] == afterNum)
                {
                    outputNum = i;
                    i = before->numOutputs;
                }
            }

            if (outputNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        clusterRefs =
            (RxClusterDefinition **)RwMalloc(pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *), rwMEMHINTDUR_FUNCTION | rwID_PIPEMODULE);
        if (clusterRefs == NULL)
        {
            RWERRORCORE((E_RW_NOMEM, pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *)));
            return NULL;
        }

        numClustersToRequest = 0;
        if (before != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (before->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = before->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[j] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        if (after != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (after->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = after->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[j] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        lpipe = RxPipelineLock(pipeline);
        if (lpipe != NULL)
        {
            /* original bug: a failed RxLockedPipeAddFragment leaves lpipe NULL, and it's used regardless */
            lpipe = RxLockedPipeAddFragment(lpipe, &debugNum, debugNodeDef, NULL);

            debugNode = &(lpipe->nodes[debugNum]);

            for (i = 0; i < numClustersToRequest; i++)
            {
                RxPipelineNodeRequestCluster(pipeline, debugNode, clusterRefs[i]);
            }

            if (before != NULL)
            {
                RxLockedPipeDeletePath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), after);
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), debugNode);
            }

            if (after != NULL)
            {
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(debugNode, 0), after);
            }

            pipeline = RxLockedPipeUnlock(lpipe);
            if (pipeline == NULL)
            {
                RxPipelineDestroy(lpipe);
            }

            RwFree(clusterRefs);

            return pipeline;
        }
    }

    return NULL;
}
