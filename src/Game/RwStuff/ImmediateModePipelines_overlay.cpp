#include "PS2AtomicPipelineBuilder.h"
#include "PS2MaterialPipeline.h"
#include <string.h>

extern RxPipeline *gImmediateMode3DMaterialPipeline;
extern RxPipeline *gImmediateMode3DAtomicPipeline;
RwBool ImmediateMode3DAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);  // 0x003C6500, name invented

extern "C" RxNodeDefinition *RxNodeDefinitionGetPS2AllMat();
extern "C" void RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *, const PS2MaterialCluster *, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *, const RwUInt32 **, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *, RwUInt32, void *);
extern "C" RwBool SkyIm3DPS2AllResEntryAllocCallBack(void *);
struct PS2WaterInstanceData;
RwBool PS2WaterInstance(PS2WaterInstanceData *, void **);
struct RxPS2AllPipeData;
RwBool PS2WaterBridgeCallBack(RxPS2AllPipeData *pData);  // 0x003C5F20, name invented

extern const PS2MaterialCluster RxClPS2xyzw;
extern const PS2MaterialCluster RxClPS2rgba;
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
        pDefinition = RxNodeDefinitionGetPS2AllMat();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);

        memcpy(&gImmediateMode3DXyzwCluster, &RxClPS2xyzw, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gImmediateMode3DXyzwCluster);
        memcpy(&gImmediateMode3DRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gImmediateMode3DRgbaCluster);
        memcpy(&gImmediateMode3DUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gImmediateMode3DUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gImmediateMode3DUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gImmediateMode3DUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gImmediateMode3DXyzwCluster, 1);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gImmediateMode3DRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gImmediateMode3DUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gImmediateMode3DUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gImmediateMode3DUser3Cluster, 8);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 5, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 60);

        gImmediateMode3DVU1Programs[0] = vu_005CBD90;
        gImmediateMode3DVU1Programs[1] = vu_005CCC40;
        gImmediateMode3DVU1Programs[2] = vu_005E5390;
        gImmediateMode3DVU1Programs[3] = vu_005E3910;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gImmediateMode3DVU1Programs, 32);

        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2WaterInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2WaterBridgeCallBack));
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
