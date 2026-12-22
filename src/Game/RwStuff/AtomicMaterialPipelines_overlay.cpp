#include "PS2AtomicPipelineBuilder.h"
#include "PS2MaterialPipeline.h"
#include <string.h>

extern "C" RxPipeline *CreateSprite2dMaterialPipeline();
RwBool PS2Sprite2dAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateSprite2dAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateSprite2dAtomicPipeline, PS2Sprite2dAtomicSetup)

extern RxPipeline *gPS2Sprite2dMaterialPipeline;
extern RxPipeline *gPS2Sprite2dAtomicPipeline;

extern "C" RxPipeline *CreateSpriteMaterialPipeline();
RwBool PS2SpriteAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateSpriteAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateSpriteAtomicPipeline, PS2SpriteAtomicSetup)

extern RxPipeline *gPS2SpriteMaterialPipeline;
extern RxPipeline *gPS2SpriteAtomicPipeline;

extern "C" RxPipeline *CreateSpriteQuadsMaterialPipeline();
RwBool PS2SpriteQuadsAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateSpriteQuadsAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateSpriteQuadsAtomicPipeline, PS2SpriteQuadsAtomicSetup)

extern RxPipeline *gPS2SpriteQuadsMaterialPipeline;
extern RxPipeline *gPS2SpriteQuadsAtomicPipeline;

extern "C" RxPipeline *CreateSpriteCornersMaterialPipeline();
RwBool PS2SpriteCornersAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateSpriteCornersAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateSpriteCornersAtomicPipeline, PS2SpriteCornersAtomicSetup)

extern RxPipeline *gPS2SpriteCornersMaterialPipeline;
extern RxPipeline *gPS2SpriteCornersAtomicPipeline;

extern "C" RxPipeline *CreateSpriteQuadsAlternateMaterialPipeline();
RwBool PS2SpriteQuadsAlternateAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateSpriteQuadsAlternateAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateSpriteQuadsAlternateAtomicPipeline, PS2SpriteQuadsAlternateAtomicSetup)

extern RxPipeline *gPS2SpriteQuadsAlternateMaterialPipeline;
extern RxPipeline *gPS2SpriteQuadsAlternateAtomicPipeline;

extern "C" RxPipeline *CreateTexturedTrianglesMaterialPipeline();
RwBool PS2TexturedTrianglesAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateTexturedTrianglesAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateTexturedTrianglesAtomicPipeline, PS2TexturedTrianglesAtomicSetup)

extern RxPipeline *gPS2TexturedTrianglesMaterialPipeline;
extern RxPipeline *gPS2TexturedTrianglesAtomicPipeline;

extern "C" RxPipeline *CreateTexturedTrianglesAlternateMaterialPipeline();
RwBool PS2TexturedTrianglesAlternateAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *CreateTexturedTrianglesAlternateAtomicPipeline(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(CreateTexturedTrianglesAlternateAtomicPipeline,
    PS2TexturedTrianglesAlternateAtomicSetup)

extern RxPipeline *gPS2TexturedTrianglesAlternateMaterialPipeline;
extern RxPipeline *gPS2TexturedTrianglesAlternateAtomicPipeline;

extern RwUInt32 gPS2SpriteFarScreenZ;
extern RwUInt32 gPS2SpriteNearScreenZ;

static inline RwBool CreateAtomicMaterialPair(RxPipeline *&pMaterialPipeline, RxPipeline *&pAtomicPipeline,
    RxPipeline *(*CreateMaterialPipeline)(), RxPipeline *(*CreateAtomicPipeline)(RxPipeline *))
{
    pMaterialPipeline = CreateMaterialPipeline();
    if (pMaterialPipeline == NULL)
        return FALSE;

    pAtomicPipeline = CreateAtomicPipeline(pMaterialPipeline);
    if (pAtomicPipeline == NULL)
        return FALSE;

    return TRUE;
}

bool InitialiseAtomicMaterialPipelines()
{
    if (!CreateAtomicMaterialPair(gPS2Sprite2dMaterialPipeline, gPS2Sprite2dAtomicPipeline,
        CreateSprite2dMaterialPipeline, CreateSprite2dAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteMaterialPipeline, gPS2SpriteAtomicPipeline,
        CreateSpriteMaterialPipeline, CreateSpriteAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteQuadsMaterialPipeline, gPS2SpriteQuadsAtomicPipeline,
        CreateSpriteQuadsMaterialPipeline, CreateSpriteQuadsAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteCornersMaterialPipeline, gPS2SpriteCornersAtomicPipeline,
        CreateSpriteCornersMaterialPipeline, CreateSpriteCornersAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteQuadsAlternateMaterialPipeline, gPS2SpriteQuadsAlternateAtomicPipeline,
        CreateSpriteQuadsAlternateMaterialPipeline, CreateSpriteQuadsAlternateAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2TexturedTrianglesMaterialPipeline, gPS2TexturedTrianglesAtomicPipeline,
        CreateTexturedTrianglesMaterialPipeline, CreateTexturedTrianglesAtomicPipeline))
        return false;

    if (!CreateAtomicMaterialPair(gPS2TexturedTrianglesAlternateMaterialPipeline,
        gPS2TexturedTrianglesAlternateAtomicPipeline,
        CreateTexturedTrianglesAlternateMaterialPipeline, CreateTexturedTrianglesAlternateAtomicPipeline))
        return false;

    gPS2SpriteNearScreenZ = 0;
    gPS2SpriteFarScreenZ = 0;
    return true;
}

struct PS2SpriteMeshData;
struct RxPS2AllPipeData;

RwBool PS2Sprite2dInstance(PS2SpriteMeshData *pData, void **pClusters);
extern "C" RxNodeDefinition *RxNodeDefinitionGetPS2AllMat();
extern "C" void RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *, const PS2MaterialCluster *, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *, const RwUInt32 **, RwUInt32);
extern "C" void RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *, RwUInt32, void *);
extern "C" RwBool SkyIm3DPS2AllResEntryAllocCallBack(void *);
RwBool PS2Sprite2dBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteQuadsInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteQuadsBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteCornersInstance(PS2SpriteMeshData *, void **);
RwBool PS2SpriteCornersBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteQuadsAlternateInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteQuadsAlternateBridgeCallBack(RxPS2AllPipeData *pData);

extern const PS2MaterialCluster RxClPS2xyz;
extern const PS2MaterialCluster RxClPS2rgba;
extern const PS2MaterialCluster RxClPS2xyzw;

PS2MaterialCluster gSprite2dXyzCluster;
PS2MaterialCluster gSprite2dRgbaCluster;
PS2MaterialCluster gSprite2dUser1Cluster;
PS2MaterialCluster gSprite2dUser2Cluster;
PS2MaterialCluster gSpriteXyzCluster;
PS2MaterialCluster gSpriteRgbaCluster;
PS2MaterialCluster gSpriteUser1Cluster;
PS2MaterialCluster gSpriteUser2Cluster;
PS2MaterialCluster gSpriteQuadsXyzCluster;
PS2MaterialCluster gSpriteQuadsRgbaCluster;
PS2MaterialCluster gSpriteQuadsUser1Cluster;
PS2MaterialCluster gSpriteQuadsUser2Cluster;
PS2MaterialCluster gSpriteQuadsUser3Cluster;
PS2MaterialCluster gSpriteCornersXyzCluster;
PS2MaterialCluster gSpriteCornersXyzwCluster;
PS2MaterialCluster gSpriteCornersRgbaCluster;
PS2MaterialCluster gSpriteCornersUser1Cluster;
PS2MaterialCluster gSpriteCornersUser2Cluster;
PS2MaterialCluster gSpriteCornersUser3Cluster;
PS2MaterialCluster gSpriteCornersUser4Cluster;
PS2MaterialCluster gSpriteQuadsAlternateXyzCluster;
PS2MaterialCluster gSpriteQuadsAlternateXyzwCluster;
PS2MaterialCluster gSpriteQuadsAlternateRgbaCluster;
PS2MaterialCluster gSpriteQuadsAlternateUser1Cluster;
PS2MaterialCluster gSpriteQuadsAlternateUser2Cluster;
PS2MaterialCluster gSpriteQuadsAlternateUser3Cluster;
PS2MaterialCluster gSpriteQuadsAlternateUser4Cluster;

extern const RwUInt32 vu_005CB3C0[];
extern const RwUInt32 vu_005CB970[];
extern const RwUInt32 vu_005ECF20[];
extern const RwUInt32 vu_005D31E0[];
extern const RwUInt32 vu_005D3990[];
extern const RwUInt32 vu_005EB040[];
extern const RwUInt32 vu_005EBEF0[];
extern const RwUInt32 vu_005D4360[];
extern const RwUInt32 vu_005CB390[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with), in main's
// .data: each pipeline's function below sets the programs it draws with
const RwUInt32 *gSprite2dVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *gSpriteVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *gSpriteQuadsVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *gSpriteCornersVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *gSpriteQuadsAlternateVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};

static const RwUInt32 VIF_UNPACK_V3_32 = 8;
static const RwUInt32 VIF_UNPACK_V4_32 = 12;

static inline void SetMaterialVertexClusterFlags(PS2MaterialCluster &cluster)
{
    cluster.vifCommand &= ~0x2000;
    cluster.vifCommand |= 4;
    cluster.vifCommand |= 1;
    cluster.vifCommand |= 8;
}

extern "C" RxPipeline *CreateSprite2dMaterialPipeline()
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
        memcpy(&gSprite2dXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSprite2dXyzCluster);
        memcpy(&gSprite2dRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSprite2dRgbaCluster);
        memcpy(&gSprite2dUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSprite2dUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gSprite2dUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSprite2dUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSprite2dXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSprite2dRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSprite2dUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSprite2dUser2Cluster, 7);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 4, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 120);
        gSprite2dVU1Programs[1] = vu_005CB970;
        gSprite2dVU1Programs[0] = vu_005CB3C0;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gSprite2dVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2Sprite2dInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2Sprite2dBridgeCallBack));
    }
    return pPipeline;
}

// Sprite material pipeline.
extern "C" RxPipeline *CreateSpriteMaterialPipeline()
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
        memcpy(&gSpriteXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteXyzCluster);
        memcpy(&gSpriteRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteRgbaCluster);
        memcpy(&gSpriteUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gSpriteUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteUser2Cluster, 7);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 4, 16, 5);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 64);
        gSpriteVU1Programs[0] = vu_005ECF20;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gSpriteVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2SpriteInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2SpriteBridgeCallBack));
    }
    return pPipeline;
}

extern "C" RxPipeline *CreateSpriteQuadsMaterialPipeline()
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
        memcpy(&gSpriteQuadsXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsXyzCluster);
        memcpy(&gSpriteQuadsRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsRgbaCluster);
        memcpy(&gSpriteQuadsUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsUser3Cluster, 8);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 5, 28, 9);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 140);
        gSpriteQuadsVU1Programs[0] = vu_005D31E0;
        gSpriteQuadsVU1Programs[1] = vu_005D3990;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gSpriteQuadsVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2SpriteQuadsInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2SpriteQuadsBridgeCallBack));
    }
    return pPipeline;
}

// Sprite material pipeline that instances each corner separately.
extern "C" RxPipeline *CreateSpriteCornersMaterialPipeline()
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
        memcpy(&gSpriteCornersXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersXyzCluster);
        memcpy(&gSpriteCornersXyzwCluster, &RxClPS2xyzw, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersXyzwCluster);
        memcpy(&gSpriteCornersRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersRgbaCluster);
        memcpy(&gSpriteCornersUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteCornersUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteCornersUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gSpriteCornersUser4Cluster, &RxClPS2user4, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser4Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersXyzwCluster, 1);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersUser3Cluster, 8);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteCornersUser4Cluster, 9);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 7, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 84);
        gSpriteCornersVU1Programs[0] = vu_005EB040;
        gSpriteCornersVU1Programs[1] = vu_005EBEF0;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gSpriteCornersVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2SpriteCornersInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2SpriteCornersBridgeCallBack));
    }
    return pPipeline;
}

extern "C" RxPipeline *CreateSpriteQuadsAlternateMaterialPipeline()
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
        memcpy(&gSpriteQuadsAlternateXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateXyzCluster);
        memcpy(&gSpriteQuadsAlternateXyzwCluster, &RxClPS2xyzw, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateXyzwCluster);
        memcpy(&gSpriteQuadsAlternateRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateRgbaCluster);
        memcpy(&gSpriteQuadsAlternateUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsAlternateUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsAlternateUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gSpriteQuadsAlternateUser4Cluster, &RxClPS2user4, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser4Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateXyzwCluster, 1);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateUser3Cluster, 8);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gSpriteQuadsAlternateUser4Cluster, 9);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 7, 25, 8);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 175);
        gSpriteQuadsAlternateVU1Programs[0] = vu_005D4360;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gSpriteQuadsAlternateVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2SpriteQuadsAlternateInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2SpriteQuadsAlternateBridgeCallBack));
    }
    return pPipeline;
}
extern const PS2MaterialCluster RxClPS2uv;
extern const PS2MaterialCluster RxClPS2uv2;
extern const PS2MaterialCluster RxClPS2normal;

extern const RwUInt32 vu_005D4C00[];
extern const RwUInt32 vu_005D5290[];
extern const RwUInt32 vu_005EDDD0[];

const RwUInt32 *gTexturedTrianglesVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *gTexturedTrianglesAlternateVU1Programs[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};

RwBool PS2TexturedTrianglesInstance(PS2SpriteMeshData *, void **);
RwBool PS2TexturedTrianglesAlternateInstance(PS2SpriteMeshData *, void **);
RwBool PS2TexturedTrianglesBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2TexturedTrianglesAlternateBridgeCallBack(RxPS2AllPipeData *pData);

static inline void SetMaterialAuxiliaryClusterFlags(PS2MaterialCluster &cluster)
{
    cluster.vifCommand &= ~0x2000;
    cluster.vifCommand &= ~1;
    cluster.vifCommand |= 4;
    cluster.vifCommand |= 0x10;
    cluster.vifCommand |= 8;
}

PS2MaterialCluster gTexturedTrianglesXyzCluster;
PS2MaterialCluster gTexturedTrianglesXyzwCluster;
PS2MaterialCluster gTexturedTrianglesUv2Cluster;
PS2MaterialCluster gTexturedTrianglesRgbaCluster;
PS2MaterialCluster gTexturedTrianglesUser1Cluster;
PS2MaterialCluster gTexturedTrianglesUser2Cluster;
PS2MaterialCluster gTexturedTrianglesUser3Cluster;

// Textured triangle material pipeline.
extern "C" RxPipeline *CreateTexturedTrianglesMaterialPipeline()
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
        memcpy(&gTexturedTrianglesXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesXyzCluster);
        memcpy(&gTexturedTrianglesXyzwCluster, &RxClPS2xyzw, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesXyzwCluster);
        memcpy(&gTexturedTrianglesUv2Cluster, &RxClPS2uv2, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesUv2Cluster);
        memcpy(&gTexturedTrianglesRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesRgbaCluster);
        memcpy(&gTexturedTrianglesUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gTexturedTrianglesUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser2Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser3Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesXyzwCluster, 1);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesUv2Cluster, 3);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesUser3Cluster, 8);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 7, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 210);
        gTexturedTrianglesVU1Programs[0] = vu_005D4C00;
        gTexturedTrianglesVU1Programs[1] = vu_005D5290;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gTexturedTrianglesVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesBridgeCallBack));
    }
    return pPipeline;
}

PS2MaterialCluster gTexturedTrianglesAlternateXyzCluster;
PS2MaterialCluster gTexturedTrianglesAlternateXyzwCluster;
PS2MaterialCluster gTexturedTrianglesAlternateUv2Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateRgbaCluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser1Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser2Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUser3Cluster;
PS2MaterialCluster gTexturedTrianglesAlternateUvCluster;
PS2MaterialCluster gTexturedTrianglesAlternateNormalCluster;

// Alternate textured triangle material pipeline.
extern "C" RxPipeline *CreateTexturedTrianglesAlternateMaterialPipeline()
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
        memcpy(&gTexturedTrianglesAlternateXyzCluster, &RxClPS2xyz, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateXyzCluster);
        memcpy(&gTexturedTrianglesAlternateXyzwCluster, &RxClPS2xyzw, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateXyzwCluster);
        memcpy(&gTexturedTrianglesAlternateUv2Cluster, &RxClPS2uv2, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateUv2Cluster);
        memcpy(&gTexturedTrianglesAlternateRgbaCluster, &RxClPS2rgba, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateRgbaCluster);
        memcpy(&gTexturedTrianglesAlternateUser1Cluster, &RxClPS2user1, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gTexturedTrianglesAlternateUser2Cluster, &RxClPS2user2, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser2Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesAlternateUser3Cluster, &RxClPS2user3, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser3Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesAlternateUvCluster, &RxClPS2uv, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(gTexturedTrianglesAlternateUvCluster);
        memcpy(&gTexturedTrianglesAlternateNormalCluster, &RxClPS2normal, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(gTexturedTrianglesAlternateNormalCluster);

        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateXyzCluster, 0);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateXyzwCluster, 1);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateUvCluster, 2);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateUv2Cluster, 3);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateRgbaCluster, 4);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateNormalCluster, 5);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateUser1Cluster, 6);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateUser2Cluster, 7);
        RxPipelineNodePS2AllMatGenerateCluster(pNode, &gTexturedTrianglesAlternateUser3Cluster, 8);
        RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(pNode, 9, 22, 7);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        RxPipelineNodePS2AllMatSetVIFOffset(pNode, 198);
        gTexturedTrianglesAlternateVU1Programs[0] = vu_005EDDD0;
        RxPipelineNodePS2AllMatSetVU1CodeArray(pNode, gTexturedTrianglesAlternateVU1Programs, 32);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 1, NULL);
        RxPipelineNodePS2AllMatSetCallBack(pNode, 2, reinterpret_cast<void *>(SkyIm3DPS2AllResEntryAllocCallBack));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateInstance));
        RxPipelineNodePS2AllMatSetCallBack(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateBridgeCallBack));
    }
    return pPipeline;
}
