// RenderWare's built-in PDS pipelines for immediate mode: two material and two object pipelines
// (0x604B68-0x604CA4).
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


PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipeDefinition = {
    rwID_PDSPLUGIN, 4,
    {{&RxClPS2xyz, 0}, {&RxClPS2uv, 2}, {&RxClPS2rgba, 4}, {&RxClPS2normal, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {4, 4, 0x45, 0x17, 0x114},
    gPDSGenericVU1Code,
    {NULL, (void (*)())SkyIm3DPS2AllResEntryAllocCallBack, (void (*)())SkyIm3DMaterialInstance,
     (void (*)())SkyIm3DPS2AllBridgeCallBack, (void (*)())SkyIm3DMaterialPostMesh}
};

PS2DefaultMaterialPipelineDefinition gPDSIm3DMatPipe2Definition = {
    rwID_PDSPLUGIN, 5,
    {{&RxClPS2xyz, 0}, {&RxClPS2uv, 2}, {&RxClPS2rgba, 4}, {&RxClPS2normal, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
     {NULL, 10}, {NULL, 10}, {NULL, 10}},
    {1, 4, 0x45, 0x22, 0x114},
    gPDSGenericVU1Code,
    {NULL, (void (*)())SkyIm3DPS2AllResEntryAllocCallBack, (void (*)())SkyIm3DMaterialInstance,
     (void (*)())SkyIm3DPS2AllBridgeCallBack, (void (*)())SkyIm3DMaterialPostMesh}
};

PS2AtomicPipelineDefinition gPDSIm3DObjPipeDefinition = {
    rwID_PDSPLUGIN, 6, SkyIm3DObjectSetupCallBack, NULL, NULL
};

PS2AtomicPipelineDefinition gPDSIm3DObjPipe2Definition = {
    rwID_PDSPLUGIN, 7, SkyIm3DObjectSetupCallBack, NULL, NULL
};

