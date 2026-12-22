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
extern "C" RxNodeDefinition *func_00395758();
extern "C" void func_003954D8(RxPipelineNode *, const PS2MaterialCluster *, RwUInt32);
extern "C" void func_00395768(RxPipelineNode *, RwUInt32, RwUInt32, RwUInt32);
extern "C" void func_00395AE0(RxPipelineNode *, RwUInt32);
extern "C" void func_00395B10(RxPipelineNode *, const RwUInt32 **, RwUInt32);
extern "C" void func_00395B90(RxPipelineNode *, RwUInt32, void *);
extern "C" RwBool func_00394E38(void *);
RwBool PS2Sprite2dBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteQuadsInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteQuadsBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteCornersInstance(PS2SpriteMeshData *, void **);
RwBool PS2SpriteCornersBridgeCallBack(RxPS2AllPipeData *pData);
RwBool PS2SpriteQuadsAlternateInstance(PS2SpriteMeshData *pData, void **pClusters);
RwBool PS2SpriteQuadsAlternateBridgeCallBack(RxPS2AllPipeData *pData);

extern const PS2MaterialCluster D_00601530;
extern const PS2MaterialCluster D_00601570;
extern const PS2MaterialCluster D_00601540;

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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gSprite2dXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSprite2dXyzCluster);
        memcpy(&gSprite2dRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSprite2dRgbaCluster);
        memcpy(&gSprite2dUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSprite2dUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gSprite2dUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSprite2dUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &gSprite2dXyzCluster, 0);
        func_003954D8(pNode, &gSprite2dRgbaCluster, 4);
        func_003954D8(pNode, &gSprite2dUser1Cluster, 6);
        func_003954D8(pNode, &gSprite2dUser2Cluster, 7);
        func_00395768(pNode, 4, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 120);
        gSprite2dVU1Programs[1] = vu_005CB970;
        gSprite2dVU1Programs[0] = vu_005CB3C0;
        func_00395B10(pNode, gSprite2dVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2Sprite2dInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2Sprite2dBridgeCallBack));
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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gSpriteXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteXyzCluster);
        memcpy(&gSpriteRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteRgbaCluster);
        memcpy(&gSpriteUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&gSpriteUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteUser2Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &gSpriteXyzCluster, 0);
        func_003954D8(pNode, &gSpriteRgbaCluster, 4);
        func_003954D8(pNode, &gSpriteUser1Cluster, 6);
        func_003954D8(pNode, &gSpriteUser2Cluster, 7);
        func_00395768(pNode, 4, 16, 5);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 64);
        gSpriteVU1Programs[0] = vu_005ECF20;
        func_00395B10(pNode, gSpriteVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteBridgeCallBack));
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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gSpriteQuadsXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsXyzCluster);
        memcpy(&gSpriteQuadsRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsRgbaCluster);
        memcpy(&gSpriteQuadsUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_32));

        func_003954D8(pNode, &gSpriteQuadsXyzCluster, 0);
        func_003954D8(pNode, &gSpriteQuadsRgbaCluster, 4);
        func_003954D8(pNode, &gSpriteQuadsUser1Cluster, 6);
        func_003954D8(pNode, &gSpriteQuadsUser2Cluster, 7);
        func_003954D8(pNode, &gSpriteQuadsUser3Cluster, 8);
        func_00395768(pNode, 5, 28, 9);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 140);
        gSpriteQuadsVU1Programs[0] = vu_005D31E0;
        gSpriteQuadsVU1Programs[1] = vu_005D3990;
        func_00395B10(pNode, gSpriteQuadsVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteQuadsInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteQuadsBridgeCallBack));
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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gSpriteCornersXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersXyzCluster);
        memcpy(&gSpriteCornersXyzwCluster, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersXyzwCluster);
        memcpy(&gSpriteCornersRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteCornersRgbaCluster);
        memcpy(&gSpriteCornersUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteCornersUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteCornersUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gSpriteCornersUser4Cluster, &D_006015C0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteCornersUser4Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &gSpriteCornersXyzCluster, 0);
        func_003954D8(pNode, &gSpriteCornersXyzwCluster, 1);
        func_003954D8(pNode, &gSpriteCornersRgbaCluster, 4);
        func_003954D8(pNode, &gSpriteCornersUser1Cluster, 6);
        func_003954D8(pNode, &gSpriteCornersUser2Cluster, 7);
        func_003954D8(pNode, &gSpriteCornersUser3Cluster, 8);
        func_003954D8(pNode, &gSpriteCornersUser4Cluster, 9);
        func_00395768(pNode, 7, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 84);
        gSpriteCornersVU1Programs[0] = vu_005EB040;
        gSpriteCornersVU1Programs[1] = vu_005EBEF0;
        func_00395B10(pNode, gSpriteCornersVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteCornersInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteCornersBridgeCallBack));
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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gSpriteQuadsAlternateXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateXyzCluster);
        memcpy(&gSpriteQuadsAlternateXyzwCluster, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateXyzwCluster);
        memcpy(&gSpriteQuadsAlternateRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gSpriteQuadsAlternateRgbaCluster);
        memcpy(&gSpriteQuadsAlternateUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser1Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsAlternateUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser2Cluster, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&gSpriteQuadsAlternateUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser3Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gSpriteQuadsAlternateUser4Cluster, &D_006015C0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gSpriteQuadsAlternateUser4Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &gSpriteQuadsAlternateXyzCluster, 0);
        func_003954D8(pNode, &gSpriteQuadsAlternateXyzwCluster, 1);
        func_003954D8(pNode, &gSpriteQuadsAlternateRgbaCluster, 4);
        func_003954D8(pNode, &gSpriteQuadsAlternateUser1Cluster, 6);
        func_003954D8(pNode, &gSpriteQuadsAlternateUser2Cluster, 7);
        func_003954D8(pNode, &gSpriteQuadsAlternateUser3Cluster, 8);
        func_003954D8(pNode, &gSpriteQuadsAlternateUser4Cluster, 9);
        func_00395768(pNode, 7, 25, 8);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 175);
        gSpriteQuadsAlternateVU1Programs[0] = vu_005D4360;
        func_00395B10(pNode, gSpriteQuadsAlternateVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteQuadsAlternateInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteQuadsAlternateBridgeCallBack));
    }
    return pPipeline;
}
extern const PS2MaterialCluster D_00601550;
extern const PS2MaterialCluster D_00601560;
extern const PS2MaterialCluster D_00601580;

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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gTexturedTrianglesXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesXyzCluster);
        memcpy(&gTexturedTrianglesXyzwCluster, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesXyzwCluster);
        memcpy(&gTexturedTrianglesUv2Cluster, &D_00601560, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesUv2Cluster);
        memcpy(&gTexturedTrianglesRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesRgbaCluster);
        memcpy(&gTexturedTrianglesUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gTexturedTrianglesUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser2Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesUser3Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));

        func_003954D8(pNode, &gTexturedTrianglesXyzCluster, 0);
        func_003954D8(pNode, &gTexturedTrianglesXyzwCluster, 1);
        func_003954D8(pNode, &gTexturedTrianglesUv2Cluster, 3);
        func_003954D8(pNode, &gTexturedTrianglesRgbaCluster, 4);
        func_003954D8(pNode, &gTexturedTrianglesUser1Cluster, 6);
        func_003954D8(pNode, &gTexturedTrianglesUser2Cluster, 7);
        func_003954D8(pNode, &gTexturedTrianglesUser3Cluster, 8);
        func_00395768(pNode, 7, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 210);
        gTexturedTrianglesVU1Programs[0] = vu_005D4C00;
        gTexturedTrianglesVU1Programs[1] = vu_005D5290;
        func_00395B10(pNode, gTexturedTrianglesVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesBridgeCallBack));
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
        pDefinition = func_00395758();
        if (!pDefinition)
            return NULL;

        RxLockedPipeAddFragment(pLocked, NULL, pDefinition, NULL);
        pNode = RxPipelineFindNodeByName(pLocked, pDefinition->name, NULL, NULL);
        memcpy(&gTexturedTrianglesAlternateXyzCluster, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateXyzCluster);
        memcpy(&gTexturedTrianglesAlternateXyzwCluster, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateXyzwCluster);
        memcpy(&gTexturedTrianglesAlternateUv2Cluster, &D_00601560, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateUv2Cluster);
        memcpy(&gTexturedTrianglesAlternateRgbaCluster, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(gTexturedTrianglesAlternateRgbaCluster);
        memcpy(&gTexturedTrianglesAlternateUser1Cluster, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser1Cluster, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&gTexturedTrianglesAlternateUser2Cluster, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser2Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesAlternateUser3Cluster, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(gTexturedTrianglesAlternateUser3Cluster,
            VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&gTexturedTrianglesAlternateUvCluster, &D_00601550, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(gTexturedTrianglesAlternateUvCluster);
        memcpy(&gTexturedTrianglesAlternateNormalCluster, &D_00601580, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(gTexturedTrianglesAlternateNormalCluster);

        func_003954D8(pNode, &gTexturedTrianglesAlternateXyzCluster, 0);
        func_003954D8(pNode, &gTexturedTrianglesAlternateXyzwCluster, 1);
        func_003954D8(pNode, &gTexturedTrianglesAlternateUvCluster, 2);
        func_003954D8(pNode, &gTexturedTrianglesAlternateUv2Cluster, 3);
        func_003954D8(pNode, &gTexturedTrianglesAlternateRgbaCluster, 4);
        func_003954D8(pNode, &gTexturedTrianglesAlternateNormalCluster, 5);
        func_003954D8(pNode, &gTexturedTrianglesAlternateUser1Cluster, 6);
        func_003954D8(pNode, &gTexturedTrianglesAlternateUser2Cluster, 7);
        func_003954D8(pNode, &gTexturedTrianglesAlternateUser3Cluster, 8);
        func_00395768(pNode, 9, 22, 7);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 198);
        gTexturedTrianglesAlternateVU1Programs[0] = vu_005EDDD0;
        func_00395B10(pNode, gTexturedTrianglesAlternateVU1Programs, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateBridgeCallBack));
    }
    return pPipeline;
}
