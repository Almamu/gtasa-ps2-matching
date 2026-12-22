#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"

// the default material pipeline's clusters, VU programs and callbacks: main's (RenderWare's sky2 driver's, and
// DefaultPipelinePS2.cpp's bridge)
struct RxPS2AllPipeData;
extern const PS2MaterialCluster D_00601530;
extern const PS2MaterialCluster D_00601550;
extern const PS2MaterialCluster D_00601570;
extern const PS2MaterialCluster D_00601580;
extern const RwUInt32 gPDSGenericVU1Code[];
extern "C" RwBool func_00393E18(RxPS2AllPipeData *pData);
extern "C" RwBool func_00392658();
extern "C" RwBool SkyMaterialInstance();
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
        {{&D_00601530, 0}, {&D_00601550, 2}, {&D_00601570, 4}, {&D_00601580, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
         {NULL, 10}, {NULL, 10}, {NULL, 10}},
        {4, 4, 0x45, 0x17, 0x114},
        gPDSGenericVU1Code,
        {(PS2MaterialPipelineCallBack)func_00393E18, (PS2MaterialPipelineCallBack)func_00392658,
         (PS2MaterialPipelineCallBack)SkyMaterialInstance, (PS2MaterialPipelineCallBack)DefaultMaterialBridgeCallBack,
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
