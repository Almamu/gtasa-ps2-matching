#include <rpworld.h>

#include "../../src/pipe/p2/p2nodetypes.h"

typedef struct SkyMaterialPipeData
{
    RwUInt32 reserved[2];
    void *sourceObject;
    RwUInt32 reservedC[2];
    RwUInt32 instanceFlags;
    RwUInt32 reserved18[4];
    RwUInt8 vifFlags;
    RwUInt8 primitiveGroupSize;
    RwBool8 modulateMaterialColour;
} SkyMaterialPipeData;

extern RwBool func_00392DF0(SkyMaterialPipeData *data);
extern RwBool func_00396018(SkyMaterialPipeData *data);

/* The node uses the low byte of RpWorldSector::type (-1) to distinguish sectors from atomics (0x00393EBC). */
RwBool SkyMaterialInstance(SkyMaterialPipeData *data)
{
    if (*(const RwUInt8 *)data->sourceObject == (RwUInt8)-1)
        return func_00396018(data);
    return func_00392DF0(data);
}

typedef const RwUInt32 *SkyVifProgram;

/* Private data for the PS2AllMat.csl node at 0x006013C0. */
typedef struct SkyMaterialNodeData
{
    void *preInstance;
    void *allocate;
    void *instance;
    void *bridge;
    void *postMesh;
    RwUInt32 vuDataSize;
    const SkyVifProgram *vifPrograms;
    RwUInt32 numVifPrograms;
    RwUInt32 reserved20[(0xC0 - 0x20) / sizeof(RwUInt32)];
    RwInt32 stripVerticesPerBatch;
    RwUInt32 reservedC4[(0x1F8 - 0xC4) / sizeof(RwUInt32)];
    RwInt32 listVerticesPerBatch;
} SkyMaterialNodeData;

extern RxNodeDefinition D_006013C0;
extern const SkyVifProgram D_00600EC0[32];

RxNodeDefinition *func_00395758(void)
{
    return &D_006013C0;
}

RxPipelineNode *func_00395AE0(RxPipelineNode *node, RwUInt32 vuDataSize)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->vuDataSize = vuDataSize;
    return node;
}

RxPipelineNode *func_00395B10(RxPipelineNode *node, const SkyVifProgram *programs, RwUInt32 numPrograms)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (programs)
    {
        if (!numPrograms)
            return NULL;
        data->vifPrograms = programs;
        data->numVifPrograms = numPrograms;
    }
    else
    {
        data->numVifPrograms = sizeof(D_00600EC0) / sizeof(D_00600EC0[0]);
        data->vifPrograms = D_00600EC0;
    }

    return node;
}

/* Name inferred from the VU program table and count at 0x00395B60. */
const SkyVifProgram *GetSkyMaterialVifPrograms(RxPipelineNode *node, RwUInt32 *numPrograms)
{
    const SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (numPrograms)
        *numPrograms = data->numVifPrograms;
    return data->vifPrograms;
}

enum SkyMaterialCallbackType
{
    SKY_MATERIAL_PRE_INSTANCE = 1,
    SKY_MATERIAL_ALLOCATE,
    SKY_MATERIAL_INSTANCE,
    SKY_MATERIAL_BRIDGE,
    SKY_MATERIAL_POST_MESH
};

RxPipelineNode *func_00395B90(RxPipelineNode *node, RwUInt32 callbackType, void *callback)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_MATERIAL_PRE_INSTANCE:
            data->preInstance = callback;
            return node;
        case SKY_MATERIAL_ALLOCATE:
            if (!callback)
                return NULL;
            data->allocate = callback;
            return node;
        case SKY_MATERIAL_INSTANCE:
            if (!callback)
                return NULL;
            data->instance = callback;
            return node;
        case SKY_MATERIAL_BRIDGE:
            if (!callback)
                return NULL;
            data->bridge = callback;
            return node;
        case SKY_MATERIAL_POST_MESH:
            data->postMesh = callback;
            return node;
        default:
            return NULL;
    }
}

/* Callback names inferred from the light flags and material modulation state. */
typedef struct SkyLightTransform
{
    RwUInt32 reserved[4];
    RwMatrix matrix;
    RwReal firstScale;
    RwReal secondScale;
} SkyLightTransform;

extern void func_00391AD8(RpLight *light, const RwMatrix *matrix, RwReal firstScale, RwReal secondScale);

RpLight *SkyAddWorldLight(RpLight *light, void *data)
{
    if (rwObjectGetFlags(light) & rpLIGHTLIGHTWORLD)
        func_00391AD8(light, NULL, 1.0f, 1.0f);
    return light;
}

RpLight *SkyAddAtomicLight(RpLight *light, void *data)
{
    const SkyLightTransform *transform = data;
    if (rwObjectGetFlags(light) & rpLIGHTLIGHTATOMICS)
        func_00391AD8(light, &transform->matrix, transform->firstScale, transform->secondScale);
    return light;
}

RpLight *SkyAddAtomicLightOnce(RpLight *light, void *data)
{
    const SkyLightTransform *transform = data;
    if (light->lightFrame != RWSRCGLOBAL(lightFrame))
    {
        if (RpLightGetFlags(light) & rpLIGHTLIGHTATOMICS)
            func_00391AD8(light, &transform->matrix, transform->firstScale, transform->secondScale);
        light->lightFrame = RWSRCGLOBAL(lightFrame);
    }
    return light;
}

enum { rpWORLDMODULATEMATERIALCOLOR = 0x40 };

void SkySetAtomicColourModulation(const RpAtomic *atomic, SkyMaterialPipeData *data)
{
    data->modulateMaterialColour = (atomic->geometry->flags & rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
}

void SkySetSectorColourModulation(SkyMaterialPipeData *data)
{
    const RpWorld *world = (const RpWorld *)RWSRCGLOBAL(curWorld);
    data->modulateMaterialColour = (world->flags & rpWORLDMODULATEMATERIALCOLOR) != 0;
}

extern RwBool func_00394970(SkyMaterialPipeData *data);

/* The immediate-mode material pipeline at 0x00604B68 installs these two callbacks. Names inferred. */
RwBool SkyIm3DMaterialInstance(SkyMaterialPipeData *data)
{
    return func_00394970(data);
}

RwBool SkyIm3DMaterialPostMesh(SkyMaterialPipeData *data)
{
    return TRUE;
}

/* The Im3D material setup also initializes this field at 0x0039443C. Name inferred. */
void SkySetIm3DInstanceFlags(SkyMaterialPipeData *data)
{
    enum { SKY_IM3D_DEFAULT_INSTANCE_FLAGS = 0x7FFF8 };
    data->instanceFlags = SKY_IM3D_DEFAULT_INSTANCE_FLAGS;
}

/* The PS2AllMat.csl node stores this body in its definition at 0x006013C0. Name inferred. */
RwBool SkyMaterialNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return FALSE;
}

/* World-sector vertices already use world coordinates (0x00396B90). Name inferred. */
void SkySetSectorViewMatrix(RwMatrix **viewMatrix)
{
    RwCamera *camera = (RwCamera *)RWSRCGLOBAL(curCamera);
    *viewMatrix = &camera->viewMatrix;
}

typedef struct SkyMaterialCluster SkyMaterialCluster;

enum
{
    SKY_MATERIAL_CLUSTER_COUNT = 10,
    SKY_MATERIAL_TRIANGLE_BATCHES = 0x03,
    SKY_MATERIAL_LINE_BATCHES = 0x0C,
    SKY_MATERIAL_POINT_BATCHES = 0x10,
    SKY_MATERIAL_STRIP_BATCHES = 0x09,
    SKY_MATERIAL_DEFAULT_VERTICES = 0x114,
    SKY_MATERIAL_DEFAULT_BATCHES = 4
};

/* The pipeline node initializes this 0x40-byte block before configuring primitive batches (0x003957DC). */
typedef struct SkyMaterialInitData
{
    const SkyMaterialCluster *clusters[SKY_MATERIAL_CLUSTER_COUNT];
    RwUInt32 reserved[2];
    RwInt32 stripVertexCount;
    RwInt32 listVertexCount;
    RwInt32 batchCount;
    RwUInt32 flags;
} SkyMaterialInitData;

extern void *RxPipelineNodeGetInitData(RxPipelineNode *node);
extern void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size);

static inline RwBool CreateSkyMaterialInitData(RxPipelineNode *node)
{
    SkyMaterialInitData *data = RxPipelineNodeCreateInitData(node, sizeof(SkyMaterialInitData));
    RwInt32 i;
    if (data)
    {
        const SkyMaterialCluster **cluster = data->clusters;
        for (i = 0; i < SKY_MATERIAL_CLUSTER_COUNT; ++i)
            *cluster++ = NULL;
        data->flags = 0;
        data->listVertexCount = SKY_MATERIAL_DEFAULT_VERTICES;
        data->batchCount = SKY_MATERIAL_DEFAULT_BATCHES;
        data->stripVertexCount = SKY_MATERIAL_DEFAULT_VERTICES;
        return TRUE;
    }
    return FALSE;
}

RxPipelineNode *func_00395768(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
                             RwInt32 primitivesPerBatch)
{
    SkyMaterialInitData *data;
    RwInt32 listVerts;
    if (!node)
        return NULL;
    if (batchCount <= 0)
        return NULL;
    if (verticesPerBatch < 3)
        return NULL;
    if (primitivesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_LINE_BATCHES | SKY_MATERIAL_POINT_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    listVerts = (2 * batchCount) + batchCount;
    data->flags = SKY_MATERIAL_TRIANGLE_BATCHES;
    data->batchCount = batchCount;
    data->stripVertexCount = verticesPerBatch * batchCount;
    data->listVertexCount = primitivesPerBatch * listVerts;
    return node;
}

RxPipelineNode *func_00395898(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
                             RwInt32 primitivesPerBatch)
{
    SkyMaterialInitData *data;
    RwInt32 listVerts;
    if (!node)
        return NULL;
    if (batchCount <= 0)
        return NULL;
    if (verticesPerBatch < 2)
        return NULL;
    if (primitivesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_TRIANGLE_BATCHES | SKY_MATERIAL_POINT_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    listVerts = 2 * batchCount;
    data->flags = SKY_MATERIAL_LINE_BATCHES;
    data->batchCount = batchCount;
    data->stripVertexCount = verticesPerBatch * batchCount;
    data->listVertexCount = primitivesPerBatch * listVerts;
    return node;
}

RxPipelineNode *func_003959C0(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch)
{
    SkyMaterialInitData *data;
    if (!node || batchCount <= 0 || verticesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_TRIANGLE_BATCHES | SKY_MATERIAL_LINE_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    data->flags = SKY_MATERIAL_POINT_BATCHES;
    data->batchCount = batchCount;
    data->listVertexCount = verticesPerBatch * batchCount;
    return node;
}

/* Name inferred from the strip and list batch sizes used during instancing (0x003939D4 and 0x003950B4). */
RwInt32 SkyMaterialGetVerticesPerBatch(const RxPipelineNode *node, RwUInt32 flags)
{
    const SkyMaterialNodeData *data = node->privateData;
    if ((flags & SKY_MATERIAL_STRIP_BATCHES) == 0)
        return data->listVerticesPerBatch;
    return data->stripVerticesPerBatch;
}
