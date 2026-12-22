#include "PS2AtomicPipelineBuilder.h"
#include "PS2MaterialPipeline.h"
#include <string.h>

extern RxPipeline *gImmediateMode3DMaterialPipeline;
extern RxPipeline *gImmediateMode3DAtomicPipeline;
RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);  // 0x003C6500, name invented

extern "C" RxNodeDefinition *func_00395758();
extern "C" void func_003954D8(RxPipelineNode *, const PS2MaterialCluster *, RwUInt32);
extern "C" void func_00395768(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
extern "C" void func_00395AE0(RxPipelineNode *, RwUInt32);
extern "C" void func_00395B10(RxPipelineNode *, const RwUInt32 **, RwUInt32);
extern "C" void func_00395B90(RxPipelineNode *, RwUInt32, void *);
extern "C" RwBool func_00394E38(void *);
struct PS2WaterInstanceData;
RwBool PS2WaterInstance(PS2WaterInstanceData *, void **);
struct RxPS2AllPipeData;
RwBool PS2WaterBridgeCallBack(RxPS2AllPipeData *pData);  // 0x003C5F20, name invented

extern const PS2MaterialCluster D_00601540;
extern const PS2MaterialCluster D_00601570;
PS2MaterialCluster gImmediateMode3DXyzwCluster;
PS2MaterialCluster gImmediateMode3DRgbaCluster;
PS2MaterialCluster gImmediateMode3DUser1Cluster;
PS2MaterialCluster gImmediateMode3DUser2Cluster;
PS2MaterialCluster gImmediateMode3DUser3Cluster;

extern const RwUInt32 vu_005CBD90[];
extern const RwUInt32 vu_005CCC40[];
extern const RwUInt32 vu_005E5390[];
extern const RwUInt32 vu_005E3910[];
extern const RwUInt32 vu_005CBD60[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: the function below sets the programs it draws with
const RwUInt32 *gImmediateMode3DVU1Programs[32] = {
    vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60,
    vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60, vu_005CBD60
};

static const RwUInt32 VIF_UNPACK_V4_32 = 0xC;

static inline void SetMaterialVertexClusterFlags(PS2MaterialCluster &cluster)
{
    cluster.vifCommand &= ~0x2000;
    cluster.vifCommand |= 4;
    cluster.vifCommand |= 1;
    cluster.vifCommand |= 8;
}

// 0x0089DF70, name invented
RxPipeline *CreateImmediateMode3DMaterialPipeline()
{
    RxNodeDefinition *pDefinition;
    RxPipelineNode *pNode;
    RxPipeline *pPipeline = RxPipelineCreate();
    if (pPipeline)
    {
        RxLockedPipe *pLocked = RxPipelineLock(pPipeline);
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);

        memcpy(&gImmediateMode3DXyzwCluster, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gImmediateMode3DXyzwCluster);
        memcpy(&gImmediateMode3DRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gImmediateMode3DRgbaCluster);
        memcpy(&gImmediateMode3DUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gImmediateMode3DUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gImmediateMode3DUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));

        func_003954D8(pNode, &gImmediateMode3DXyzwCluster, 1);
        func_003954D8(pNode, &gImmediateMode3DRgbaCluster, 4);
        func_003954D8(pNode, &gImmediateMode3DUser1Cluster, 6);
        func_003954D8(pNode, &gImmediateMode3DUser2Cluster, 7);
        func_003954D8(pNode, &gImmediateMode3DUser3Cluster, 8);
        func_00395768(pNode, 5, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 60);

        gImmediateMode3DVU1Programs[0] = vu_005CBD90;
        gImmediateMode3DVU1Programs[1] = vu_005CCC40;
        gImmediateMode3DVU1Programs[2] = vu_005E5390;
        gImmediateMode3DVU1Programs[3] = vu_005E3910;
        func_00395B10(pNode, gImmediateMode3DVU1Programs, 32);

        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2WaterInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2WaterBridgeCallBack));
    }
    return pPipeline;
}

DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateImmediateMode3DAtomicPipeline, ImmediateMode3DAtomicSetup)

RwBool CreateImmediateMode3DPipelines()
{
    gImmediateMode3DMaterialPipeline = CreateImmediateMode3DMaterialPipeline();
    if (gImmediateMode3DMaterialPipeline == NULL)
        return FALSE;

    gImmediateMode3DAtomicPipeline = CreateImmediateMode3DAtomicPipeline(gImmediateMode3DMaterialPipeline);
    return gImmediateMode3DAtomicPipeline != NULL;
}

bool InitialiseImmediateMode3DPipelines()
{
    return CreateImmediateMode3DPipelines() != FALSE;
}
