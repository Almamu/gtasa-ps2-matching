#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"

/* The file's RCS id, which the exe holds with these bytes (0x00650AB0) */
static const char rcsid[] = "@@@@(#)$Id:";

enum PS2MaterialCallbackType
{
    PS2_MATERIAL_MESH_INSTANCE_TEST = 1,
    PS2_MATERIAL_ALLOCATE,
    PS2_MATERIAL_INSTANCE,
    PS2_MATERIAL_BRIDGE,
    PS2_MATERIAL_POST_MESH
};

enum PS2MaterialPrimitiveConfigIndex
{
    PS2_MATERIAL_PRIMITIVE_TYPE,
    PS2_MATERIAL_BATCH_COUNT,
    PS2_MATERIAL_VERTICES_PER_BATCH,
    PS2_MATERIAL_LIST_PRIMITIVES_PER_BATCH,
    PS2_MATERIAL_VU_DATA_SIZE
};

typedef struct PS2MaterialVUCode PS2MaterialVUCode;

struct PS2MaterialVUCode
{
    const RwUInt32 *const *programs;
    RwUInt32 slots;
};

extern RxNodeDefinition *RxNodeDefinitionGetPS2AllMat(void);
extern RxPipelineNode *RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *node, const PS2MaterialCluster *definition,
                                                              RwUInt32 type);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetLineVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount,
                                                                   RwInt32 verticesPerBatch,
                                                                   RwInt32 listPrimitivesPerBatch);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount,
                                                                       RwInt32 verticesPerBatch,
                                                                       RwInt32 listPrimitivesPerBatch);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetPointListVUBufferSize(RxPipelineNode *node, RwInt32 batchCount,
                                                                       RwInt32 verticesPerBatch);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *node, RwUInt32 vuDataSize);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *node, const RwUInt32 *const *programs,
                                                              RwUInt32 slots);
extern RxPipelineNode *RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *node, RwUInt32 callbackType,
                                                          void (*callback)());

extern RwInt32 _rwerror(RwInt32 code, ...);

#define SetPDSError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_PDSPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

/* RpPDSSkyMatPipeCreate in the Sky SDK (0x003C1F30). */
RxPipeline *RpPDSSkyMatPipeCreate(PS2DefaultMaterialPipelineDefinition *definition)
{
    RwUInt32 i;
    RxPipeline *pipeline;
    RxLockedPipe *locked;
    RxNodeDefinition *matNode;
    RxPipelineNode *node;
    RxPipeline *unlocked;
    const PS2MaterialVUCode *vuCode;

    pipeline = RxPipelineCreate();
    pipeline->pluginId = definition->pluginId;
    pipeline->pluginData = definition->pipelineId;

    locked = RxPipelineLock(pipeline);
    matNode = RxNodeDefinitionGetPS2AllMat();
    locked = RxLockedPipeAddFragment(locked, NULL, matNode, NULL);

    node = RxPipelineFindNodeByName(locked, matNode->name, NULL, NULL);
    for (i = 0; i < sizeof(definition->clusters) / sizeof(definition->clusters[0]) && definition->clusters[i].cluster;
         ++i)
        RxPipelineNodePS2AllMatGenerateCluster(node, definition->clusters[i].cluster, definition->clusters[i].index);

    switch (definition->primitiveConfig[PS2_MATERIAL_PRIMITIVE_TYPE])
    {
    case rwPRIMTYPELINELIST:
    case rwPRIMTYPEPOLYLINE:
        RxPipelineNodePS2AllMatSetLineVUBufferSizes(node, definition->primitiveConfig[PS2_MATERIAL_BATCH_COUNT],
                                                    definition->primitiveConfig[PS2_MATERIAL_VERTICES_PER_BATCH],
                                                    definition->primitiveConfig[PS2_MATERIAL_LIST_PRIMITIVES_PER_BATCH]);
        break;
    case rwPRIMTYPETRILIST:
    case rwPRIMTYPETRISTRIP:
    case rwPRIMTYPETRIFAN:
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(node, definition->primitiveConfig[PS2_MATERIAL_BATCH_COUNT],
                                                        definition->primitiveConfig[PS2_MATERIAL_VERTICES_PER_BATCH],
                                                        definition->primitiveConfig[PS2_MATERIAL_LIST_PRIMITIVES_PER_BATCH]);
        break;
    case rwPRIMTYPEPOINTLIST:
        RxPipelineNodePS2AllMatSetPointListVUBufferSize(node, definition->primitiveConfig[PS2_MATERIAL_BATCH_COUNT],
                                                        definition->primitiveConfig[PS2_MATERIAL_VERTICES_PER_BATCH]);
        break;
    case rwPRIMTYPENAPRIMTYPE:
    default:
        SetPDSError(0);
        break;
    }

    unlocked = RxLockedPipeUnlock(locked);
    node = RxPipelineFindNodeByName(unlocked, matNode->name, NULL, NULL);
    node = RxPipelineNodePS2AllMatSetVIFOffset(node, definition->primitiveConfig[PS2_MATERIAL_VU_DATA_SIZE]);
    /* The block at 0x00667D20 holds the VU program table pointer and slot count. */
    vuCode = (const PS2MaterialVUCode *)definition->vuPrograms;
    RxPipelineNodePS2AllMatSetVU1CodeArray(node, vuCode->programs, vuCode->slots);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_MESH_INSTANCE_TEST, definition->callbacks[0]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_ALLOCATE, definition->callbacks[1]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_INSTANCE, definition->callbacks[2]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_BRIDGE, definition->callbacks[3]);
    RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_POST_MESH, definition->callbacks[4]);
    return pipeline;
}

/* Build a PS2 atomic pipeline from its registration definition (0x003C2160). */
RxPipeline *RpPDSSkyObjPipeCreate(PS2AtomicPipelineDefinition *pDefinition)
{
    RxPipeline *pPipeline;
    RxLockedPipe *pLocked;
    RxNodeDefinition *pAtomicNode;
    RxPipeline *pUnlocked;
    RxPipelineNode *pNode;

    pPipeline = RxPipelineCreate();
    pPipeline->pluginId = pDefinition->pluginId;
    pPipeline->pluginData = pDefinition->pipelineId;

    pLocked = RxPipelineLock(pPipeline);
    pAtomicNode = RxNodeDefinitionGetPS2Atomic();
    pLocked = RxLockedPipeAddFragment(pLocked, NULL, pAtomicNode, NULL);
    pUnlocked = RxLockedPipeUnlock(pLocked);
    pNode = RxPipelineFindNodeByName(pUnlocked, pAtomicNode->name, NULL, NULL);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, pDefinition->setup);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_FINALIZE_CALLBACK, pDefinition->finalize);
    RxPS2AtomicSetMaterialPipeline(pNode, pDefinition->pMaterialPipeline);
    return pPipeline;
}
