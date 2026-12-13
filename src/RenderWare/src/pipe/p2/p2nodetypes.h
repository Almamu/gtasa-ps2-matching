#ifndef RW_PS2_P2NODETYPES_H
#define RW_PS2_P2NODETYPES_H

#include <rwcore.h>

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

#endif
