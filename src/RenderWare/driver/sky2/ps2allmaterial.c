#include <rpworld.h>
#include <eetypes.h>
#include <eekernel.h>

#include "../../src/pipe/p2/p2nodetypes.h"
#include "../../src/pipe/p2/baim3d.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/ps2allmat.c#1 $";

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

/* The mesh header Im3D renders from (one mesh) and its material (names invented) */
SkyIm3DMeshHeader skyIm3DMeshHeader = {{0, 1, 0, 0, 0}, {NULL, 0, NULL}};
RpMaterial skyIm3DMaterial = {NULL, {255, 255, 255, 254}, NULL, {1.0f, 1.0f, 1.0f}, 1, 0};

static RwChar _PS2AllMat_csl[] = "PS2AllMat.csl";

/* The node definition (RenderWare's static nodePS2AllMatCSL) */
RxNodeDefinition nodePS2AllMatCSL = {
    _PS2AllMat_csl,
    { SkyMaterialNodeBody, NULL, NULL, SkyMaterialPipelineNodeInit, NULL, NULL, NULL },
    { 0, NULL, NULL, 0, NULL },
    sizeof(SkyMaterialNodeData),
    rxNODEDEFCONST,
    0
};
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

/* The PS2 clusters (RenderWare's RxClPS2DMASessionRecord, RxClPS2Mesh, RxClPS2xyz ... RxClPS2user4) */
static RwChar _PS2DMAChain_csl[] = "PS2DMAChain.csl";
static RwChar _PS2LightsBlock_csl[] = "PS2LightsBlock.csl";
static RwChar _PS2DMASessionRecord_csl[] = "PS2DMASessionRecord.csl";
static RwChar _PS2Mesh_csl[] = "PS2Mesh.csl";
static RwChar _PS2xyz_csl[] = "PS2xyz.csl";
static RwChar _PS2xyzw_csl[] = "PS2xyzw.csl";
static RwChar _PS2uv_csl[] = "PS2uv.csl";
static RwChar _PS2uv2_csl[] = "PS2uv2.csl";
static RwChar _PS2rgba_csl[] = "PS2rgba.csl";
static RwChar _PS2normal_csl[] = "PS2normal.csl";
static RwChar _PS2user1_csl[] = "PS2user1.csl";
static RwChar _PS2user2_csl[] = "PS2user2.csl";
static RwChar _PS2user3_csl[] = "PS2user3.csl";
static RwChar _PS2user4_csl[] = "PS2user4.csl";

RxClusterDefinition RxClPS2DMAChain = {_PS2DMAChain_csl, 0, 0, NULL};
RxClusterDefinition RxClPS2LightsBlock = {_PS2LightsBlock_csl, 0, 0, NULL};
RxClusterDefinition RxClPS2DMASessionRecord = {_PS2DMASessionRecord_csl, 0, 0, "PS2"};
RxClusterDefinition RxClPS2Mesh = {_PS2Mesh_csl, 0, 0, "PS2"};
RxClusterDefinition RxClPS2xyz = {_PS2xyz_csl, 0, CL_V3_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2xyzw = {_PS2xyzw_csl, 0, CL_V4_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2uv = {_PS2uv_csl, 0, CL_V2_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2uv2 = {_PS2uv2_csl, 0, CL_V4_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2rgba = {_PS2rgba_csl, 0, CL_V4_8 | CL_USN | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2normal = {_PS2normal_csl, 0, CL_V4_8 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user1 = {_PS2user1_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user2 = {_PS2user2_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user3 = {_PS2user3_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user4 = {_PS2user4_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};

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

/* How the Im3D instance callback walks a primitive's vertices (name invented): vertex k of the expanded list is
 * indices[v << a[state]] + (v << b[state]), v then steps on and the state moves to the next one in `next` (two bits a
 * state). A shift of 0xFF drops the term (the index is 16 bits), and the unindexed primitives read the zero at the
 * table's start: a list is the vertices in turn, a fan is the first vertex before each pair. */
static const struct
{
    RwImVertexIndex zero;
    RwUInt8 listNext, listFirst, listA[1], listB[1], listStep[1];
    RwUInt8 fanNext, fanFirst, fanA[3], fanB[3], fanStep[3];
} SkyIm3DIndexTable = {0, 0x00, 0, {0xFF}, {0x00}, {1}, 0x09, 1, {0xFF, 0xFF, 0xFF}, {0xFF, 0x00, 0x00}, {0, 1, 0}};

/* How the world sector instance callback walks a mesh's vertices: the same table as the Im3D instance callback's
 * (SkyIm3DIndexTable), the sector code's own copy. Name invented. */
static const struct
{
    RwImVertexIndex zero;
    RwUInt8 listNext, listFirst, listA[1], listB[1], listStep[1];
    RwUInt8 fanNext, fanFirst, fanA[3], fanB[3], fanStep[3];
} SkySectorIndexTable = {0, 0x00, 0, {0xFF}, {0x00}, {1}, 0x09, 1, {0xFF, 0xFF, 0xFF}, {0xFF, 0x00, 0x00}, {0, 1, 0}};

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
/* Im3D's mesh cache: a single entry, and two words after it that nothing refers to (names invented) */
RwMeshCache skyIm3DMeshCache = {1, {NULL}};
RwUInt32 skyIm3DUnused0 = 0;
RwUInt32 skyIm3DUnused1 = 0;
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

/* The node uses the low byte of RpWorldSector::type (-1) to distinguish sectors from atomics (0x00393EBC). */
RwBool RpMeshPS2AllInstanceCallBack(SkyMaterialPipeData *data)
{
    if (*(const RwUInt8 *)data->sourceObject == (RwUInt8)-1)
        return RpWorldSectorPS2AllInstanceCallBack(data);
    return RpAtomicPS2AllInstanceCallBack(data);
}

/* 0x00393EF0 */
RwBool RpMeshPS2AllPostMeshCallBack(void)
{
    return TRUE;
}

RpLight *SkyAddAtomicLight(RpLight *light, void *data)
{
    const SkyLightTransform *transform = data;
    if (rwObjectGetFlags(light) & rpLIGHTLIGHTATOMICS)
        SkyLightsPacketAddLight(light, &transform->matrix, transform->firstScale, transform->secondScale);
    return light;
}

RpLight *SkyAddAtomicLightOnce(RpLight *light, void *data)
{
    const SkyLightTransform *transform = data;
    if (light->lightFrame != RWSRCGLOBAL(lightFrame))
    {
        if (RpLightGetFlags(light) & rpLIGHTLIGHTATOMICS)
            SkyLightsPacketAddLight(light, &transform->matrix, transform->firstScale, transform->secondScale);
        light->lightFrame = RWSRCGLOBAL(lightFrame);
    }
    return light;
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

/* nodePS2All.h's RpAtomicPS2AllMatModulateSetup, as a function. */
void SkySetAtomicColourModulation(const RpAtomic *atomic, SkyMaterialPipeData *data)
{
    data->matModulate = (atomic->geometry->flags & rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
}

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

/* The Im3D material pipelines' bridge callback: uploads the material and its state, then the instance data. Name
 * invented. Each block is one of RenderWare's bridge statement macros (RpMeshPS2AllStartVIFUploadMacro and on, as
 * DefaultPipelinePS2.cpp's bridge has them), whose MACRO_START/MACRO_STOP keep the scheduler within each.
 */
RwBool SkyIm3DPS2AllBridgeCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    /* start the VIF uploads */
    MACRO_START
    {
        RwUInt32 numInitialQW = 10;
        RwUInt32 numExtraQW = 1;

        _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
        {
            RwUInt128 ltmp;
            u_long tmp = (1 << 28) | (u_long)numInitialQW;

            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
        }
    }
    MACRO_STOP;

    /* the GIF tag */
    MACRO_START
    {
        u_long tmp;
        RwUInt128 ltmp;
        RwUInt32 prim;

        tmp = ((u_long)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        skyVertexAlpha = ps2AllPipeData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;

        prim = (RwUInt32)skyPrim_State | ps2AllPipeData->primType;
        tmp = ((u_long *)&gifTag128)[0] & ~((u_long)0x7FF << 47);
        tmp |= (u_long)(prim & 0x7FF) << 47;
        MAKE128(ltmp, ((u_long *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;

    /* the material colour */
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FB << 32) | 0x01000404;
        RwReal colScale;

        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        if (skyPrim_State & 0x10)
            colScale = 128.1f / (255.0f * 255.0f);
        else
            colScale = 1.0f / 255.0f;
        SkyUploadMatColour(&ps2AllPipeData->matCol, colScale);
    }
    MACRO_STOP;

    /* the surface properties */
    MACRO_START
    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);

        SkyUploadSurfaceProperties(ps2AllPipeData->surfProps, ps2AllPipeData->spExtra);
    }
    MACRO_STOP;

    /* the clipping information */
    MACRO_START
    {
        u_long tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = ps2AllPipeData->transType & 7;

        tmp = ((u_long)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((u_long)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }
    MACRO_STOP;

    /* the VU1 code: fogging, and the culling or clipping of the transform type */
    MACRO_START
    {
        ps2AllPipeData->vu1CodeIndex = ((ps2AllPipeData->transType & 0x10) >> 2) |
                                       ((ps2AllPipeData->transType & 0x08) >> 2) |
                                       ((ps2AllPipeData->transType & 0x20) >> 5);
    }
    MACRO_STOP;
    MACRO_START
    {
        const void *code =
            ((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vifPrograms[ps2AllPipeData->vu1CodeIndex];

        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            u_long tmp = ((u_long)(RwUInt32)code << 32) | 0x50000000;

            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = (void *)code;
        }
    }
    MACRO_STOP;

    /* Im3D's instance data is new each time (0x003948C8). A statement of its own: the game reads the instance data's
     * header before the node's VIF offset (0x003948C0-0x003948D8), which the scheduler would otherwise hoist */
    MACRO_START
    {
        rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);

        header->clrCnt = 1;
    }
    MACRO_STOP;

    /* end the VIF uploads */
    MACRO_START
    {
        rwPS2AllResEntryHeader *header = (rwPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        u_long tmp, tmp1;

        tmp = ((u_long)(RwUInt32)header->data << 32) | 0x50000000;
        tmp1 = (((u_long)((SkyMaterialNodeData *)ps2AllPipeData->matPvtData)->vuDataSize | 0x02000000) << 32) |
               0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        DI();
        header->refCnt++;
        EI();

        header->clrCnt++;
        if (header->clrCnt == 1)
            _rwDMAAddPURef(header);
    }
    MACRO_STOP;

    return TRUE;
}

/* The Im3D material pipelines' instance callback: expands the primitive's vertices into the batches of each cluster
 * the stash has. Name invented. The batch count is the function's, as the sector callback's: the colour cluster's
 * count keeps $a1 (0x00394D14). */
RwBool SkyIm3DPS2AllInstanceCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    PS2Im3DStash *stash = ps2AllPipeData->sourceObject;
    SkyPS2AllResEntryHeader *header = (SkyPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwInt32 numVerts = header->numVerts;
    const RwUInt8 *a, *b, *step;
    RwUInt32 next;
    RwInt32 first;
    RwInt32 overlap;
    const RwImVertexIndex *indices;
    RwUInt32 state;
    RwInt32 vertex;
    RwInt32 left;
    RwInt32 count;

    SkyInstanceWalkSetup(ps2AllPipeData, SkyIm3DIndexTable);

    if ((ps2AllPipeData->meshInstance & 0x10) && (stash->flags & 0x08))
    {
        SkyIm3DInstanceCluster(CL_XYZ, dst, RwReal, {
            RwV3d pos = vert->objVertex;

            *dst++ = pos.x;
            *dst++ = pos.y;
            *dst++ = pos.z;
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x80) && (stash->flags & 0x01))
    {
        SkyIm3DInstanceCluster(CL_UV, dst, RwReal, {
            *dst++ = vert->u;
            *dst++ = vert->v;
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x40) && (stash->flags & 0x10))
    {
        SkyIm3DInstanceCluster(CL_RGBA, dst, RwUInt32, {
            RwRGBA colour = vert->color;

            *dst++ = colour.red | (colour.green << 8) | (colour.blue << 16) | (colour.alpha << 24);
        });
    }

    return TRUE;
}

/* The resource entry callback of the Im3D material pipelines and of the game's own ones that rebuild their meshes
 * every frame (AtomicMaterialPipelines_overlay.cpp). */
RwResEntry *SkyIm3DPS2AllResEntryAllocCallBack(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                          RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    do
    {
        _rwDMAOpenVIFPkt(0, 0x80);
        resEntry = _rwDMAAllocPktData(size + sizeof(RwResEntry), 0);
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

/* The immediate-mode material pipeline at 0x00604B68 installs these two callbacks. Names inferred. */
RwBool SkyIm3DMaterialInstance(SkyMaterialPipeData *data)
{
    return SkyIm3DPS2AllInstanceCallBack(data);
}

RwBool SkyIm3DMaterialPostMesh(SkyMaterialPipeData *data)
{
    return TRUE;
}

void SkyIm3DPS2AllGetMeshHeaderMeshCache(PS2Im3DStash *stash, RxPS2AllPipeData *ps2AllPipeData)
{
    SkyIm3DPS2AllGetMeshHeaderMeshCacheMacro(stash, ps2AllPipeData);
}

void SkyIm3DPS2AllGatherObjMetrics(PS2Im3DStash *stash)
{
}

/* The Im3D material setup also initializes this field at 0x0039443C. Name inferred. */
void SkySetIm3DInstanceFlags(SkyMaterialPipeData *data)
{
    enum { SKY_IM3D_DEFAULT_INSTANCE_FLAGS = 0x7FFF8 };
    data->objInstance = SKY_IM3D_DEFAULT_INSTANCE_FLAGS;
}

void SkyIm3DPS2AllTransformSetup(PS2Im3DStash *stash, RwMatrix **transform)
{
    SkyIm3DPS2AllTransformSetupMacro(stash, transform);
}

void SkyIm3DPS2AllFrustumTest(PS2Im3DStash *stash, SkyFrustumTestResult *inFrustum)
{
    SkyIm3DPS2AllFrustumTestMacro(stash, inFrustum);
}

void SkyIm3DPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                                RwResEntryDestroyNotify destroyNotify)
{
    SkyIm3DPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify);
}

/* 0x00395068. Name invented. */
void SkyIm3DPS2AllGatherMeshMetrics(RxPS2AllPipeData *ps2AllPipeData)
{
}

/* PS2AllMatProcessInitData (its error messages name it): takes the clusters, batch sizes and primitive types the
 * node's init data (RxPipelineNodePS2AllMatGenerateCluster and the batch size setters) asked for. The errors are
 * formatted for RWERROR, which release builds leave out. */
RwBool PS2AllMatProcessInitData(RxPipelineNode *self)
{
    SkyMaterialNodeData *data = (SkyMaterialNodeData *)self->privateData;
    SkyMaterialInitData *initData;
    RwUInt32 numClusters = 0;
    RwUInt32 i;

    initData = RxPipelineNodeGetInitData(self);
    if (initData)
    {
        data->numBatches = (RwUInt8)initData->batchCount;
        if (!data->numBatches)
            return FALSE;

        data->stripVertexCount = initData->stripVertexCount;
        data->primTypes = initData->flags;
        data->listVertexCount = initData->listVertexCount;
        if (!data->primTypes)
            data->primTypes = SKY_MATERIAL_TRIANGLE_BATCHES;
        data->numBreakOuts = 0;

        for (i = 0; i < CL_MAXCL; i++)
        {
            const RxClusterDefinition *cluster = (const RxClusterDefinition *)initData->clusters[i];

            if (cluster)
            {
                RwUInt32 attrib = cluster->defaultAttributes;

                numClusters++;
                if (attrib & CL_ATTRIB_REQUIRED)
                {
                    data->clinfo[i].attrib = attrib;
                    if (cluster->defaultAttributes & CL_ATTRIB_PLACEHOLDER)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; cluster %s has both CL_ATTRIB_REQUIRED and "
                                           "CL_ATTRIB_PLACEHOLDER set in its attributes - illegal!"),
                                  cluster->name);
                        return FALSE;
                    }
                    switch (attrib & CL_TYPE_MASK)
                    {
                    case CL_S32:
                    case CL_V2_16:
                    case CL_V4_8:
                        data->clinfo[i].stride = 1;
                        break;
                    case CL_V2_32:
                    case CL_V4_16:
                        data->clinfo[i].stride = 2;
                        break;
                    case CL_V3_32:
                        data->clinfo[i].stride = 3;
                        break;
                    case CL_V4_32: /* a case of its own: the compare tree splits at CL_V3_32 (0x00395128) */
                    default:
                        data->clinfo[i].stride = 4;
                        break;
                    }

                    if (cluster->defaultAttributes & (CL_ATTRIB_READ | CL_ATTRIB_WRITE))
                    {
                        if (cluster->defaultAttributes & CL_ATTRIB_OPAQUE)
                        {
                            RwChar errorString[256];

                            rwsprintf(errorString,
                                      RWSTRING("PS2AllMatProcessInitData; cluster %s has both (CL_ATTRIB_READ or "
                                               "CL_ATTRIB_WRITE) and CL_ATTRIB_OPAQUE set, these are mutually "
                                               "incompatible"),
                                      cluster->name);
                            return FALSE;
                        }
                        data->breakOuts[data->numBreakOuts] = 0;
                        data->numBreakOuts++;
                    }
                    else if (i >= CL_USER1)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; user clusters must have attributes set to "
                                           "CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE or they will have no effect!"),
                                  cluster->name);
                        return FALSE;
                    }
                    else if (cluster->defaultAttributes & CL_ATTRIB_DONT_FILL)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; non-user clusters with CL_ATTRIB_DONTFILL "
                                           "attributes must also have either CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE "
                                           "attributes, or uninitialised junk will be uploaded to VU1"),
                                  cluster->name);
                        return FALSE;
                    }
                }
                else if (attrib & CL_ATTRIB_PLACEHOLDER)
                {
                    data->clinfo[i].attrib = attrib;
                    switch (attrib & CL_TYPE_MASK)
                    {
                    case CL_S32:
                    case CL_V2_16:
                    case CL_V4_8:
                        data->clinfo[i].stride = 1;
                        break;
                    case CL_V2_32:
                    case CL_V4_16:
                        data->clinfo[i].stride = 2;
                        break;
                    case CL_V3_32:
                        data->clinfo[i].stride = 3;
                        break;
                    case CL_V4_32:
                    default:
                        data->clinfo[i].stride = 4;
                        break;
                    }
                }
                else
                {
                    RwChar errorString[256];
                    RwChar clusterName[32]; /* the frame is 0x550 bytes (0x00395070) */

                    switch (i)
                    {
                    case CL_XYZ:
                        strcpy(clusterName, "XYZ");
                        break;
                    case CL_XYZUV:
                        strcpy(clusterName, "XYZW");
                        break;
                    case CL_UV:
                        strcpy(clusterName, "UV");
                        break;
                    case CL_UV2:
                        strcpy(clusterName, "UV2");
                        break;
                    case CL_RGBA:
                        strcpy(clusterName, "RGBA");
                        break;
                    case CL_NORMAL:
                        strcpy(clusterName, "Normal");
                        break;
                    case CL_USER1:
                        strcpy(clusterName, "User1");
                        break;
                    case CL_USER2:
                        strcpy(clusterName, "User2");
                        break;
                    case CL_USER3:
                        strcpy(clusterName, "User3");
                        break;
                    case CL_USER4:
                        strcpy(clusterName, "User4");
                        break;
                    default:
                        strcpy(clusterName, "!UNKNOWN!");
                        break;
                    }
                    rwsprintf(errorString, RWSTRING("PS2AllMatProcessInitData; %s cluster has unrecognised attributes"),
                              clusterName);
                    return FALSE;
                }
            }
            else
            {
                data->clinfo[i].attrib = 0;
            }
        }
    }
    else
    {
        data->numBatches = 4;
        data->stripVertexCount = 0x100;
        data->listVertexCount = 0x40;
        data->primTypes = SKY_MATERIAL_TRIANGLE_BATCHES;
    }

    if (!initData || !numClusters)
        return FALSE;

    return _rxPS2AllMatSetupVULayout(data);
}

/* RxPipelineNodePS2AllMatGenerateCluster: has the node instance a cluster of the given type. */
RxPipelineNode *RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *node, RxClusterDefinition *clusterDef, RwUInt32 type)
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
        if (!(clusterDef->defaultAttributes & CL_V3_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_XYZUV:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_UV:
        if (!(clusterDef->defaultAttributes & CL_V2_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_UV2:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_RGBA:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || !(clusterDef->defaultAttributes & CL_USN) ||
            rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_NORMAL:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    }

    if (!rwstrcmp(clusterDef->attributeSet, "PS2"))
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

RxNodeDefinition *RxNodeDefinitionGetPS2AllMat(void)
{
    return &nodePS2AllMatCSL;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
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

RxPipelineNode *RxPipelineNodePS2AllMatSetLineVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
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

RxPipelineNode *RxPipelineNodePS2AllMatSetPointListVUBufferSize(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch)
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
RwInt32 RxPipelineNodePS2AllMatGetVUBatchSize(const RxPipelineNode *node, RwUInt32 flags)
{
    const SkyMaterialNodeData *data = node->privateData;
    if ((flags & SKY_MATERIAL_STRIP_BATCHES) == 0)
        return data->listVerticesPerBatch;
    return data->stripVerticesPerBatch;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *node, RwUInt32 vuDataSize)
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

RxPipelineNode *RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *node, const SkyVifProgram *programs, RwUInt32 numPrograms)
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
        data->numVifPrograms = sizeof(skyDefaultVifPrograms) / sizeof(skyDefaultVifPrograms[0]);
        data->vifPrograms = skyDefaultVifPrograms;
    }

    return node;
}

const SkyVifProgram *RxPipelineNodePS2AllMatGetVU1CodeArray(RxPipelineNode *node, RwUInt32 *numPrograms)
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

RxPipelineNode *RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *node, RwUInt32 callbackType, void *callback)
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
    data->vifPrograms = skyDefaultVifPrograms;
    data->numVifPrograms = sizeof(skyDefaultVifPrograms) / sizeof(skyDefaultVifPrograms[0]);
    data->vuDataSize = 0x114;
    data->magicValue = 0x34F9;

    return result;
}

/* The PS2AllMat.csl node stores this body in its definition at 0x006013C0. Name inferred. */
RwBool SkyMaterialNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return FALSE;
}

RwBool RpWorldSectorPS2AllObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    RpWorldSector *sector = (RpWorldSector *)ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(sector, ps2AllPipeData);
    RpWorldSectorPS2AllObjInstanceTestMacro(ps2AllPipeData);
    RpWorldSectorPS2AllTransformSetupMacro(transform);
    SkyWorldSectorPS2AllFrustumTest(sector, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    RpWorldSectorPS2AllMatModulateSetupMacro(ps2AllPipeData);
    RpWorldSectorPS2AllLightingSetupMacro(ps2AllPipeData);

    return TRUE;
}

/* The world sector material pipelines' instance callback (RpMeshPS2AllInstanceCallBack's for sectors): expands the mesh's
 * vertices into the batches of each cluster the node uploads. Name invented.
 * The walk's state, vertex, count left and batch count are the function's variables, which the cluster macro sets
 * (as the Im3D callback's): the game keeps state in $t5 and the `state * 2` temporary in $a0 (0x003961A0) and runs
 * out of registers for numVerts, spilled next to the world (0x00396064) and reloaded in each cluster. The cluster
 * macro is plain braces, not a statement macro: a do-while's loop depth doubles the weight of each cluster's
 * `left = numVerts` (13 references to the sector's 8, global.c's allocno priority), which keeps numVerts in a
 * register and spills the sector instead. One count for all the clusters merges the preferences of its copies, so the
 * colour cluster's keeps the others' $a1 (0x00396674). The copies read the vertex through a pointer to it (the
 * array's base the first operand of the sum, 0x00396470). */
RwBool RpWorldSectorPS2AllInstanceCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    const RpWorld *world = (const RpWorld *)RWSRCGLOBAL(curWorld);
    RpWorldSector *sector = (RpWorldSector *)ps2AllPipeData->sourceObject;
    SkyPS2AllResEntryHeader *header = (SkyPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwInt32 numVerts = header->numVerts;
    const RwUInt8 *a, *b, *step;
    RwUInt32 next;
    RwInt32 first;
    RwInt32 overlap;
    const RwImVertexIndex *indices;
    RwUInt32 state;
    RwInt32 vertex;
    RwInt32 left;
    RwInt32 count;

    SkyInstanceWalkSetup(ps2AllPipeData, SkySectorIndexTable);

    if ((ps2AllPipeData->meshInstance & 0x10) && (SkySectorClusterAttrib(ps2AllPipeData, CL_XYZ) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_XYZ) & CL_ATTRIB_DONT_FILL))
    {
        const RwV3d *vertices;

        SkySectorInstanceCluster(CL_XYZ, dst, RwReal, vertices = sector->vertices, SkySectorForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x10) && (SkySectorClusterAttrib(ps2AllPipeData, CL_XYZUV) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_XYZUV) & CL_ATTRIB_DONT_FILL))
    {
        const RwV3d *vertices;

        SkySectorInstanceCluster(CL_XYZUV, dst, RwReal, vertices = sector->vertices, SkySectorForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
            *dst++ = 0.0f;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && (SkySectorClusterAttrib(ps2AllPipeData, CL_UV) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_UV) & CL_ATTRIB_DONT_FILL) && (world->flags & 0x84))
    {
        const RwTexCoords *texCoords;

        SkySectorInstanceCluster(CL_UV, dst, RwReal, texCoords = sector->texCoords[0], SkySectorForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && (SkySectorClusterAttrib(ps2AllPipeData, CL_UV2) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_UV2) & CL_ATTRIB_DONT_FILL) && (world->flags & 0x84))
    {
        const RwTexCoords *texCoords1;
        const RwTexCoords *texCoords2;

        SkySectorInstanceCluster(CL_UV2, dst, RwReal, {
            texCoords1 = sector->texCoords[0];
            texCoords2 = (world->flags & 0x80) ? sector->texCoords[1] : texCoords1;
        }, SkySectorForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords1[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
            uv = &texCoords2[index];
            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x40) && (SkySectorClusterAttrib(ps2AllPipeData, CL_RGBA) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_RGBA) & CL_ATTRIB_DONT_FILL))
    {
        const RwRGBA *preLitLum;

        SkySectorInstanceCluster(CL_RGBA, dst, RwUInt32, preLitLum = sector->preLitLum, {
            if (world->flags & 0x08)
            {
                SkySectorForBatchVertices(RwUInt16, {
                    const RwRGBA *colour = &preLitLum[index];

                    *dst++ = colour->red | (colour->green << 8) | (colour->blue << 16) | (colour->alpha << 24);
                });
            }
            else
            {
                while (count--)
                    *dst++ = 0xFF000000;
            }
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x20) && (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_DONT_FILL))
    {
        const RpVertexNormal *normals;

        SkySectorInstanceCluster(CL_NORMAL, dst, RwInt8, normals = sector->normals, {
            if (world->flags & 0x10)
            {
                if (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_OPAQUE)
                {
                    SkySectorForBatchVertices(RwInt32, {
                        const RpVertexNormal *normal = &normals[index];

                        *dst++ = normal->x;
                        *dst++ = normal->y;
                        *dst++ = normal->z;
                    });
                }
                else
                {
                    SkySectorForBatchVertices(RwInt32, {
                        const RpVertexNormal *normal = &normals[index];

                        *dst++ = normal->x;
                        *dst++ = normal->y;
                        *dst++ = normal->z;
                        *dst++ = 0;
                    });
                }
            }
            else
            {
                if (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_OPAQUE)
                {
                    while (count--)
                    {
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                    }
                }
                else
                {
                    while (count--)
                    {
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                    }
                }
            }
        });
    }

    return TRUE;
}

RpLight *SkyAddWorldLight(RpLight *light, void *data)
{
    if (rwObjectGetFlags(light) & rpLIGHTLIGHTWORLD)
        SkyLightsPacketAddLight(light, NULL, 1.0f, 1.0f);
    return light;
}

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

void SkySetSectorViewMatrix(RwMatrix **viewMatrix)
{
    RpWorldSectorPS2AllTransformSetupMacro(viewMatrix);
}

void RpWorldSectorPS2AllFrustumTest(RpWorldSector *sector, SkyFrustumTestResult *inFrustum)
{
    RpWorldSectorPS2AllFrustumTestMacro(sector, inFrustum);
}

/* nodePS2All.h's RpWorldSectorPS2AllMatModulateSetup, as a function. */
void SkySetSectorColourModulation(SkyMaterialPipeData *data)
{
    RpWorldSectorPS2AllMatModulateSetupMacro(data);
}

/* 0x00396D58 */
void RpWorldSectorPS2AllLightingSetup(RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllLightingSetupMacro(ps2AllPipeData);
}

/* 0x00396DC0. Name invented after RpAtomicPS2AllResEntryAlloc. */
RwResEntry *RpWorldSectorPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                                             RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    RpWorldSectorPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify, resEntry);

    return resEntry;
}
