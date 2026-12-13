#include "../../src/pipe/p2/p2nodetypes.h"

struct rwPS2AllPipeData;
typedef RwBool (*SkyAtomicCallback)(struct rwPS2AllPipeData *, RwMatrix **);

/* The PS2All.csl node stores its setup and finalize callbacks at 0x10 and 0x14. */
typedef struct SkyAtomicNodeData
{
    RwUInt32 reserved[4];
    SkyAtomicCallback setup;
    SkyAtomicCallback finalize;
    RxPipeline *materialPipeline;
} SkyAtomicNodeData;

enum SkyAtomicCallbackType
{
    SKY_ATOMIC_SETUP_CALLBACK = 1,
    SKY_ATOMIC_FINALIZE_CALLBACK = 2
};

/* The Sky node definition at 0x00601330 remains in the driver data. */
extern RxNodeDefinition D_00601330;

RxNodeDefinition *RxNodeDefinitionGetPS2Atomic(void)
{
    return &D_00601330;
}

RxPipelineNode *RxPS2AtomicSetSetupCallback(RxPipelineNode *node, RwUInt32 callbackType,
                                          SkyAtomicCallback callback)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_ATOMIC_SETUP_CALLBACK:
            /* Setup is mandatory. The finalize callback can be cleared. */
            if (!callback)
                return NULL;
            data->setup = callback;
            return node;
        case SKY_ATOMIC_FINALIZE_CALLBACK:
            data->finalize = callback;
            return node;
        default:
            return NULL;
    }
}

RxPipelineNode *RxPS2AtomicSetMaterialPipeline(RxPipelineNode *node, RxPipeline *materialPipeline)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->materialPipeline = materialPipeline;
    return node;
}
