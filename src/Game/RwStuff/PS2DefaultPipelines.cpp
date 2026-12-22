#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"

static const RwUInt32 PS2_ATOMIC_FINALIZE_CALLBACK = 2;

// Build a PS2 atomic pipeline from its registration definition (0x003C2160).

extern "C" RxPipeline *RpPDSSkyObjPipeCreate(PS2AtomicPipelineDefinition *pDefinition)
{
    RxPipeline *pPipeline = RxPipelineCreate();
    pPipeline->pluginId = pDefinition->pluginId;
    pPipeline->pluginData = pDefinition->pipelineId;

    RxLockedPipe *pLocked = RxPipelineLock(pPipeline);
    RxNodeDefinition *pAtomicNode = RxNodeDefinitionGetPS2Atomic();
    pLocked = RxLockedPipeAddFragment(pLocked, NULL, pAtomicNode, NULL);
    RxPipeline *pUnlocked = RxLockedPipeUnlock(pLocked);
    RxPipelineNode *pNode = RxPipelineFindNodeByName(pUnlocked, pAtomicNode->name, NULL, NULL);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, pDefinition->setup);
    pNode = RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_FINALIZE_CALLBACK, pDefinition->finalize);
    RxPS2AtomicSetMaterialPipeline(pNode, pDefinition->pMaterialPipeline);
    return pPipeline;
}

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

struct PS2MaterialVUCode
{
    const RwUInt32 *const *programs;
    RwUInt32 slots;
};

extern "C" RxNodeDefinition *RxNodeDefinitionGetPS2AllMat();
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *node, const PS2MaterialCluster *definition, RwUInt32 type);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetLineVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
    RwInt32 listPrimitivesPerBatch);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
    RwInt32 listPrimitivesPerBatch);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetPointListVUBufferSize(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *node, RwUInt32 vuDataSize);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *node, const RwUInt32 *const *programs, RwUInt32 slots);
extern "C" RxPipelineNode *RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *node, RwUInt32 callbackType, void (*callback)());

extern "C" RwInt32 _rwerror(RwInt32 code, ...);
extern "C" RwError *RwErrorSet(RwError *error);

#define SetPDSError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_PDSPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

// RpPDSSkyMatPipeCreate in the Sky SDK (0x003C1F30).
extern "C" RxPipeline *RpPDSSkyMatPipeCreate(PS2DefaultMaterialPipelineDefinition *definition)
{
    RwUInt32 i;
    RxPipeline *pipeline = RxPipelineCreate();
    pipeline->pluginId = definition->pluginId;
    pipeline->pluginData = definition->pipelineId;

    RxLockedPipe *locked = RxPipelineLock(pipeline);
    RxNodeDefinition *matNode = RxNodeDefinitionGetPS2AllMat();
    locked = RxLockedPipeAddFragment(locked, NULL, matNode, NULL);

    RxPipelineNode *node = RxPipelineFindNodeByName(locked, matNode->name, NULL, NULL);
    const RwUInt32 numClusters = sizeof(definition->clusters) / sizeof(definition->clusters[0]);
    for (i = 0; i < numClusters && definition->clusters[i].cluster; ++i)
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

    RxPipeline *unlocked = RxLockedPipeUnlock(locked);
    node = RxPipelineFindNodeByName(unlocked, matNode->name, NULL, NULL);
    node = RxPipelineNodePS2AllMatSetVIFOffset(node, definition->primitiveConfig[PS2_MATERIAL_VU_DATA_SIZE]);
    // The block at 0x00667D20 holds the VU program table pointer and slot count.
    const PS2MaterialVUCode *vuCode = reinterpret_cast<const PS2MaterialVUCode *>(definition->vuPrograms);
    RxPipelineNodePS2AllMatSetVU1CodeArray(node, vuCode->programs, vuCode->slots);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_MESH_INSTANCE_TEST, definition->callbacks[0]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_ALLOCATE, definition->callbacks[1]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_INSTANCE, definition->callbacks[2]);
    node = RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_BRIDGE, definition->callbacks[3]);
    RxPipelineNodePS2AllMatSetCallBack(node, PS2_MATERIAL_POST_MESH, definition->callbacks[4]);
    return pipeline;
}
