#include <rwcore.h>

extern void _rwDMAForceBufferSwap(void);

/* The native mesh reader installs this destroy notification at 0x003904B4. Name inferred. */
void SkyMeshEntryDestroyNotify(RwResEntry *entry)
{
    const rwPS2AllResEntryHeader *header = (const rwPS2AllResEntryHeader *)(entry + 1);
    if (header->refCnt)
    {
        _rwDMAForceBufferSwap();
        _rwDMAForceBufferSwap();
    }
}

extern void _rwMeshCacheDestroy(RwMeshCache *cache);

/* The registrar at 0x00396E78 installs both callbacks for geometry, atomic and sector caches. Names inferred. */
void *SkyMeshCachePluginConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    *RWPLUGINOFFSET(RwMeshCache *, object, offset) = NULL;
    return object;
}

void *SkyMeshCachePluginDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    RwMeshCache *cache = *RWPLUGINOFFSET(RwMeshCache *, object, offset);
    if (cache)
        _rwMeshCacheDestroy(cache);
    return object;
}

#include <rpworld.h>

/* The mesh cache plugin's offsets in a geometry, an atomic and a world sector */
RwInt32 meshCacheGeometryOffset;
RwInt32 meshCacheAtomicOffset; /* (an atomic's: name invented after the geometry's) */
RwInt32 meshCacheWorldSectorOffset; /* (a world sector's: name invented after the geometry's) */

/* Resizes an object's mesh cache to this many meshes, freeing the entries it had (0x0038FD98) */
extern RwMeshCache **_rwMeshCacheReset(RwMeshCache **cacheRef, RwUInt32 numMeshes);

/* An object's mesh cache, sized for its mesh header's meshes (the header is read again for the resize, 0x397218) */
#define SkyMeshCacheGet(_cacheRef, _mesh) \
    (((NULL != *(_cacheRef)) && ((*(_cacheRef))->lengthOfMeshesArray == (_mesh)->numMeshes)) \
         ? (_cacheRef) \
         : _rwMeshCacheReset((_cacheRef), (_mesh)->numMeshes))

/* 0x3971d0-0x397448: name invented. A copied geometry gets a cache for its meshes, or none without a mesh header. */
static void *SkyGeometryMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    RpGeometry *geometry = (RpGeometry *)dstObject;

    if (geometry->mesh)
    {
        if (!*SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset), geometry->mesh))
        {
            return NULL;
        }
    }
    else
    {
        *RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset) = NULL;
    }

    return dstObject;
}

/* Name invented. Only an atomic whose geometry has morph targets to interpolate has a cache of its own. */
static void *SkyAtomicMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)dstObject;
    RpGeometry *geometry = atomic->geometry;

    if (geometry->mesh && geometry->numMorphTargets > 1)
    {
        if (!*SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, atomic, meshCacheAtomicOffset), geometry->mesh))
        {
            return NULL;
        }
    }
    else
    {
        *RWPLUGINOFFSET(RwMeshCache *, atomic, meshCacheAtomicOffset) = NULL;
    }

    return dstObject;
}

/* Name invented */
static void *SkyWorldSectorMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size)
{
    RpWorldSector *sector = (RpWorldSector *)dstObject;

    if (sector->mesh)
    {
        if (!*SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset), sector->mesh))
        {
            return NULL;
        }
    }
    else
    {
        *RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset) = NULL;
    }

    return dstObject;
}

/* Name invented. A streamed atomic's cache: its geometry's when it has one morph target, its own otherwise. */
static RwBool SkyAtomicMeshCacheStreamAlways(void *object, RwInt32 offset, RwInt32 size)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = atomic->geometry;

    if (geometry->mesh)
    {
        if (geometry->numMorphTargets == 1)
        {
            if (!*SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, geometry, meshCacheGeometryOffset), geometry->mesh))
            {
                return FALSE;
            }
        }
        else
        {
            if (!*SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, atomic, meshCacheAtomicOffset), geometry->mesh))
            {
                return FALSE;
            }
        }
    }

    return TRUE;
}

/* Name invented */
static RwBool SkyWorldSectorMeshCacheStreamAlways(void *object, RwInt32 offset, RwInt32 size)
{
    RpWorldSector *sector = (RpWorldSector *)object;

    if (sector->mesh)
    {
        RwMeshCache **cacheRef = SkyMeshCacheGet(RWPLUGINOFFSET(RwMeshCache *, sector, meshCacheWorldSectorOffset), sector->mesh);

        if (!*cacheRef)
        {
            return FALSE;
        }
    }

    return TRUE;
}

enum { rwID_MESHCACHEPLUGIN = 0x50F };  /* real name unknown */

typedef RwBool (*SkyPluginDataChunkAlwaysCallBack)(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
extern RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, SkyPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 pluginID, SkyPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                           RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

/* 0x396e78, called from RpWorldPluginAttach (GTA III's name; the PC source's wrldpipe.h declares it too) */
RwBool _rxWorldDevicePluginAttach(void)
{
    RwInt32 status;

    meshCacheGeometryOffset =
        RpGeometryRegisterPlugin(sizeof(RwMeshCache *), rwID_MESHCACHEPLUGIN, SkyMeshCachePluginConstruct,
                                 SkyMeshCachePluginDestruct, SkyGeometryMeshCacheCopy);
    meshCacheAtomicOffset = RpAtomicRegisterPlugin(sizeof(RwMeshCache *), rwID_MESHCACHEPLUGIN, SkyMeshCachePluginConstruct,
                                        SkyMeshCachePluginDestruct, SkyAtomicMeshCacheCopy);
    meshCacheWorldSectorOffset = RpWorldSectorRegisterPlugin(sizeof(RwMeshCache *), rwID_MESHCACHEPLUGIN, SkyMeshCachePluginConstruct,
                                             SkyMeshCachePluginDestruct, SkyWorldSectorMeshCacheCopy);

    status = RpAtomicSetStreamAlwaysCallBack(rwID_MESHCACHEPLUGIN, SkyAtomicMeshCacheStreamAlways);
    status |= RpWorldSectorSetStreamAlwaysCallBack(rwID_MESHCACHEPLUGIN, SkyWorldSectorMeshCacheStreamAlways);

    if ((meshCacheGeometryOffset | meshCacheAtomicOffset | meshCacheWorldSectorOffset | status) < 0)
    {
        return FALSE;
    }

    return TRUE;
}
