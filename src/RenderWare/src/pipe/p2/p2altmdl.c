#include <rwcore.h>

#include "p2nodetypes.h"

/* The PS2 build of RenderWare's p2altmdl.c: the embedded packet's moves between pipelines and nodes (0x36a848-0x36af84,
   between bapipe.c's and p2core.c's code, as the SDK's file order has it). */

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

/* A cluster's release and reset as statement macros (names invented): the game's loop has the nops gcc leaves where
   a do-while (0) starts on an unaligned address (0x36ad34, 0x36ad54), which plain statements don't give */
#define rxClusterResetMacro(_cl)                                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        /* flags and stride cleared as one word */                                                                     \
        *(RwUInt32 *)&(_cl)->flags = 0;                                                                                \
        (_cl)->data = NULL;                                                                                            \
        (_cl)->numAlloced = 0;                                                                                         \
        (_cl)->numUsed = 0;                                                                                            \
        (_cl)->clusterRef = NULL;                                                                                      \
    }                                                                                                                  \
    MACRO_STOP

#define rxClusterDestroyMacro(_cl)                                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if ((_cl)->clusterRef != NULL)                                                                                 \
        {                                                                                                              \
            if ((_cl)->data != NULL && !((_cl)->flags & rxCLFLAGS_EXTERNAL))                                           \
            {                                                                                                          \
                RxHeapFree(_rxHeapGlobal, (_cl)->data);                                                                \
            }                                                                                                          \
            rxClusterResetMacro(_cl);                                                                                  \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* Moves the clusters the next pipeline needs from the old packet into its own (the search loop tests the old packet's
   cluster count, which gcc reads once per requirement, 0x36a8a4) */
static void rxPacketCrossPipelineAlignClusters(RxPacket *packet, RxPipeline *toPipeline, RxPacket *oldPacket)
{
    RwUInt32 i, j;

    for (i = 0; i < toPipeline->numInputRequirements; i++)
    {
        RxPipelineRequiresCluster *reqdCluster = &toPipeline->inputRequirements[i];

        for (j = 0; j < oldPacket->numClusters; j++)
        {
            if (oldPacket->clusters[j].clusterRef != NULL &&
                oldPacket->clusters[j].clusterRef->clusterRef == reqdCluster->clusterDef)
            {
                break;
            }
        }

        if (j != oldPacket->numClusters && oldPacket->clusters[j].data != NULL)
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

/* The Android reference's DWARF puts the body at p2altmdl.cpp:212:5, with a result local outside it and no
   cluster-pointer local inside: evidence for one statement macro (name invented here). The PS2 code agrees: its loop note
   keeps the output lookup after the frame saves (0x0036AA20), and the extra loop depth makes gcc save the packet
   around RxHeapFree in a caller-save slot (0x0036AAF4), instead of spilling it for the whole function. */
#define rxEmbeddedPacketBetweenNodesMacro(_result, _pipeline, _nodeFrom, _whichOutput)                                \
    MACRO_START                                                                                                       \
    {                                                                                                                 \
        RwUInt32 outputIndex = (_nodeFrom)->outputs[(_whichOutput)];                                                  \
                                                                                                                      \
        if (outputIndex != (RwUInt32)-1)                                                                              \
        {                                                                                                             \
            RxPipelineNode *nodeTo = &(_pipeline)->nodes[outputIndex];                                                \
                                                                                                                      \
            if ((_pipeline)->embeddedPacketState > rxPKST_UNUSED)                                                     \
            {                                                                                                         \
                RxPacket *packet = (_pipeline)->embeddedPacket;                                                       \
                RwUInt32 outputMask = 1 << (_whichOutput);                                                            \
                                                                                                                      \
                /* slotsContinue[0] combines every slot's mask; slot n uses slotsContinue[n + 1]. */                  \
                if (!(packet->slotsContinue[0] & outputMask))                                                         \
                {                                                                                                     \
                    RwUInt32 n = packet->numClusters;                                                                 \
                                                                                                                      \
                    do                                                                                                \
                    {                                                                                                 \
                        if (!(packet->slotsContinue[n] & outputMask))                                                 \
                        {                                                                                             \
                            rxClusterDestroyMacro(&packet->clusters[n - 1]);                                          \
                        }                                                                                             \
                    } while (--n);                                                                                    \
                }                                                                                                     \
                                                                                                                      \
                packet->inputToClusterSlot = nodeTo->inputToClusterSlot;                                              \
                packet->slotsContinue = nodeTo->slotsContinue;                                                        \
                packet->slotClusterRefs = nodeTo->slotClusterRefs;                                                    \
                                                                                                                      \
                (_pipeline)->embeddedPacketState = rxPKST_PENDING;                                                    \
            }                                                                                                         \
                                                                                                                      \
            (_result) = nodeTo;                                                                                       \
        }                                                                                                             \
                                                                                                                      \
        else                                                                                                          \
        {                                                                                                             \
            (_result) = NULL;                                                                                         \
        }                                                                                                             \
    }                                                                                                                 \
    MACRO_STOP

RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline, RxPipelineNode *nodeFrom, RwUInt32 whichOutput)
{
    RxPipelineNode *result;
    rxEmbeddedPacketBetweenNodesMacro(result, pipeline, nodeFrom, whichOutput);
    return result;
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
        rxClusterDestroyMacro(cl);
        cl++;
    } while (--n);

    packet->flags = 0;
}
