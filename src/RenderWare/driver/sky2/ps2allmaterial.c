#include <rpworld.h>

#include "../../src/pipe/p2/p2nodetypes.h"
#include "../../src/pipe/p2/baim3d.h"

/* RenderWare's PS2All pipeline data (nodePS2All.h), handed to every PS2All and PS2AllMat callback. */
typedef struct RxPS2AllPipeData
{
    void *objPvtData;
    void *matPvtData;
    void *sourceObject;
    RpMeshHeader *meshHeader;
    RwMeshCache *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    const RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
} RxPS2AllPipeData;

typedef RxPS2AllPipeData SkyMaterialPipeData;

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
    RwUInt32 reserved1FC[(0x328 - 0x1FC) / sizeof(RwUInt32)];
    RwUInt32 unknown328; /* set to 0x34F9 by the node's pipelineNodeInit (0x00395C54) */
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

/* nodePS2All.h's RpAtomicPS2AllMatModulateSetup, as a function. */
void SkySetAtomicColourModulation(const RpAtomic *atomic, SkyMaterialPipeData *data)
{
    data->matModulate = (atomic->geometry->flags & rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
}

#define RpWorldSectorPS2AllMatModulateSetupMacro(_p2apd)                                          \
    do                                                                                             \
    {                                                                                              \
        const RpWorld *_world = (const RpWorld *)RWSRCGLOBAL(curWorld);                            \
        (_p2apd)->matModulate = (_world->flags & rpWORLDMODULATEMATERIALCOLOR) != 0;               \
    } while (0)

/* nodePS2All.h's RpWorldSectorPS2AllMatModulateSetup, as a function. */
void SkySetSectorColourModulation(SkyMaterialPipeData *data)
{
    RpWorldSectorPS2AllMatModulateSetupMacro(data);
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
    data->objInstance = SKY_IM3D_DEFAULT_INSTANCE_FLAGS;
}

/* The PS2AllMat.csl node stores this body in its definition at 0x006013C0. Name inferred. */
RwBool SkyMaterialNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return FALSE;
}

/* nodePS2All.h's RpWorldSectorPS2AllTransformSetup: world sector vertices already use world coordinates. */
#define RpWorldSectorPS2AllTransformSetupMacro(_transform)                                         \
    do                                                                                             \
    {                                                                                              \
        RwCamera *_camera = (RwCamera *)RWSRCGLOBAL(curCamera);                                    \
        *(_transform) = &_camera->viewMatrix;                                                      \
    } while (0)

void SkySetSectorViewMatrix(RwMatrix **viewMatrix)
{
    RpWorldSectorPS2AllTransformSetupMacro(viewMatrix);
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

/* RenderWare's PS2 cluster definitions (p2core.h's RxClusterDefinition): VIF unpack formats and flags in the
 * default attributes, and the name of the attribute set the definition belongs to. */
struct RxClusterDefinition
{
    RwChar *name;
    RwUInt32 defaultStride;
    RwUInt32 defaultAttributes;
    const RwChar *attributeSet;
};

enum RxPS2ClusterType
{
    CL_XYZ = 0,
    CL_XYZUV = 1,
    CL_UV = 2,
    CL_UV2 = 3,
    CL_RGBA = 4,
    CL_NORMAL = 5,
    CL_USER1 = 6,
    CL_USER2 = 7,
    CL_USER3 = 8,
    CL_USER4 = 9,
    CL_MAXCL = 10
};

#define CL_V2_32 0x64000000
#define CL_V3_32 0x68000000
#define CL_V4_32 0x6C000000
#define CL_V4_8 0x6E000000
#define CL_USN 0x00004000

/* The "PS2" attribute set the PS2 cluster definitions name (0x00601550 and on all point at this one copy).
 * TODO(#1461): most likely this file's own "PS2" literal: ee-gcc puts small literals in .sdata, and this one follows
 * PS2AllMatProcessInitData's cluster names there (0x00667BF8 on). auto-match places plain .rodata string pools but not
 * .sdata ones, so the code names the string instead. */
extern RwChar D_00667C50[];

/* RxPipelineNodePS2AllMatGenerateCluster: has the node instance a cluster of the given type. */
RxPipelineNode *func_003954D8(RxPipelineNode *node, RxClusterDefinition *clusterDef, RwUInt32 type)
{
    SkyMaterialInitData *data;

    if (!node)
        return NULL;
    if (!clusterDef)
        return NULL;
    if (type >= CL_MAXCL)
        return NULL;

    switch (type)
    {
    case CL_XYZ:
        if (!(clusterDef->defaultAttributes & CL_V3_32) || rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    case CL_XYZUV:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    case CL_UV:
        if (!(clusterDef->defaultAttributes & CL_V2_32) || rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    case CL_UV2:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    case CL_RGBA:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || !(clusterDef->defaultAttributes & CL_USN) ||
            rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    case CL_NORMAL:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || rwstrcmp(clusterDef->attributeSet, D_00667C50))
            return NULL;
        break;
    }

    if (!rwstrcmp(clusterDef->attributeSet, D_00667C50))
    {
        data = RxPipelineNodeGetInitData(node);
        if (!data)
        {
            if (!CreateSkyMaterialInitData(node))
                return NULL;
            data = RxPipelineNodeGetInitData(node);
        }

        data->clusters[type] = (const SkyMaterialCluster *)clusterDef;
    }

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

/* RenderWare's PS2All atomic helpers (the function forms of nodePS2All.h's RpAtomicPS2All* macros), which the
 * default atomic object setup callback strings together. */
extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 D_0066C3EC;
extern RwInt32 D_0066C30C;
extern RwUInt8 D_00667AC0;
extern RwMeshCache **func_0038FD98(RwMeshCache **meshCache, RwUInt32 numMeshes);
extern const RwSphere *func_00377A48(RpAtomic *atomic);
extern RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                               RwResEntryDestroyNotify destroyNotify);

/* What the frustum tests report: the object straddles the frustum and needs clipping, or is all inside. Names
 * invented; an enum, not an RwInt32, in the original (0x00394FC0 moves the flags load above the first store). */
typedef enum SkyFrustumTestResult
{
    SKYFRUSTUMCLIP = 1,
    SKYFRUSTUMINSIDE = 2
} SkyFrustumTestResult;

/* RenderWare's RpMeshHeaderFlags (rpworld.h). */
enum
{
    rpMESHHEADERTRISTRIP = 0x0001,
    rpMESHHEADERTRIFAN = 0x0002,
    rpMESHHEADERLINELIST = 0x0004,
    rpMESHHEADERPOLYLINE = 0x0008,
    rpMESHHEADERPOINTLIST = 0x0010,
    rpMESHHEADERPRIMMASK = 0x00FF,
    rpMESHHEADERUNINDEXED = 0x0100
};

/* rpworld.h, next to rpINTERPOLATORDIRTYSPHERE */
#define rpINTERPOLATORDIRTYINSTANCE 0x01

#define rpMeshCacheGetEntryRefMacro(_object, _offset, _numMeshes)                                  \
    ((*RWPLUGINOFFSET(RwMeshCache *, _object, _offset) &&                                          \
      (*RWPLUGINOFFSET(RwMeshCache *, _object, _offset))->lengthOfMeshesArray == (_numMeshes))     \
         ? RWPLUGINOFFSET(RwMeshCache *, _object, _offset)                                         \
         : func_0038FD98(RWPLUGINOFFSET(RwMeshCache *, _object, _offset), (_numMeshes)))

/* The atomic helpers are macros in RenderWare's header, each a do { } while (0) block; these are their function
 * forms. */
#define RpAtomicPS2AllGetMeshHeaderMeshCacheMacro(_atomic, _p2apd)                                 \
    do                                                                                             \
    {                                                                                              \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                      \
                                                                                                   \
        (_p2apd)->meshHeader = _geometry->mesh;                                                    \
        if (RpGeometryGetNumMorphTargets(_geometry) != 1)                                          \
            (_p2apd)->meshCache =                                                                  \
                *rpMeshCacheGetEntryRefMacro(_atomic, D_0066C3EC, _geometry->mesh->numMeshes);     \
        else                                                                                       \
            (_p2apd)->meshCache =                                                                  \
                *rpMeshCacheGetEntryRefMacro(_geometry, meshCacheGeometryOffset,                   \
                                             _geometry->mesh->numMeshes);                          \
    } while (0)

#define RpAtomicPS2AllMorphSetupMacro(_atomic, _p2apd)                                             \
    do                                                                                             \
    {                                                                                              \
        (_p2apd)->numMorphTargets = RpGeometryGetNumMorphTargets(RpAtomicGetGeometry(_atomic));    \
        if ((_p2apd)->numMorphTargets > 1)                                                         \
        {                                                                                          \
            RpInterpolator *_interpolator = &(_atomic)->interpolator;                              \
            (_p2apd)->spExtra = _interpolator->recipTime * _interpolator->position;                \
        }                                                                                          \
    } while (0)

#define RpAtomicPS2AllClearMacro(_atomic)                                                          \
    do                                                                                             \
    {                                                                                              \
        RpAtomicGetGeometry(_atomic)->lockedSinceLastInst = 0;                                     \
        (_atomic)->interpolator.flags &= ~rpINTERPOLATORDIRTYINSTANCE;                             \
    } while (0)

#define RpAtomicPS2AllTransformSetupMacro(_atomic, _transform)                                     \
    do                                                                                             \
    {                                                                                              \
        RwMatrix *_viewMatrix = &((RwCamera *)RWSRCGLOBAL(curCamera))->viewMatrix;                 \
        RwMatrixMultiply(*(_transform), RwFrameGetLTM(RpAtomicGetFrame(_atomic)), _viewMatrix);    \
    } while (0)

#define RpAtomicPS2AllFrustumTestMacro(_atomic, _inFrustum)                                        \
    do                                                                                             \
    {                                                                                              \
        const RwSphere *_sphere;                                                                   \
        const RwFrustumPlane *_frustumPlane;                                                       \
        RwUInt32 _numPlanes;                                                                       \
                                                                                                   \
        *(_inFrustum) = SKYFRUSTUMINSIDE;                                                          \
        _sphere = func_00377A48(_atomic);                                                          \
        _frustumPlane = (const RwFrustumPlane *)((const RwUInt8 *)RWSRCGLOBAL(curCamera) +         \
                                                 D_0066C30C + 0x60);                               \
        _numPlanes = 6;                                                                            \
        while (_numPlanes--)                                                                       \
        {                                                                                          \
            RwReal _dot = RwV3dDotProduct(&_sphere->center, &_frustumPlane->plane.normal);         \
            _dot -= _frustumPlane->plane.distance;                                                 \
            if (_dot > -_sphere->radius)                                                           \
            {                                                                                      \
                *(_inFrustum) = SKYFRUSTUMCLIP;                                                    \
                break;                                                                             \
            }                                                                                      \
            _frustumPlane++;                                                                       \
        }                                                                                          \
    } while (0)

#define RpAtomicPS2AllPrimTypeTransTypeSetupMacro(_p2apd, _inFrustum)                              \
    do                                                                                             \
    {                                                                                              \
        RwUInt32 _flags = (_p2apd)->meshHeader->flags;                                             \
                                                                                                   \
        if ((_flags & rpMESHHEADERTRISTRIP) == rpMESHHEADERTRISTRIP)                               \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = D_00667AC0;                                                      \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPRIMMASK) == 0 ||                                           \
                 (_flags & rpMESHHEADERTRIFAN) == rpMESHHEADERTRIFAN)                              \
        {                                                                                          \
            (_p2apd)->primType = 3;                                                                \
            (_p2apd)->transType = D_00667AC0 | 4;                                                  \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPOINTLIST) == rpMESHHEADERPOINTLIST)                        \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = D_00667AC0;                                                      \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPOLYLINE) == rpMESHHEADERPOLYLINE)                          \
        {                                                                                          \
            (_p2apd)->primType = 2;                                                                \
            (_p2apd)->transType = D_00667AC0 | 0x10;                                               \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            (_p2apd)->primType = 1;                                                                \
            (_p2apd)->transType = D_00667AC0 | 0x14;                                               \
        }                                                                                          \
                                                                                                   \
        if ((_inFrustum) != SKYFRUSTUMINSIDE)                                                      \
            (_p2apd)->transType |= 2;                                                              \
    } while (0)

/* 0x00393EF0 */
RwBool func_00393EF0(void)
{
    return TRUE;
}

void RpAtomicPS2AllGetMeshHeaderMeshCache(RpAtomic *atomic, RxPS2AllPipeData *ps2AllPipeData)
{
    RpAtomicPS2AllGetMeshHeaderMeshCacheMacro(atomic, ps2AllPipeData);
}

/* Empty without RWMETRICS. */
void RpAtomicPS2AllGatherObjMetrics(RpAtomic *atomic)
{
}

void RpAtomicPS2AllMorphSetup(RpAtomic *atomic, RxPS2AllPipeData *ps2AllPipeData)
{
    RpAtomicPS2AllMorphSetupMacro(atomic, ps2AllPipeData);
}

void RpAtomicPS2AllClear(RpAtomic *atomic)
{
    RpAtomicPS2AllClearMacro(atomic);
}

void RpAtomicPS2AllTransformSetup(RpAtomic *atomic, RwMatrix **transform)
{
    RpAtomicPS2AllTransformSetupMacro(atomic, transform);
}

void RpAtomicPS2AllFrustumTest(RpAtomic *atomic, SkyFrustumTestResult *inFrustum)
{
    RpAtomicPS2AllFrustumTestMacro(atomic, inFrustum);
}

void RpAtomicPS2AllPrimTypeTransTypeSetup(RxPS2AllPipeData *ps2AllPipeData, SkyFrustumTestResult inFrustum)
{
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
}

/* An atomic's instance data belongs to the atomic when it morphs, otherwise to its geometry; a natively instanced
 * geometry's entry comes from the heap instead of the resource arena. Macro name invented. */
#define RpAtomicPS2AllResEntryAllocMacro(_p2apd, _repEntry, _size, _destroyNotify, _resEntry)      \
    do                                                                                             \
    {                                                                                              \
        if ((_p2apd)->fastMorphing)                                                                \
        {                                                                                          \
            (_resEntry) = RwResourcesAllocateResEntry((_p2apd)->sourceObject, (_repEntry), (_size), \
                                                      (_destroyNotify));                           \
            *(_repEntry) = (_resEntry);                                                            \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            RpGeometry *_geometry = RpAtomicGetGeometry((RpAtomic *)(_p2apd)->sourceObject);       \
                                                                                                   \
            if (RpGeometryGetFlags(_geometry) & rpGEOMETRYNATIVEINSTANCE)                          \
            {                                                                                      \
                (_resEntry) = RwMalloc(sizeof(RwResEntry) + (_size), 0x3050D);                     \
                (_resEntry)->destroyNotify = (_destroyNotify);                                     \
                (_resEntry)->owner = _geometry;                                                    \
                (_resEntry)->size = (_size);                                                       \
                *(_repEntry) = (_resEntry);                                                        \
                (_resEntry)->ownerRef = (_repEntry);                                               \
                (_resEntry)->link.next = NULL;                                                     \
                (_resEntry)->link.prev = NULL;                                                     \
            }                                                                                      \
            else                                                                                   \
            {                                                                                      \
                (_resEntry) = RwResourcesAllocateResEntry(_geometry, (_repEntry), (_size),         \
                                                          (_destroyNotify));                       \
                *(_repEntry) = (_resEntry);                                                        \
            }                                                                                      \
        }                                                                                          \
    } while (0)

RwResEntry *RpAtomicPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                          RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    RpAtomicPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify, resEntry);

    return resEntry;
}

/* Empty like the GatherObjMetrics helpers (0x00394390). Name invented. */
void RpAtomicPS2AllGatherMeshMetrics(RxPS2AllPipeData *ps2AllPipeData)
{
}

/* RenderWare's PS2All world sector helpers: the function forms of nodePS2All.h's RpWorldSectorPS2All* macros. */
extern RwInt32 D_0066C3F0;

/* RenderWare's RpWorldFlags rpWORLDLIGHT and rpWORLDNATIVE (rpworld.h), and the bits of an RpWorld's flags its
 * instance key keeps. */
#define rpWORLDLIGHT 0x00000020
#define rpWORLDNATIVE 0x01000000
#define rpWORLDINSTANCEFLAGSMASK 0x9D

/* What follows each mesh's RwResEntry (rwPS2AllResEntryHeader), up to the key of what it was instanced from. */
typedef struct SkyPS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
} SkyPS2AllResEntryHeader;

#define RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(_sector, _p2apd)                            \
    do                                                                                             \
    {                                                                                              \
        (_p2apd)->meshHeader = (_sector)->mesh;                                                    \
        (_p2apd)->meshCache =                                                                      \
            *rpMeshCacheGetEntryRefMacro(_sector, D_0066C3F0, (_p2apd)->meshHeader->numMeshes);    \
    } while (0)

#define RpWorldSectorPS2AllObjInstanceTestMacro(_p2apd)                                            \
    do                                                                                             \
    {                                                                                              \
        RpWorld *_world = (RpWorld *)RWSRCGLOBAL(curWorld);                                        \
                                                                                                   \
        if (!(_world->flags & rpWORLDNATIVE))                                                      \
        {                                                                                          \
            RwResEntry *_resEntry;                                                                 \
                                                                                                   \
            (_p2apd)->objIdentifier = (_p2apd)->meshHeader->serialNum |                            \
                                      ((RwUInt8)(_world->flags & rpWORLDINSTANCEFLAGSMASK) << 16); \
            (_p2apd)->objInstance &= ~1;                                                           \
            _resEntry = (_p2apd)->meshCache->meshes[0];                                            \
            if (_resEntry)                                                                         \
            {                                                                                      \
                RwUInt32 _oldIdentifier = ((SkyPS2AllResEntryHeader *)(_resEntry + 1))->objIdentifier; \
                                                                                                   \
                if ((_p2apd)->objIdentifier != _oldIdentifier)                                     \
                {                                                                                  \
                    if ((RwUInt8)((_p2apd)->objIdentifier >> 16) != (RwUInt8)(_oldIdentifier >> 16)) \
                        (_p2apd)->objInstance |= 8;                                                \
                    else                                                                           \
                        (_p2apd)->objInstance |= 4;                                                \
                }                                                                                  \
            }                                                                                      \
        }                                                                                          \
    } while (0)

#define RpWorldSectorPS2AllFrustumTestMacro(_sector, _inFrustum)                                   \
    do                                                                                             \
    {                                                                                              \
        const RwFrustumPlane *_frustumPlane;                                                       \
        RwUInt32 _numPlanes;                                                                       \
                                                                                                   \
        *(_inFrustum) = SKYFRUSTUMINSIDE;                                                          \
        _frustumPlane = (const RwFrustumPlane *)((const RwUInt8 *)RWSRCGLOBAL(curCamera) +         \
                                                 D_0066C30C + 0x60);                               \
        _numPlanes = 6;                                                                            \
        while (_numPlanes--)                                                                       \
        {                                                                                          \
            RwV3d _corner;                                                                         \
            RwReal _dot;                                                                           \
                                                                                                   \
            _corner.x = ((const RwV3d *)&(_sector)->tightBoundingBox)[1 - _frustumPlane->closestX].x; \
            _corner.y = ((const RwV3d *)&(_sector)->tightBoundingBox)[1 - _frustumPlane->closestY].y; \
            _corner.z = ((const RwV3d *)&(_sector)->tightBoundingBox)[1 - _frustumPlane->closestZ].z; \
            _dot = RwV3dDotProduct(&_corner, &_frustumPlane->plane.normal);                        \
            _dot -= _frustumPlane->plane.distance;                                                 \
            if (_dot > 0.0f)                                                                       \
            {                                                                                      \
                *(_inFrustum) = SKYFRUSTUMCLIP;                                                    \
                break;                                                                             \
            }                                                                                      \
            _frustumPlane++;                                                                       \
        }                                                                                          \
    } while (0)

void RpWorldSectorPS2AllGetMeshHeaderMeshCache(RpWorldSector *sector, RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(sector, ps2AllPipeData);
}

void RpWorldSectorPS2AllGatherObjMetrics(RpWorldSector *sector)
{
}

void RpWorldSectorPS2AllObjInstanceTest(RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllObjInstanceTestMacro(ps2AllPipeData);
}

void RpWorldSectorPS2AllFrustumTest(RpWorldSector *sector, SkyFrustumTestResult *inFrustum)
{
    RpWorldSectorPS2AllFrustumTestMacro(sector, inFrustum);
}

/* The default world sector object setup callback, which the world sector pipeline at 0x00604B50 installs: what
 * nodePS2All.h's RpWorldSectorPS2All* helpers do, in order. Name invented after them.
 * Near miss (166/223 words, same size and flow): the original reloads the sector from ps2AllPipeData for the local
 * lights, and keeps the mesh header flags in v1 and the frustum test's result in a0 where this build picks a0 and v1.
 * Writing the frustum test as the macro keeps inFrustum in a register (the original's is on the stack), hence the
 * call, which the unit's -finline-functions inlines. */
RwBool RpWorldSectorPS2AllObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    RpWorldSector *sector = (RpWorldSector *)ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(sector, ps2AllPipeData);
    RpWorldSectorPS2AllObjInstanceTestMacro(ps2AllPipeData);
    RpWorldSectorPS2AllTransformSetupMacro(transform);
    RpWorldSectorPS2AllFrustumTest(sector, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    RpWorldSectorPS2AllMatModulateSetupMacro(ps2AllPipeData);

    /* world sectors are lit by the world's lights and their own local ones */
    if (((const RpWorld *)RWSRCGLOBAL(curWorld))->flags & rpWORLDLIGHT)
    {
        _rpWorldForAllGlobalLights(SkyAddWorldLight, NULL);
        _rpWorldSectorForAllLocalLights(sector, SkyAddWorldLight, NULL);
    }

    return TRUE;
}

/* The Im3D material pipeline's helpers: Im3D renders one mesh of the stash's primitives from a static mesh header
 * and cache. Names invented after the atomic and world sector ones. */
typedef struct SkyIm3DMeshHeader
{
    RpMeshHeader header;
    RpMesh mesh;
} SkyIm3DMeshHeader;

/* The Sky driver's globals (RWPLUGINOFFSET from the engine instance) map each RwPrimitiveType to its mesh header
 * flags. */
typedef struct SkyIm3DGlobals
{
    RwUInt8 reserved[0x27];
    RwUInt8 primTypeToMeshFlags[rwPRIMTYPEPOINTLIST + 1];
} SkyIm3DGlobals;

extern SkyIm3DMeshHeader D_00601370;
extern RpMaterial D_00601390;
extern RwMeshCache D_00667BE8;
extern RwInt32 D_0066C3C0;

#define SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(_stash, _p2apd)                                   \
    do                                                                                             \
    {                                                                                              \
        RpMesh *_mesh;                                                                             \
                                                                                                   \
        (_p2apd)->meshCache = &D_00667BE8;                                                         \
        (_p2apd)->meshHeader = &D_00601370.header;                                                 \
        D_00601370.header.totalIndicesInMesh = (_stash)->numIndices;                               \
        D_00601370.header.firstMeshOffset = 0;                                                     \
        D_00601370.header.flags = RWPLUGINOFFSET(SkyIm3DGlobals, RwEngineInstance, D_0066C3C0)     \
                                      ->primTypeToMeshFlags[(RwUInt8)(_stash)->primType];          \
        if (!(_stash)->indices)                                                                    \
            D_00601370.header.flags |= rpMESHHEADERUNINDEXED;                                      \
                                                                                                   \
        (_p2apd)->meshCache->meshes[0] = NULL;                                                     \
        _mesh = (RpMesh *)((_p2apd)->meshHeader + 1);                                              \
        _mesh->indices = (_stash)->indices;                                                        \
        _mesh->material = &D_00601390;                                                             \
        _mesh->numIndices = (_stash)->numIndices;                                                  \
    } while (0)

void SkyIm3DPS2AllGetMeshHeaderMeshCache(PS2Im3DStash *stash, RxPS2AllPipeData *ps2AllPipeData)
{
    SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(stash, ps2AllPipeData);
}

void SkyIm3DPS2AllGatherObjMetrics(PS2Im3DStash *stash)
{
}

#define SkyIm3DPS2AllTransformSetupMacro(_stash, _transform)                                       \
    do                                                                                             \
    {                                                                                              \
        RwMatrix *_ltm = (_stash)->ltm;                                                            \
        RwMatrix *_viewMatrix = &((RwCamera *)RWSRCGLOBAL(curCamera))->viewMatrix;                 \
                                                                                                   \
        if (_ltm)                                                                                  \
            RwMatrixMultiply(*(_transform), _ltm, _viewMatrix);                                    \
        else                                                                                       \
            *(_transform) = _viewMatrix;                                                           \
    } while (0)

#define SkyIm3DPS2AllFrustumTestMacro(_stash, _inFrustum)                                          \
    do                                                                                             \
    {                                                                                              \
        *(_inFrustum) = SKYFRUSTUMCLIP;                                                            \
        if ((_stash)->flags & rwIM3D_NOCLIP)                                                       \
            *(_inFrustum) = SKYFRUSTUMINSIDE;                                                      \
    } while (0)

void SkyIm3DPS2AllTransformSetup(PS2Im3DStash *stash, RwMatrix **transform)
{
    SkyIm3DPS2AllTransformSetupMacro(stash, transform);
}

void SkyIm3DPS2AllFrustumTest(PS2Im3DStash *stash, SkyFrustumTestResult *inFrustum)
{
    SkyIm3DPS2AllFrustumTestMacro(stash, inFrustum);
}

/* Im3D's instance data lives only as long as the DMA packet it is built in. */
extern RwBool func_0034E968(RwUInt32 flags, RwInt32 count);
extern RwResEntry *func_0034EF80(RwUInt32 size, RwUInt32 flags);

/* The resource entry callback of the Im3D material pipelines and of the game's own ones that rebuild their meshes
 * every frame (AtomicMaterialPipelines_overlay.cpp). */
RwResEntry *func_00394E38(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                          RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    do
    {
        func_0034E968(0, 0x80);
        resEntry = func_0034EF80(size + sizeof(RwResEntry), 0);
        *repEntry = resEntry;
        resEntry->owner = ps2AllPipeData->sourceObject;
        resEntry->size = size;
        resEntry->destroyNotify = destroyNotify;
        resEntry->link.prev = NULL;
        resEntry->link.next = NULL;
        resEntry->ownerRef = NULL;
    } while (0);

    return resEntry;
}

#define SkyIm3DPS2AllResEntryAllocMacro(_p2apd, _repEntry, _size, _destroyNotify)                  \
    do                                                                                             \
    {                                                                                              \
        RwResEntry *_resEntry;                                                                     \
                                                                                                   \
        func_0034E968(0, 0x80);                                                                    \
        _resEntry = func_0034EF80((_size) + sizeof(RwResEntry), 0);                                \
        _resEntry->owner = (_p2apd)->sourceObject;                                                 \
        _resEntry->destroyNotify = (_destroyNotify);                                               \
        *(_repEntry) = _resEntry;                                                                  \
        _resEntry->size = (_size);                                                                 \
        _resEntry->link.next = NULL;                                                               \
        _resEntry->ownerRef = NULL;                                                                \
        _resEntry->link.prev = NULL;                                                               \
    } while (0)

void SkyIm3DPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                                RwResEntryDestroyNotify destroyNotify)
{
    SkyIm3DPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify);
}

/* 0x00395068. Name invented. */
void SkyIm3DPS2AllGatherMeshMetrics(RxPS2AllPipeData *ps2AllPipeData)
{
}

/* 0x00395070, named by its own error messages: takes the clusters, batch sizes and primitive types the node's init
 * data asked for. */
extern RwBool PS2AllMatProcessInitData(RxPipelineNode *self);

/* PS2AllMat.csl's pipelineNodeInit (0x006013D0). Name invented. */
RwBool SkyMaterialPipelineNodeInit(RxPipelineNode *self)
{
    SkyMaterialNodeData *data = self->privateData;
    RwBool result = PS2AllMatProcessInitData(self);

    if (!result)
        return FALSE;

    data->preInstance = NULL;
    data->allocate = NULL;
    data->instance = NULL;
    data->bridge = NULL;
    data->postMesh = NULL;
    data->vifPrograms = D_00600EC0;
    data->numVifPrograms = sizeof(D_00600EC0) / sizeof(D_00600EC0[0]);
    data->vuDataSize = 0x114;
    data->unknown328 = 0x34F9;

    return result;
}

/* Im3D always reinstances everything (the flags SkySetIm3DInstanceFlags sets). */
/* Only RWMETRICS builds gather metrics. */
#define SkyIm3DPS2AllGatherObjMetricsMacro(_stash)                                                 \
    do                                                                                             \
    {                                                                                              \
    } while (0)

#define SkyIm3DPS2AllObjInstanceTestMacro(_p2apd)                                                  \
    do                                                                                             \
    {                                                                                              \
        (_p2apd)->objInstance = 0x7FFF8;                                                           \
    } while (0)

/* The Im3D material pipelines' object setup callback (0x00604C80). Name invented. */
RwBool SkyIm3DObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    PS2Im3DStash *stash = ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(stash, ps2AllPipeData);
    SkyIm3DPS2AllGatherObjMetricsMacro(stash);
    SkyIm3DPS2AllObjInstanceTestMacro(ps2AllPipeData);
    SkyIm3DPS2AllTransformSetupMacro(stash, transform);
    SkyIm3DPS2AllFrustumTestMacro(stash, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    ps2AllPipeData->matModulate = TRUE;

    return TRUE;
}

