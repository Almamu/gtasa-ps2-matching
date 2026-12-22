#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"

// the default material pipeline's clusters, VU programs and callbacks: main's (RenderWare's sky2 driver's, and
// DefaultPipelinePS2.cpp's bridge)
struct RxPS2AllPipeData;
extern const PS2MaterialCluster RxClPS2xyz;
extern const PS2MaterialCluster RxClPS2uv;
extern const PS2MaterialCluster RxClPS2rgba;
extern const PS2MaterialCluster RxClPS2normal;
extern const RwUInt32 gPDSGenericVU1Code[];
extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);
extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
extern "C" RwBool RpMeshPS2AllInstanceCallBack();
RwBool DefaultMaterialBridgeCallBack(RxPS2AllPipeData *pData);
typedef void (*PS2MaterialPipelineCallBack)();
// DefaultPipelinePS2.cpp's atomic setup callbacks: the default pipeline's and the skinned one's
RwBool DefaultAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
RwBool DefaultSkinAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RxPipeline *RpPDSSkyObjPipeCreate(PS2AtomicPipelineDefinition *pDefinition);

extern RxPipeline *gDefaultAtomicPipeline;
extern RxPipeline *gDefaultSkinAtomicPipeline;
extern RxPipeline *gDefaultMaterialPipeline;

RwBool InitialiseDefaultAtomicPipelines()
{
    PS2AtomicPipelineDefinition atomicDefinition = {0x253F2, 0x5001, DefaultAtomicPipelineSetup, NULL, NULL};
    PS2AtomicPipelineDefinition skinAtomicDefinition = {0x253F2, 0x5002, DefaultSkinAtomicPipelineSetup, NULL, NULL};
    PS2DefaultMaterialPipelineDefinition materialDefinition = {  // (its initial values: 0x8A1F90)
        0x253F2, 0x5003,
        {{&RxClPS2xyz, 0}, {&RxClPS2uv, 2}, {&RxClPS2rgba, 4}, {&RxClPS2normal, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
         {NULL, 10}, {NULL, 10}, {NULL, 10}},
        {4, 4, 0x45, 0x17, 0x114},
        gPDSGenericVU1Code,
        {(PS2MaterialPipelineCallBack)RpMeshPS2AllMeshInstanceTestCallBack, (PS2MaterialPipelineCallBack)RpMeshPS2AllResEntryAllocCallBack,
         (PS2MaterialPipelineCallBack)RpMeshPS2AllInstanceCallBack, (PS2MaterialPipelineCallBack)DefaultMaterialBridgeCallBack,
         NULL}
    };

    gDefaultAtomicPipeline = RpPDSSkyObjPipeCreate(&atomicDefinition);
    gDefaultSkinAtomicPipeline = RpPDSSkyObjPipeCreate(&skinAtomicDefinition);
    gDefaultMaterialPipeline = RpPDSSkyMatPipeCreate(&materialDefinition);

    RxPipeline *pPipeline = GetPS2Pipeline(0x11002);
    RxNodeDefinition *pNodeDefinition = RxNodeDefinitionGetPS2Atomic();
    RxPipelineNode *pNode = RxPipelineFindNodeByName(pPipeline, pNodeDefinition->name, NULL, NULL);
    RxPS2AtomicSetSetupCallback(pNode, PS2_ATOMIC_SETUP_CALLBACK, DefaultSkinAtomicPipelineSetup);
    return TRUE;
}
