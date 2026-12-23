#include "../../src/pipe/p2/pipelineglobals.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/wrldpipe.c#1 $";

enum
{
    rwID_WORLDPLUGIN = 2,
    E_RW_DEFAULTPIPELINECREATION = 0x80000006
};

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);


#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } while (0)

/* the game's own PS2All pipelines, by ID (0x1001 material, 0x1002 atomic, 0x1003 sector) */
extern RxPipeline *GetPS2Pipeline(RwUInt32 pipelineId);

extern RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
extern RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);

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

extern void _rwMeshCacheDestroy(RwMeshCache *cache);

enum { rwID_MESHCACHEPLUGIN = 0x50F };  /* real name unknown */

typedef RwBool (*SkyPluginDataChunkAlwaysCallBack)(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
extern RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, SkyPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 pluginID, SkyPluginDataChunkAlwaysCallBack alwaysCB);
extern RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                           RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);

/* the mesh cache plugin's callbacks, registered by _rxWorldDevicePluginAttach */
void *SkyMeshCachePluginConstruct(void *object, RwInt32 offset, RwInt32 size);
void *SkyMeshCachePluginDestruct(void *object, RwInt32 offset, RwInt32 size);
static void *SkyGeometryMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static void *SkyAtomicMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static void *SkyWorldSectorMeshCacheCopy(void *dstObject, const void *srcObject, RwInt32 offset, RwInt32 size);
static RwBool SkyAtomicMeshCacheStreamAlways(void *object, RwInt32 offset, RwInt32 size);
static RwBool SkyWorldSectorMeshCacheStreamAlways(void *object, RwInt32 offset, RwInt32 size);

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

/* These Sky platform-default getters have inferred names (0x00396F58 to 0x00396F88). */
RxPipeline *SkyGetPlatformMaterialPipeline(void)
{
    return RXPIPELINEGLOBAL(platformMaterialPipeline);
}

RxPipeline *SkyGetPlatformAtomicPipeline(void)
{
    return RXPIPELINEGLOBAL(platformAtomicPipeline);
}

RxPipeline *SkyGetPlatformSectorPipeline(void)
{
    return RXPIPELINEGLOBAL(platformWorldSectorPipeline);
}

RwBool _rpCreatePlatformMaterialPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1001);
    RXPIPELINEGLOBAL(platformMaterialPipeline) = pipe;

    if (pipe)
    {
        RpMaterialSetDefaultPipeline(pipe);
        return TRUE;
    }

    RpMaterialSetDefaultPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 material pipes"));
    return TRUE;
}

RwBool _rpCreatePlatformWorldSectorPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1003);
    RXPIPELINEGLOBAL(platformWorldSectorPipeline) = pipe;

    if (pipe)
    {
        RpWorldSetDefaultSectorPipeline(pipe);
        return TRUE;
    }

    RpWorldSetDefaultSectorPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 sector pipes"));
    return TRUE;
}

/* "stomic": the game's spelling */
RwBool _rpCreatePlatformAtomicPipelines(void)
{
    RxPipeline *pipe;

    pipe = GetPS2Pipeline(0x1002);
    RXPIPELINEGLOBAL(platformAtomicPipeline) = pipe;

    if (pipe)
    {
        RpAtomicSetDefaultPipeline(pipe);
        return TRUE;
    }

    RpAtomicSetDefaultPipeline(NULL);
    RWERROR((E_RW_DEFAULTPIPELINECREATION, "PS2 stomic pipes"));
    return TRUE;
}

void _rpDestroyPlatformMaterialPipelines(void)
{
    RpMaterialSetDefaultPipeline(NULL);
}

void _rpDestroyPlatformAtomicPipelines(void)
{
    RpAtomicSetDefaultPipeline(NULL);
}

void _rpDestroyPlatformWorldSectorPipelines(void)
{
    RpWorldSetDefaultSectorPipeline(NULL);
}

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
