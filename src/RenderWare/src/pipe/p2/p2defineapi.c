#include <rwcore.h>

#include "../../plcore/baerr.h"
#include "p2nodetypes.h"

enum { rwMEMHINTDUR_EVENT = 0x30000, rwID_PIPEMODULE = 0x409, rwID_COREPLUGIN = 1 };
#define E_RW_NOMEM 0x80000013u
/* These two error entry points retain address-based linker names. */
#define _rwerror func_003331D8
#define RwErrorSet func_003332A0
extern RwInt32 func_003331D8(RwInt32 error, ...);
extern RwError *func_003332A0(RwError *error);
extern RxPipeline *RxPipelineCreate(void);
extern void RxPipelineDestroy(RxPipeline *pipeline);
extern RxPipeline *RxPipelineLock(RxPipeline *pipeline);
extern RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);
extern RwBool func_0036C098(RxPipeline *dst, RxPipeline *src);
extern RxPipelineNode *PipelineNodeDestroy(RxPipelineNode *node, RxPipeline *pipeline);
extern RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *cluster2add);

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
                if (func_0036C098(clonePipe, pipeline))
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
    if (pipeline != NULL && nodeindex < pipeline->numNodes)
    {
        return &pipeline->nodes[nodeindex];
    }

    return NULL;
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
