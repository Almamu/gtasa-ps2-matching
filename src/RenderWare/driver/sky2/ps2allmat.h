/* What ps2allim3d.c, ps2allmaterial.c and ps2allsector.c share (RenderWare's nodePS2All.h and nodePS2AllMat.h, as
 * far as the three use them) */
#ifndef PS2ALLMAT_H
#define PS2ALLMAT_H

#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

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
    RxInstanceFlags objInstance;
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
    RxInstanceFlags meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
} RxPS2AllPipeData;

typedef RxPS2AllPipeData SkyMaterialPipeData;

extern RwBool RpAtomicPS2AllInstanceCallBack(SkyMaterialPipeData *data);
extern RwBool RpWorldSectorPS2AllInstanceCallBack(SkyMaterialPipeData *data);

typedef const RwUInt32 *SkyVifProgram;

/* RenderWare's RpMeshHeaderFlags (rpworld.h). The node's primitive types are of this enum type, not an integer:
 * PS2AllMatProcessInitData loads the init data's (0x003950B0) before storing the batch size it loaded first. */
typedef enum RpMeshHeaderFlags
{
    rpMESHHEADERTRISTRIP = 0x0001,
    rpMESHHEADERTRIFAN = 0x0002,
    rpMESHHEADERLINELIST = 0x0004,
    rpMESHHEADERPOLYLINE = 0x0008,
    rpMESHHEADERPOINTLIST = 0x0010,
    rpMESHHEADERPRIMMASK = 0x00FF,
    rpMESHHEADERUNINDEXED = 0x0100
} RpMeshHeaderFlags;

/* How the node uploads each cluster: its attributes and its stride in quadwords. The node keeps two more than
 * the ten cluster types (RenderWare's CL_MAXCL plus fast morphing's FMADD). */
typedef struct SkyClusterInstanceInfo
{
    RwUInt32 attrib;
    RwUInt32 stride;
} SkyClusterInstanceInfo;

#define SKY_MATERIAL_MAX_CLUSTERS 12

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
    SkyClusterInstanceInfo clinfo[SKY_MATERIAL_MAX_CLUSTERS]; /* PS2AllMatProcessInitData's (0x00395070) */
    RwUInt32 breakOuts[SKY_MATERIAL_MAX_CLUSTERS];
    RpMeshHeaderFlags primTypes;
    RwUInt8 reservedB4;
    RwUInt8 numBreakOuts;
    RwUInt8 numBatches;
    RwUInt8 reservedB7;
    RwUInt32 reservedB8;
    RwInt32 stripVertexCount;
    RwInt32 stripVerticesPerBatch;
    RwUInt32 reservedC4[(0x1F4 - 0xC4) / sizeof(RwUInt32)];
    RwInt32 listVertexCount;
    RwInt32 listVerticesPerBatch;
    RwUInt32 reserved1FC[(0x328 - 0x1FC) / sizeof(RwUInt32)];
    RwUInt32 magicValue; /* set to 0x34F9 by the node's pipelineNodeInit (0x00395C54) */
} SkyMaterialNodeData;

RwBool SkyMaterialNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params);
RwBool SkyMaterialPipelineNodeInit(RxPipelineNode *self);

/* The Im3D material pipeline's helpers: Im3D renders one mesh of the stash's primitives from a static mesh header
 * and cache. Names invented after the atomic and world sector ones. */
typedef struct SkyIm3DMeshHeader
{
    RpMeshHeader header;
    RpMesh mesh;
} SkyIm3DMeshHeader;

/* The mesh header Im3D renders from and its material (ps2allim3d.c) */
extern SkyIm3DMeshHeader skyIm3DMeshHeader;
extern RpMaterial skyIm3DMaterial;

extern RxNodeDefinition nodePS2AllMatCSL; /* ps2allmaterial.c */
extern const SkyVifProgram skyDefaultVifPrograms[32];

enum SkyMaterialCallbackType
{
    SKY_MATERIAL_PRE_INSTANCE = 1,
    SKY_MATERIAL_ALLOCATE,
    SKY_MATERIAL_INSTANCE,
    SKY_MATERIAL_BRIDGE,
    SKY_MATERIAL_POST_MESH
};

/* Callback names inferred from the light flags and material modulation state. */
typedef struct SkyLightTransform
{
    RwUInt32 reserved[4];
    RwMatrix matrix;
    RwReal firstScale;
    RwReal secondScale;
} SkyLightTransform;

extern void SkyLightsPacketAddLight(RpLight *light, const RwMatrix *matrix, RwReal firstScale, RwReal secondScale);

enum { rpWORLDMODULATEMATERIALCOLOR = 0x40 };

#define RpWorldSectorPS2AllMatModulateSetupMacro(_p2apd)                                          \
    do                                                                                             \
    {                                                                                              \
        const RpWorld *_world = (const RpWorld *)RWSRCGLOBAL(curWorld);                            \
        (_p2apd)->matModulate = (_world->flags & rpWORLDMODULATEMATERIALCOLOR) != 0;               \
    } while (0)

extern RwBool SkyIm3DPS2AllInstanceCallBack(SkyMaterialPipeData *data);

/* nodePS2All.h's RpWorldSectorPS2AllTransformSetup: world sector vertices already use world coordinates. */
#define RpWorldSectorPS2AllTransformSetupMacro(_transform)                                         \
    do                                                                                             \
    {                                                                                              \
        RwCamera *_camera = (RwCamera *)RWSRCGLOBAL(curCamera);                                    \
        *(_transform) = &_camera->viewMatrix;                                                      \
    } while (0)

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
    RpMeshHeaderFlags flags;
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

/* RenderWare's PS2 cluster attributes (stddef PS2 / nodePS2All.h). */
#define CL_ATTRIB_REQUIRED 0x00000001
#define CL_ATTRIB_READ 0x00000002
#define CL_ATTRIB_WRITE 0x00000004
#define CL_ATTRIB_DONT_FILL 0x00000008
#define CL_ATTRIB_PLACEHOLDER 0x00000010
#define CL_ATTRIB_OPAQUE 0x00002000
#define CL_TYPE_MASK 0xFF000000
#define CL_S32 0x60000000
#define CL_V2_16 0x65000000
#define CL_V4_16 0x6D000000

extern RwBool _rxPS2AllMatSetupVULayout(SkyMaterialNodeData *data);

/* The PS2 clusters (ps2allmaterial.c) */
extern RxClusterDefinition RxClPS2DMAChain;
extern RxClusterDefinition RxClPS2LightsBlock;
extern RxClusterDefinition RxClPS2DMASessionRecord;
extern RxClusterDefinition RxClPS2Mesh;
extern RxClusterDefinition RxClPS2xyz;
extern RxClusterDefinition RxClPS2xyzw;
extern RxClusterDefinition RxClPS2uv;
extern RxClusterDefinition RxClPS2uv2;
extern RxClusterDefinition RxClPS2rgba;
extern RxClusterDefinition RxClPS2normal;
extern RxClusterDefinition RxClPS2user1;
extern RxClusterDefinition RxClPS2user2;
extern RxClusterDefinition RxClPS2user3;
extern RxClusterDefinition RxClPS2user4;

/* RenderWare's PS2All atomic helpers (the function forms of nodePS2All.h's RpAtomicPS2All* macros), which the
 * default atomic object setup callback strings together. */
extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 meshCacheAtomicOffset;
extern RwInt32 skyCameraExt;
extern RwUInt8 skyTransType;
extern RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCache, RwUInt32 numMeshes);
extern const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);
extern RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                               RwResEntryDestroyNotify destroyNotify);

/* What the frustum tests report: the object straddles the frustum and needs clipping, or is all inside. Names
 * invented; an enum, not an RwInt32, in the original (0x00394FC0 moves the flags load above the first store). */
typedef enum SkyFrustumTestResult
{
    SKYFRUSTUMCLIP = 1,
    SKYFRUSTUMINSIDE = 2
} SkyFrustumTestResult;

/* rpworld.h, next to rpINTERPOLATORDIRTYSPHERE */
#define rpINTERPOLATORDIRTYINSTANCE 0x01

#define rpMeshCacheGetEntryRefMacro(_object, _offset, _numMeshes)                                  \
    ((*RWPLUGINOFFSET(RwMeshCache *, _object, _offset) &&                                          \
      (*RWPLUGINOFFSET(RwMeshCache *, _object, _offset))->lengthOfMeshesArray == (_numMeshes))     \
         ? RWPLUGINOFFSET(RwMeshCache *, _object, _offset)                                         \
         : _rwMeshCacheReset(RWPLUGINOFFSET(RwMeshCache *, _object, _offset), (_numMeshes)))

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
                *rpMeshCacheGetEntryRefMacro(_atomic, meshCacheAtomicOffset, _geometry->mesh->numMeshes);     \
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
        _sphere = RpAtomicGetWorldBoundingSphere(_atomic);                                         \
        _frustumPlane = (const RwFrustumPlane *)((const RwUInt8 *)RWSRCGLOBAL(curCamera) +         \
                                                 skyCameraExt + 0x60);                             \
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
        SkyFrustumTestResult _inF = (_inFrustum);                                                  \
        RwUInt32 _flags = (_p2apd)->meshHeader->flags;                                             \
                                                                                                   \
        if ((_flags & rpMESHHEADERTRISTRIP) == rpMESHHEADERTRISTRIP)                               \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPRIMMASK) == 0 ||                                           \
                 (_flags & rpMESHHEADERTRIFAN) == rpMESHHEADERTRIFAN)                              \
        {                                                                                          \
            (_p2apd)->primType = 3;                                                                \
            (_p2apd)->transType = skyTransType | 4;                                                                    \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPOINTLIST) == rpMESHHEADERPOINTLIST)                        \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & rpMESHHEADERPOLYLINE) == rpMESHHEADERPOLYLINE)                          \
        {                                                                                          \
            (_p2apd)->primType = 2;                                                                \
            (_p2apd)->transType = skyTransType | 0x10;                                                                 \
        }                                                                                          \
        else                                                                                       \
        {                                                                                          \
            (_p2apd)->primType = 1;                                                                \
            (_p2apd)->transType = skyTransType | 0x14;                                                                 \
        }                                                                                          \
                                                                                                   \
        if (_inF != SKYFRUSTUMINSIDE)                                                              \
            (_p2apd)->transType |= 2;                                                              \
    } while (0)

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

/* RenderWare's PS2All world sector helpers: the function forms of nodePS2All.h's RpWorldSectorPS2All* macros. */
extern RwInt32 meshCacheWorldSectorOffset;

/* RenderWare's RpWorldFlags rpWORLDLIGHT and rpWORLDNATIVE (rpworld.h), and the bits of an RpWorld's flags its
 * instance key keeps. */
#define rpWORLDLIGHT 0x00000020
#define rpWORLDNATIVE 0x01000000
#define rpWORLDINSTANCEFLAGSMASK 0x9D

/* RenderWare's rwPS2AllClusterQuickInfo and rwPS2AllFieldRec: a cluster's instanced data, and where its batches lie in
 * the DMA chain (offsets and strides in quadwords). */
typedef struct SkyClusterQuickInfo
{
    RwUInt128 *data;
    RwUInt32 stride;
} SkyClusterQuickInfo;

typedef struct SkyFieldRec
{
    RwInt32 numVerts;
    RwInt32 morphNumVerts;
    RwInt32 dataoffset;
    RwInt32 morphDataoffset;
    RwInt16 skip;
    RwInt16 morphSkip;
    RwInt16 reverse;
    RwUInt8 vuoffset;
    RwUInt8 pad;
} SkyFieldRec;

/* What follows each mesh's RwResEntry (rwPS2AllResEntryHeader). */
typedef struct SkyPS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
    RwUInt32 numVerts;
    RwUInt32 objIdentifier;
    RwUInt32 meshIdentifier;
    RwInt32 batchSize;
    RwInt32 numBatches;
    RwInt32 batchesPerTag;
    RwInt32 morphStart;
    RwInt32 morphFinish;
    RwInt32 morphNum;
    SkyClusterQuickInfo clquickinfo[SKY_MATERIAL_MAX_CLUSTERS];
    SkyFieldRec fieldRec[SKY_MATERIAL_MAX_CLUSTERS]; /* where each cluster's data goes in the DMA chain (0x00394A6C) */
} SkyPS2AllResEntryHeader;

#define RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(_sector, _p2apd)                            \
    do                                                                                             \
    {                                                                                              \
        (_p2apd)->meshHeader = (_sector)->mesh;                                                    \
        (_p2apd)->meshCache =                                                                      \
            *rpMeshCacheGetEntryRefMacro(_sector, meshCacheWorldSectorOffset, (_p2apd)->meshHeader->numMeshes);    \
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
                                                 skyCameraExt + 0x60);                             \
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

extern RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *data);
RpLight *SkyAddWorldLight(RpLight *light, void *data);

/* World sectors are lit by the world's lights and their own local ones. Name invented after the other
 * RpWorldSectorPS2All* helpers. */
#define RpWorldSectorPS2AllLightingSetupMacro(_p2apd)                                              \
    MACRO_START                                                                                    \
    {                                                                                              \
        RpWorldSector *_sector = (RpWorldSector *)(_p2apd)->sourceObject;                          \
                                                                                                   \
        if (((const RpWorld *)RWSRCGLOBAL(curWorld))->flags & rpWORLDLIGHT)                        \
        {                                                                                          \
            _rpWorldForAllGlobalLights(SkyAddWorldLight, NULL);                                    \
            _rpWorldSectorForAllLocalLights(_sector, SkyAddWorldLight, NULL);                      \
        }                                                                                          \
    }                                                                                              \
    MACRO_STOP

/* RenderWare's RpWorldFlag rpWORLDNATIVEINSTANCE (rpworld.h) */
#define rpWORLDNATIVEINSTANCE 0x02000000

/* A world sector's instance data belongs to the sector; a natively instanced world's entries come from the heap
 * instead of the resource arena. Macro name invented after RpAtomicPS2AllResEntryAllocMacro. */
#define RpWorldSectorPS2AllResEntryAllocMacro(_p2apd, _repEntry, _size, _destroyNotify, _resEntry)  \
    do                                                                                              \
    {                                                                                               \
        if (((const RpWorld *)RWSRCGLOBAL(curWorld))->flags & rpWORLDNATIVEINSTANCE)                \
        {                                                                                           \
            void *_owner = (_p2apd)->sourceObject;                                                  \
                                                                                                    \
            (_resEntry) = RwMalloc(sizeof(RwResEntry) + (_size), 0x3050D);                          \
            (_resEntry)->destroyNotify = (_destroyNotify);                                          \
            (_resEntry)->owner = _owner;                                                            \
            (_resEntry)->size = (_size);                                                            \
            *(_repEntry) = (_resEntry);                                                             \
            (_resEntry)->ownerRef = (_repEntry);                                                    \
            (_resEntry)->link.next = NULL;                                                          \
            (_resEntry)->link.prev = NULL;                                                          \
        }                                                                                           \
        else                                                                                        \
        {                                                                                           \
            (_resEntry) = RwResourcesAllocateResEntry((_p2apd)->sourceObject, (_repEntry), (_size),  \
                                                      (_destroyNotify));                            \
            *(_repEntry) = (_resEntry);                                                             \
        }                                                                                           \
    } while (0)

/* The default world sector object setup callback, which the world sector pipeline at 0x00604B50 installs: what
 * nodePS2All.h's RpWorldSectorPS2All* helpers do, in order. Name invented after them.
 * Writing the frustum test as the macro keeps inFrustum in a register (the original's is on the stack), hence the
 * inlined function, as ps2allatomic.c's SkyAtomicPS2AllFrustumTest. */
static inline void SkyWorldSectorPS2AllFrustumTest(RpWorldSector *sector, SkyFrustumTestResult *inFrustum)
{
    RpWorldSectorPS2AllFrustumTestMacro(sector, inFrustum);
}

/* The walk's setup for the mesh (name invented): the table's entries for the primitive type, the vertices a batch
 * repeats from the one before it, and the indices, with the two shifts swapped for an indexed mesh (the index term
 * first). Sets the caller's a, b, step, next, first, overlap and indices. TODO(#1514): a statement macro, as the
 * game's code shows: the fan arm's else label is aligned (0x003949E8, 0x003960A0) as a loop note makes it, and the
 * loop depth weighs the walk's variables up as the game's registers need (the swap puts a and b ahead of overlap,
 * global.c's allocno priority). The indices are set from the mesh first: the constant set first would give them a
 * REG_EQUIV note and double their live length (local-alloc.c's update_equiv_regs), and the game has them in $t8
 * ahead of the table's other entries */
#define SkyInstanceWalkSetup(_p2apd, _table)                                                                           \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                          \
        {                                                                                                              \
            next = (_table).fanNext;                                                                                   \
            first = (_table).fanFirst;                                                                                 \
            a = (_table).fanA;                                                                                         \
            b = (_table).fanB;                                                                                         \
            step = (_table).fanStep;                                                                                   \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            next = (_table).listNext;                                                                                  \
            first = (_table).listFirst;                                                                                \
            a = (_table).listA;                                                                                        \
            b = (_table).listB;                                                                                        \
            step = (_table).listStep;                                                                                  \
        }                                                                                                              \
                                                                                                                       \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRISTRIP)                                                        \
            overlap = 2;                                                                                               \
        else if ((_p2apd)->meshHeader->flags & rpMESHHEADERPOLYLINE)                                                   \
            overlap = 1;                                                                                               \
        else                                                                                                           \
            overlap = 0;                                                                                               \
                                                                                                                       \
        if (!((_p2apd)->meshHeader->flags & rpMESHHEADERUNINDEXED))                                                    \
        {                                                                                                              \
            const RwUInt8 *swap = a;                                                                                   \
                                                                                                                       \
            a = b;                                                                                                     \
            b = swap;                                                                                                  \
            indices = (_p2apd)->mesh->indices;                                                                         \
        }                                                                                                              \
        else                                                                                                           \
            indices = &(_table).zero;                                                                                  \
    }                                                                                                                  \
    MACRO_STOP

/* A world sector cluster's batches: _setup sets the cluster's source arrays (after the batch's start: the UV2 cluster
 * computes its batch before its second set's test, 0x003964F0), and _batch fills count vertices of the batch at _dst,
 * the last batch ending where the others do. Name invented. */
#define SkySectorInstanceCluster(_cluster, _dst, _type, _setup, _batch)                                                \
    {                                                                                                                  \
        RwUInt128 *batch = header->data + header->fieldRec[_cluster].dataoffset;                                       \
        _type *_dst = (_type *)batch;                                                                                  \
                                                                                                                       \
        _setup;                                                                                                        \
        state = 0;                                                                                                     \
        vertex = first;                                                                                                \
        left = numVerts;                                                                                               \
                                                                                                                       \
        while (left > 0)                                                                                               \
        {                                                                                                              \
            if (left <= header->batchSize)                                                                             \
            {                                                                                                          \
                count = left;                                                                                          \
                left = 0;                                                                                              \
                batch -= header->fieldRec[_cluster].reverse;                                                           \
                _dst = (_type *)batch;                                                                                 \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                count = header->fieldRec[_cluster].numVerts;                                                           \
                left -= count - overlap;                                                                               \
            }                                                                                                          \
            _batch;                                                                                                    \
            vertex -= overlap;                                                                                         \
            batch += header->fieldRec[_cluster].skip;                                                                  \
            _dst = (_type *)batch;                                                                                     \
        }                                                                                                              \
    }

/* A cluster's attributes in the node's private data. Name invented. */
#define SkySectorClusterAttrib(_p2apd, _cluster)                                                                       \
    (((const SkyMaterialNodeData *)(_p2apd)->matPvtData)->clinfo[_cluster].attrib)

/* The vertices of a batch in turn, index (of type _indexType) being each one's in the sector. The shifted term comes
 * first: the normals' 32-bit index keeps its register (0x0039688C). Name invented. */
#define SkySectorForBatchVertices(_indexType, _copy)                                                                   \
    while (count--)                                                                                                    \
    {                                                                                                                  \
        _indexType index = (_indexType)((vertex << b[state]) + indices[vertex << a[state]]);                           \
                                                                                                                       \
        _copy;                                                                                                         \
        vertex += step[state];                                                                                         \
        state = (next >> (state * 2)) & 3;                                                                             \
    }

/* The Sky driver's globals (RWPLUGINOFFSET from the engine instance) map each RwPrimitiveType to its mesh header
 * flags. */
typedef struct SkyIm3DGlobals
{
    RwUInt8 reserved[0x27];
    RwUInt8 primTypeToMeshFlags[rwPRIMTYPEPOINTLIST + 1];
} SkyIm3DGlobals;
/* Im3D's mesh cache (ps2allim3d.c) */
extern RwMeshCache skyIm3DMeshCache;
extern RwInt32 meshModule;

#define SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(_stash, _p2apd)                                   \
    do                                                                                             \
    {                                                                                              \
        RpMesh *_mesh;                                                                             \
                                                                                                   \
        (_p2apd)->meshCache = &skyIm3DMeshCache;                                                         \
        (_p2apd)->meshHeader = &skyIm3DMeshHeader.header;                                                 \
        skyIm3DMeshHeader.header.totalIndicesInMesh = (_stash)->numIndices;                               \
        skyIm3DMeshHeader.header.firstMeshOffset = 0;                                                     \
        skyIm3DMeshHeader.header.flags = RWPLUGINOFFSET(SkyIm3DGlobals, RwEngineInstance, meshModule)     \
                                      ->primTypeToMeshFlags[(RwUInt8)(_stash)->primType];          \
        if (!(_stash)->indices)                                                                    \
            skyIm3DMeshHeader.header.flags |= rpMESHHEADERUNINDEXED;                                      \
                                                                                                   \
        (_p2apd)->meshCache->meshes[0] = NULL;                                                     \
        _mesh = (RpMesh *)((_p2apd)->meshHeader + 1);                                              \
        _mesh->indices = (_stash)->indices;                                                        \
        _mesh->material = &skyIm3DMaterial;                                                             \
        _mesh->numIndices = (_stash)->numIndices;                                                  \
    } while (0)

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

/* Im3D's instance data lives only as long as the DMA packet it is built in. */
extern RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern RwResEntry *_rwDMAAllocPktData(RwUInt32 size, RwUInt32 flags);

#define SkyIm3DPS2AllResEntryAllocMacro(_p2apd, _repEntry, _size, _destroyNotify)                  \
    do                                                                                             \
    {                                                                                              \
        RwResEntry *_resEntry;                                                                     \
                                                                                                   \
        _rwDMAOpenVIFPkt(0, 0x80);                                                                    \
        _resEntry = _rwDMAAllocPktData((_size) + sizeof(RwResEntry), 0);                                \
        _resEntry->owner = (_p2apd)->sourceObject;                                                 \
        _resEntry->destroyNotify = (_destroyNotify);                                               \
        *(_repEntry) = _resEntry;                                                                  \
        _resEntry->size = (_size);                                                                 \
        _resEntry->link.next = NULL;                                                               \
        _resEntry->ownerRef = NULL;                                                                \
        _resEntry->link.prev = NULL;                                                               \
    } while (0)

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


/* eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls; the bridge disables interrupts inline, with
 * badma.c's loop (0x00394910-0x00394928: the nop between the and and the bnez, and the explicit delay slot nop). */
#undef DI
#undef EI
#define EI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile("ei");                                                                                        \
    } while (0)
/* TODO(#1424, #1488) DI() as one asm loop that reads Status into $v1 without telling the compiler (badma.c's). The
 * "memory" clobber makes it a barrier, as DI() is: an asm without outputs or clobbers flushes cse's table (the
 * header's address would then not be the node pointer's + 24 at 0x0039492C), and a declared output or $v1 clobber
 * keeps the next value out of $v1 (0x00394918-0x0039492C) */
#define DI()                                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        __asm__ volatile(".set push\n\t.set noreorder\n"                                                               \
                         "1:\n\tdi\n\tsync.p\n\tmfc0 $3, $12\n\tand $3, $3, %0\n\tnop\n\tbnez $3, 1b\n\tnop\n"          \
                         ".set pop"                                                                                    \
                         :                                                                                             \
                         : "r"(0x00010000)                                                                             \
                         : "memory");                                                                                  \
    } while (0)

/* The bridge's DMA packet: RenderWare's MAKE128 and ADD_TO_PKT (the write position at 0x0066C270). */
#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))
#define ADD_TO_PKT(_q) MACRO_START { *_rwDMAPktPtr++ = (_q); } MACRO_STOP

/* The material colour and surface properties uploads (the bridges' own functions at 0x0038E648 and 0x0038E6C0): each
 * scales four floats and packs them into a quadword, red or ambient in its lowest word, through the EE's mfc1, pexew
 * and ppacw. Those are MMI instructions ee-gcc never emits from C, so RenderWare wrote the uploads in asm, the scaling
 * with them: the products go to registers of their own, never an input's (0x003946A0-0x003946C8 and
 * 0x00394718-0x0039473C here, 0x0038E67C-0x0038E6A4 and 0x0038E6D0-0x0038E6F4 there). */
#define SkyUploadMatColour(_col, _scale)                                                                               \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwReal _red = (RwReal)(_col)->red;                                                                             \
        RwReal _green = (RwReal)(_col)->green;                                                                         \
        RwReal _blue = (RwReal)(_col)->blue;                                                                           \
        RwReal _alpha = (RwReal)(_col)->alpha;                                                                         \
        RwUInt128 _colour, _rg;                                                                                        \
        RwReal _t0, _t1;                                                                                               \
                                                                                                                       \
        __asm__ volatile("mul.s %2, %4, %5\n\tmul.s %3, %6, %7\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\t"                     \
                         "pexew %0, %0\n\tpexew %1, %1\n\t"                                                            \
                         "mul.s %2, %8, %7\n\tmul.s %3, %9, %7\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\tppacw %0, %0, %1"       \
                         : "=&r"(_colour), "=&r"(_rg), "=&f"(_t0), "=&f"(_t1)                                          \
                         : "f"(_alpha), "f"(128.1f / (255.0f * 255.0f)), "f"(_green), "f"(_scale), "f"(_blue),        \
                           "f"(_red));                                                                                 \
        ADD_TO_PKT(_colour);                                                                                           \
    }                                                                                                                  \
    MACRO_STOP

#define SkyUploadSurfaceProperties(_surfProps, _extra)                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RwReal _ambient = (_surfProps)->ambient;                                                                       \
        RwReal _specular = (_surfProps)->specular;                                                                     \
        RwReal _diffuse = (_surfProps)->diffuse;                                                                       \
        RwReal _spExtra = (_extra);                                                                                     \
        RwUInt128 _props, _as;                                                                                         \
        RwReal _t0, _t1;                                                                                               \
                                                                                                                       \
        __asm__ volatile("mul.s %3, %4, %5\n\tmfc1 %0, %6\n\tmfc1 %1, %3\n\tpexew %0, %0\n\tpexew %1, %1\n\t"        \
                         "mul.s %2, %7, %5\n\tmul.s %3, %8, %5\n\tmfc1 %0, %2\n\tmfc1 %1, %3\n\tppacw %0, %0, %1"       \
                         : "=&r"(_props), "=&r"(_as), "=&f"(_t0), "=&f"(_t1)                                           \
                         : "f"(_specular), "f"(255.00001f), "f"(_spExtra), "f"(_diffuse), "f"(_ambient));              \
        ADD_TO_PKT(_props);                                                                                            \
    }                                                                                                                  \
    MACRO_STOP

extern RwUInt128 *_rwDMAPktPtr;
extern RwBool skyAlphaTex;
extern RwBool skyVertexAlpha;
extern u_long skyPrim_State;
extern RwUInt128 gifTag128; /* the GIF tag's shadow, PRIM in bits 47-57 */
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
extern RwInt32 skyCullMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern void _rwDMAAddPURef(void *ref);

/* One cluster's batches. The walk's state, vertex, count left and batch count are the caller's variables, set again
 * for each cluster, so that global allocation colours them once for the function as the game's registers have it (306
 * instructions, the UV loop's vertices spilled as the game's are, 0x00394BD8). Plain braces, not a statement macro:
 * the loop depth of a do-while would weigh the walk's references up (global.c's allocno priority) and give the pipe
 * data and the walk table other registers */
#define SkyIm3DInstanceCluster(_cluster, _dst, _type, _copy)                                                           \
    {                                                                                                                  \
        RwUInt128 *batch = header->data + header->fieldRec[_cluster].dataoffset;                                       \
        const RxObjSpace3DVertex *verts = stash->objVerts;                                                             \
        _type *_dst = (_type *)batch;                                                                                  \
                                                                                                                       \
        state = 0;                                                                                                     \
        vertex = first;                                                                                                \
        left = numVerts;                                                                                               \
                                                                                                                       \
        while (left > 0)                                                                                               \
        {                                                                                                              \
            if (left <= header->batchSize)                                                                             \
            {                                                                                                          \
                count = left;                                                                                          \
                left = 0;                                                                                              \
                batch -= header->fieldRec[_cluster].reverse;                                                           \
                _dst = (_type *)batch;                                                                                 \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                count = header->fieldRec[_cluster].numVerts;                                                           \
                left -= count - overlap;                                                                               \
            }                                                                                                          \
            while (count--)                                                                                            \
            {                                                                                                          \
                const RxObjSpace3DVertex *vert =                                                                       \
                    &verts[(RwImVertexIndex)(indices[vertex << a[state]] + (vertex << b[state]))];                    \
                                                                                                                       \
                _copy;                                                                                                 \
                vertex += step[state];                                                                                 \
                state = (next >> (state * 2)) & 3;                                                                     \
            }                                                                                                          \
            vertex -= overlap;                                                                                         \
            batch += header->fieldRec[_cluster].skip;                                                                  \
            _dst = (_type *)batch;                                                                                     \
        }                                                                                                              \
    }

#endif /* PS2ALLMAT_H */
