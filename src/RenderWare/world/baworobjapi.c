#include <rwcore.h>
#include <rpworld.h>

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
 * RwCameraForAllClumpsInFrustum that called the clump back (name unknown) */
typedef struct RpWorldClumpExt RpWorldClumpExt;

struct RpWorldClumpExt
{
    RpWorld *world;
    RwInt32 unk4;
};

typedef struct RpWorldLightExt RpWorldLightExt;

struct RpWorldLightExt
{
    RpWorld *world;
    RwObjectHasFrameSyncFunction oldSync;
};

/* PC's has a third member Android's hasn't (RwEngineRegisterPlugin's size is 12): the frame count that
 * RwCameraForAllClumpsInFrustum and RwCameraForAllAtomicsInFrustum step (name unknown) */
typedef struct rpWorldObjGlobals rpWorldObjGlobals;

struct rpWorldObjGlobals
{
    RwFreeList *tieFreeList;
    RwFreeList *lightTieFreeList;
    RwInt32 unk8;
};

/* World-object lifecycle callbacks still linked from assembly. */
extern void *func_0038C1B8(void *, RwInt32, RwInt32);
extern void *func_0038C268(void *, RwInt32, RwInt32);
extern void *func_0038C2D8(void *, RwInt32, RwInt32);
extern void *func_0038C318(void *, RwInt32, RwInt32);
extern void *func_0038C460(void *, RwInt32, RwInt32);
extern void *func_0038C4C8(void *, RwInt32, RwInt32);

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
extern RwInt32 D_00667BA0;
extern RwInt32 D_00667BA4;
extern RwInt32 D_00667BA8;
extern RwInt32 D_00667BAC;

extern RwStream *_rpMeshWrite(const RpMeshHeader *mesh, const void *object, RwStream *stream, const RpMaterialList *materials);
extern RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *materials);
extern RwInt32 _rpMeshSize(const RpMeshHeader *mesh, const void *object);
extern RwStream *func_0038FF78(RwStream *stream, const RpGeometry *geometry);
extern RpGeometry *func_00390330(RwStream *stream, RpGeometry *geometry);
extern RwInt32 func_00390C98(const RpGeometry *geometry);
extern RwStream *func_00390600(RwStream *stream, const RpWorldSector *sector);
extern RpWorldSector *func_003909C0(RwStream *stream, RpWorldSector *sector);
extern RwInt32 func_00390F58(const RpWorldSector *sector);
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

    return func_0038FF78(stream, geometry);
}

static RwStream *readGeometryNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                    RwInt32 sizeInObject)
{
    RpGeometry *geometry = (RpGeometry *)object;

    if (!func_00390330(stream, geometry))
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeGeometryNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpGeometry *geometry = (const RpGeometry *)object;

    return func_00390C98(geometry);
}

static RwStream *writeWorldSectorNative(RwStream *stream, RwInt32 binaryLength, const void *object,
                                        RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;

    return func_00390600(stream, sector);
}

static RwStream *readWorldSectorNative(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                       RwInt32 sizeInObject)
{
    RpWorldSector *sector = (RpWorldSector *)object;

    if (!func_003909C0(stream, sector))
    {
        return NULL;
    }

    return stream;
}

static RwInt32 sizeWorldSectorNative(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RpWorldSector *sector = (const RpWorldSector *)object;

    return func_00390F58(sector);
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

extern RwModuleInfo D_0066C3D8;

#define RWWORLDOBJGLOBAL(var) (RWPLUGINOFFSET(rpWorldObjGlobals, RwEngineInstance, D_0066C3D8.globalsOffset)->var)
#define WORLDCAMERAEXTFROMCAMERA(camera) ((RpWorldCameraExt *)(((RwUInt8 *)(camera)) + D_00667BA0))
#define WORLDATOMICEXTFROMATOMIC(atomic) ((RpWorldAtomicExt *)(((RwUInt8 *)(atomic)) + D_00667BA4))
#define WORLDCLUMPEXTFROMCLUMP(clump) ((RpWorldClumpExt *)(((RwUInt8 *)(clump)) + D_00667BA8))
#define WORLDCAMERAEXTFROMCONSTCAMERA(camera) \
    ((const RpWorldCameraExt *)(((const RwUInt8 *)(camera)) + D_00667BA0))
#define WORLDATOMICEXTFROMCONSTATOMIC(atomic) \
    ((const RpWorldAtomicExt *)(((const RwUInt8 *)(atomic)) + D_00667BA4))
#define WORLDCLUMPEXTFROMCONSTCLUMP(clump) ((const RpWorldClumpExt *)(((const RwUInt8 *)(clump)) + D_00667BA8))
#define WORLDLIGHTEXTFROMLIGHT(light) ((RpWorldLightExt *)(((RwUInt8 *)(light)) + D_00667BAC))
#define WORLDLIGHTEXTFROMCONSTLIGHT(light) ((const RpWorldLightExt *)(((const RwUInt8 *)(light)) + D_00667BAC))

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

    const RwInt32 frame = RWWORLDOBJGLOBAL(unk8);

    clumpExt->world = NULL;
    clumpExt->unk4 = frame;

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

extern RwFreeList D_0082A9F0, D_0082AA18;
extern RwInt32 D_00667BB0, D_00667BB4, D_00667BB8, D_00667BBC;

void RpTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    D_00667BB0 = blockSize;
    D_00667BB4 = numBlocksToPrealloc;
}

void RpLightTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    D_00667BB8 = blockSize;
    D_00667BBC = numBlocksToPrealloc;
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
    D_0066C3D8.globalsOffset = offset;

    RWWORLDOBJGLOBAL(tieFreeList) =
        RwFreeListCreateAndPreallocateSpace(rpTIEFREELISTENTRYSIZE, D_00667BB0, sizeof(RwUInt32),
                                            D_00667BB4, &D_0082A9F0,
                                            rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (!RWWORLDOBJGLOBAL(tieFreeList))
    {
        return NULL;
    }

    RWWORLDOBJGLOBAL(lightTieFreeList) =
        RwFreeListCreateAndPreallocateSpace(rpLIGHTTIEFREELISTENTRYSIZE, D_00667BB8, sizeof(RwUInt32),
                                            D_00667BBC, &D_0082AA18,
                                            rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (!RWWORLDOBJGLOBAL(lightTieFreeList))
    {
        RwFreeListDestroy(RWWORLDOBJGLOBAL(tieFreeList));
        RWWORLDOBJGLOBAL(tieFreeList) = NULL;
        return NULL;
    }

    RWSRCGLOBAL(renderFrame) = 1;
    RWWORLDOBJGLOBAL(unk8) = 0;

    D_0066C3D8.numInstances++;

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

    D_0066C3D8.numInstances--;

    return instance;
}

RwBool _rpWorldObjRegisterExtensions(void)
{
    RwInt32 status;

    status = RwEngineRegisterPlugin(sizeof(rpWorldObjGlobals), rwID_WORLDOBJMODULE, WorldObjectOpen, WorldObjectClose);

    D_00667BA0 = RwCameraRegisterPlugin(sizeof(RpWorldCameraExt), rwID_WORLDOBJMODULE, func_0038C1B8,
                                             func_0038C268, WorldCopyCameraExt);
    status |= D_00667BA0;

    D_00667BA4 = RpAtomicRegisterPlugin(sizeof(RpWorldAtomicExt), rwID_WORLDOBJMODULE, func_0038C2D8,
                                             func_0038C318, WorldCopyAtomicExt);
    status |= D_00667BA4;

    D_00667BA8 = RpClumpRegisterPlugin(sizeof(RpWorldClumpExt), rwID_WORLDOBJMODULE, WorldInitClumpExt,
                                           WorldDeInitClumpExt, WorldCopyClumpExt);
    status |= D_00667BA8;

    D_00667BAC = RpLightRegisterPlugin(sizeof(RpWorldLightExt), rwID_WORLDOBJMODULE, func_0038C460,
                                           func_0038C4C8, WorldCopyLightExt);
    status |= D_00667BAC;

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

/* Sky light ties link a light and a sector. The removal loop accesses the second link at +0xC (0x0038B6EC). */
typedef struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
} RpLightTie;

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
extern RwMatrix *func_00334700(RwMatrix *, void *);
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
        func_00334700(RwFrameGetMatrix(clumpFrame), NULL);
        RwFrameUpdateObjects(clumpFrame);
    }

    clumpExt->unk4 = RWWORLDOBJGLOBAL(unk8);

    return world;
}

extern RwInt32 func_003331D8(RwInt32, ...);
extern RwError *func_003332A0(RwError *);

enum { rwID_WORLDPLUGIN = 2, E_RP_WORLD_CLUMPNOTINWORLD = 4 };

#define SetWorldError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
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

extern const RwSphere *func_00377A48(RpAtomic *atomic);

RwCamera *RwCameraForAllClumpsInFrustum(RwCamera *camera, void *data)
{
    RpWorldCameraExt *cameraExt;
    RpWorldSector **frustumSectors;
    RwInt32 sectorsRemaining, sectorIndex;
    RwInt32 renderFrame;

    RWWORLDOBJGLOBAL(unk8)++;
    renderFrame = RWWORLDOBJGLOBAL(unk8);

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

                if (clumpExt->unk4 != renderFrame)
                {
                    const RwSphere *sphere = func_00377A48(tie->apAtom);

                    if (RwCameraFrustumTestSphere(camera, sphere) != rwSPHEREOUTSIDE)
                    {
                        clumpExt->unk4 = renderFrame;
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
