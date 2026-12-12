#include <rwcore.h>
#include <rpworld.h>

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

/* World-object lifecycle callbacks still linked from the original module. */
extern void *func_0038C048(void *, RwInt32, RwInt32);
extern void *func_0038C128(void *, RwInt32, RwInt32);
extern void *func_0038C1B8(void *, RwInt32, RwInt32);
extern void *func_0038C268(void *, RwInt32, RwInt32);
extern void *func_0038C2D8(void *, RwInt32, RwInt32);
extern void *func_0038C318(void *, RwInt32, RwInt32);
extern void *func_0038C3E8(void *, RwInt32, RwInt32);
extern void *func_0038C458(void *, RwInt32, RwInt32);
extern void *func_0038C460(void *, RwInt32, RwInt32);
extern void *func_0038C4C8(void *, RwInt32, RwInt32);
extern void *func_0038C218(void *, const void *, RwInt32, RwInt32);
extern void *func_0038C310(void *, const void *, RwInt32, RwInt32);
extern void *func_0038C418(void *, const void *, RwInt32, RwInt32);
extern void *func_0038C488(void *, const void *, RwInt32, RwInt32);

/* Stream rights callbacks live in the clump, material and binary-world modules. */
extern RwStream *func_00378FE8(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *func_00376DF8(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *func_00376EF8(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *_rpReadMaterialRights(RwStream *, RwInt32, void *, RwInt32, RwInt32);
extern RwStream *func_00379058(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *func_00376E68(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *func_00376F68(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwStream *_rpWriteMaterialRights(RwStream *, RwInt32, const void *, RwInt32, RwInt32);
extern RwInt32 func_003790C0(const void *, RwInt32, RwInt32);
extern RwInt32 func_00376ED0(const void *, RwInt32, RwInt32);
extern RwInt32 func_00376FD0(const void *, RwInt32, RwInt32);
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

extern RwStream *func_0037F420(const RpMeshHeader *mesh, const void *object, RwStream *stream, const RpMaterialList *materials);
extern RpMeshHeader *func_0037F680(RwStream *stream, const void *object, const RpMaterialList *materials);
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

    return func_0037F420(geometry->mesh, geometry, stream, &geometry->matList);
}

static RwStream *readGeometryMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                  RwInt32 sizeInObject)
{
    RpGeometry *geometry = (RpGeometry *)object;

    geometry->mesh = func_0037F680(stream, geometry, &geometry->matList);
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

    return func_0037F420(sector->mesh, world, stream, &world->matList);
}

static RwStream *readSectorMesh(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                                RwInt32 sizeInObject)
{
    RpWorldSector *sector = (RpWorldSector *)object;
    const RpWorld *world = RpWorldSectorGetWorld(sector);

    sector->mesh = func_0037F680(stream, world, &world->matList);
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

RwBool _rpWorldObjRegisterExtensions(void)
{
    RwInt32 status;

    status = RwEngineRegisterPlugin(sizeof(rpWorldObjGlobals), rwID_WORLDOBJMODULE, func_0038C048, func_0038C128);

    D_00667BA0 = RwCameraRegisterPlugin(sizeof(RpWorldCameraExt), rwID_WORLDOBJMODULE, func_0038C1B8,
                                             func_0038C268, func_0038C218);
    status |= D_00667BA0;

    D_00667BA4 = RpAtomicRegisterPlugin(sizeof(RpWorldAtomicExt), rwID_WORLDOBJMODULE, func_0038C2D8,
                                             func_0038C318, func_0038C310);
    status |= D_00667BA4;

    D_00667BA8 = RpClumpRegisterPlugin(sizeof(RpWorldClumpExt), rwID_WORLDOBJMODULE, func_0038C3E8,
                                           func_0038C458, func_0038C418);
    status |= D_00667BA8;

    D_00667BAC = RpLightRegisterPlugin(sizeof(RpWorldLightExt), rwID_WORLDOBJMODULE, func_0038C460,
                                           func_0038C4C8, func_0038C488);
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
    status |= RpAtomicRegisterPluginStream(rwID_RIGHTTORENDER, func_00378FE8, func_00379058,
                                           func_003790C0);
    status |= RpWorldRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |=
        RpWorldRegisterPluginStream(rwID_RIGHTTORENDER, func_00376DF8, func_00376E68, func_00376ED0);
    status |= RpWorldSectorRegisterPlugin(0, rwID_RIGHTTORENDER, NULL, NULL, NULL);
    status |=
        RpWorldSectorRegisterPluginStream(rwID_RIGHTTORENDER, func_00376EF8, func_00376F68, func_00376FD0);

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
