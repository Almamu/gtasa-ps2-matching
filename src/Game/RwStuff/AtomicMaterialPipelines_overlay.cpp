#include "PS2AtomicPipelineBuilder.h"
#include "PS2MaterialPipeline.h"
#include <string.h>

extern "C" RxPipeline *func_00896860();
RwBool PS2Sprite2dAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00896BA0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00896BA0, PS2Sprite2dAtomicSetup)

extern RxPipeline *gPS2Sprite2dMaterialPipeline;
extern RxPipeline *gPS2Sprite2dAtomicPipeline;

extern "C" RxPipeline *func_00896CB0();
RwBool PS2SpriteAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00896FE0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00896FE0, PS2SpriteAtomicSetup)

extern RxPipeline *gPS2SpriteMaterialPipeline;
extern RxPipeline *gPS2SpriteAtomicPipeline;

extern "C" RxPipeline *func_008970F0();
RwBool PS2SpriteQuadsAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_008974B0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_008974B0, PS2SpriteQuadsAtomicSetup)

extern RxPipeline *gPS2SpriteQuadsMaterialPipeline;
extern RxPipeline *gPS2SpriteQuadsAtomicPipeline;

extern "C" RxPipeline *func_008975C0();
RwBool PS2SpriteCornersAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00897A70(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00897A70, PS2SpriteCornersAtomicSetup)

extern RxPipeline *gPS2SpriteCornersMaterialPipeline;
extern RxPipeline *gPS2SpriteCornersAtomicPipeline;

extern "C" RxPipeline *func_00897B80();
RwBool PS2SpriteQuadsAlternateAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00898020(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00898020, PS2SpriteQuadsAlternateAtomicSetup)

extern RxPipeline *gPS2SpriteQuadsAlternateMaterialPipeline;
extern RxPipeline *gPS2SpriteQuadsAlternateAtomicPipeline;

extern "C" RxPipeline *func_00898130();
RwBool PS2TexturedTrianglesAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_008985F0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_008985F0, PS2TexturedTrianglesAtomicSetup)

extern RxPipeline *gPS2TexturedTrianglesMaterialPipeline;
extern RxPipeline *gPS2TexturedTrianglesAtomicPipeline;

extern "C" RxPipeline *func_00898700();
RwBool PS2TexturedTrianglesAlternateAtomicSetup(rwPS2AllPipeData *pData, RwMatrix **ppViewMatrix);

extern "C" RxPipeline *func_00898CE0(RxPipeline *pMaterialPipeline);
DEFINE_PS2_ATOMIC_NODE_PIPELINE(func_00898CE0, PS2TexturedTrianglesAlternateAtomicSetup)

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
    if (!CreateAtomicMaterialPair(gPS2Sprite2dMaterialPipeline, gPS2Sprite2dAtomicPipeline, func_00896860, func_00896BA0))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteMaterialPipeline, gPS2SpriteAtomicPipeline, func_00896CB0, func_00896FE0))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteQuadsMaterialPipeline, gPS2SpriteQuadsAtomicPipeline, func_008970F0, func_008974B0))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteCornersMaterialPipeline, gPS2SpriteCornersAtomicPipeline, func_008975C0, func_00897A70))
        return false;

    if (!CreateAtomicMaterialPair(gPS2SpriteQuadsAlternateMaterialPipeline, gPS2SpriteQuadsAlternateAtomicPipeline, func_00897B80, func_00898020))
        return false;

    if (!CreateAtomicMaterialPair(gPS2TexturedTrianglesMaterialPipeline, gPS2TexturedTrianglesAtomicPipeline, func_00898130, func_008985F0))
        return false;

    if (!CreateAtomicMaterialPair(gPS2TexturedTrianglesAlternateMaterialPipeline, gPS2TexturedTrianglesAlternateAtomicPipeline, func_00898700, func_00898CE0))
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

PS2MaterialCluster D_00836230;
PS2MaterialCluster D_00836240;
PS2MaterialCluster D_00836250;
PS2MaterialCluster D_00836260;
PS2MaterialCluster D_0088D140;
PS2MaterialCluster D_0088D150;
PS2MaterialCluster D_0088D160;
PS2MaterialCluster D_0088D170;
PS2MaterialCluster D_008563B0;
PS2MaterialCluster D_008563C0;
PS2MaterialCluster D_008563D0;
PS2MaterialCluster D_008563E0;
PS2MaterialCluster D_008563F0;
PS2MaterialCluster D_0088D0D0;
PS2MaterialCluster D_0088D130;
PS2MaterialCluster D_0088D100;
PS2MaterialCluster D_0088D110;
PS2MaterialCluster D_0088D120;
PS2MaterialCluster D_0088D0E0;
PS2MaterialCluster D_0088D0F0;
PS2MaterialCluster D_00856340;
PS2MaterialCluster D_008563A0;
PS2MaterialCluster D_00856370;
PS2MaterialCluster D_00856380;
PS2MaterialCluster D_00856390;
PS2MaterialCluster D_00856350;
PS2MaterialCluster D_00856360;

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
const RwUInt32 *D_006249A0[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *D_0064A4C0[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *D_00625DE0[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *D_0064A420[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *D_00625D40[32] = {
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

extern "C" RxPipeline *func_00896860()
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
        memcpy(&D_00836230, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00836230);
        memcpy(&D_00836240, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00836240);
        memcpy(&D_00836250, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00836250, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&D_00836260, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00836260, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &D_00836230, 0);
        func_003954D8(pNode, &D_00836240, 4);
        func_003954D8(pNode, &D_00836250, 6);
        func_003954D8(pNode, &D_00836260, 7);
        func_00395768(pNode, 4, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 120);
        D_006249A0[1] = vu_005CB970;
        D_006249A0[0] = vu_005CB3C0;
        func_00395B10(pNode, D_006249A0, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2Sprite2dInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2Sprite2dBridgeCallBack));
    }
    return pPipeline;
}

// Sprite material pipeline.
extern "C" RxPipeline *func_00896CB0()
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
        memcpy(&D_0088D140, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D140);
        memcpy(&D_0088D150, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D150);
        memcpy(&D_0088D160, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D160, VifUnpackCommand(VIF_UNPACK_V4_32));
        memcpy(&D_0088D170, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D170, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &D_0088D140, 0);
        func_003954D8(pNode, &D_0088D150, 4);
        func_003954D8(pNode, &D_0088D160, 6);
        func_003954D8(pNode, &D_0088D170, 7);
        func_00395768(pNode, 4, 16, 5);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 64);
        D_0064A4C0[0] = vu_005ECF20;
        func_00395B10(pNode, D_0064A4C0, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteBridgeCallBack));
    }
    return pPipeline;
}

extern "C" RxPipeline *func_008970F0()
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
        memcpy(&D_008563B0, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_008563B0);
        memcpy(&D_008563C0, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_008563C0);
        memcpy(&D_008563D0, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_008563D0, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_008563E0, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_008563E0, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_008563F0, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_008563F0, VifUnpackCommand(VIF_UNPACK_V4_32));

        func_003954D8(pNode, &D_008563B0, 0);
        func_003954D8(pNode, &D_008563C0, 4);
        func_003954D8(pNode, &D_008563D0, 6);
        func_003954D8(pNode, &D_008563E0, 7);
        func_003954D8(pNode, &D_008563F0, 8);
        func_00395768(pNode, 5, 28, 9);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 140);
        D_00625DE0[0] = vu_005D31E0;
        D_00625DE0[1] = vu_005D3990;
        func_00395B10(pNode, D_00625DE0, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteQuadsInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteQuadsBridgeCallBack));
    }
    return pPipeline;
}

// Sprite material pipeline that instances each corner separately.
extern "C" RxPipeline *func_008975C0()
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
        memcpy(&D_0088D0D0, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D0D0);
        memcpy(&D_0088D130, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D130);
        memcpy(&D_0088D100, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D100);
        memcpy(&D_0088D110, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D110, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_0088D120, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D120, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_0088D0E0, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D0E0, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&D_0088D0F0, &D_006015C0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D0F0, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &D_0088D0D0, 0);
        func_003954D8(pNode, &D_0088D130, 1);
        func_003954D8(pNode, &D_0088D100, 4);
        func_003954D8(pNode, &D_0088D110, 6);
        func_003954D8(pNode, &D_0088D120, 7);
        func_003954D8(pNode, &D_0088D0E0, 8);
        func_003954D8(pNode, &D_0088D0F0, 9);
        func_00395768(pNode, 7, 12, 4);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 84);
        D_0064A420[0] = vu_005EB040;
        D_0064A420[1] = vu_005EBEF0;
        func_00395B10(pNode, D_0064A420, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2SpriteCornersInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2SpriteCornersBridgeCallBack));
    }
    return pPipeline;
}

extern "C" RxPipeline *func_00897B80()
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
        memcpy(&D_00856340, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856340);
        memcpy(&D_008563A0, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_008563A0);
        memcpy(&D_00856370, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856370);
        memcpy(&D_00856380, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856380, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_00856390, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856390, VifUnpackCommand(VIF_UNPACK_V3_32));
        memcpy(&D_00856350, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856350, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&D_00856360, &D_006015C0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856360, VifUnpackCommand(VIF_UNPACK_V4_16));

        func_003954D8(pNode, &D_00856340, 0);
        func_003954D8(pNode, &D_008563A0, 1);
        func_003954D8(pNode, &D_00856370, 4);
        func_003954D8(pNode, &D_00856380, 6);
        func_003954D8(pNode, &D_00856390, 7);
        func_003954D8(pNode, &D_00856350, 8);
        func_003954D8(pNode, &D_00856360, 9);
        func_00395768(pNode, 7, 25, 8);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 175);
        D_00625D40[0] = vu_005D4360;
        func_00395B10(pNode, D_00625D40, 32);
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

const RwUInt32 *D_00625E80[32] = {
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390,
    vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390, vu_005CB390
};
const RwUInt32 *D_0064B520[32] = {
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

PS2MaterialCluster D_00856400;
PS2MaterialCluster D_00856410;
PS2MaterialCluster D_00856420;
PS2MaterialCluster D_00856430;
PS2MaterialCluster D_00856440;
PS2MaterialCluster D_00856450;
PS2MaterialCluster D_00856460;

// Textured triangle material pipeline.
extern "C" RxPipeline *func_00898130()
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
        memcpy(&D_00856400, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856400);
        memcpy(&D_00856410, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856410);
        memcpy(&D_00856420, &D_00601560, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856420);
        memcpy(&D_00856430, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_00856430);
        memcpy(&D_00856440, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856440, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&D_00856450, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856450, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&D_00856460, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_00856460, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));

        func_003954D8(pNode, &D_00856400, 0);
        func_003954D8(pNode, &D_00856410, 1);
        func_003954D8(pNode, &D_00856420, 3);
        func_003954D8(pNode, &D_00856430, 4);
        func_003954D8(pNode, &D_00856440, 6);
        func_003954D8(pNode, &D_00856450, 7);
        func_003954D8(pNode, &D_00856460, 8);
        func_00395768(pNode, 7, 30, 10);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 210);
        D_00625E80[0] = vu_005D4C00;
        D_00625E80[1] = vu_005D5290;
        func_00395B10(pNode, D_00625E80, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesBridgeCallBack));
    }
    return pPipeline;
}

PS2MaterialCluster D_0088D8C0;
PS2MaterialCluster D_0088D8D0;
PS2MaterialCluster D_0088D8E0;
PS2MaterialCluster D_0088D8F0;
PS2MaterialCluster D_0088D900;
PS2MaterialCluster D_0088D910;
PS2MaterialCluster D_0088D920;
PS2MaterialCluster D_0088D930;
PS2MaterialCluster D_0088D940;

// Alternate textured triangle material pipeline.
extern "C" RxPipeline *func_00898700()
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
        memcpy(&D_0088D8C0, &D_00601530, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D8C0);
        memcpy(&D_0088D8D0, &D_00601540, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D8D0);
        memcpy(&D_0088D8E0, &D_00601560, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D8E0);
        memcpy(&D_0088D8F0, &D_00601570, sizeof(PS2MaterialCluster));
        SetMaterialVertexClusterFlags(D_0088D8F0);
        memcpy(&D_0088D900, &D_00601590, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D900, VifUnpackCommand(VIF_UNPACK_V4_16));
        memcpy(&D_0088D910, &D_006015A0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D910, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&D_0088D920, &D_006015B0, sizeof(PS2MaterialCluster));
        SetPS2MaterialClusterUnpack(D_0088D920, VifUnpackCommand(VIF_UNPACK_V4_8, VIF_UNPACK_UNSIGNED));
        memcpy(&D_0088D930, &D_00601550, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(D_0088D930);
        memcpy(&D_0088D940, &D_00601580, sizeof(PS2MaterialCluster));
        SetMaterialAuxiliaryClusterFlags(D_0088D940);

        func_003954D8(pNode, &D_0088D8C0, 0);
        func_003954D8(pNode, &D_0088D8D0, 1);
        func_003954D8(pNode, &D_0088D930, 2);
        func_003954D8(pNode, &D_0088D8E0, 3);
        func_003954D8(pNode, &D_0088D8F0, 4);
        func_003954D8(pNode, &D_0088D940, 5);
        func_003954D8(pNode, &D_0088D900, 6);
        func_003954D8(pNode, &D_0088D910, 7);
        func_003954D8(pNode, &D_0088D920, 8);
        func_00395768(pNode, 9, 22, 7);

        pPipeline = RxLockedPipeUnlock(pLocked);
        pNode = RxPipelineFindNodeByName(pPipeline, pDefinition->name, NULL, NULL);
        func_00395AE0(pNode, 198);
        D_0064B520[0] = vu_005EDDD0;
        func_00395B10(pNode, D_0064B520, 32);
        func_00395B90(pNode, 1, NULL);
        func_00395B90(pNode, 2, reinterpret_cast<void *>(func_00394E38));
        func_00395B90(pNode, 3, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateInstance));
        func_00395B90(pNode, 4, reinterpret_cast<void *>(PS2TexturedTrianglesAlternateBridgeCallBack));
    }
    return pPipeline;
}
