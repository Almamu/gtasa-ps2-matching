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
extern RxPipelineNode *func_0036B040(RxPipelineNode *node, RxPipeline *pipeline);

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
        func_0036B040(node, pipeline);
        return pipeline;
    }

    return NULL;
}
