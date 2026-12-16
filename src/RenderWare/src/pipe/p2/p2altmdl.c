#include <rwcore.h>

#include "p2nodetypes.h"

/* The PS2 build of RenderWare's p2altmdl.c: the embedded packet's moves between pipelines and nodes (0x36a848-0x36af84,
   between bapipe.c's and p2core.c's code, as the SDK's file order has it). Drafts, none matched yet: the bodies are the
   PC version's. _rxPacketDestroy is closest (its unrolled loop has the original's shape, but the original leaves a nop
   after the cluster's first cleared word, 0x36ad3c, and allocates other registers) */

enum
{
    rxCLFLAGS_NULL = 0x00,
    rxCLFLAGS_CLUSTERVALID = 0x01,
    rxCLFLAGS_EXTERNAL = 0x02,
    rxCLFLAGS_EXTERNALMODIFIABLE = 0x04 | rxCLFLAGS_EXTERNAL,
    rxCLFLAGS_MODIFIED = 0x08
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

typedef struct RxHeap RxHeap;

/* in p2core.c */
extern RxHeap *_rxHeapGlobal;

/* in p2heap.c */
extern void RxHeapFree(RxHeap *heap, void *block);

void _rxPacketDestroy(RxPacket *packet);

/* Moves the clusters the next pipeline needs from the old packet into its own, the cluster count read once per
   requirement */
static void rxPacketCrossPipelineAlignClusters(RxPacket *packet, RxPipeline *toPipeline, RxPacket *oldPacket)
{
    RwUInt32 i, j;

    for (i = 0; i < toPipeline->numInputRequirements; i++)
    {
        RxPipelineRequiresCluster *reqdCluster = &toPipeline->inputRequirements[i];
        RwUInt32 numClusters = oldPacket->numClusters;

        for (j = 0; j < numClusters; j++)
        {
            if (oldPacket->clusters[j].clusterRef != NULL &&
                oldPacket->clusters[j].clusterRef->clusterRef == reqdCluster->clusterDef)
            {
                break;
            }
        }

        if (j != numClusters && oldPacket->clusters[j].data != NULL)
        {
            packet->clusters[reqdCluster->slotIndex] = oldPacket->clusters[j];
            packet->clusters[reqdCluster->slotIndex].clusterRef =
                toPipeline->nodes[0].slotClusterRefs[reqdCluster->slotIndex];

            oldPacket->clusters[j].data = NULL;
        }
    }
}

void _rxEmbeddedPacketBetweenPipelines(RxPipeline *fromPipeline, RxPipeline *toPipeline)
{
    if (fromPipeline->embeddedPacketState > rxPKST_UNUSED)
    {
        RxPacket *oldPacket = fromPipeline->embeddedPacket;
        RxPacket *newPacket = toPipeline->embeddedPacket;

        rxPacketCrossPipelineAlignClusters(newPacket, toPipeline, oldPacket);

        _rxPacketDestroy(oldPacket);

        newPacket->slotClusterRefs = toPipeline->nodes[0].slotClusterRefs;
        newPacket->inputToClusterSlot = toPipeline->nodes[0].inputToClusterSlot;
        newPacket->slotsContinue = toPipeline->nodes[0].slotsContinue;

        toPipeline->embeddedPacketState = rxPKST_PENDING;
    }
}

RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline, RxPipelineNode *nodeFrom, RwUInt32 whichOutput)
{
    RwUInt32 outputIndex = nodeFrom->outputs[whichOutput];

    if (outputIndex != (RwUInt32)-1)
    {
        RxPipelineNode *nodeTo = &pipeline->nodes[outputIndex];

        if (pipeline->embeddedPacketState > rxPKST_UNUSED)
        {
            RxPacket *packet = pipeline->embeddedPacket;
            RwUInt32 outputMask = 1 << whichOutput;

            /* slotsContinue[0] is every slot's mask ANDed (p2dep), slot n's mask is slotsContinue[n + 1]: unless this
               output carries every cluster on, reset the ones it doesn't */
            if (!(packet->slotsContinue[0] & outputMask))
            {
                RwUInt32 n = packet->numClusters;

                do
                {
                    if (!(packet->slotsContinue[n] & outputMask))
                    {
                        RxCluster *cl = &packet->clusters[n - 1];

                        if (cl->clusterRef != NULL)
                        {
                            if (cl->data != NULL && !(cl->flags & rxCLFLAGS_EXTERNAL))
                            {
                                RxHeapFree(_rxHeapGlobal, cl->data);
                            }
                            /* flags and stride cleared as one word */
                            *(RwUInt32 *)&cl->flags = 0;
                            cl->data = NULL;
                            cl->numAlloced = 0;
                            cl->numUsed = 0;
                            cl->clusterRef = NULL;
                        }
                    }
                } while (--n);
            }

            packet->inputToClusterSlot = nodeTo->inputToClusterSlot;
            packet->slotsContinue = nodeTo->slotsContinue;
            packet->slotClusterRefs = nodeTo->slotClusterRefs;

            pipeline->embeddedPacketState = rxPKST_PENDING;
        }

        return nodeTo;
    }

    return NULL;
}

void _rxPacketDestroy(RxPacket *packet)
{
    RxPipeline *pipeline;
    RwUInt32 n;
    RxCluster *cl;

    pipeline = packet->pipeline;
    pipeline->embeddedPacketState = rxPKST_UNUSED;

    n = packet->numClusters;
    cl = &packet->clusters[0];
    do
    {
        if (cl->clusterRef != NULL)
        {
            if (cl->data != NULL && !(cl->flags & rxCLFLAGS_EXTERNAL))
            {
                RxHeapFree(_rxHeapGlobal, cl->data);
            }
            /* flags and stride cleared as one word */
            *(RwUInt32 *)&cl->flags = 0;
            cl->data = NULL;
            cl->numAlloced = 0;
            cl->numUsed = 0;
            cl->clusterRef = NULL;
        }
        cl++;
    } while (--n);

    packet->flags = 0;
}
