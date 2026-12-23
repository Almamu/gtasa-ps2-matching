#include <rwcore.h>
#include <rpworld.h>

#include "../src/plcore/bamemory.h"
#include "../src/plcore/baresour.h"

enum { rwID_WORLDOBJMODULE = 0x509, rwID_BINMESHPLUGIN = 0x50E, rwID_NATIVEDATAPLUGIN = 0x510 };


typedef struct RpWorldCameraExt RpWorldCameraExt;

struct RpWorldCameraExt
{
    RpWorldSector **frustumSectors;
    RwInt32 space;
    RwInt32 position;
    RpWorld *world;
    RwCameraBeginUpdateFunc oldBeginUpdate;
    RwCameraEndUpdateFunc oldEndUpdate;
    RwObjectHasFrameSyncFunction oldSync;
};

typedef struct RpWorldAtomicExt RpWorldAtomicExt;

struct RpWorldAtomicExt
{
    RpWorld *world;
    RwObjectHasFrameSyncFunction oldSync;
};

/* PC's has a second member Android's hasn't (RpClumpRegisterPlugin's size is 8): the frame count of the last
 * RwCameraForAllClumpsInFrustum that called the clump back (name invented) */
typedef struct RpWorldClumpExt RpWorldClumpExt;

struct RpWorldClumpExt
{
    RpWorld *world;
    RwInt32 frustumFrame;
};

typedef struct RpWorldLightExt RpWorldLightExt;

struct RpWorldLightExt
{
    RpWorld *world;
    RwObjectHasFrameSyncFunction oldSync;
};

/* PC's has a third member Android's hasn't (RwEngineRegisterPlugin's size is 12): the frame count that
 * RwCameraForAllClumpsInFrustum and RwCameraForAllAtomicsInFrustum step (name invented) */
typedef struct rpWorldObjGlobals rpWorldObjGlobals;

struct rpWorldObjGlobals
{
    RwFreeList *tieFreeList;
    RwFreeList *lightTieFreeList;
    RwInt32 frustumFrame;
};

/* The module's callbacks: ee-gcc writes these after the public functions, in the order of these first declarations */
static void *WorldObjectOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *WorldObjectClose(void *instance, RwInt32 offset, RwInt32 size);
static void *WorldInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *WorldCopyCameraExt(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *WorldDeInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *WorldInitAtomicExt(void *object, RwInt32 offset, RwInt32 size);
static void *WorldCopyAtomicExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static void *WorldDeInitAtomicExt(void *object, RwInt32 offset, RwInt32 size);
static void *WorldInitClumpExt(void *object, RwInt32 offset, RwInt32 size);
static void *WorldCopyClumpExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static void *WorldDeInitClumpExt(void *object, RwInt32 offset, RwInt32 size);
static void *WorldInitLightExt(void *object, RwInt32 offset, RwInt32 size);
static void *WorldCopyLightExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static void *WorldDeInitLightExt(void *object, RwInt32 offset, RwInt32 size);
static RpAtomic *WorldAddClumpAtomic(RpAtomic *atomic, void *data);
static RpAtomic *WorldRemoveClumpAtomic(RpAtomic *atomic, void *data);
static RpLight *WorldAddClumpLight(RpLight *light, void *data);
static RpLight *WorldRemoveClumpLight(RpLight *light, void *data);
static RwCamera *WorldAddClumpCamera(RwCamera *camera, void *data);
static RwCamera *WorldRemoveClumpCamera(RwCamera *camera, void *data);
static RwStream *writeGeometryMesh(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject);
static RwStream *readGeometryMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject);
static RwInt32 sizeGeometryMesh(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *writeGeometryNative(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                     RwInt32 sizeInObject);
static RwStream *readGeometryNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                    RwInt32 sizeInObject);
static RwInt32 sizeGeometryNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *writeWorldSectorNative(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *readWorldSectorNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject);
static RwInt32 sizeWorldSectorNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *writeSectorMesh(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                 RwInt32 sizeInObject);
static RwStream *readSectorMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                RwInt32 sizeInObject);
static RwInt32 sizeSectorMesh(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwCamera *WorldCameraBeginUpdate(RwCamera *camera);
static RwCamera *WorldCameraEndUpdate(RwCamera *camera);
static RwObjectHasFrame *WorldCameraSync(RwObjectHasFrame *object);
static RwObjectHasFrame *WorldAtomicSync(RwObjectHasFrame *type);

/* Stream rights callbacks live in the clump, material and binary-world modules. */
extern RwStream *_rpReadAtomicRights(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *_rpReadWorldRights(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *_rpReadSectRights(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *_rpReadMaterialRights(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *_rpWriteAtomicRights(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *_rpWriteWorldRights(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *_rpWriteSectRights(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *_rpWriteMaterialRights(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwInt32 _rpSizeAtomicRights(const void *, RwInt32, RwInt32);
extern RwInt32 _rpSizeWorldRights(const void *, RwInt32, RwInt32);
extern RwInt32 _rpSizeSectRights(const void *, RwInt32, RwInt32);
extern RwInt32 _rpSizeMaterialRights(const void *, RwInt32, RwInt32);
extern RwBool _rpWorldPipeAttach(void);
extern RwInt32 RpLightRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
extern RwInt32 RpWorldSectorRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
extern RwInt32 RpWorldRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
extern RwInt32 RpMaterialRegisterPlugin(RwInt32, RwUInt32, RwPluginObjectConstructor, RwPluginObjectDestructor, RwPluginObjectCopy);
extern RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack, RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);
extern RwInt32 RpWorldRegisterPluginStream(RwUInt32, RwPluginDataChunkReadCallBack, RwPluginDataChunkWriteCallBack, RwPluginDataChunkGetSizeCallBack);

/* Camera, atomic, clump and light plugin offsets, respectively. */
RwInt32 cameraExtOffset = 0;
RwInt32 atomicExtOffset = 0;
RwInt32 clumpExtOffset = 0;
RwInt32 lightExtOffset = 0;

extern RwStream *_rpMeshWrite(const RpMeshHeader *mesh, const void *object, RwStream *stream, const RpMaterialList *materials);
extern RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *materials);
extern RwInt32 _rpMeshSize(const RpMeshHeader *mesh, const void *object);
extern RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry);
extern RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry);
extern RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry);
extern RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *sector);
extern RpWorldSector *_rpWorldSectorNativeRead(RwStream *stream, RpWorldSector *sector);
extern RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *sector);
extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);

static RwStream *writeGeometryMesh(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                   RwInt32 sizeInObject)
{
    const RpGeometry *geometry = (const RpGeometry *)object;

    return _rpMeshWrite(geometry->mesh, geometry, stream, &geometry->matList);
}

static RwStream *readGeometryMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject)
{
    RpGeometry *geometry = (RpGeometry *)object;

    geometry->mesh = _rpMeshRead(stream, geometry, &geometry->matList);
    if (!geometry->mesh)
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeGeometryMesh(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpGeometry *geometry = (const RpGeometry *)object;

    return _rpMeshSize(geometry->mesh, geometry);
}

static RwStream *writeGeometryNative(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                     RwInt32 sizeInObject)
{
    const RpGeometry *geometry = (const RpGeometry *)object;

    return _rpGeometryNativeWrite(stream, geometry);
}

static RwStream *readGeometryNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                    RwInt32 sizeInObject)
{
    RpGeometry *geometry = (RpGeometry *)object;

    if (!_rpGeometryNativeRead(stream, geometry))
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeGeometryNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpGeometry *geometry = (const RpGeometry *)object;

    return _rpGeometryNativeSize(geometry);
}

static RwStream *writeWorldSectorNative(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;

    return _rpWorldSectorNativeWrite(stream, sector);
}

static RwStream *readWorldSectorNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject)
{
    RpWorldSector *sector = (RpWorldSector *)object;

    if (!_rpWorldSectorNativeRead(stream, sector))
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeWorldSectorNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;

    return _rpWorldSectorNativeSize(sector);
}

static RwStream *writeSectorMesh(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                                 RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;
    const RpWorld *world = RpWorldSectorGetWorld(sector);

    return _rpMeshWrite(sector->mesh, world, stream, &world->matList);
}

static RwStream *readSectorMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                RwInt32 sizeInObject)
{
    RpWorldSector *sector = (RpWorldSector *)object;
    const RpWorld *world = RpWorldSectorGetWorld(sector);

    sector->mesh = _rpMeshRead(stream, world, &world->matList);
    if (!sector->mesh)
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeSectorMesh(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;

    return _rpMeshSize(sector->mesh, RpWorldSectorGetWorld(sector));
}

static RwModuleInfo worldObjModule;

#define RWWORLDOBJGLOBAL(var) (RWPLUGINOFFSET(rpWorldObjGlobals, RwEngineInstance, worldObjModule.globalsOffset)->var)
#define WORLDCAMERAEXTFROMCAMERA(camera) ((RpWorldCameraExt *)(((RwUInt8 *)(camera)) + cameraExtOffset))
#define WORLDATOMICEXTFROMATOMIC(atomic) ((RpWorldAtomicExt *)(((RwUInt8 *)(atomic)) + atomicExtOffset))
#define WORLDCLUMPEXTFROMCLUMP(clump) ((RpWorldClumpExt *)(((RwUInt8 *)(clump)) + clumpExtOffset))
#define WORLDCAMERAEXTFROMCONSTCAMERA(camera) \
    ((const RpWorldCameraExt *)(((const RwUInt8 *)(camera)) + cameraExtOffset))
#define WORLDATOMICEXTFROMCONSTATOMIC(atomic) \
    ((const RpWorldAtomicExt *)(((const RwUInt8 *)(atomic)) + atomicExtOffset))
#define WORLDCLUMPEXTFROMCONSTCLUMP(clump) ((const RpWorldClumpExt *)(((const RwUInt8 *)(clump)) + clumpExtOffset))
#define WORLDLIGHTEXTFROMLIGHT(light) ((RpWorldLightExt *)(((RwUInt8 *)(light)) + lightExtOffset))
#define WORLDLIGHTEXTFROMCONSTLIGHT(light) ((const RpWorldLightExt *)(((const RwUInt8 *)(light)) + lightExtOffset))

static void *WorldCopyCameraExt(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpWorldCameraExt *dstCameraExt = WORLDCAMERAEXTFROMCAMERA(dstObject);
    const RpWorldCameraExt *srcCameraExt = WORLDCAMERAEXTFROMCONSTCAMERA(srcObject);

    RpWorld *world = srcCameraExt->world;

    dstCameraExt->frustumSectors = NULL;
    dstCameraExt->space = 0;
    dstCameraExt->position = 0;

    if (world)
    {
        RpWorldAddCamera(world, (RwCamera *)dstObject);
    }

    return dstObject;
}

static void *WorldCopyAtomicExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    return dstObject;
}

static void *WorldInitClumpExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpWorldClumpExt *clumpExt = WORLDCLUMPEXTFROMCLUMP(object);

    const RwInt32 frame = RWWORLDOBJGLOBAL(frustumFrame);

    clumpExt->world = NULL;
    clumpExt->frustumFrame = frame;

    return object;
}

static void *WorldCopyClumpExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpWorldClumpExt *srcClumpExt = WORLDCLUMPEXTFROMCLUMP(srcObject);

    if (srcClumpExt->world)
    {
        RpWorldAddClump(srcClumpExt->world, (RpClump *)dstObject);
    }

    return dstObject;
}

static void *WorldDeInitClumpExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static void *WorldCopyLightExt(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    const RpWorldLightExt *srcLightExt = WORLDLIGHTEXTFROMCONSTLIGHT(srcObject);

    if (srcLightExt->world)
    {
        RpWorldAddLight(srcLightExt->world, (RpLight *)dstObject);
    }

    return dstObject;
}

/* RpWorldAddClump's and RpWorldRemoveClump's callbacks come before the functions they call, which they don't inline
   (0x38c58c, 0x38c5d4) */
static RpAtomic *WorldAddClumpAtomic(RpAtomic *atomic, void *data)
{
    RpWorldAddAtomic((RpWorld *)data, atomic);

    return atomic;
}

static RpLight *WorldAddClumpLight(RpLight *light, void *data)
{
    RpWorldAddLight((RpWorld *)data, light);

    return light;
}

static RwCamera *WorldAddClumpCamera(RwCamera *camera, void *data)
{
    RpWorldAddCamera((RpWorld *)data, camera);

    return camera;
}

static RpAtomic *WorldRemoveClumpAtomic(RpAtomic *atomic, void *data)
{
    RpWorld *const world = (RpWorld *)data;
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(atomic);

    if (atomicExt && world == atomicExt->world)
    {
        RpWorldRemoveAtomic(world, atomic);
    }

    return atomic;
}

static RpLight *WorldRemoveClumpLight(RpLight *light, void *data)
{
    RpWorld *const world = (RpWorld *)data;
    RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMLIGHT(light);

    if (lightExt && world == lightExt->world)
    {
        RpWorldRemoveLight(world, light);
    }

    return light;
}

static RwCamera *WorldRemoveClumpCamera(RwCamera *camera, void *data)
{
    RpWorld *const world = (RpWorld *)data;
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);

    if (cameraExt && world == cameraExt->world)
    {
        RpWorldRemoveCamera(world, camera);
    }

    return camera;
}

RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);
    RwFrame *frame = RwCameraGetFrame(camera);

    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    cameraExt->world = world;

    return world;
}

RpWorld *RpWorldRemoveCamera(RpWorld *world, RwCamera *camera)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);

    if (cameraExt->world)
    {
        cameraExt->world = NULL;
        cameraExt->position = 0;

        return world;
    }

    return NULL;
}

RpWorld *RwCameraGetWorld(const RwCamera *camera)
{
    const RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCONSTCAMERA(camera);

    return cameraExt->world;
}

RpWorld *RpWorldAddAtomic(RpWorld *world, RpAtomic *atomic)
{
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(atomic);
    RwFrame *frame = RpAtomicGetFrame(atomic);

    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    atomicExt->world = world;

    return world;
}

RpWorld *RpAtomicGetWorld(const RpAtomic *atomic)
{
    const RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMCONSTATOMIC(atomic);

    return atomicExt->world;
}

RpWorld *RpClumpGetWorld(const RpClump *clump)
{
    const RpWorldClumpExt *clumpExt = WORLDCLUMPEXTFROMCONSTCLUMP(clump);

    return clumpExt->world;
}

RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light)
{
    RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMLIGHT(light);

    lightExt->world = world;

    if (RpLightGetType(light) < rpLIGHTPOINT)
    {
        rwLinkListAddLLLink(&world->directionalLightList, &light->inWorld);
    }
    else
    {
        RwFrame *frame = RpLightGetFrame(light);

        if (frame)
        {
            RwFrameUpdateObjects(frame);
        }

        rwLinkListAddLLLink(&world->lightList, &light->inWorld);
    }

    return world;
}

RpWorld *RpLightGetWorld(const RpLight *light)
{
    const RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMCONSTLIGHT(light);

    return lightExt->world;
}

/* the tie and light tie free lists' creation parameters (RpTieSetFreeListCreateParams,
   RpLightTieSetFreeListCreateParams) and the free lists */
RwInt32 _rpTieFreeListBlockSize = 256, _rpTieFreeListPreallocBlocks = 1, _rpLightTieFreeListBlockSize = 32, _rpLightTieFreeListPreallocBlocks = 1;
RwFreeList _rpTieFreeList, _rpLightTieFreeList;

void RpTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpTieFreeListBlockSize = blockSize;
    _rpTieFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RpLightTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpLightTieFreeListBlockSize = blockSize;
    _rpLightTieFreeListPreallocBlocks = numBlocksToPrealloc;
}

enum
{
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwID_WORLDMODULE = 0x507,
    rpTIEFREELISTENTRYSIZE = 0x18,
    rpLIGHTTIEFREELISTENTRYSIZE = 0x18
};

static void *WorldObjectOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    worldObjModule.globalsOffset = offset;

    RWWORLDOBJGLOBAL(tieFreeList) =
        RwFreeListCreateAndPreallocateSpace(rpTIEFREELISTENTRYSIZE, _rpTieFreeListBlockSize, sizeof(RwUInt32),
                                            _rpTieFreeListPreallocBlocks, &_rpTieFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (!RWWORLDOBJGLOBAL(tieFreeList))
    {
        return NULL;
    }

    RWWORLDOBJGLOBAL(lightTieFreeList) =
        RwFreeListCreateAndPreallocateSpace(rpLIGHTTIEFREELISTENTRYSIZE, _rpLightTieFreeListBlockSize, sizeof(RwUInt32),
                                            _rpLightTieFreeListPreallocBlocks, &_rpLightTieFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (!RWWORLDOBJGLOBAL(lightTieFreeList))
    {
        RwFreeListDestroy(RWWORLDOBJGLOBAL(tieFreeList));
        RWWORLDOBJGLOBAL(tieFreeList) = NULL;
        return NULL;
    }

    RWSRCGLOBAL(renderFrame) = 1;
    RWWORLDOBJGLOBAL(frustumFrame) = 0;

    worldObjModule.numInstances++;

    return instance;
}

static void *WorldObjectClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWWORLDOBJGLOBAL(lightTieFreeList))
    {
        RwFreeListDestroy(RWWORLDOBJGLOBAL(lightTieFreeList));
        RWWORLDOBJGLOBAL(lightTieFreeList) = NULL;
    }

    if (RWWORLDOBJGLOBAL(tieFreeList))
    {
        RwFreeListDestroy(RWWORLDOBJGLOBAL(tieFreeList));
        RWWORLDOBJGLOBAL(tieFreeList) = NULL;
    }

    worldObjModule.numInstances--;

    return instance;
}

/* Sky light ties link a light and a sector. The removal loop accesses the second link at +0xC (0x0038B6EC). */
typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
} RpLightTie;

RwBool _rpLightTieDestroy(RpLightTie *tie)
{
    rwLinkListRemoveLLLink(&tie->WorldSectorInLight);
    rwLinkListRemoveLLLink(&tie->lightInWorldSector);

    RWSRCGLOBAL(memoryFree)(RWWORLDOBJGLOBAL(lightTieFreeList), tie);

    return TRUE;
}

static inline void LightDestroyTies(RpLight *light)
{
    RwLLLink *cur, *end;
    RpLightTie *tie;

    cur = rwLinkListGetFirstLLLink(&light->WorldSectorsInLight);
    end = rwLinkListGetTerminator(&light->WorldSectorsInLight);
    while (cur != end)
    {
        tie = rwLLLinkGetData(cur, RpLightTie, WorldSectorInLight);
        cur = rwLLLinkGetNext(cur);
        rwLinkListRemoveLLLink(&tie->WorldSectorInLight);
        rwLinkListRemoveLLLink(&tie->lightInWorldSector);
        RWSRCGLOBAL(memoryFree)(RWWORLDOBJGLOBAL(lightTieFreeList), tie);
    }
}

RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light)
{
    RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMLIGHT(light);

    lightExt->world = NULL;

    LightDestroyTies(light);

    rwLinkListRemoveLLLink(&light->inWorld);

    return world;
}

typedef struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
} RpTie;

RwBool _rpTieDestroy(RpTie *tie)
{
    if (tie->apAtom && tie->worldSector)
    {
        rwLinkListRemoveLLLink(&tie->lWorldSectorInAtomic);
        rwLinkListRemoveLLLink(&tie->lAtomicInWorldSector);

        RWSRCGLOBAL(memoryFree)(RWWORLDOBJGLOBAL(tieFreeList), tie);
    }

    return TRUE;
}

static inline void AtomicDestroyTies(RpAtomic *atomic)
{
    RwLLLink *cur, *end;
    RpTie *tie;

    cur = rwLinkListGetFirstLLLink(&atomic->llWorldSectorsInAtomic);
    end = rwLinkListGetTerminator(&atomic->llWorldSectorsInAtomic);
    while (cur != end)
    {
        tie = rwLLLinkGetData(cur, RpTie, lWorldSectorInAtomic);
        cur = rwLLLinkGetNext(cur);
        if (tie->apAtom && tie->worldSector)
        {
            rwLinkListRemoveLLLink(&tie->lWorldSectorInAtomic);
            rwLinkListRemoveLLLink(&tie->lAtomicInWorldSector);
            RWSRCGLOBAL(memoryFree)(RWWORLDOBJGLOBAL(tieFreeList), tie);
        }
    }
}

RpWorld *RpWorldRemoveAtomic(RpWorld *world, RpAtomic *atomic)
{
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(atomic);

    if (atomic->repEntry)
        RwResourcesFreeResEntry(atomic->repEntry);

    AtomicDestroyTies(atomic);

    atomicExt->world = NULL;

    return world;
}

extern RpClump *RpClumpForAllCameras(RpClump *, RwCameraCallBack, void *);
RpWorld *RpWorldAddClump(RpWorld *world, RpClump *clump)
{
    RpWorldClumpExt *clumpExt = WORLDCLUMPEXTFROMCLUMP(clump);
    RwFrame *clumpFrame = RpClumpGetFrame(clump);

    rwLinkListAddLLLink(&world->clumpList, &clump->inWorldLink);
    world->numClumpsInWorld++;
    clumpExt->world = world;

    RpClumpForAllAtomics(clump, WorldAddClumpAtomic, world);
    RpClumpForAllLights(clump, WorldAddClumpLight, world);
    RpClumpForAllCameras(clump, WorldAddClumpCamera, world);

    if (clumpFrame)
    {
        RwMatrixOptimize(RwFrameGetMatrix(clumpFrame), NULL);
        RwFrameUpdateObjects(clumpFrame);
    }

    clumpExt->frustumFrame = RWWORLDOBJGLOBAL(frustumFrame);

    return world;
}

extern RwInt32 _rwerror(RwInt32, ...);
extern RwError *RwErrorSet(RwError *);

enum { rwID_WORLDPLUGIN = 2, E_RP_WORLD_CLUMPNOTINWORLD = 4 };

#define SetWorldError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = _rwerror(code); \
        RwErrorSet(&error); \
    } while (0)

RpWorld *RpWorldRemoveClump(RpWorld *world, RpClump *clump)
{
    RpWorldClumpExt *clumpExt = WORLDCLUMPEXTFROMCLUMP(clump);

    if (clumpExt->world)
    {
        clumpExt->world->numClumpsInWorld--;

        if (&clump->inWorldLink == clumpExt->world->currentClumpLink)
        {
            clumpExt->world->currentClumpLink = rwLLLinkGetNext(&clump->inWorldLink);
        }

        rwLinkListRemoveLLLink(&clump->inWorldLink);

        RpClumpForAllAtomics(clump, WorldRemoveClumpAtomic, world);
        RpClumpForAllLights(clump, WorldRemoveClumpLight, world);
        RpClumpForAllCameras(clump, WorldRemoveClumpCamera, world);

        clumpExt->world = NULL;

        return world;
    }

    SetWorldError(E_RP_WORLD_CLUMPNOTINWORLD);
    return NULL;
}

#undef SetWorldError

RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *camera, RpWorldSectorCallBack callback, void *data)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);
    RpWorldSector **frustumSectors;
    RwInt32 i;

    i = cameraExt->position;
    frustumSectors = cameraExt->frustumSectors;
    for (; i; i--)
    {
        if (!callback(*frustumSectors, data))
        {
            return camera;
        }
        frustumSectors++;
    }

    return camera;
}

extern RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack callback, void *data);

RpLight *RpLightForAllWorldSectors(RpLight *light, RpWorldSectorCallBack callback, void *data)
{
    RwInt32 type = RpLightGetType(light);

    if (type < rpLIGHTPOINT)
    {
        RpWorld *world = WORLDLIGHTEXTFROMLIGHT(light)->world;

        if (world)
        {
            if (!RpWorldForAllWorldSectors(world, callback, data))
            {
                return NULL;
            }
        }
    }
    else
    {
        RwLLLink *cur, *end, *next;

        cur = rwLinkListGetFirstLLLink(&light->WorldSectorsInLight);
        end = rwLinkListGetTerminator(&light->WorldSectorsInLight);
        while (cur != end)
        {
            RpLightTie *tie = rwLLLinkGetData(cur, RpLightTie, WorldSectorInLight);

            next = rwLLLinkGetNext(cur);
            if (!callback(tie->sect, data))
            {
                return light;
            }
            cur = next;
        }
    }

    return light;
}

RpAtomic *RpAtomicForAllWorldSectors(RpAtomic *atomic, RpWorldSectorCallBack callback, void *data)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&atomic->llWorldSectorsInAtomic);
    end = rwLinkListGetTerminator(&atomic->llWorldSectorsInAtomic);
    while (cur != end)
    {
        RpTie *tie = rwLLLinkGetData(cur, RpTie, lWorldSectorInAtomic);
        RwLLLink *next = rwLLLinkGetNext(cur);

        if (!callback(tie->worldSector, data))
        {
            return atomic;
        }
        cur = next;
    }

    return atomic;
}

RpWorldSector *RpWorldSectorForAllAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data)
{
    RwLLLink *cur, *end;
    RpTie dummyTie;

    dummyTie.apAtom = NULL;
    dummyTie.worldSector = NULL;

    cur = rwLinkListGetFirstLLLink(&sector->collAtomicsInWorldSector);
    end = rwLinkListGetTerminator(&sector->collAtomicsInWorldSector);
    while (cur != end)
    {
        RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);

        dummyTie.lAtomicInWorldSector.next = cur->next;
        dummyTie.lAtomicInWorldSector.prev = cur;
        cur->next->prev = &dummyTie.lAtomicInWorldSector;
        cur->next = &dummyTie.lAtomicInWorldSector;

        if (tie->apAtom)
        {
            if (!callback(tie->apAtom, data))
            {
                rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
                return sector;
            }
        }

        cur = dummyTie.lAtomicInWorldSector.next;
        rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
    }

    return sector;
}

RpWorldSector *RpWorldSectorForAllCollisionAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data)
{
    RwLLLink *cur, *end;
    RpTie dummyTie;

    dummyTie.apAtom = NULL;
    dummyTie.worldSector = NULL;

    cur = rwLinkListGetFirstLLLink(&sector->collAtomicsInWorldSector);
    end = rwLinkListGetTerminator(&sector->collAtomicsInWorldSector);
    while (cur != end)
    {
        RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);

        dummyTie.lAtomicInWorldSector.next = cur->next;
        dummyTie.lAtomicInWorldSector.prev = cur;
        cur->next->prev = &dummyTie.lAtomicInWorldSector;
        cur->next = &dummyTie.lAtomicInWorldSector;

        if (tie->apAtom)
        {
            if (!callback(tie->apAtom, data))
            {
                rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
                return sector;
            }
        }

        cur = dummyTie.lAtomicInWorldSector.next;
        rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
    }

    return sector;
}

RpWorldSector *RpWorldSectorForAllLights(RpWorldSector *sector, RpLightCallBack callback, void *data)
{
    RwLLLink *cur, *end;
    RpWorld *world;
    RpLightTie dummyTie;

    dummyTie.light = NULL;
    dummyTie.sect = NULL;

    cur = rwLinkListGetFirstLLLink(&sector->lightsInWorldSector);
    end = rwLinkListGetTerminator(&sector->lightsInWorldSector);
    while (cur != end)
    {
        RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

        dummyTie.lightInWorldSector.next = cur->next;
        dummyTie.lightInWorldSector.prev = cur;
        cur->next->prev = &dummyTie.lightInWorldSector;
        cur->next = &dummyTie.lightInWorldSector;

        if (lightTie->light)
        {
            if (!callback(lightTie->light, data))
            {
                rwLinkListRemoveLLLink(&dummyTie.lightInWorldSector);
                return sector;
            }
        }

        cur = dummyTie.lightInWorldSector.next;
        rwLinkListRemoveLLLink(&dummyTie.lightInWorldSector);
    }

    world = RpWorldSectorGetWorld(sector);
    if (world)
    {
        cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        end = rwLinkListGetTerminator(&world->directionalLightList);
        while (cur != end)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            dummyTie.lightInWorldSector.next = cur->next;
            dummyTie.lightInWorldSector.prev = cur;
            cur->next->prev = &dummyTie.lightInWorldSector;
            cur->next = &dummyTie.lightInWorldSector;

            if (light)
            {
                if (!callback(light, data))
                {
                    rwLinkListRemoveLLLink(&dummyTie.lightInWorldSector);
                    return sector;
                }
            }

            cur = dummyTie.lightInWorldSector.next;
            rwLinkListRemoveLLLink(&dummyTie.lightInWorldSector);
        }
    }

    return sector;
}

/* The BSP tree: a sector is a world sector (type < 0) or a plane sector splitting space in two */
#define rpWORLDMAXBSPDEPTH 64

struct RpSector
{
    RwInt32 type;
};

typedef struct RpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RpSector *leftSubTree;
    RpSector *rightSubTree;
    RwReal leftValue;
    RwReal rightValue;
} RpPlaneSector;

/* a plane sector's type is the byte offset of the coordinate it splits on */
#define GETCOORD(vect, type) (*(RwReal *)(((RwUInt8 *)(&(vect))) + (type)))

/* a camera's list of world sectors in its frustum grows by this many when full */
#define rpWORLDCAMERASECTORSGROWBY 50  /* real name unknown */

#define rwCAMERANUMFRUSTUMPLANES 6

enum
{
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    E_RW_NOMEM = (RwInt32)0x80000013,
    E_RW_NULLP = (RwInt32)0x80000016
};

/* RenderWare's release RWERROR: the error's code from _rwerror, set with RwErrorSet */
#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

/* Ties the atomic to every world sector its bounding sphere's box reaches */
static void WorldAttachAtomicSphere(RpWorld *world, RpAtomic *atomic)
{
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RwInt32 nStack;
    const RwSphere *worldSphere;
    RpSector *spSect;
    RwV3d inf, sup;

    nStack = 0;

    worldSphere = RpAtomicGetWorldBoundingSphere(atomic);
    inf = worldSphere->center;
    sup = inf;
    inf.x -= worldSphere->radius;
    inf.y -= worldSphere->radius;
    inf.z -= worldSphere->radius;
    sup.x += worldSphere->radius;
    sup.y += worldSphere->radius;
    sup.z += worldSphere->radius;

    spSect = world->rootSector;

    do
    {
        if (spSect->type < 0)
        {
            RpTie *tie = (RpTie *)RWSRCGLOBAL(memoryAlloc)(RWWORLDOBJGLOBAL(tieFreeList), rwMEMHINTDUR_EVENT | rwID_WORLDMODULE);

            tie->worldSector = (RpWorldSector *)spSect;
            tie->apAtom = atomic;

            rwLinkListAddLLLink(&((RpWorldSector *)spSect)->collAtomicsInWorldSector, &tie->lAtomicInWorldSector);
            rwLinkListAddLLLink(&atomic->llWorldSectorsInAtomic, &tie->lWorldSectorInAtomic);

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            if (GETCOORD(inf, pspPlane->type) < pspPlane->leftValue)
            {
                spSect = pspPlane->leftSubTree;
                if (pspPlane->rightValue < GETCOORD(sup, pspPlane->type))
                {
                    spaStack[++nStack] = pspPlane->rightSubTree;
                }
            }
            else if (pspPlane->rightValue < GETCOORD(sup, pspPlane->type))
            {
                spSect = pspPlane->rightSubTree;
            }
            else
            {
                spSect = spaStack[nStack--];
            }
        }
    } while (nStack >= 0);
}

/* The error is the old sync's else arm, joining the shared `return object`: with that copy outside its block, sched2
   issues the error code's low half before the plugin ID's store, which fills _rwerror's delay slot (0x38a9b4) */
static RwObjectHasFrame *WorldLightSync(RwObjectHasFrame *object)
{
    RpLight *light = (RpLight *)object;
    RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMLIGHT(light);

    if (lightExt->oldSync(object))
    {
        RpWorld *world;
        RwFrame *lightFrame;
        RwInt32 type = RpLightGetType(light);

        /* local lights (point and spot types) are tied to the sectors their range's box reaches, as atomics are */
        if (type >= rpLIGHTPOINT)
        {
            world = lightExt->world;
            lightFrame = RpLightGetFrame(light);

            if (world && lightFrame)
            {
                RpSector *sect;
                RpSector *spaStack[rpWORLDMAXBSPDEPTH];
                RwInt32 nStack = 0;
                RwV3d inf, sup;
                RwReal radius;

                radius = light->radius;

                LightDestroyTies(light);

                sup = inf = RwFrameGetLTM(lightFrame)->pos;
                sup.x += radius;
                sup.y += radius;
                sup.z += radius;
                inf.x -= radius;
                inf.y -= radius;
                inf.z -= radius;

                sect = world->rootSector;

                do
                {
                    if (sect->type < 0)
                    {
                        RpLightTie *tie = (RpLightTie *)RWSRCGLOBAL(memoryAlloc)(RWWORLDOBJGLOBAL(lightTieFreeList),
                                                                        rwMEMHINTDUR_EVENT | rwID_WORLDMODULE);

                        tie->sect = (RpWorldSector *)sect;
                        tie->light = light;

                        rwLinkListAddLLLink(&((RpWorldSector *)sect)->lightsInWorldSector, &tie->lightInWorldSector);
                        rwLinkListAddLLLink(&light->WorldSectorsInLight, &tie->WorldSectorInLight);

                        sect = spaStack[nStack--];
                    }
                    else
                    {
                        RpPlaneSector *pspPlane = (RpPlaneSector *)sect;

                        if (GETCOORD(inf, pspPlane->type) < pspPlane->leftValue)
                        {
                            sect = pspPlane->leftSubTree;
                            if (pspPlane->rightValue < GETCOORD(sup, pspPlane->type))
                            {
                                spaStack[++nStack] = pspPlane->rightSubTree;
                            }
                        }
                        else if (pspPlane->rightValue < GETCOORD(sup, pspPlane->type))
                        {
                            sect = pspPlane->rightSubTree;
                        }
                        else
                        {
                            sect = spaStack[nStack--];
                        }
                    }
                } while (nStack >= 0);
            }
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
    }

    return object;
}

/* Inlined into WorldSyncCamera: the reallocation's success is the tested arm, laid out before the error (0x38ac78) */
static RwBool SectorsInFrustumAddSpace(RpWorldCameraExt *cameraExt, RwInt32 nNum)
{
    RwInt32 memSize;
    RpWorldSector **newFrustumSectors;

    memSize = (cameraExt->space + nNum) * sizeof(RpWorldSector *);
    if (cameraExt->frustumSectors)
    {
        newFrustumSectors = (RpWorldSector **)RwRealloc(cameraExt->frustumSectors, memSize,
                                                        rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_WORLDMODULE);
    }
    else
    {
        newFrustumSectors =
            (RpWorldSector **)RwMalloc(memSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_WORLDMODULE);
    }

    if (newFrustumSectors)
    {
        cameraExt->frustumSectors = newFrustumSectors;
        cameraExt->space += nNum;

        return TRUE;
    }

    RWERROR((E_RW_NOMEM, memSize));
    return FALSE;
}

/* Not inlined into WorldCameraSync (0x38c9e8). Running out of memory for the frustum's sectors keeps those found so far
   and still returns the world (0x38acc0) */
static RpWorld *WorldSyncCamera(RpWorld *world, RwCamera *camera)
{
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RpSector *spSect;
    RwV3d vViewPoint;
    RwV3d inf, sup;
    const RwFrustumPlane *plpPlanes;
    RpWorldCameraExt *cameraExt;
    RwBool goBackToFront;
    RwInt32 nStack;
    RwInt32 position;

    position = 0;
    nStack = 0;
    cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);
    vViewPoint = RwFrameGetLTM(RwCameraGetFrame(camera))->pos;
    inf = camera->frustumBoundBox.inf;
    sup = camera->frustumBoundBox.sup;

    goBackToFront = (world->renderOrder == rpWORLDRENDERBACK2FRONT);
    spSect = cameraExt->world->rootSector;
    plpPlanes = camera->frustumPlanes;

    do
    {
        const RwBool isAtomic = (spSect->type < 0);

        if (isAtomic)
        {
            RwBool outside;
            RwInt32 i;
            RpWorldSector *worldSector = (RpWorldSector *)spSect;
            const RwV3d *const base = (const RwV3d *)&worldSector->boundingBox;

            outside = FALSE;
            for (i = 0; i < rwCAMERANUMFRUSTUMPLANES; i++)
            {
                RwV3d vCorner;
                RwSplitBits sbSide;

                vCorner.x = base[plpPlanes[i].closestX].x;
                vCorner.y = base[plpPlanes[i].closestY].y;
                vCorner.z = base[plpPlanes[i].closestZ].z;

                sbSide.nReal = RwV3dDotProduct(&vCorner, &plpPlanes[i].plane.normal) - plpPlanes[i].plane.distance;
                outside = (sbSide.nInt > 0);
                if (outside)
                {
                    break;
                }
            }

            if (!outside)
            {
                if (position >= cameraExt->space)
                {
                    const RwInt32 nNum = rpWORLDCAMERASECTORSGROWBY;

                    if (!SectorsInFrustumAddSpace(cameraExt, nNum))
                    {
                        cameraExt->position = position;
                        return world;
                    }
                }

                cameraExt->frustumSectors[position++] = worldSector;
            }

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;
            RwSplitBits sbLeft;
            RwSplitBits sbRight;

            sbLeft.nReal = GETCOORD(inf, pspPlane->type) - pspPlane->leftValue;
            sbRight.nReal = pspPlane->rightValue - GETCOORD(sup, pspPlane->type);

            if ((sbLeft.nInt < 0) && (sbRight.nInt < 0))
            {
                const RwBool viewPointIsHigher = (GETCOORD(vViewPoint, pspPlane->type) > pspPlane->value);

                if ((goBackToFront && viewPointIsHigher) || (!goBackToFront && !viewPointIsHigher))
                {
                    spSect = pspPlane->leftSubTree;
                    spaStack[++nStack] = pspPlane->rightSubTree;
                }
                else
                {
                    spSect = pspPlane->rightSubTree;
                    spaStack[++nStack] = pspPlane->leftSubTree;
                }
            }
            else
            {
                spSect = (sbLeft.nInt < 0) ? pspPlane->leftSubTree : pspPlane->rightSubTree;
            }
        }
    } while (nStack >= 0);

    cameraExt->position = position;

    return world;
}

RwBool _rpWorldObjRegisterExtensions(void)
{
    RwInt32 status;

    status = RwEngineRegisterPlugin(sizeof(rpWorldObjGlobals), rwID_WORLDOBJMODULE, WorldObjectOpen, WorldObjectClose);

    cameraExtOffset = RwCameraRegisterPlugin(sizeof(RpWorldCameraExt), rwID_WORLDOBJMODULE, WorldInitCameraExt,
                                             WorldDeInitCameraExt, WorldCopyCameraExt);
    status |= cameraExtOffset;

    atomicExtOffset = RpAtomicRegisterPlugin(sizeof(RpWorldAtomicExt), rwID_WORLDOBJMODULE, WorldInitAtomicExt,
                                             WorldDeInitAtomicExt, WorldCopyAtomicExt);
    status |= atomicExtOffset;

    clumpExtOffset = RpClumpRegisterPlugin(sizeof(RpWorldClumpExt), rwID_WORLDOBJMODULE, WorldInitClumpExt,
                                           WorldDeInitClumpExt, WorldCopyClumpExt);
    status |= clumpExtOffset;

    lightExtOffset = RpLightRegisterPlugin(sizeof(RpWorldLightExt), rwID_WORLDOBJMODULE, WorldInitLightExt,
                                           WorldDeInitLightExt, WorldCopyLightExt);
    status |= lightExtOffset;

    status |= RpGeometryRegisterPlugin(0, rwID_BINMESHPLUGIN, NULL, NULL, NULL);
    status |= RpWorldSectorRegisterPlugin(0, rwID_BINMESHPLUGIN, NULL, NULL, NULL);
    status |= RpGeometryRegisterPluginStream(rwID_BINMESHPLUGIN, readGeometryMesh, writeGeometryMesh, sizeGeometryMesh);
    status |= RpWorldSectorRegisterPluginStream(rwID_BINMESHPLUGIN, readSectorMesh, writeSectorMesh, sizeSectorMesh);

    status |= RpGeometryRegisterPlugin(0, rwID_NATIVEDATAPLUGIN, NULL, NULL, NULL);
    status |= RpWorldSectorRegisterPlugin(0, rwID_NATIVEDATAPLUGIN, NULL, NULL, NULL);
    status |= RpGeometryRegisterPluginStream(rwID_NATIVEDATAPLUGIN, readGeometryNative, writeGeometryNative,
                                             sizeGeometryNative);
    status |= RpWorldSectorRegisterPluginStream(rwID_NATIVEDATAPLUGIN, readWorldSectorNative, writeWorldSectorNative,
                                                sizeWorldSectorNative);

    status |= RpAtomicRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |= RpAtomicRegisterPluginStream(rwID_RIGHTTORENDER, _rpReadAtomicRights, _rpWriteAtomicRights,
                                           _rpSizeAtomicRights);
    status |= RpWorldRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |=
        RpWorldRegisterPluginStream(rwID_RIGHTTORENDER, _rpReadWorldRights, _rpWriteWorldRights, _rpSizeWorldRights);
    status |= RpWorldSectorRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |=
        RpWorldSectorRegisterPluginStream(rwID_RIGHTTORENDER, _rpReadSectRights, _rpWriteSectRights, _rpSizeSectRights);

    /* The PS2 also registers material stream rights. */
    status |= RpMaterialRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |= RpMaterialRegisterPluginStream(rwID_RIGHTTORENDER, _rpReadMaterialRights, _rpWriteMaterialRights,
                                             _rpSizeMaterialRights);

    if (status < 0)
    {
        return FALSE;
    }

    if (!_rpWorldPipeAttach())
    {
        return FALSE;
    }

    return TRUE;
}

extern const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);

RwCamera *RwCameraForAllClumpsInFrustum(RwCamera *camera, void *data)
{
    RpWorldCameraExt *cameraExt;
    RpWorldSector **frustumSectors;
    RwInt32 sectorsRemaining, sectorIndex;
    RwInt32 renderFrame;

    RWWORLDOBJGLOBAL(frustumFrame)++;
    renderFrame = RWWORLDOBJGLOBAL(frustumFrame);

    cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);
    frustumSectors = cameraExt->frustumSectors;
    for (sectorsRemaining = cameraExt->position, sectorIndex = 0; sectorsRemaining != 0;
         sectorsRemaining--, sectorIndex++)
    {
        RwLLLink *cur, *end;
        RpTie dummyTie;
        RwLinkList *list;

        dummyTie.worldSector = NULL;
        dummyTie.apAtom = NULL;
        list = &frustumSectors[sectorIndex]->collAtomicsInWorldSector;

        cur = rwLinkListGetFirstLLLink(list);
        end = rwLinkListGetTerminator(list);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            RpClump *clump = tie->apAtom->clump;

            /* Preserve the next link if the callback removes this atomic. */
            dummyTie.lAtomicInWorldSector.next = cur->next;
            dummyTie.lAtomicInWorldSector.prev = cur;
            cur->next->prev = &dummyTie.lAtomicInWorldSector;
            cur->next = &dummyTie.lAtomicInWorldSector;

            if (clump)
            {
                RpWorldClumpExt *clumpExt = WORLDCLUMPEXTFROMCLUMP(clump);

                if (clumpExt->frustumFrame != renderFrame)
                {
                    const RwSphere *sphere = RpAtomicGetWorldBoundingSphere(tie->apAtom);

                    if (RwCameraFrustumTestSphere(camera, sphere) != rwSPHEREOUTSIDE)
                    {
                        clumpExt->frustumFrame = renderFrame;
                        if (!clump->callback(clump, data))
                        {
                            rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
                            return camera;
                        }
                    }
                }
            }

            cur = dummyTie.lAtomicInWorldSector.next;
            rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
        }
    }

    return camera;
}

/* As RwCameraForAllClumpsInFrustum, for the atomics, which keep the frame count in their renderFrame */
RwCamera *RwCameraForAllAtomicsInFrustum(RwCamera *camera, RpAtomicCallBack callback, void *data)
{
    RpWorldCameraExt *cameraExt;
    RpWorldSector **frustumSectors;
    RwInt32 i;
    RwInt32 renderFrame;

    RWWORLDOBJGLOBAL(frustumFrame)++;
    renderFrame = RWWORLDOBJGLOBAL(frustumFrame);

    cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);
    frustumSectors = cameraExt->frustumSectors;
    for (i = cameraExt->position; i; i--, frustumSectors++)
    {
        RwLinkList *list;
        RwLLLink *cur, *end;
        RpTie dummyTie;

        dummyTie.apAtom = NULL;
        dummyTie.worldSector = NULL;

        list = &(*frustumSectors)->collAtomicsInWorldSector;
        cur = rwLinkListGetFirstLLLink(list);
        end = rwLinkListGetTerminator(list);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            RpAtomic *atomic = tie->apAtom;

            dummyTie.lAtomicInWorldSector.next = cur->next;
            dummyTie.lAtomicInWorldSector.prev = cur;
            cur->next->prev = &dummyTie.lAtomicInWorldSector;
            cur->next = &dummyTie.lAtomicInWorldSector;

            if (atomic && atomic->renderFrame != renderFrame)
            {
                const RwSphere *sphere = RpAtomicGetWorldBoundingSphere(tie->apAtom);

                if (RwCameraFrustumTestSphere(camera, sphere) != rwSPHEREOUTSIDE)
                {
                    atomic->renderFrame = (RwUInt16)renderFrame;
                    if (!callback(atomic, data))
                    {
                        rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
                        return camera;
                    }
                }
            }

            cur = dummyTie.lAtomicInWorldSector.next;
            rwLinkListRemoveLLLink(&dummyTie.lAtomicInWorldSector);
        }
    }

    return camera;
}

static RwCamera *WorldCameraBeginUpdate(RwCamera *camera)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);

    RWSRCGLOBAL(curWorld) = cameraExt->world;
    RWSRCGLOBAL(renderFrame)++;

    return cameraExt->oldBeginUpdate(camera);
}

static RwCamera *WorldCameraEndUpdate(RwCamera *camera)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(camera);

    RWSRCGLOBAL(curWorld) = NULL;

    return cameraExt->oldEndUpdate(camera);
}

static RwObjectHasFrame *WorldCameraSync(RwObjectHasFrame *object)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(object);

    if (cameraExt->oldSync(object))
    {
        RwCamera *camera = (RwCamera *)object;
        RpWorld *world = cameraExt->world;

        if (world)
        {
            RwStandardFunc hintRenderFront2Back = RWSRCGLOBAL(stdFunc[rwSTANDARDHINTRENDERF2B]);

            WorldSyncCamera(world, camera);
            hintRenderFront2Back(NULL, NULL, (world->renderOrder == rpWORLDRENDERFRONT2BACK));
        }

        return object;
    }

    return NULL;
}

static void *WorldInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(object);
    RwCamera *camera = (RwCamera *)object;

    cameraExt->frustumSectors = NULL;
    cameraExt->space = 0;
    cameraExt->position = 0;

    cameraExt->oldBeginUpdate = camera->beginUpdate;
    cameraExt->oldEndUpdate = camera->endUpdate;
    cameraExt->oldSync = camera->object.sync;

    camera->object.sync = WorldCameraSync;
    camera->beginUpdate = WorldCameraBeginUpdate;
    camera->endUpdate = WorldCameraEndUpdate;

    cameraExt->world = NULL;

    return object;
}

static void *WorldDeInitCameraExt(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    RpWorldCameraExt *cameraExt = WORLDCAMERAEXTFROMCAMERA(object);
    RwCamera *camera = (RwCamera *)object;

    if (cameraExt->frustumSectors)
    {
        RwFree(cameraExt->frustumSectors);
    }

    cameraExt->frustumSectors = NULL;
    cameraExt->space = 0;
    cameraExt->position = 0;

    camera->beginUpdate = cameraExt->oldBeginUpdate;
    camera->endUpdate = cameraExt->oldEndUpdate;
    camera->object.sync = cameraExt->oldSync;

    return object;
}

static RwObjectHasFrame *WorldAtomicSync(RwObjectHasFrame *type)
{
    RpAtomic *atomic = (RpAtomic *)type;
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(atomic);

    if (atomicExt->oldSync(type))
    {
        RpWorld *world = atomicExt->world;

        if (world)
        {
            AtomicDestroyTies(atomic);
            WorldAttachAtomicSphere(world, atomic);
        }

        return type;
    }

    return NULL;
}

static void *WorldInitAtomicExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(object);
    RpAtomic *atomic = (RpAtomic *)object;

    atomicExt->world = NULL;
    atomic->renderFrame = RWSRCGLOBAL(renderFrame) - 1;

    atomicExt->oldSync = atomic->object.sync;
    atomic->object.sync = WorldAtomicSync;

    return object;
}

static void *WorldDeInitAtomicExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpWorldAtomicExt *atomicExt = WORLDATOMICEXTFROMATOMIC(object);
    RpAtomic *atomic = (RpAtomic *)object;

    AtomicDestroyTies(atomic);

    atomic->object.sync = atomicExt->oldSync;

    return object;
}

static void *WorldInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpLight *light = (RpLight *)object;
    RpWorldLightExt *lightExt = WORLDLIGHTEXTFROMLIGHT(light);

    lightExt->world = NULL;

    lightExt->oldSync = light->object.sync;
    light->object.sync = WorldLightSync;

    return object;
}

static void *WorldDeInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpLight *light = (RpLight *)object;

    LightDestroyTies(light);

    return object;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 worldObjUnused0 = 0;
static const RwInt32 worldObjUnused1 = 0;
