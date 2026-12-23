// RenderWare's built-in PDS pipelines for the generic world: its material, atomic and world sector pipelines
// (0x604A90-0x604B64).
// PluginAttach (Main.cpp) registers them. A file of their own (name invented), apart from the plug-in's globals in
// PS2PDSRegistry.cpp and from the other groups': the original's dead-strip walk reaches each group only through
// PluginAttach's reference to it, which puts the callbacks' literals where the original's pool has them (the immediate
// mode's SkyIm3DPS2AllBridgeCallBack's 255 at 0x00663A18, after the game code RegisterPS2Pipeline reaches); one
// ee-gcc file is one .data, which the walk takes whole
// Names invented
#include "PS2PDSPipeline.h"
#include "PS2DefaultMaterialPipeline.h"
#include <rpworld.h>
#include "RenderWare/src/plcore/batkreg.h"

extern "C" const RwUInt32 vu_00604D70[], vu_00607C20[], vu_0060B5E0[], vu_0060D070[], vu_0060EDC0[], vu_00611820[],
    vu_00614310[], vu_006174A0[], vu_0061B130[], vu_0061CE90[], vu_0061EEB0[], vu_00621BE0[];
extern const PS2MaterialCluster RxClPS2xyz;
extern const PS2MaterialCluster RxClPS2uv;
extern const PS2MaterialCluster RxClPS2rgba;
extern const PS2MaterialCluster RxClPS2normal;
extern const PS2MaterialCluster RxClPS2user1;
extern "C" RwUInt32 gPDSGenericVU1Code[];
extern "C" RwUInt32 gPDSSkinVU1Code[];
extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack();
extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
extern "C" RwBool RpMeshPS2AllInstanceCallBack();
extern "C" RwBool RpMeshPS2AllBridgeCallBack();
extern "C" RwBool SkyIm3DPS2AllResEntryAllocCallBack();
extern "C" RwBool SkyIm3DMaterialInstance();
extern "C" RwBool SkyIm3DPS2AllBridgeCallBack();
extern "C" RwBool SkyIm3DMaterialPostMesh();
extern "C" RwBool RpPDS_G3_Skin_PS2AllInstanceCallBack();
extern "C" RwBool RxPS2AllDefaultAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool RpWorldSectorPS2AllObjectSetupCallBack(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool SkyIm3DObjectSetupCallBack(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);
extern "C" RwBool _rpSkinPS2AllObjectSetupCallBack(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);


// the generic material pipelines' VU programs, by transform type (gPDSGenericVU1Code gives them); both tables are
// 16-aligned in the original (the skin one at 0x00604CB0, after 0xC bytes of padding)
const RwUInt32 *gPDSGenericVU1Transforms[8] __attribute__((aligned(16))) = {
    vu_00611820, vu_00607C20, vu_0060EDC0, vu_00604D70, vu_0060D070, vu_0060D070, vu_0060B5E0, vu_0060B5E0
};
// the table and its number of entries, as the pipeline definitions take them (main's small data)
// 16-aligned in the original's .sdata (0x00667D20), as the skin one is (0x00667D30)
RwUInt32 gPDSGenericVU1Code[2] __attribute__((aligned(16))) = { (RwUInt32)gPDSGenericVU1Transforms, 8 };

PS2DefaultMaterialPipelineDefinition gPDSGenericMatPipeDefinition = {
    rwID_PDSPLUGIN, 1,
    {{&RxClPS2xyz, 0}, {&RxClPS2uv, 2}, {&RxClPS2rgba, 4}, {&RxClPS2normal, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {4, 4, 0x45, 0x17, 0x114},
    gPDSGenericVU1Code,
    {(void (*)())RpMeshPS2AllMeshInstanceTestCallBack, (void (*)())RpMeshPS2AllResEntryAllocCallBack, (void (*)())RpMeshPS2AllInstanceCallBack,
     (void (*)())RpMeshPS2AllBridgeCallBack, NULL}
};

PS2AtomicPipelineDefinition gPDSGenericAtomicPipeDefinition = {
    rwID_PDSPLUGIN, 2, RxPS2AllDefaultAtomicSetup, NULL, NULL
};

PS2AtomicPipelineDefinition gPDSGenericSectorPipeDefinition = {
    rwID_PDSPLUGIN, 3, RpWorldSectorPS2AllObjectSetupCallBack, NULL, NULL
};

