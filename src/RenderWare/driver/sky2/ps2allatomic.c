#include <rpworld.h>
#include "../../src/pipe/p2/p2nodetypes.h"
#include <eetypes.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/ps2allatomic.c#1 $";

#define MAKE128(RES, MSB, LSB) __asm__("pcpyld %0, %1, %2" : "=r"(RES) : "r"((u_long)(MSB)), "r"((u_long)(LSB)))

struct rwPS2AllPipeData;
typedef RwBool (*SkyAtomicCallback)(struct rwPS2AllPipeData *, RwMatrix **);

/* The PS2All.csl node stores its setup and finalize callbacks at 0x10 and 0x14. */
typedef struct SkyAtomicNodeData
{
    RwUInt8 flags[16]; /* set up by the node's pipelineNodeInit (0x00391A48-0x00391AD0); meanings unknown */
    SkyAtomicCallback setup;
    SkyAtomicCallback finalize;
    RxPipeline *materialPipeline;
    RwUInt32 vifOffset;  /* the VU1 data's offset (0x3D0 by default) */
    RwUInt32 vifSize;    /* and the rest of the 0x3F0 qwords (0x20) */
    RwUInt128 *gifTag;   /* the quadword aligned GIF tag in the rest of the data */
    RwUInt8 storage[0x58 - 0x28];
} SkyAtomicNodeData;

enum SkyAtomicCallbackType
{
    SKY_ATOMIC_SETUP_CALLBACK = 1,
    SKY_ATOMIC_FINALIZE_CALLBACK = 2
};

/* The node definition (RenderWare's static nodePS2AllCSL): the node body at 0x00391208 and
 * PS2AllPipelineNodeInit as its pipelineNodeInit */
RwBool PS2AllNodeBody(RxPipelineNode *self, const RxPipelineNodeParam *params);

RwBool PS2AllPipelineNodeInit(RxPipelineNode *self);

static RwChar _PS2All_csl[] = "PS2All.csl";

RxNodeDefinition nodePS2AllCSL = {
    _PS2All_csl,
    { PS2AllNodeBody, NULL, NULL, PS2AllPipelineNodeInit, NULL, NULL, NULL },
    { 0, NULL, NULL, 0, NULL },
    sizeof(SkyAtomicNodeData),
    rxNODEDEFCONST,
    0
};

/* rpLIGHT* subtypes (rpworld.h) */
#define rpNALIGHTTYPE 0
#define rpLIGHTDIRECTIONAL 1
#define rpLIGHTAMBIENT 2
#define rpLIGHTPOINT 0x80
#define rpLIGHTSPOT 0x81
#define rpLIGHTSPOTSOFT 0x82

/* The lights' packet (the game's DefaultPipelinePS2.cpp writes it too) */
RwReal *gLightingPacketCursor;
RwUInt32 gLightingPacketQuadwordCount;

/* RenderWare's PS2All pipeline data (nodePS2All.h), as ps2allmaterial.c has it */
typedef struct rwPS2AllPipeData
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

/* The instance data's header after its resource entry (ps2allpipe.h's rwPS2AllResEntryHeader, the members used here) */
typedef struct SkyResEntryHeader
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
} SkyResEntryHeader;

#define rxINSTANCEINPUTDATACHANGE 0x08 /* rwPS2AllInstanceFlags: the mesh changed */
#define rpMESHHEADERTRIFAN 0x0002     /* RpMeshHeaderFlags, as ps2allmaterial.c has it */

/* A mesh's vertex count as instanced: a fan's indices expanded to a list's, three for each triangle after the first
 * two. A statement of its own: the game works the instance header out first (0x00393E1C-0x00393E24) */
#define SkyMeshGetNumVertsMacro(_numVerts, _p2apd)                                                                      \
    MACRO_START                                                                                                         \
    {                                                                                                                   \
        (_numVerts) = (_p2apd)->mesh->numIndices;                                                                       \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                           \
            (_numVerts) = ((_numVerts) - 2) * 3;                                                                        \
    }                                                                                                                   \
    MACRO_STOP

/* RpMeshPS2AllTestMeshIDMacro: a mesh whose mesh header flags changed since it was instanced is reinstanced */
#define SkyMeshTestMeshIDMacro(_p2apd)                                                                                 \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        SkyResEntryHeader *_header = (SkyResEntryHeader *)(*(_p2apd)->cacheEntryRef + 1);                              \
                                                                                                                       \
        (_p2apd)->meshIdentifier = (_p2apd)->meshHeader->flags;                                                        \
        if ((_p2apd)->meshIdentifier != _header->meshIdentifier)                                                       \
            (_p2apd)->meshInstance |= rxINSTANCEINPUTDATACHANGE;                                                       \
    }                                                                                                                  \
    MACRO_STOP

#define rpWORLDNATIVEINSTANCE 0x02000000 /* RpWorldFlag (rpworld.h) */

extern RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                               RwResEntryDestroyNotify destroyNotify);

/* Native instances use the heap, while ordinary instances use the resource arena. The allocation macros' names
 * are invented. The separate sector and atomic statement macros are inferred from the callback's saved registers
 * and exit-block layout (0x00392658-0x0039274C): gcc moves the geometry's native allocation ahead of its tests and
 * shares the resource-arena calls. Publish the entry after initializing it; the resEntry->ownerRef member store is
 * scheduled into the exit branch's delay slot (0x003926F0).
 * The atomic macro updates its owner argument to the geometry when fast morphing is disabled. */
#define SkyPS2AllSectorResEntryAllocMacro(_owner, _repEntry, _size, _destroyNotify)                               \
    MACRO_START                                                                                                   \
    {                                                                                                             \
        if (((RpWorld *)RWSRCGLOBAL(curWorld))->flags & rpWORLDNATIVEINSTANCE)                                    \
        {                                                                                                         \
            RwResEntry *resEntry = RwMalloc(sizeof(RwResEntry) + (_size), 0x3050D);                               \
                                                                                                                  \
            resEntry->destroyNotify = (_destroyNotify);                                                           \
            resEntry->owner = (_owner);                                                                           \
            resEntry->size = (_size);                                                                             \
            resEntry->link.next = NULL;                                                                           \
            resEntry->link.prev = NULL;                                                                           \
            resEntry->ownerRef = (_repEntry);                                                                     \
            *(_repEntry) = resEntry;                                                                              \
        }                                                                                                         \
        else                                                                                                      \
            *(_repEntry) = RwResourcesAllocateResEntry((_owner), (_repEntry), (_size), (_destroyNotify));         \
    }                                                                                                             \
    MACRO_STOP

#define SkyPS2AllAtomicResEntryAllocMacro(_ps2AllPipeData, _owner, _repEntry, _size, _destroyNotify)              \
    MACRO_START                                                                                                   \
    {                                                                                                             \
        if ((_ps2AllPipeData)->fastMorphing)                                                                      \
            *(_repEntry) = RwResourcesAllocateResEntry((_owner), (_repEntry), (_size), (_destroyNotify));         \
        else                                                                                                      \
        {                                                                                                         \
            (_owner) = RpAtomicGetGeometry((RpAtomic *)(_owner));                                                 \
            if (RpGeometryGetFlags((RpGeometry *)(_owner)) & rpGEOMETRYNATIVEINSTANCE)                            \
            {                                                                                                     \
                RwResEntry *resEntry = RwMalloc(sizeof(RwResEntry) + (_size), 0x3050D);                           \
                                                                                                                  \
                resEntry->destroyNotify = (_destroyNotify);                                                       \
                resEntry->owner = (_owner);                                                                       \
                resEntry->size = (_size);                                                                         \
                resEntry->link.next = NULL;                                                                       \
                resEntry->link.prev = NULL;                                                                       \
                resEntry->ownerRef = (_repEntry);                                                                 \
                *(_repEntry) = resEntry;                                                                          \
            }                                                                                                     \
            else                                                                                                  \
                *(_repEntry) = RwResourcesAllocateResEntry((_owner), (_repEntry), (_size), (_destroyNotify));     \
        }                                                                                                         \
    }                                                                                                             \
    MACRO_STOP

/* rwPS2AllInstanceFlags and the rest the instance test needs (nodePS2All.h, rpworld.h) */
#define rxINSTANCEDONTINSTANCE 0x01
#define rxINSTANCEINPUTINSTANCE 0x02
#define rxINSTANCECONGRUENTINSTANCE 0x04
#define rxINSTANCEFULLINSTANCE 0x08
#define rpINTERPOLATORDIRTYINSTANCE 0x01
#define rpGEOMETRYINSTANCEFLAGSMASK 0x9F /* the geometry flags an atomic's instance key keeps */

/* RpAtomicPS2AllObjInstanceTest: what of an atomic needs instancing again. The instance key keeps the mesh header's
 * serial number, the geometry's flags RenderWare instances by and its morph target count; a geometry's locks since
 * the last instance and a dirty interpolator add to it. */
#define RpAtomicPS2AllObjInstanceTestMacro(_atomic, _p2apd)                                                            \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                                          \
                                                                                                                       \
        if (!(RpGeometryGetFlags(_geometry) & rpGEOMETRYNATIVE))                                                       \
        {                                                                                                              \
            RwResEntry *_resEntry;                                                                                     \
                                                                                                                       \
            (_p2apd)->objIdentifier = (_p2apd)->meshHeader->serialNum |                                                \
                                      ((RwUInt8)(_geometry->flags & rpGEOMETRYINSTANCEFLAGSMASK) << 16) |              \
                                      ((RwUInt8)RpGeometryGetNumMorphTargets(_geometry) << 24);                        \
            (_p2apd)->objInstance &= ~rxINSTANCEDONTINSTANCE;                                                          \
            _resEntry = (_p2apd)->meshCache->meshes[0];                                                                \
            if (_resEntry)                                                                                             \
            {                                                                                                          \
                SkyResEntryHeader *_header = (SkyResEntryHeader *)(_resEntry + 1);                                     \
                RpInterpolator *_interpolator = &(_atomic)->interpolator;                                              \
                                                                                                                       \
                if ((_p2apd)->objIdentifier != _header->objIdentifier)                                                 \
                {                                                                                                      \
                    if ((RwUInt8)((_p2apd)->objIdentifier >> 16) != (RwUInt8)(_header->objIdentifier >> 16) ||         \
                        (RwUInt8)((_p2apd)->objIdentifier >> 24) != (RwUInt8)(_header->objIdentifier >> 24))          \
                        (_p2apd)->objInstance |= rxINSTANCEFULLINSTANCE;                                               \
                    else                                                                                               \
                        (_p2apd)->objInstance |= rxINSTANCECONGRUENTINSTANCE;                                          \
                }                                                                                                      \
                if (_geometry->lockedSinceLastInst)                                                                    \
                {                                                                                                      \
                    if (_geometry->lockedSinceLastInst & rpGEOMETRYLOCKPOLYGONS)                                       \
                        (_p2apd)->objInstance |= rxINSTANCEFULLINSTANCE;                                               \
                    else                                                                                               \
                        (_p2apd)->objInstance |= rxINSTANCEINPUTINSTANCE | (_geometry->lockedSinceLastInst << 3);      \
                }                                                                                                      \
                if (_interpolator->flags & rpINTERPOLATORDIRTYINSTANCE)                                       \
                {                                                                                                      \
                    if (_header->morphFinish != _interpolator->endMorphTarget ||                              \
                        _header->morphStart != _interpolator->startMorphTarget)                               \
                        (_p2apd)->objInstance |= rxINSTANCECONGRUENTINSTANCE;                                          \
                }                                                                                                      \
            }                                                                                                          \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* RenderWare's PS2All atomic helpers, nodePS2All.h's RpAtomicPS2All* macros, as skinsky2.c and ps2allmaterial.c have
 * them, and what they need */
extern RwInt32 meshCacheGeometryOffset;
extern RwInt32 meshCacheAtomicOffset;
extern RwInt32 skyCameraExt;
extern RwUInt8 skyTransType;
extern RwMeshCache **_rwMeshCacheReset(RwMeshCache **meshCache, RwUInt32 numMeshes);
extern const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);
extern RpLight *SkyAddAtomicLight(RpLight *light, void *data);
extern RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *data);

typedef enum SkyFrustumTestResult
{
    SKYFRUSTUMCLIP = 1,
    SKYFRUSTUMINSIDE = 2
} SkyFrustumTestResult;

/* SkyAddAtomicLight's data: the first mesh's surface properties, the inverse of the atomic's frame and its scales */
typedef struct SkyLightTransform
{
    const RwSurfaceProperties *surfaceProps;
    RwUInt32 reserved[3];
    RwMatrix matrix;
    RwReal firstScale;
    RwReal secondScale;
} SkyLightTransform;

/* the links tying atomics and lights to the world sectors they're in (as baworldapi.c has them) */
typedef struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
} RpTie;

typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
} RpLightTie;

#define rpMeshCacheGetEntryRefMacro(_object, _offset, _numMeshes)                                  \
    ((*RWPLUGINOFFSET(RwMeshCache *, _object, _offset) &&                                          \
      (*RWPLUGINOFFSET(RwMeshCache *, _object, _offset))->lengthOfMeshesArray == (_numMeshes))     \
         ? RWPLUGINOFFSET(RwMeshCache *, _object, _offset)                                         \
         : _rwMeshCacheReset(RWPLUGINOFFSET(RwMeshCache *, _object, _offset), (_numMeshes)))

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
        (_atomic)->interpolator.flags &= ~1;                                                       \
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
        RwUInt32 _flags = (_p2apd)->meshHeader->flags;                                             \
                                                                                                   \
        if ((_flags & 1) == 1)                                                                     \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & 0xFF) == 0 || (_flags & 2) == 2)                                        \
        {                                                                                          \
            (_p2apd)->primType = 3;                                                                \
            (_p2apd)->transType = skyTransType | 4;                                                                    \
        }                                                                                          \
        else if ((_flags & 0x10) == 0x10)                                                          \
        {                                                                                          \
            (_p2apd)->primType = 4;                                                                \
            (_p2apd)->transType = skyTransType;                                                                        \
        }                                                                                          \
        else if ((_flags & 8) == 8)                                                                \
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
        if ((_inFrustum) != SKYFRUSTUMINSIDE)                                                      \
            (_p2apd)->transType |= 2;                                                              \
    } while (0)

#define RpAtomicPS2AllMatModulateSetupMacro(_atomic, _p2apd)                                       \
    ((_p2apd)->matModulate =                                                                       \
         (RpGeometryGetFlags(RpAtomicGetGeometry(_atomic)) & rpGEOMETRYMODULATEMATERIALCOLOR) ? TRUE : FALSE)

/* The atomic's lighting: the world's global lights, then each local light of the sectors the atomic is in that reaches
 * its bounding sphere, once each (RWSRCGLOBAL(lightFrame)), as RenderWare's other drivers light an atomic. Name
 * invented after the other RpAtomicPS2All* helpers.
 * The scale's square root is the sqrt.s as an asm statement of its own, not rwSqrtMacro: the macro's do-while would
 * keep the comparison's zero after the root, where the game makes it before (it takes $f1 with the dot product in
 * $f0, the root $f2: 0x003920C0). The sqrt.s itself is one ee-gcc can't emit (its sqrtf is MIPS IV's encoding, which
 * the EE reads as c1 0x10044). TODO(#1509): RenderWare's form of this square root is unknown. */
#define RpAtomicPS2AllLightingSetupMacro(_p2apd)                                                   \
    MACRO_START                                                                                    \
    {                                                                                              \
        RpAtomic *_atomic = (RpAtomic *)(_p2apd)->sourceObject;                                    \
        RpGeometry *_geometry = RpAtomicGetGeometry(_atomic);                                      \
                                                                                                   \
        if (RpGeometryGetFlags(_geometry) & rpGEOMETRYLIGHT)                                       \
        {                                                                                          \
            SkyLightTransform _lighting;                                                           \
            RwMatrix *_ltm;                                                                        \
            RwLLLink *_curSector, *_endSector;                                                     \
                                                                                                   \
            RWSRCGLOBAL(lightFrame)++;                                                             \
            _ltm = RwFrameGetLTM(RpAtomicGetFrame(_atomic));                                       \
            RwMatrixInvert(&_lighting.matrix, _ltm);                                               \
            if ((rwMatrixGetFlags(_ltm) & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)            \
            {                                                                                      \
                _lighting.firstScale = 1.0f;                                                       \
                _lighting.secondScale = 1.0f;                                                      \
            }                                                                                      \
            else                                                                                   \
            {                                                                                      \
                RwReal _length2 = RwV3dDotProduct(&_lighting.matrix.at, &_lighting.matrix.at);     \
                RwReal _length;                                                                    \
                                                                                                   \
                MACRO_START                                                                        \
                {                                                                                  \
                    __asm__("sqrt.s %0, %1" : "=f"(_length) : "f"(_length2));                      \
                    _lighting.firstScale = _length;                                                \
                    if (_length > 0.0f)                                                            \
                        _lighting.secondScale = 1.0f / _length;                                    \
                    else                                                                           \
                        _lighting.secondScale = _length;                                           \
                }                                                                                  \
                MACRO_STOP;                                                                        \
            }                                                                                      \
            _lighting.surfaceProps =                                                               \
                &((const RpMesh *)((const RwUInt8 *)(_geometry->mesh + 1) +                        \
                                   _geometry->mesh->firstMeshOffset))->material->surfaceProps;     \
            _rpWorldForAllGlobalLights(SkyAddAtomicLight, &_lighting);                             \
                                                                                                   \
            _curSector = rwLinkListGetFirstLLLink(&_atomic->llWorldSectorsInAtomic);               \
            _endSector = rwLinkListGetTerminator(&_atomic->llWorldSectorsInAtomic);                \
            while (_curSector != _endSector)                                                       \
            {                                                                                      \
                RpTie *_tie = rwLLLinkGetData(_curSector, RpTie, lWorldSectorInAtomic);            \
                RwLLLink *_curLight, *_endLight;                                                   \
                                                                                                   \
                _curLight = rwLinkListGetFirstLLLink(&_tie->worldSector->lightsInWorldSector);     \
                _endLight = rwLinkListGetTerminator(&_tie->worldSector->lightsInWorldSector);      \
                while (_curLight != _endLight)                                                     \
                {                                                                                  \
                    RpLightTie *_lightTie = rwLLLinkGetData(_curLight, RpLightTie, lightInWorldSector); \
                                                                                                   \
                    if (_lightTie->light && _lightTie->light->lightFrame != RWSRCGLOBAL(lightFrame) && \
                        (rwObjectTestFlags(_lightTie->light, rpLIGHTLIGHTATOMICS)))                \
                    {                                                                              \
                        const RwV3d *_pos;                                                         \
                        const RwSphere *_sphere;                                                   \
                        RwV3d _distanceVector;                                                     \
                        RwReal _distanceSquare, _distance;                                         \
                                                                                                   \
                        _lightTie->light->lightFrame = RWSRCGLOBAL(lightFrame);                    \
                        _pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(_lightTie->light)));   \
                        _sphere = RpAtomicGetWorldBoundingSphere(_atomic);                         \
                        RwV3dSub(&_distanceVector, &_sphere->center, _pos);                        \
                        _distanceSquare = RwV3dDotProduct(&_distanceVector, &_distanceVector);     \
                        _distance = _sphere->radius + _lightTie->light->radius;                    \
                        if (_distanceSquare < _distance * _distance &&                             \
                            rwObjectTestFlags(_lightTie->light, rpLIGHTLIGHTATOMICS))              \
                            SkyLightsPacketAddLight(_lightTie->light, &_lighting.matrix, _lighting.firstScale, \
                                          _lighting.secondScale);                                  \
                    }                                                                              \
                    _curLight = rwLLLinkGetNext(_curLight);                                        \
                }                                                                                  \
                _curSector = rwLLLinkGetNext(_curSector);                                          \
            }                                                                                      \
        }                                                                                          \
    }                                                                                              \
    MACRO_STOP

void RpAtomicPS2AllObjInstanceTest(RpAtomic *atomic, RxPS2AllPipeData *ps2AllPipeData);
void RpAtomicPS2AllLightingSetup(RxPS2AllPipeData *ps2AllPipeData);

/* The frustum test as a function (inlined): the game keeps inFrustum on the stack and stores through its address
 * (0x00392498), which the macro on a local doesn't. Name invented. */
static inline void SkyAtomicPS2AllFrustumTest(RpAtomic *atomic, SkyFrustumTestResult *inFrustum)
{
    RpAtomicPS2AllFrustumTestMacro(atomic, inFrustum);
}

/* The primitive and transform type setup as a function (inlined) too: the game reads inFrustum, the argument, before
 * the mesh header's tests (0x0039258C). Name invented. */
static inline void SkyAtomicPS2AllPrimTypeTransTypeSetup(RxPS2AllPipeData *ps2AllPipeData, SkyFrustumTestResult inFrustum)
{
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
}

/* PS2AllMat.csl's private data, the start of it (ps2allmaterial.c has it all) */
typedef struct SkyMaterialNodeData
{
    void *preInstance;
    void *allocate;
    void *instance;
    void *bridge;
    void *postMesh;
    RwUInt32 vuDataSize;
    const void **vifPrograms;
    RwUInt32 numVifPrograms;
} SkyMaterialNodeData;

#include "../../world/pipe/p2/sky2/ps2allbridge.h"
/* The node body's parameters (p2core.h) */
struct RxPipelineNodeParam
{
    void *dataParam;
    void *heap;
};

typedef RwBool (*SkyMeshCallback)(RxPS2AllPipeData *);

/* The material pipelines' private data, as far as the node body uses it */
typedef struct SkyMatNodeData
{
    SkyMeshCallback meshInstanceTest;
    void *resEntryAlloc;
    void *instance;
    SkyMeshCallback bridge;
    SkyMeshCallback postMesh;
} SkyMatNodeData;

/* the lights' upload packet: its VIF tag and up to 128 qwords of lights (name invented) */
RwUInt128 skyLightsPacket[129];
extern RwInt32 _rxPipelineGlobalsOffset;
extern RwModuleInfo resourcesModule;
extern void openVU1LightingBatch(RwMatrix *transform, RwReal *lights, RwUInt32 numQW);
extern RwBool PS2AllReInstance(RxPS2AllPipeData *ps2AllPipeData);

#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(struct { RwUInt8 pad[0x44]; RxPipeline *currentMaterialPipeline; }, RwEngineInstance, _rxPipelineGlobalsOffset)->var)
#define RWRESOURCESGLOBAL(var) (RWPLUGINOFFSET(struct { RwUInt8 pad[0x24]; RwLinkList *usedEntries; }, RwEngineInstance, resourcesModule.globalsOffset)->var)

/* The instance data's cluster field records and its full header (ps2allpipe.h's rwPS2AllFieldRec and
 * rwPS2AllResEntryHeader) */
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

typedef struct SkyClusterQuickInfo
{
    RwUInt128 *data;
    RwUInt32 stride;
} SkyClusterQuickInfo;

typedef struct SkyResEntryHeaderFull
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
    SkyClusterQuickInfo clquickinfo[12];
    SkyFieldRec fieldRec[12];
} SkyResEntryHeaderFull;

typedef RwResEntry *(*SkyResEntryAllocCallback)(RxPS2AllPipeData *, RwResEntry **, RwUInt32, RwResEntryDestroyNotify);
typedef RwBool (*SkyInstanceCallback)(RxPS2AllPipeData *, void **, RwUInt32);

/* How the node uploads each cluster (ps2allmaterial.c's) */
typedef struct SkyClusterInstanceInfo
{
    RwUInt32 attrib;
    RwUInt32 stride;
} SkyClusterInstanceInfo;

typedef struct SkyMatPvtData
{
    SkyMeshCallback meshInstanceTest;
    SkyResEntryAllocCallback resEntryAlloc;
    SkyInstanceCallback instance;
    SkyMeshCallback bridge;
    SkyMeshCallback postMesh;
    RwUInt32 vuDataSize;
    const void *vifPrograms;
    RwUInt32 numVifPrograms;
    SkyClusterInstanceInfo clinfo[12];
    RwUInt32 breakOuts[12];
    RwUInt32 primTypes;
    RwUInt8 alignData; /* invented */
    RwUInt8 numBreakOuts;
} SkyMatPvtData;

extern RwUInt32 _rpMeshPS2AllInstanceLayout(RxPS2AllPipeData *ps2AllPipeData, RwUInt32 numVerts, SkyFieldRec *fieldRec,
                              RwInt32 *batchSize, RwInt32 *batchesPerTag, RwInt32 *numBatches);
extern RwBool _rpMeshPS2AllBuildInstanceDMA(RxPS2AllPipeData *ps2AllPipeData);
extern void SkyMeshEntryDestroyNotify(RwResEntry *entry);
extern void SyncDCache(void *start, void *end);

/* The instance callback's clusters (ps2allmaterial.c's) */
#define CL_XYZ 0
#define CL_XYZUV 1
#define CL_UV 2
#define CL_UV2 3
#define CL_RGBA 4
#define CL_NORMAL 5
#define CL_MAXCL 10
#define CL_ATTRIB_REQUIRED 0x00000001
#define CL_ATTRIB_DONT_FILL 0x00000008
#define CL_ATTRIB_OPAQUE 0x00002000
#define rpMESHHEADERTRISTRIP 0x0001
#define rpMESHHEADERPOLYLINE 0x0008
#define rpMESHHEADERUNINDEXED 0x0100

/* How the atomic instance callback walks a mesh's vertices: the world sector's table (ps2allmaterial.c's
 * SkySectorIndexTable), this file's own copy. Name invented. */
typedef struct SkyAtomicIndexTable
{
    RwImVertexIndex zero;
    RwUInt8 listNext, listFirst, listA[1], listB[1], listStep[1];
    RwUInt8 fanNext, fanFirst, fanA[3], fanB[3], fanStep[3];
} SkyAtomicIndexTable;

const SkyAtomicIndexTable skyAtomicIndexTable = {0, 0, 0, {0xFF}, {0}, {1}, 9, 1, {0xFF, 0xFF, 0xFF}, {0xFF, 0, 0}, {0, 1, 0}};

/* A cluster's attributes in the node's private data. Name invented. */
#define SkyAtomicClusterAttrib(_p2apd, _cluster) (((const SkyMatPvtData *)(_p2apd)->matPvtData)->clinfo[_cluster].attrib)

/* Whether a cluster is filled: the mesh asks for its data and the node uploads it from here. Name invented. The game
 * tests the attributes one after the other (0x00392F00); "&&" folds them into one masked compare */
#define SkyAtomicClusterFilled(_p2apd, _cluster)                                                                       \
    ((SkyAtomicClusterAttrib(_p2apd, _cluster) & CL_ATTRIB_REQUIRED)                                                   \
         ? !(SkyAtomicClusterAttrib(_p2apd, _cluster) & CL_ATTRIB_DONT_FILL)                                           \
         : FALSE)

/* The vertices of a batch in turn, index (of type _indexType) being each one's in the geometry, the shifted term first
 * (as ps2allmaterial.c's). Name invented. */
#define SkyAtomicForBatchVertices(_indexType, _copy)                                                                   \
    while (count--)                                                                                                    \
    {                                                                                                                  \
        _indexType index = (_indexType)((vertex << b[state]) + indices[vertex << a[state]]);                           \
                                                                                                                       \
        _copy;                                                                                                         \
        vertex += step[state];                                                                                         \
        state = (next >> (state * 2)) & 3;                                                                             \
    }

/* A cluster's batches: _batch fills count vertices of the batch at _dst, the last batch ending where the others do.
 * The field record's morph values are used when the geometry has more than one morph target (_morph forces them, for
 * the second target's clusters): each is the plain value, then the morph one over it, as the game's delay slots have
 * them (0x00392FF4, 0x003930B4). Name invented. The walk's state, vertex, count left and batch count are the caller's
 * variables, set after the batch's start, and the macro is plain braces, as ps2allmaterial.c's cluster macros (see
 * SkyIm3DInstanceCluster). */
#define SkyAtomicInstanceCluster(_cluster, _morph, _dst, _type, _batch)                                                \
    {                                                                                                                  \
        RwUInt128 *batch;                                                                                              \
        _type *_dst;                                                                                                   \
                                                                                                                       \
        batch = header->data + header->fieldRec[_cluster].dataoffset;                                                  \
        if ((_morph) || geometry->numMorphTargets > 1)                                                                 \
            batch = header->data + header->fieldRec[_cluster].morphDataoffset;                                         \
        _dst = (_type *)batch;                                                                                         \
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
                if ((_morph) || geometry->numMorphTargets > 1)                                                         \
                    count = header->fieldRec[_cluster].morphNumVerts;                                                  \
                left -= count - overlap;                                                                               \
            }                                                                                                          \
            _batch;                                                                                                    \
            vertex -= overlap;                                                                                         \
            if (_morph)                                                                                               \
                batch += header->fieldRec[_cluster].morphSkip;                                                         \
            else                                                                                                       \
            {                                                                                                          \
                count = header->fieldRec[_cluster].skip;                                                              \
                if (geometry->numMorphTargets > 1)                                                                    \
                    count = header->fieldRec[_cluster].morphSkip;                                                     \
                batch += count;                                                                                       \
            }                                                                                                         \
            _dst = (_type *)batch;                                                                                     \
        }                                                                                                              \
    }

/* The compressed normals' clusters: three bytes a vertex where the cluster is opaque, four otherwise (the last zero),
 * zero when the geometry has none. Name invented. */
#define SkyAtomicInstanceNormals(_cluster, _morph)                                                                     \
    SkyAtomicInstanceCluster(_cluster, _morph, dst, RwInt8, {                                                          \
        if (geometry->flags & rpGEOMETRYNORMALS)                                                                       \
        {                                                                                                              \
            if (SkyAtomicClusterAttrib(ps2AllPipeData, _cluster) & CL_ATTRIB_OPAQUE)                                   \
            {                                                                                                          \
                SkyAtomicForBatchVertices(RwInt32, {                                                                   \
                    *dst++ = (RwInt8)(normals[index].x * 127.0f);                                                      \
                    *dst++ = (RwInt8)(normals[index].y * 127.0f);                                                      \
                    *dst++ = (RwInt8)(normals[index].z * 127.0f);                                                      \
                });                                                                                                    \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                SkyAtomicForBatchVertices(RwInt32, {                                                                   \
                    *dst++ = (RwInt8)(normals[index].x * 127.0f);                                                      \
                    *dst++ = (RwInt8)(normals[index].y * 127.0f);                                                      \
                    *dst++ = (RwInt8)(normals[index].z * 127.0f);                                                      \
                    *dst++ = 0;                                                                                        \
                });                                                                                                    \
            }                                                                                                          \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            if (SkyAtomicClusterAttrib(ps2AllPipeData, _cluster) & CL_ATTRIB_OPAQUE)                                   \
            {                                                                                                          \
                while (count--)                                                                                        \
                {                                                                                                      \
                    *dst++ = 0;                                                                                        \
                    *dst++ = 0;                                                                                        \
                    *dst++ = 0;                                                                                        \
                }                                                                                                      \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                while (count--)                                                                                        \
                {                                                                                                      \
                    *dst++ = 0;                                                                                        \
                    *dst++ = 0;                                                                                        \
                    *dst++ = 0;                                                                                        \
                    *dst++ = 0;                                                                                        \
                }                                                                                                      \
            }                                                                                                          \
        }                                                                                                              \
    })

/* The walk's setup for the mesh (name invented), as ps2allmaterial.c's SkyInstanceWalkSetup: the table's entries for
 * the primitive type, the vertices a batch repeats from the one before it, and the indices, the shifts swapped for an
 * indexed mesh. TODO(#1514): a statement macro, as the game's code shows (the fan arm's else label aligned) and the
 * global allocation of the walk's variables needs */
#define SkyAtomicWalkSetup(_p2apd)                                                                                     \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if ((_p2apd)->meshHeader->flags & rpMESHHEADERTRIFAN)                                                          \
        {                                                                                                              \
            next = skyAtomicIndexTable.fanNext;                                                                                 \
            first = skyAtomicIndexTable.fanFirst;                                                                               \
            a = skyAtomicIndexTable.fanA;                                                                                       \
            b = skyAtomicIndexTable.fanB;                                                                                       \
            step = skyAtomicIndexTable.fanStep;                                                                                 \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            next = skyAtomicIndexTable.listNext;                                                                                \
            first = skyAtomicIndexTable.listFirst;                                                                              \
            a = skyAtomicIndexTable.listA;                                                                                      \
            b = skyAtomicIndexTable.listB;                                                                                      \
            step = skyAtomicIndexTable.listStep;                                                                                \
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
            indices = &skyAtomicIndexTable.zero;                                                                                \
    }                                                                                                                  \
    MACRO_STOP

/* The PS2All.csl node body (RenderWare's PS2AllNodeBody, name invented): the object setup callback, the lights' packet
 * and its upload tag, then each mesh with its material pipeline's instance test, reinstancing, bridge and post-mesh
 * callbacks. The globals' setup comes before the pipeline data's, and the data's initialisation order gives the
 * game's prologue schedule and registers (the 1 in $a3, the parameter in $t0 and the matrix's address in $v1,
 * 0x00391208-0x003912B8; the stack stores don't depend on the globals' or the parameters' loads and stores, so only
 * the scheduler's ties order them).
 * The mesh's instance flags start from "don't instance" and take the object's on top, through a copy: that store of
 * the constant 1 is dead (overwritten in its block before any read; cse turns the read into the 1's register), and
 * flow's block-local dead-store removal (mem_set_list) deletes it, but when loop.c runs it is still there, so the
 * instance test's 1 is used outside its block and isn't a movable (scan_loop: used in other blocks, after a label).
 * With the 1 and &ourGlobals kept in the loop, the flags take $v1 and the 1 $v0 (0x0039147C), and the resource
 * list's &ourGlobals is a lui and an addiu scheduled apart (0x003914FC), as in the game. A plain `|=` lets
 * move_movables hoist both (with -fmove-all-movables every movable moves), and they are spilled and remade. */
RwBool PS2AllNodeBody(RxPipelineNode *self, const RxPipelineNodeParam *params)
{
    SkyAtomicNodeData *objPvtData;
    RxPS2AllPipeData ps2AllPipeData;
    RwMatrix transformMatrix;
    RwMatrix *transform;
    RxPipeline *defaultMatPipe;

    gLightingPacketQuadwordCount = 0;
    objPvtData = self->privateData;
    {
        RwUInt128 *lightBuffer = skyLightsPacket;

        gLightingPacketCursor = (RwReal *)(lightBuffer + 1);
    }
    defaultMatPipe = RXPIPELINEGLOBAL(currentMaterialPipeline);
    ps2AllPipeData.sourceObject = params->dataParam;
    ps2AllPipeData.primType = 0xFF;
    ps2AllPipeData.objPvtData = objPvtData;
    ps2AllPipeData.transType = 0;
    ps2AllPipeData.matPvtData = NULL;
    ps2AllPipeData.objInstance = rxINSTANCEDONTINSTANCE;
    ps2AllPipeData.matModulate = FALSE;
    ps2AllPipeData.numMorphTargets = 1;
    transform = &transformMatrix;
    ps2AllPipeData.objIdentifier = 0;
    ps2AllPipeData.spExtra = 0;
    ps2AllPipeData.fastMorphing = 0;
    ps2AllPipeData.meshHeader = NULL;
    ps2AllPipeData.meshCache = NULL;

    if (!objPvtData->setup(&ps2AllPipeData, &transform))
        return TRUE;

    if (ps2AllPipeData.numMorphTargets > 1)
        ps2AllPipeData.fastMorphing = 2;

    if (gLightingPacketQuadwordCount == 0)
    {
        gLightingPacketQuadwordCount = 2;
        gLightingPacketCursor = (RwReal *)objPvtData->gifTag;
    }
    else if ((RwInt32)gLightingPacketQuadwordCount == -1)
    {
        gLightingPacketQuadwordCount = 0;
    }
    else
    {
        RwUInt128 ltmp;
        u_long tmp;

        if ((RwInt32)gLightingPacketQuadwordCount == -5)
            gLightingPacketQuadwordCount = 4;
        else
        {
            gLightingPacketQuadwordCount++;
            *(RwUInt128 *)gLightingPacketCursor = objPvtData->gifTag[1];
        }
        tmp = (((u_long)gLightingPacketQuadwordCount << 16 | 0x6C000000 | (u_long)objPvtData->vifOffset) << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        gLightingPacketQuadwordCount++;
        gLightingPacketCursor = (RwReal *)skyLightsPacket;
        *(RwUInt128 *)gLightingPacketCursor = ltmp;
    }

    openVU1LightingBatch(transform, gLightingPacketCursor, gLightingPacketQuadwordCount);

    {
        RpMeshHeader *meshHeader = ps2AllPipeData.meshHeader;
        RwMeshCache *meshCache = ps2AllPipeData.meshCache;
        const RpMesh *mesh = (const RpMesh *)((RwUInt8 *)(meshHeader + 1) + meshHeader->firstMeshOffset);
        RxPipeline *lastPipe = NULL;
        SkyMatNodeData *matPvtData = NULL;
        RwUInt32 n;

        for (n = 0; n < meshHeader->numMeshes; n++)
        {
            RxPipeline *matPipe;
            RwRGBA matCol = {255, 255, 255, 255};

            matPipe = objPvtData->materialPipeline;
            if (!matPipe)
            {
                matPipe = mesh->material->pipeline;
                if (!matPipe)
                    matPipe = defaultMatPipe;
            }
            if (matPipe != lastPipe)
            {
                matPvtData = matPipe->nodes[0].privateData;
                lastPipe = matPipe;
                ps2AllPipeData.matPvtData = matPvtData;
            }

            ps2AllPipeData.vu1CodeIndex = ps2AllPipeData.transType & 0x1F;
            ps2AllPipeData.mesh = mesh;
            ps2AllPipeData.meshInstance = ps2AllPipeData.objInstance;
            ps2AllPipeData.cacheEntryRef = &meshCache->meshes[n];
            ps2AllPipeData.meshIdentifier = 0;
            ps2AllPipeData.surfProps = &mesh->material->surfaceProps;
            ps2AllPipeData.texture = mesh->material->texture;
            ps2AllPipeData.matCol = matCol;
            if (ps2AllPipeData.matModulate)
                ps2AllPipeData.matCol = mesh->material->color;

            if (ps2AllPipeData.objInstance != rxINSTANCEDONTINSTANCE)
            {
                SkyMatNodeData *matData = ps2AllPipeData.matPvtData;
                RxInstanceFlags flags = ps2AllPipeData.meshInstance;

                /* TODO(#1587) the original's exact statements are unknown: the game needs the constant 1 stored
                 * here and overwritten in the same block (see the comment above) */
                ps2AllPipeData.meshInstance = rxINSTANCEDONTINSTANCE;
                ps2AllPipeData.meshInstance |= flags;
                if (*ps2AllPipeData.cacheEntryRef)
                {
                    if (matData->meshInstanceTest)
                        matData->meshInstanceTest(&ps2AllPipeData);
                }
                else
                    ps2AllPipeData.meshInstance |= 0x7FFF8;

                if (ps2AllPipeData.meshInstance & 0xE)
                {
                    if (!PS2AllReInstance(&ps2AllPipeData))
                        return FALSE;
                }
                {
                    RwResEntry *resEntry = *ps2AllPipeData.cacheEntryRef;

                    if (resEntry->link.next)
                    {
                        rwLinkListRemoveLLLink(&resEntry->link);
                        rwLinkListAddLLLink(RWRESOURCESGLOBAL(usedEntries), &resEntry->link);
                    }
                }
            }

            mesh++;
            ((SkyMatNodeData *)ps2AllPipeData.matPvtData)->bridge(&ps2AllPipeData);
            if (matPvtData->postMesh)
                matPvtData->postMesh(&ps2AllPipeData);

        }
    }

    if (objPvtData->finalize)
        ((SkyMeshCallback)objPvtData->finalize)(&ps2AllPipeData);

    return TRUE;
}

/* Reinstances a mesh (RenderWare's PS2AllReInstance?, name invented): a congruent or full reinstance works out the
 * layout, allocates the resource entry and fills its header and the clusters' quick info, then the material's instance
 * callback gets the clusters' data. The cluster's info is a pointer of its own: the game walks it from its attributes
 * (0x00391798, $a3) */
RwBool PS2AllReInstance(RxPS2AllPipeData *ps2AllPipeData)
{
    SkyFieldRec fieldRec[12];
    void *clusterData[12];
    RwInt32 batchSize = 0, batchesPerTag = 0, numBatches = 0;
    RwResEntry **cacheEntryRef = ps2AllPipeData->cacheEntryRef;
    SkyMatPvtData *matPvtData = ps2AllPipeData->matPvtData;
    SkyResEntryHeaderFull *header = (SkyResEntryHeaderFull *)(*cacheEntryRef + 1);
    RwBool result;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numBreakOuts;

    if (ps2AllPipeData->meshInstance & (rxINSTANCECONGRUENTINSTANCE | rxINSTANCEFULLINSTANCE))
    {
        RwUInt32 numVerts;
        RwUInt32 size;
        RwResEntry *resEntry;
        RwUInt128 *data;

        ps2AllPipeData->meshInstance |= 0x7FFF0;
        SkyMeshGetNumVertsMacro(numVerts, ps2AllPipeData);
        size = _rpMeshPS2AllInstanceLayout(ps2AllPipeData, numVerts, fieldRec, &batchSize, &batchesPerTag, &numBatches);
        if (*cacheEntryRef)
        {
            (*cacheEntryRef)->ownerRef = NULL;
            *cacheEntryRef = NULL;
        }
        resEntry = matPvtData->resEntryAlloc(ps2AllPipeData, cacheEntryRef, size, SkyMeshEntryDestroyNotify);
        *cacheEntryRef = resEntry;
        if (!resEntry)
            return FALSE;

        header = (SkyResEntryHeaderFull *)(resEntry + 1);
        header->refCnt = 0;
        header->clrCnt = 0;
        header->objIdentifier = ps2AllPipeData->objIdentifier;
        ps2AllPipeData->meshIdentifier = ps2AllPipeData->meshHeader->flags;
        header->meshIdentifier = ps2AllPipeData->meshIdentifier;
        header->numVerts = numVerts;
        for (i = 0; i < ps2AllPipeData->fastMorphing + 10; i++)
            header->fieldRec[i] = fieldRec[i];
        header->batchSize = batchSize;
        header->numBatches = numBatches;
        header->batchesPerTag = batchesPerTag;
        header->morphStart = 0;
        header->morphFinish = 0;
        header->morphNum = 1;

        data = (RwUInt128 *)(((RwUInt32)header + sizeof(SkyResEntryHeaderFull) + 63) & ~63);
        if (matPvtData->alignData)
            data = (RwUInt128 *)(((RwUInt32)data + 127) & ~127);
        header->data = data;

        j = 0;
        for (i = 0; i < ps2AllPipeData->fastMorphing + 10; i++)
        {
            SkyClusterInstanceInfo *clinfo = &matPvtData->clinfo[i];

            if ((clinfo->attrib & 0x2001) == 1)
            {
                RwInt32 offset = header->fieldRec[i].dataoffset;

                if (ps2AllPipeData->fastMorphing)
                    offset = header->fieldRec[i].morphDataoffset;
                header->clquickinfo[j].data = header->data + offset;
                header->clquickinfo[j].stride = clinfo->stride << 2;
                j++;
            }
        }

        _rpMeshPS2AllBuildInstanceDMA(ps2AllPipeData);
    }

    numBreakOuts = matPvtData->numBreakOuts;
    for (i = 0; i < numBreakOuts; i++)
        clusterData[i] = header->clquickinfo[i].data;

    result = matPvtData->instance(ps2AllPipeData, clusterData, numBreakOuts);
    SyncDCache(header->data, (RwUInt8 *)(*ps2AllPipeData->cacheEntryRef + 1) + (*ps2AllPipeData->cacheEntryRef)->size + 0xC3);
    return result;
}

RxNodeDefinition *RxNodeDefinitionGetPS2Atomic(void)
{
    return &nodePS2AllCSL;
}

RxPipelineNode *RxPS2AtomicSetSetupCallback(RxPipelineNode *node, RwUInt32 callbackType,
                                          SkyAtomicCallback callback)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_ATOMIC_SETUP_CALLBACK:
            /* Setup is mandatory. The finalize callback can be cleared. */
            if (!callback)
                return NULL;
            data->setup = callback;
            return node;
        case SKY_ATOMIC_FINALIZE_CALLBACK:
            data->finalize = callback;
            return node;
        default:
            return NULL;
    }
}

RxPipelineNode *RxPS2AtomicSetMaterialPipeline(RxPipelineNode *node, RxPipeline *materialPipeline)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->materialPipeline = materialPipeline;
    return node;
}

/* Sets where the node's VU1 data goes (0x3D0 and the 0x20 qwords after it by default) and rebuilds the GIF tag that
 * points at it. Name invented. */
RxPipelineNode *RxPS2AtomicSetVIFOffset(RxPipelineNode *node, RwUInt32 vifOffset)
{
    SkyAtomicNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (!vifOffset)
    {
        data->vifOffset = 0x3D0;
        data->vifSize = 0x20;
    }
    else
    {
        data->vifOffset = vifOffset;
        data->vifSize = 0x3F0 - vifOffset;
    }

    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)((data->vifOffset + 4) | 0x6C010000) << 32) | 0x01000404;

        MAKE128(ltmp, tmp, 0L);
        *data->gifTag = ltmp;
    }

    return node;
}

/* The node's pipelineNodeInit (static in RenderWare): the default VU1 data place, the GIF tag for it and the flags,
 * whose meanings aren't known. Name invented. */
RwBool PS2AllPipelineNodeInit(RxPipelineNode *self)
{
    SkyAtomicNodeData *data = self->privateData;
    RwUInt128 *gifTag;

    data->vifOffset = 0x3D0;
    data->vifSize = 0x20;
    gifTag = (RwUInt128 *)(((RwUInt32)data->storage + 15) & ~15);
    ((RwUInt32 *)gifTag)[4] = 0;
    ((RwUInt32 *)gifTag)[5] = 0;
    ((RwUInt32 *)gifTag)[6] = 0;
    ((RwUInt32 *)gifTag)[7] = 0;
    data->materialPipeline = NULL;
    data->gifTag = gifTag;
    data->setup = NULL;
    data->finalize = NULL;

    {
        RwUInt128 ltmp;
        u_long tmp = ((u_long)((data->vifOffset + 4) | 0x6C010000) << 32) | 0x01000404;

        MAKE128(ltmp, tmp, 0L);
        *gifTag = ltmp;
    }

    data->flags[1] = 1;
    data->flags[2] = 2;
    data->flags[3] = 1;
    data->flags[4] = 1;
    data->flags[5] = 3;
    data->flags[6] = 1;
    data->flags[8] = 0;
    data->flags[9] = 1;
    data->flags[10] = 0;
    data->flags[11] = 2;
    data->flags[12] = 2;
    data->flags[13] = 0;

    return TRUE;
}

/* Adds a light to the lights' packet: the object's inverse matrix (or the identity) with its scales before the first
 * one, then the light's colour and type, and the direction, position and radius, or both and the cone, its type uses;
 * the packet holds 124 quadwords. The switch has the no-light type's case of its own (the game tests it, 0x00391D38).
 * Name invented. */
void SkyLightsPacketAddLight(RpLight *light, const RwMatrix *matrix, RwReal scale, RwReal w)
{
    RwUInt32 type = RpLightGetType(light);
    RwFrame *frame = RpLightGetFrame(light);
    const RwRGBAReal *colour = RpLightGetColor(light);

    if (gLightingPacketQuadwordCount < 0x7C)
    {
        const RwV3d *pos, *at;

        if (gLightingPacketQuadwordCount == 0)
        {
            if (matrix)
            {
                *gLightingPacketCursor++ = matrix->right.x;
                *gLightingPacketCursor++ = matrix->right.y;
                *gLightingPacketCursor++ = matrix->right.z;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = matrix->up.x;
                *gLightingPacketCursor++ = matrix->up.y;
                *gLightingPacketCursor++ = matrix->up.z;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = matrix->at.x;
                *gLightingPacketCursor++ = matrix->at.y;
                *gLightingPacketCursor++ = matrix->at.z;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = matrix->pos.x;
                *gLightingPacketCursor++ = matrix->pos.y;
                *gLightingPacketCursor++ = matrix->pos.z;
                *gLightingPacketCursor++ = w;
            }
            else
            {
                *gLightingPacketCursor++ = 1.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 1.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 1.0f;
                *gLightingPacketCursor++ = scale;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = 0.0f;
                *gLightingPacketCursor++ = w;
            }
            gLightingPacketQuadwordCount += 4;
        }

        if (frame)
        {
            RwMatrix *ltm = RwFrameGetLTM(frame);

            at = &ltm->at;
            pos = &ltm->pos;
        }
        else
        {
            pos = NULL;
            at = NULL;
        }

        gLightingPacketCursor[0] = colour->red;
        gLightingPacketCursor[1] = colour->green;
        gLightingPacketCursor[2] = colour->blue;
        ((RwUInt32 *)gLightingPacketCursor)[3] = type;

        switch (type)
        {
            case rpNALIGHTTYPE:
                break;
            case rpLIGHTDIRECTIONAL:
                gLightingPacketCursor += 4;
                *gLightingPacketCursor++ = at->x;
                *gLightingPacketCursor++ = at->y;
                *gLightingPacketCursor++ = at->z;
                *gLightingPacketCursor++ = 0.0f;
                gLightingPacketQuadwordCount += 2;
                break;
            case rpLIGHTAMBIENT:
                gLightingPacketCursor += 4;
                gLightingPacketQuadwordCount += 1;
                break;
            case rpLIGHTPOINT:
                gLightingPacketCursor += 4;
                *gLightingPacketCursor++ = pos->x;
                *gLightingPacketCursor++ = pos->y;
                *gLightingPacketCursor++ = pos->z;
                *gLightingPacketCursor++ = light->radius;
                gLightingPacketQuadwordCount += 2;
                break;
            case rpLIGHTSPOT:
            case rpLIGHTSPOTSOFT:
                gLightingPacketCursor += 4;
                *gLightingPacketCursor++ = pos->x;
                *gLightingPacketCursor++ = pos->y;
                *gLightingPacketCursor++ = pos->z;
                *gLightingPacketCursor++ = light->radius;
                *gLightingPacketCursor++ = at->x;
                *gLightingPacketCursor++ = at->y;
                *gLightingPacketCursor++ = at->z;
                *gLightingPacketCursor++ = light->minusCosAngle;
                gLightingPacketQuadwordCount += 3;
                break;
        }
    }
}

void RpAtomicPS2AllObjInstanceTest(RpAtomic *atomic, RxPS2AllPipeData *ps2AllPipeData)
{
    RpAtomicPS2AllObjInstanceTestMacro(atomic, ps2AllPipeData);
}

/* RpAtomicPS2AllLightingSetup (name invented): the local lights' SkyAddAtomicLight is inlined (0x003921E4). The
 * scales are a statement of their own: the game lays the reciprocal's block out before the square root's
 * (0x00392090), what gcc does with an if-else in a do-while. */
void RpAtomicPS2AllLightingSetup(RxPS2AllPipeData *ps2AllPipeData)
{
    RpAtomicPS2AllLightingSetupMacro(ps2AllPipeData);
}

/* Writes a light transform's matrix to the lights' packet, a row at a time with the scale after each and the
 * translation's w last; no matrix means no lights. The writes are a statement of their own: the game aligns the else
 * arm's label after them (0x00392354). The counts are written as unsigned constants: the game loads them with lui and
 * ori (0x00392254, 0x00392358), how gcc writes an int's -5 or -1 in an unsigned variable. Name invented. */
void SkyLightsPacketAddMatrix(const RwMatrix *matrix, RwReal scale, RwReal w)
{
    if (matrix)
    {
        MACRO_START
        {
            *gLightingPacketCursor++ = matrix->right.x;
            *gLightingPacketCursor++ = matrix->right.y;
            *gLightingPacketCursor++ = matrix->right.z;
            *gLightingPacketCursor++ = scale;
            *gLightingPacketCursor++ = matrix->up.x;
            *gLightingPacketCursor++ = matrix->up.y;
            *gLightingPacketCursor++ = matrix->up.z;
            *gLightingPacketCursor++ = scale;
            *gLightingPacketCursor++ = matrix->at.x;
            *gLightingPacketCursor++ = matrix->at.y;
            *gLightingPacketCursor++ = matrix->at.z;
            *gLightingPacketCursor++ = scale;
            gLightingPacketQuadwordCount = 0xFFFFFFFB;
            *gLightingPacketCursor++ = matrix->pos.x;
            *gLightingPacketCursor++ = matrix->pos.y;
            *gLightingPacketCursor++ = matrix->pos.z;
            *gLightingPacketCursor++ = w;
        }
        MACRO_STOP;
    }
    else
    {
        gLightingPacketQuadwordCount = 0xFFFFFFFF;
    }
}

/* The default atomic object setup callback (name invented): nodePS2All.h's helpers in order, the instance test and
 * the lighting as calls */
RwBool RxPS2AllDefaultAtomicSetup(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    RpAtomic *atomic = (RpAtomic *)ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    RpAtomicPS2AllGetMeshHeaderMeshCacheMacro(atomic, ps2AllPipeData);
    RpAtomicPS2AllMorphSetupMacro(atomic, ps2AllPipeData);
    RpAtomicPS2AllObjInstanceTest(atomic, ps2AllPipeData);
    RpAtomicPS2AllClearMacro(atomic);
    RpAtomicPS2AllTransformSetupMacro(atomic, transform);
    SkyAtomicPS2AllFrustumTest(atomic, &inFrustum);
    SkyAtomicPS2AllPrimTypeTransTypeSetup(ps2AllPipeData, inFrustum);
    RpAtomicPS2AllMatModulateSetupMacro(atomic, ps2AllPipeData);
    RpAtomicPS2AllLightingSetup(ps2AllPipeData);

    return TRUE;
}

/* Default PS2All resource allocation: sectors own their entries; a non-morphing atomic uses its geometry's. */
RwResEntry *RpMeshPS2AllResEntryAllocCallBack(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                          RwResEntryDestroyNotify destroyNotify)
{
    void *owner = ps2AllPipeData->sourceObject;

    if (*(const RwUInt8 *)owner == (RwUInt8)-1)
        SkyPS2AllSectorResEntryAllocMacro(owner, repEntry, size, destroyNotify);
    else
        SkyPS2AllAtomicResEntryAllocMacro(ps2AllPipeData, owner, repEntry, size, destroyNotify);

    return *repEntry;
}

/* The default material bridge (RenderWare's RpMeshPS2AllBridgeCallBack): nodePS2All.h's statements in order, a fifteen quadword
 * header and one extra. The second zero quadword of an untextured mesh is a reload into $v1 (0x00392C60): DI()'s
 * Status reload makes $v1 a spill register of the function, and reload rotates through those (ps2allbridge.h). */
RwBool RpMeshPS2AllBridgeCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    RpMeshPS2AllAsyncTextureUploadMacro(ps2AllPipeData);
    RpMeshPS2AllSyncTextureUploadMacro(ps2AllPipeData);
    RpMeshPS2AllStartVIFUploadsMacro(0xF, 1);
    RpMeshPS2AllGIFTagUploadMacro(ps2AllPipeData);
    RpMeshPS2AllMatColUploadMacro(ps2AllPipeData);
    RpMeshPS2AllSurfPropsUploadMacro(ps2AllPipeData);
    RpMeshPS2AllClipInfoUploadMacro(ps2AllPipeData);
    RpMeshPS2AllTextureStateUploadMacro(ps2AllPipeData);
    RpMeshPS2AllVU1CodeIndexSetupMacro(ps2AllPipeData);
    RpMeshPS2AllVU1CodeUploadMacro(ps2AllPipeData);
    RpMeshPS2AllEndVIFUploadsMacro(ps2AllPipeData);
    return TRUE;
}

/* The atomic material pipelines' instance callback (RpMeshPS2AllInstanceCallBack's for atomics): expands the mesh's vertices
 * into the batches of each cluster the node uploads, the interpolation's second morph target into the morph clusters.
 * Name invented.
 * The count is shared with the walk macros. After vertex processing it holds the qword stride;
 * forced morph clusters advance directly by their morph stride. The geometry is fetched with the walk setup. */
RwBool RpAtomicPS2AllInstanceCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    RpAtomic *atomic = (RpAtomic *)ps2AllPipeData->sourceObject;
    RpGeometry *geometry;
    RpInterpolator *interpolator = &atomic->interpolator;
    SkyResEntryHeaderFull *header = (SkyResEntryHeaderFull *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwInt32 numVerts = header->numVerts;
    const RwUInt8 *a, *b, *step;
    RwUInt32 next;
    RwInt32 first;
    RwInt32 overlap;
    const RwImVertexIndex *indices;
    RwBool doXYZ, doXYZUV, doNormals;
    RpMorphTarget *morphTarget;
    RwUInt32 state;
    RwInt32 vertex;
    RwInt32 left;
    RwInt32 count;

    geometry = atomic->geometry;
    SkyAtomicWalkSetup(ps2AllPipeData);

    doXYZ = (ps2AllPipeData->meshInstance & 0x10) && SkyAtomicClusterFilled(ps2AllPipeData, CL_XYZ);
    doXYZUV = (ps2AllPipeData->meshInstance & 0x10) && SkyAtomicClusterFilled(ps2AllPipeData, CL_XYZUV);
    doNormals = (ps2AllPipeData->meshInstance & 0x20) && SkyAtomicClusterFilled(ps2AllPipeData, CL_NORMAL);

    morphTarget = &geometry->morphTarget[interpolator->startMorphTarget];

    if (doXYZ)
    {
        const RwV3d *vertices = morphTarget->verts;

        SkyAtomicInstanceCluster(CL_XYZ, FALSE, dst, RwReal, SkyAtomicForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
        }));
    }

    if (doXYZUV)
    {
        const RwV3d *vertices = morphTarget->verts;

        SkyAtomicInstanceCluster(CL_XYZUV, FALSE, dst, RwReal, SkyAtomicForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
            *dst++ = 0.0f;
        }));
    }

    if (doNormals)
    {
        const RwV3d *normals = morphTarget->normals;

        SkyAtomicInstanceNormals(CL_NORMAL, FALSE);
    }

    header->morphStart = interpolator->startMorphTarget;
    header->morphFinish = interpolator->endMorphTarget;
    header->morphNum = geometry->numMorphTargets;

    if (geometry->numMorphTargets > 1)
    {
        const RpMorphTarget *endMorphTarget = &geometry->morphTarget[interpolator->endMorphTarget];

        if (doXYZ)
        {
            const RwV3d *vertices = endMorphTarget->verts;

            SkyAtomicInstanceCluster(CL_MAXCL, TRUE, dst, RwReal, SkyAtomicForBatchVertices(RwUInt16, {
                *dst++ = vertices[index].x;
                *dst++ = vertices[index].y;
                *dst++ = vertices[index].z;
            }));
        }

        if (doNormals)
        {
            const RwV3d *normals = endMorphTarget->normals;

            SkyAtomicInstanceNormals(CL_MAXCL + 1, TRUE);
        }
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && SkyAtomicClusterFilled(ps2AllPipeData, CL_UV) &&
        (geometry->flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)))
    {
        const RwTexCoords *texCoords = geometry->texCoords[0];

        SkyAtomicInstanceCluster(CL_UV, FALSE, dst, RwReal, SkyAtomicForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && SkyAtomicClusterFilled(ps2AllPipeData, CL_UV2) &&
        (geometry->flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)))
    {
        const RwTexCoords *texCoords1 = geometry->texCoords[0];
        const RwTexCoords *texCoords2 = (geometry->flags & rpGEOMETRYTEXTURED2) ? geometry->texCoords[1] : texCoords1;

        SkyAtomicInstanceCluster(CL_UV2, FALSE, dst, RwReal, SkyAtomicForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords1[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
            uv = &texCoords2[index];
            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x40) && SkyAtomicClusterFilled(ps2AllPipeData, CL_RGBA))
    {
        const RwRGBA *preLitLum = geometry->preLitLum;

        SkyAtomicInstanceCluster(CL_RGBA, FALSE, dst, RwUInt32, {
            if (geometry->flags & rpGEOMETRYPRELIT)
            {
                SkyAtomicForBatchVertices(RwUInt16, {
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

    return TRUE;
}

/* The default mesh instance test (RpMeshPS2AllMeshInstanceTestCallBack): the game's pipelines call it too. A mesh
 * whose vertex count isn't its instance data's is reinstanced, and so is one whose mesh header flags changed since it
 * was instanced. The vertex count test is a statement of its own, as matinstance.c's RpMeshPS2AllTestNumVerts has it: its loop
 * notes weigh the fan's count minus 2 so that local allocation gives it a register of its own, $v0 (0x00393E40).
 * TODO(#1516): the resource entry reference is read ahead of that statement: local allocation then counts the
 * reference's load at the function's loop depth and the entry's inside the statement, so the entry is coloured first
 * and takes $v0, the reference $v1 (0x00393E1C), as the game has them; read inside, the two tie and the reference
 * (born first) takes $v0. Where RenderWare's macro reads it isn't known. */
RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    RwResEntry **cacheEntryRef = ps2AllPipeData->cacheEntryRef;

    MACRO_START
    {
        SkyResEntryHeader *header = (SkyResEntryHeader *)(*cacheEntryRef + 1);
        RwUInt32 numVerts;

        SkyMeshGetNumVertsMacro(numVerts, ps2AllPipeData);
        if (numVerts != header->numVerts)
            ps2AllPipeData->meshInstance |= rxINSTANCEINPUTDATACHANGE;
    }
    MACRO_STOP;
    if (ps2AllPipeData->meshInstance & rxINSTANCEINPUTDATACHANGE)
        return TRUE;
    SkyMeshTestMeshIDMacro(ps2AllPipeData);
    return TRUE;
}

/* nodePS2All.h's RpAtomicPS2All* helpers as functions, and the PS2All mesh callbacks the atomic and world sector
 * pipelines share (0x00393E88-0x00394378, after this file's other code) */
extern RwBool RpWorldSectorPS2AllInstanceCallBack(RxPS2AllPipeData *data);

/* The node uses the low byte of RpWorldSector::type (-1) to distinguish sectors from atomics (0x00393EBC). */
RwBool RpMeshPS2AllInstanceCallBack(RxPS2AllPipeData *data)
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
void SkySetAtomicColourModulation(const RpAtomic *atomic, RxPS2AllPipeData *data)
{
    data->matModulate = (atomic->geometry->flags & rpGEOMETRYMODULATEMATERIALCOLOR) != 0;
}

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


/* two words at the end of the file's .sdata, after the node body's opaque white, that nothing refers to: unreferenced
 * small static consts, which ee-gcc keeps (names invented) */
static const RwInt32 ps2AllAtomicUnused0 = 0;
static const RwInt32 ps2AllAtomicUnused1 = 0;
