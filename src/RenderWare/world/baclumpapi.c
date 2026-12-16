#include "baclump.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/baresour.h"
#include "../src/pipe/p2/pipelineglobals.h"

#include <math.h>

#define RwStreamWriteChunkHeader(stream, type, size) \
    func_00332E50(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

#undef RpClumpSetCallBack
#undef RpClumpGetCallBack

enum
{
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000
};

extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern RpGeometry *RpGeometryCreateSpace(RwReal radius);
extern const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);
extern const RwCamera *RwCameraStreamWrite(const RwCamera *camera, RwStream *stream);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *func_00332F40(RwStream *stream, const void *data, RwUInt32 bytes);
extern RwUInt32 lastSeenRightsPluginId;
extern RwUInt32 lastSeenExtraData;

extern RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);
extern RwModuleInfo D_0066C390;
extern RpWorld *RpAtomicGetWorld(const RpAtomic *atomic);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);
extern RwFreeList _rpAtomicFreeList, _rpClumpFreeList;
extern RwFreeList *RwFreeListForAllUsed(RwFreeList *list, void (*callback)(void *, void *), void *data);
extern void _rwObjectHasFrameReleaseFrame(void *object);
extern void func_00390DF0(RpGeometry *geometry);
extern RwPluginRegistry atomicTKList;
extern RwPluginRegistry clumpTKList;
extern RwInt32 _rpClumpCameraExtOffset, _rpClumpLightExtOffset;
extern RwInt32 _rpAtomicFreeListBlockSize, _rpAtomicFreeListPreallocBlocks;
extern RwInt32 _rpClumpFreeListBlockSize, _rpClumpFreeListPreallocBlocks;
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *, RwUInt32);
extern RpClump *RpClumpForAllCameras(RpClump *, RwCameraCallBack, void *);
extern RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor construct,
                                      RwPluginObjectDestructor destroy, RwPluginObjectCopy copy);

typedef struct RpClumpCameraExt RpClumpCameraExt;

struct RpClumpCameraExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

typedef struct RpClumpLightExt RpClumpLightExt;

struct RpClumpLightExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

#define RWCLUMPGLOBAL(var) (RWPLUGINOFFSET(rpClumpGlobals, RwEngineInstance, D_0066C390.globalsOffset)->var)

#define RPCLUMPLIGHTEXTFROMLIGHT(light) ((RpClumpLightExt *)((RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPLIGHTFROMCLUMPLIGHTEXT(ext) ((RpLight *)((RwUInt8 *)(ext) - _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCAMERA(camera) ((RpClumpCameraExt *)((RwUInt8 *)(camera) + _rpClumpCameraExtOffset))
#define RPCAMERAFROMCLUMPCAMERAEXT(ext) ((RwCamera *)((RwUInt8 *)(ext) - _rpClumpCameraExtOffset))
#define RPCLUMPLIGHTEXTFROMCONSTLIGHT(light) \
    ((const RpClumpLightExt *)((const RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera) \
    ((const RpClumpCameraExt *)((const RwUInt8 *)(camera) + _rpClumpCameraExtOffset))

static RpAtomic *CountAtomic(RpAtomic *atomic, void *pData)
{
    (*(RwInt32 *)pData)++;

    return atomic;
}

static RpLight *CountLight(RpLight *light, void *pData)
{
    (*(RwInt32 *)pData)++;

    return light;
}

static RwCamera *CountCamera(RwCamera *camera, void *pData)
{
    (*(RwInt32 *)pData)++;

    return camera;
}

RpClump *ClumpCallBack(RpClump *clump, void *data)
{
    return clump;
}

void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpAtomicFreeListBlockSize = blockSize;
    _rpAtomicFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpClumpFreeListBlockSize = blockSize;
    _rpClumpFreeListPreallocBlocks = numBlocksToPrealloc;
}

typedef struct rpGeometryList rpGeometryList;

struct rpGeometryList
{
    RpGeometry **geometries;
    RwInt32 numGeoms;
};

/* RenderWare's clump stream struct (baclump.c's _rpClump) */
typedef struct rpClump _rpClump;

struct rpClump
{
    RwInt32 numAtomics;
    RwInt32 numLights;
    RwInt32 numCameras;
};

enum
{
    rwID_WORLDPLUGIN = 2,
    E_RW_NOMEM = 0x80000013
};

extern RwBool _rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame);
extern RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList);
extern rwFrameList *_rwFrameListStreamWrite(const rwFrameList *frameList, RwStream *stream);
extern const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

/* Defined below: the geometry list's statics come first, so they call it out of line (0x377E24) */
RwInt32 RpClumpGetNumAtomics(RpClump *clump);

#define RWERROR(ecode) \
    do \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN; \
        _rwErrorCode.errorCode = func_003331D8 ecode; \
        func_003332A0(&_rwErrorCode); \
    } while (0)

static inline rpGeometryList *GeometryListDeinitialize(rpGeometryList *geomList)
{
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometryDestroy(geomList->geometries[i]);
    }

    if (geomList->geometries)
    {
        RwFree(geomList->geometries);
        geomList->geometries = NULL;
    }

    return geomList;
}

static inline RwBool GeometryListFindGeometry(const rpGeometryList *geomList, const RpGeometry *geom, RwInt32 *npIndex)
{
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        if (geomList->geometries[i] == geom)
        {
            if (npIndex)
            {
                *npIndex = i;
            }

            return TRUE;
        }
    }

    return FALSE;
}

static inline RwUInt32 GeometryListStreamGetSize(const rpGeometryList *geomList)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(RwInt32);
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        size += RpGeometryStreamGetSize(geom) + rwCHUNKHEADERSIZE;
    }

    return size;
}

static inline const rpGeometryList *GeometryListStreamWrite(const rpGeometryList *geomList, RwStream *stream)
{
    RwInt32 gl;
    RwInt32 i;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRYLIST, GeometryListStreamGetSize(geomList)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RwInt32)))
    {
        return NULL;
    }

    gl = geomList->numGeoms;
    if (!RwStreamWrite(stream, &gl, sizeof(gl)))
    {
        return NULL;
    }

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        if (!RpGeometryStreamWrite(geom, stream))
        {
            return NULL;
        }
    }

    return geomList;
}

static inline rpGeometryList *GeometryListInitialize(rpGeometryList *geomList, RpClump *clump)
{
    RwInt32 numGeoms;
    RpGeometry **fppCur;
    RwLLLink *cur;
    RwLLLink *end;

    numGeoms = RpClumpGetNumAtomics(clump);
    if (numGeoms > 0)
    {
        geomList->geometries =
            (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * numGeoms, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!geomList->geometries)
        {
            RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * numGeoms));
            return NULL;
        }
    }
    else
    {
        geomList->geometries = NULL;
    }

    geomList->numGeoms = 0;
    fppCur = geomList->geometries;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *apAtom = rwLLLinkGetData(cur, RpAtomic, inClumpLink);
        RpGeometry *geom = RpAtomicGetGeometry(apAtom);

        if (!GeometryListFindGeometry(geomList, geom, NULL))
        {
            RpGeometryAddRef(geom);
            *fppCur = geom;
            fppCur++;
            geomList->numGeoms++;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return geomList;
}

inline RwInt32 RpClumpGetNumAtomics(RpClump *clump)
{
    RwInt32 nNumAtomics = 0;

    RpClumpForAllAtomics(clump, CountAtomic, &nNumAtomics);

    return nNumAtomics;
}

inline RwInt32 RpClumpGetNumLights(RpClump *clump)
{
    RwInt32 nNumLights = 0;

    RpClumpForAllLights(clump, CountLight, &nNumLights);

    return nNumLights;
}

inline RwInt32 RpClumpGetNumCameras(RpClump *clump)
{
    RwInt32 nNumCameras = 0;

    RpClumpForAllCameras(clump, CountCamera, &nNumCameras);

    return nNumCameras;
}

inline RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        next = rwLLLinkGetNext(cur);

        if (!callback(atomic, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

inline RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->cameraList);
    end = rwLinkListGetTerminator(&clump->cameraList);
    while (cur != end)
    {
        RwCamera *camera = RPCAMERAFROMCLUMPCAMERAEXT(rwLLLinkGetData(cur, RpClumpCameraExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(camera, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

inline RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->lightList);
    end = rwLinkListGetTerminator(&clump->lightList);
    while (cur != end)
    {
        RpLight *light = RPLIGHTFROMCLUMPLIGHTEXT(rwLLLinkGetData(cur, RpClumpLightExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(light, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

RpClump *RpLightGetClump(const RpLight *light)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    return lightExt->clump;
}

RpClump *RwCameraGetClump(const RwCamera *camera)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    return cameraExt->clump;
}

RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback)
{
    if (callback)
    {
        clump->callback = callback;
    }
    else
    {
        clump->callback = ClumpCallBack;
    }

    return clump;
}

RpClumpCallBack RpClumpGetCallBack(const RpClump *clump)
{
    if (clump->callback != ClumpCallBack)
    {
        return clump->callback;
    }

    return NULL;
}

RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&atomicTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&clumpTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&atomicTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&atomicTKList, pluginID, alwaysCB);
}

RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    return _rwPluginRegistryAddPlgnStrmRightsCB(&atomicTKList, pluginID, rightsCB);
}

RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&clumpTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&clumpTKList, pluginID, alwaysCB);
}

RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&atomicTKList, pluginID);
}

RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&clumpTKList, pluginID);
}

RwBool RpAtomicValidatePlugins(const RpAtomic *atomic)
{
    return TRUE;
}

RwBool RpClumpValidatePlugins(const RpClump *clump)
{
    return TRUE;
}

static void *ClumpInitCameraEx(void *object, RwInt32 offset, RwInt32 size)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(object);

    rwLLLinkInitialize(&cameraExt->inClumpLink);
    cameraExt->clump = NULL;

    return object;
}

static void *ClumpDeInitCameraExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static void *ClumpInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(object);

    rwLLLinkInitialize(&lightExt->inClumpLink);
    lightExt->clump = NULL;

    return object;
}

static void *ClumpDeInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

RwBool _rpClumpRegisterExtensions(void)
{
    _rpClumpCameraExtOffset = RwCameraRegisterPlugin(sizeof(RpClumpCameraExt), rwID_CLUMP, ClumpInitCameraEx,
                                                     ClumpDeInitCameraExt, NULL);
    if (_rpClumpCameraExtOffset < 0)
    {
        return FALSE;
    }

    _rpClumpLightExtOffset = RpLightRegisterPlugin(sizeof(RpClumpLightExt), rwID_CLUMP, ClumpInitLightExt,
                                                   ClumpDeInitLightExt, NULL);

    if (_rpClumpLightExtOffset < 0)
    {
        return FALSE;
    }

    return TRUE;
}

RwObjectHasFrame *AtomicSync(RwObjectHasFrame *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpInterpolator *interpolator = &atomic->interpolator;

    if (interpolator->flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return object;
}

RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic)
{
    RxPipeline *pipeline = atomic->pipeline;

    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(currentAtomicPipeline);
    }

    if (RxPipelineExecute(pipeline, atomic, TRUE))
    {
        return atomic;
    }

    return NULL;
}

RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius)
{
    RpClump *clump;
    RpGeometry *geometry;
    RwFrame *frame;
    RpAtomic *atomic;
    RwV3d *pos;

    geometry = RpGeometryCreateSpace(radius);
    if (!geometry)
    {
        return NULL;
    }

    frame = RwFrameCreate();
    if (!frame)
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    pos = &RwFrameGetMatrix(frame)->pos;
    *pos = *position;

    atomic = RpAtomicCreate();
    if (!atomic)
    {
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    clump = RpClumpCreate();
    if (!clump)
    {
        RpAtomicDestroy(atomic);
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    RpAtomicSetFrame(atomic, frame);
    RpAtomicSetGeometry(atomic, geometry, 0);
    /* The space atomic is excluded from rendering (0x00379410–0x00379420). */
    RpAtomicSetFlags(atomic, RpAtomicGetFlags(atomic) & ~rpATOMICRENDER);
    RpGeometryDestroy(geometry);

    RpClumpAddAtomic(clump, atomic);
    RpClumpSetFrame(clump, frame);

    return clump;
}

typedef struct RpClumpStreamWriteStatus RpClumpStreamWriteStatus;

struct RpClumpStreamWriteStatus
{
    RwStream *stream;
    rwFrameList fl;
    rpGeometryList gl;
    RwBool success;
};

typedef struct rpAtomicBinary _rpAtomicBinary;

struct rpAtomicBinary
{
    RwInt32 frameIndex;
    RwInt32 geomIndex;
    RwInt32 flags;
    RwInt32 unused;
};

/* what an atomic streams besides its geometry's chunk and its plugins' data: its struct chunk (the header and
   _rpAtomicBinary) and one more chunk's header (0x28) */
#define rpATOMICSTREAMSTRUCTSIZE \
    (rwCHUNKHEADERSIZE + sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE)

extern RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic);

enum
{
    E_RW_BADVERSION = 0x80000004,
    E_RW_READ = 0x8000001A,
    rwLIBRARYBASEVERSION = 0x34000
};

extern RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex);
extern RpGeometry *RpGeometryStreamRead(RwStream *stream);
extern const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *reg, RwUInt32 id, void *obj,
                                                             RwUInt32 extraData);

/* The original's code (0x00377148), out of line; placed once its only caller, RpClumpStreamRead, matches */
static rpGeometryList *GeometryListStreamRead(RwStream *stream, rpGeometryList *geomList)
{
    RwInt32 gl;
    RwInt32 i;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &gl, sizeof(gl)) != sizeof(gl))
        {
            return NULL;
        }

        geomList->numGeoms = 0;

        if (gl > 0)
        {
            geomList->geometries = (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * gl, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
            if (!geomList->geometries)
            {
                RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * gl));
                return NULL;
            }
        }
        else
        {
            geomList->geometries = NULL;
        }

        for (i = 0; i < gl; i++)
        {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version))
            {
                GeometryListDeinitialize(geomList);
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                if (!(geomList->geometries[i] = RpGeometryStreamRead(stream)))
                {
                    GeometryListDeinitialize(geomList);
                    return NULL;
                }

                geomList->numGeoms++;
            }
            else
            {
                GeometryListDeinitialize(geomList);
                return NULL;
            }
        }

    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    return geomList;
}

static RpAtomic *ClumpAtomicStreamWrite(RpAtomic *atomic, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    _rpAtomicBinary a;

    if (!status->gl.numGeoms)
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, RpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            return NULL;
        }
    }
    else
    {
        RwUInt32 size = _rwPluginRegistryGetSize(&atomicTKList, atomic) + rpATOMICSTREAMSTRUCTSIZE;

        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, size))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(a)))
    {
        return NULL;
    }

    a.flags = RpAtomicGetFlags(atomic);
    a.unused = 0;

    if (status->fl.numFrames)
    {
        if (!_rwFrameListFindFrame(&status->fl, RpAtomicGetFrame(atomic), &a.frameIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (status->gl.numGeoms)
    {
        if (!GeometryListFindGeometry(&status->gl, RpAtomicGetGeometry(atomic), &a.geomIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!RwStreamWrite(status->stream, &a, sizeof(a)))
    {
        status->success = FALSE;
        return NULL;
    }

    if (!status->gl.numGeoms)
    {
        if (!RpGeometryStreamWrite(atomic->geometry, status->stream))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&atomicTKList, status->stream, atomic))
    {
        status->success = FALSE;
        return NULL;
    }

    return atomic;
}

static RpAtomic *ClumpAtomicStreamRead(RwStream *stream, rwFrameList *fl, rpGeometryList *gl)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpAtomic *atom;
        _rpAtomicBinary a;
        RpGeometry *geom;

        memset(&a, 0, sizeof(a));
        if (size != RwStreamRead(stream, &a, size))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        atom = RpAtomicCreate();
        if (!atom)
        {
            return NULL;
        }

        RpAtomicSetFlags(atom, a.flags);

        if (fl->numFrames)
        {
            RpAtomicSetFrame(atom, fl->frames[a.frameIndex]);
        }

        if (gl->numGeoms)
        {
            RpAtomicSetGeometry(atom, gl->geometries[a.geomIndex], 0);
        }
        else
        {
            status = RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version);
            if (!status)
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_READ));
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                geom = RpGeometryStreamRead(stream);
                if (!geom)
                {
                    RpAtomicDestroy(atom);
                    RWERROR((E_RW_READ));
                    return NULL;
                }
            }
            else
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_BADVERSION));
                return NULL;
            }

            RpAtomicSetGeometry(atom, geom, 0);
            RpGeometryDestroy(geom);
        }

        lastSeenRightsPluginId = 0;
        lastSeenExtraData = 0;

        if (!_rwPluginRegistryReadDataChunks(&atomicTKList, stream, atom))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        if (lastSeenRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&atomicTKList, lastSeenRightsPluginId, atom, lastSeenExtraData);
        }

        return atom;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

inline RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags)
{
    if (geometry != atomic->geometry)
    {
        if (geometry)
        {
            RpGeometryAddRef(geometry);
        }

        if (atomic->geometry)
        {
            RpGeometryDestroy(atomic->geometry);
        }

        atomic->geometry = geometry;

        if (!(flags & rpATOMICSAMEBOUNDINGSPHERE))
        {
            if (geometry)
            {
                atomic->boundingSphere = geometry->morphTarget[0].boundingSphere;
            }

            {
                RwFrame *frame = RpAtomicGetFrame(atomic);

                if (frame && RpAtomicGetWorld(atomic))
                {
                    RwFrameUpdateObjects(frame);
                }
            }
        }
    }

    return atomic;
}

/* RenderWare 3.6's rwObjectCopy (rwplcore.h), which the header here doesn't have */
#define rwObjectCopy(d, s) \
    do \
    { \
        ((RwUInt8 *)(d))[0] = ((RwUInt8 *)(s))[0]; \
        ((RwUInt8 *)(d))[1] = ((RwUInt8 *)(s))[1]; \
        ((RwUInt8 *)(d))[2] = ((RwUInt8 *)(s))[2]; \
        ((RwUInt8 *)(d))[3] = ((RwUInt8 *)(s))[3]; \
        ((RwObject *)(d))->parent = NULL; \
    } while (0)

extern const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *registry, void *destination,
                                                           const void *source);

RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListRemoveLLLink(&atomic->inClumpLink);
    atomic->clump = NULL;

    return clump;
}

RpClump *RpClumpRender(RpClump *clump)
{
    RpClump *result = clump;
    RwLLLink *cur;
    RwLLLink *end;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);

    while (cur != end)
    {
        RpAtomic *atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        if (RpAtomicGetFlags(atomic) & rpATOMICRENDER)
        {
            RwFrameGetLTM(RpAtomicGetFrame(atomic));

            if (!RpAtomicRender(atomic))
            {
                result = NULL;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return result;
}

RwBool RpAtomicInstance(RpAtomic *atomic)
{
    RpGeometry *geometry = atomic->geometry;

    if (geometry->numMorphTargets != 1)
    {
        return FALSE;
    }

    if (geometry->flags & rpGEOMETRYNATIVE)
    {
        return TRUE;
    }

    /* Drop cached Sky mesh resources before generating the native instance. */
    func_00390DF0(geometry);

    geometry->flags |= rpGEOMETRYNATIVEINSTANCE;
    RpAtomicRender(atomic);
    geometry->flags = (geometry->flags & ~rpGEOMETRYNATIVEINSTANCE) | rpGEOMETRYNATIVE;

    return TRUE;
}

static RpLight *DestroyClumpLight(RpLight *light, void *data);
static RwCamera *DestroyClumpCamera(RwCamera *camera, void *data);
static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *pData);

RwBool RpClumpDestroy(RpClump *clump)
{
    RwFrame *frame;

    _rwPluginRegistryDeInitObject(&clumpTKList, clump);

    RpClumpForAllAtomics(clump, DestroyClumpAtomic, NULL);
    RpClumpForAllLights(clump, DestroyClumpLight, NULL);
    RpClumpForAllCameras(clump, DestroyClumpCamera, NULL);

    frame = RpClumpGetFrame(clump);
    if (frame)
    {
        RwFrameDestroyHierarchy(frame);
    }

    RWSRCGLOBAL(memoryFree)(RWCLUMPGLOBAL(clumpFreeList), clump);

    return TRUE;
}

static void ClumpTidyDestroyClump(void *object, void *data)
{
    RpClumpDestroy((RpClump *)object);
}

static void ClumpTidyDestroyAtomic(void *object, void *data)
{
    RpAtomicDestroy((RpAtomic *)object);
}

static RpLight *DestroyClumpLight(RpLight *light, void *data)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    RpClumpRemoveLight(lightExt->clump, light);
    RpLightDestroy(light);

    return light;
}

static RwCamera *DestroyClumpCamera(RwCamera *camera, void *data)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    RpClumpRemoveCamera(cameraExt->clump, camera);
    RwCameraDestroy(camera);

    return camera;
}

static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *pData)
{
    RpAtomicDestroy(atomic);

    return atomic;
}

void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(RWCLUMPGLOBAL(clumpFreeList), ClumpTidyDestroyClump, NULL);
    RwFreeListForAllUsed(RWCLUMPGLOBAL(atomicFreeList), ClumpTidyDestroyAtomic, NULL);

    RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
    RwFreeListDestroy(RWCLUMPGLOBAL(clumpFreeList));

    RWCLUMPGLOBAL(atomicFreeList) = NULL;
    RWCLUMPGLOBAL(clumpFreeList) = NULL;

    D_0066C390.numInstances--;

    return instance;
}

void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    D_0066C390.globalsOffset = offset;

    RWCLUMPGLOBAL(atomicFreeList) =
        RwFreeListCreateAndPreallocateSpace(atomicTKList.sizeOfStruct, _rpAtomicFreeListBlockSize, 16,
                      _rpAtomicFreeListPreallocBlocks, &_rpAtomicFreeList,
                      rwMEMHINTDUR_GLOBAL | rwID_CLUMP);
    if (RWCLUMPGLOBAL(atomicFreeList))
    {
        RWCLUMPGLOBAL(clumpFreeList) =
            RwFreeListCreateAndPreallocateSpace(clumpTKList.sizeOfStruct, _rpClumpFreeListBlockSize, 16,
                          _rpClumpFreeListPreallocBlocks, &_rpClumpFreeList,
                          rwMEMHINTDUR_GLOBAL | rwID_ATOMIC);
        if (RWCLUMPGLOBAL(clumpFreeList))
        {
            D_0066C390.numInstances++;

            return instance;
        }

        RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
        RWCLUMPGLOBAL(atomicFreeList) = NULL;
    }

    return NULL;
}

RwStream *_rpReadAtomicRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, &lastSeenRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, &lastSeenExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteAtomicRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (!func_00332F40(s, &at->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!func_00332F40(s, &at->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeAtomicRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (at->pipeline && at->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic)
{
    RwUInt32 size;

    size = RpGeometryStreamGetSize(atomic->geometry) + rpATOMICSTREAMSTRUCTSIZE;
    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return size;
}

RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream)
{
    RpClumpStreamWriteStatus streamStatus;

    streamStatus.success = TRUE;
    streamStatus.stream = stream;
    streamStatus.fl.numFrames = 0;
    streamStatus.gl.numGeoms = 0;

    return ClumpAtomicStreamWrite(atomic, &streamStatus);
}

RpAtomic *RpAtomicStreamRead(RwStream *stream)
{
    rwFrameList fl;
    rpGeometryList gl;

    fl.numFrames = 0;
    gl.numGeoms = 0;

    return ClumpAtomicStreamRead(stream, &fl, &gl);
}


enum { rpERROR_ATOMICNOFRAME = 5 };
#define RWERRORWORLD(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_WORLDPLUGIN; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

typedef struct RpClumpCloneStatus RpClumpCloneStatus;

struct RpClumpCloneStatus
{
    RpClump *oldClump;
    RpClump *newClump;
    RwBool success;
};

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClumpCloneStatus *cloneStatus = (RpClumpCloneStatus *)pData;
    RpAtomic *newAtomic;
    RwFrame *frame;

    newAtomic = RpAtomicClone(atomic);
    if (!newAtomic)
    {
        cloneStatus->success = FALSE;
        return NULL;
    }

    frame = RpAtomicGetFrame(atomic);
    if (frame)
    {
        RpAtomicSetFrame(newAtomic, frame->root);
        RpClumpAddAtomic(cloneStatus->newClump, newAtomic);

        return atomic;
    }

    RpAtomicDestroy(newAtomic);
    RWERRORWORLD(rpERROR_ATOMICNOFRAME);
    return NULL;
}

RpAtomic *RpAtomicClone(RpAtomic *atomic)
{
    RpAtomic *newAtomic;

    newAtomic = RpAtomicCreate();
    if (!newAtomic)
    {
        return NULL;
    }

    rwObjectCopy(newAtomic, atomic);
    RpAtomicSetFlags(newAtomic, RpAtomicGetFlags(atomic));

    RpAtomicSetFrame(newAtomic, NULL);

    RpAtomicSetGeometry(newAtomic, atomic->geometry, 0);

    newAtomic->boundingSphere = atomic->boundingSphere;
    newAtomic->renderCallBack = atomic->renderCallBack;
    newAtomic->pipeline = atomic->pipeline;
    newAtomic->interpolator = atomic->interpolator;

    _rwPluginRegistryCopyObject(&atomicTKList, newAtomic, atomic);

    return newAtomic;
}

#define rwObjectHasFrameInitialize(o, t, s, syncFunc) \
    MACRO_START \
    { \
        rwObjectInitialize(o, t, s); \
        ((RwObjectHasFrame *)(o))->sync = (syncFunc); \
    } \
    MACRO_STOP

RpAtomic *RpAtomicCreate(void)
{
    RpAtomic *atomic;

    atomic = (RpAtomic *)RWSRCGLOBAL(memoryAlloc)(RWCLUMPGLOBAL(atomicFreeList), rwMEMHINTDUR_EVENT | rwID_ATOMIC);
    if (!atomic)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(atomic, rpATOMIC, 0, AtomicSync);
    atomic->repEntry = NULL;

    rwObjectSetFlags(atomic, rpATOMICCOLLISIONTEST | rpATOMICRENDER);
    rwObjectSetPrivateFlags(atomic, rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RpAtomicSetFrame(atomic, NULL);

    atomic->geometry = NULL;

    atomic->boundingSphere.radius = (RwReal)0;
    atomic->boundingSphere.center.x = (RwReal)0;
    atomic->boundingSphere.center.y = (RwReal)0;
    atomic->boundingSphere.center.z = (RwReal)0;
    atomic->worldBoundingSphere.radius = (RwReal)0;
    atomic->worldBoundingSphere.center.x = (RwReal)0;
    atomic->worldBoundingSphere.center.y = (RwReal)0;
    atomic->worldBoundingSphere.center.z = (RwReal)0;

    RpAtomicSetRenderCallBackMacro(atomic, AtomicDefaultRenderCallBack);

    atomic->interpolator.time = (RwReal)1;
    atomic->interpolator.recipTime = (RwReal)1;
    atomic->interpolator.startMorphTarget = 0;
    atomic->interpolator.endMorphTarget = 0;
    atomic->interpolator.position = (RwReal)0;
    atomic->interpolator.flags = rpINTERPOLATORDIRTYINSTANCE | rpINTERPOLATORDIRTYSPHERE;

    rwLLLinkInitialize(&atomic->inClumpLink);
    atomic->clump = NULL;

    atomic->pipeline = NULL;

    rwLinkListInitialize(&atomic->llWorldSectorsInAtomic);

    _rwPluginRegistryInitObject(&atomicTKList, atomic);

    return atomic;
}

RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame)
{
    _rwObjectHasFrameSetFrame(atomic, frame);
    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return atomic;
}

RwBool RpAtomicDestroy(RpAtomic *atomic)
{
    _rwPluginRegistryDeInitObject(&atomicTKList, atomic);

    if (atomic->repEntry)
    {
        RwResourcesFreeResEntry(atomic->repEntry);
    }

    RpAtomicSetGeometry(atomic, NULL, 0);

    _rwObjectHasFrameReleaseFrame(atomic);

    RWSRCGLOBAL(memoryFree)(RWCLUMPGLOBAL(atomicFreeList), atomic);

    return TRUE;
}

RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    lightExt->clump = NULL;
    rwLinkListRemoveLLLink(&lightExt->inClumpLink);
    lightExt->inClumpLink.next = NULL;
    lightExt->inClumpLink.prev = NULL;

    return clump;
}

RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    cameraExt->clump = NULL;
    rwLinkListRemoveLLLink(&cameraExt->inClumpLink);
    cameraExt->inClumpLink.next = NULL;
    cameraExt->inClumpLink.prev = NULL;

    return clump;
}

RpClump *RpClumpClone(RpClump *clump)
{
    RpClumpCloneStatus clumpCloneStatus;
    RwFrame *clone;

    clumpCloneStatus.oldClump = clump;
    clumpCloneStatus.newClump = RpClumpCreate();
    if (!clumpCloneStatus.newClump)
    {
        return NULL;
    }

    clone = _rwFrameCloneAndLinkClones(RpClumpGetFrame(clumpCloneStatus.oldClump));
    RpClumpSetFrame(clumpCloneStatus.newClump, clone);
    if (!clone)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.success = TRUE;
    RpClumpForAllAtomics(clumpCloneStatus.oldClump, ClumpAtomicCloneAndAttach, &clumpCloneStatus);

    _rwFramePurgeClone(RpClumpGetFrame(clumpCloneStatus.oldClump));

    if (!clumpCloneStatus.success)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.newClump->callback = clumpCloneStatus.oldClump->callback;

    _rwPluginRegistryCopyObject(&clumpTKList, clumpCloneStatus.newClump, clumpCloneStatus.oldClump);

    return clumpCloneStatus.newClump;
}

extern RwUInt32 RpLightStreamGetSize(const RpLight *light);
extern RwUInt32 RwCameraStreamGetSize(const RwCamera *camera);

RpLight *ClumpLightStreamWrite(RpLight *light, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, (RwFrame *)rwObjectGetParent(light), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        func_00332F40(status->stream, &frameIndex, sizeof(RwInt32)) && RpLightStreamWrite(light, status->stream))
    {
        return light;
    }

    status->success = FALSE;
    return NULL;
}

RwCamera *ClumpCameraStreamWrite(RwCamera *camera, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, (RwFrame *)rwObjectGetParent(camera), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        func_00332F40(status->stream, &frameIndex, sizeof(RwInt32)) && RwCameraStreamWrite(camera, status->stream))
    {
        return camera;
    }

    status->success = FALSE;
    return NULL;
}

RpLight *ClumpLightAddSize(RpLight *light, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rwCHUNKHEADERSIZE + sizeof(RwInt32);
    *size += RpLightStreamGetSize(light) + rwCHUNKHEADERSIZE;

    return light;
}

RwCamera *ClumpCameraAddSize(RwCamera *camera, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rwCHUNKHEADERSIZE + sizeof(RwInt32);
    *size += RwCameraStreamGetSize(camera) + rwCHUNKHEADERSIZE;

    return camera;
}

RpAtomic *ClumpAtomicAddSize(RpAtomic *atomic, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rpATOMICSTREAMSTRUCTSIZE;
    *size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return atomic;
}

RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, version;

    if (RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        RwUInt32 sizeOfInfo = sizeof(*clumpChunkInfo);
        RwUInt32 bytes = RwStreamRead(stream, clumpChunkInfo, sizeOfInfo);

        if (bytes == sizeOfInfo)
        {
            *bytesRead = size + rwCHUNKHEADERSIZE;
            return clumpChunkInfo;
        }
    }

    return NULL;
}

RwUInt32 RpClumpStreamGetSize(RpClump *clump)
{
    RwUInt32 size;
    rwFrameList fl;
    rpGeometryList gl;

    size = sizeof(_rpClump) + rwCHUNKHEADERSIZE;

    if (!_rwFrameListInitialize(&fl, RpClumpGetFrame(clump)))
    {
        return 0;
    }

    size += _rwFrameListStreamGetSize(&fl) + rwCHUNKHEADERSIZE;
    _rwFrameListDeinitialize(&fl);

    gl.numGeoms = 0;
    if (!GeometryListInitialize(&gl, clump))
    {
        return 0;
    }

    size += GeometryListStreamGetSize(&gl) + rwCHUNKHEADERSIZE;
    GeometryListDeinitialize(&gl);

    RpClumpForAllAtomics(clump, ClumpAtomicAddSize, &size);
    RpClumpForAllLights(clump, ClumpLightAddSize, &size);
    RpClumpForAllCameras(clump, ClumpCameraAddSize, &size);

    size += _rwPluginRegistryGetSize(&clumpTKList, clump) + rwCHUNKHEADERSIZE;

    return size;
}

RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream)
{
    _rpClump cl;
    RpClumpStreamWriteStatus streamStatus;

    if (!RwStreamWriteChunkHeader(stream, rwID_CLUMP, RpClumpStreamGetSize(clump)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(cl)))
    {
        return NULL;
    }

    cl.numAtomics = RpClumpGetNumAtomics(clump);
    cl.numLights = RpClumpGetNumLights(clump);
    cl.numCameras = RpClumpGetNumCameras(clump);
    if (!RwStreamWrite(stream, &cl, sizeof(cl)))
    {
        return NULL;
    }

    if (!_rwFrameListInitialize(&streamStatus.fl, RpClumpGetFrame(clump)))
    {
        return NULL;
    }

    if (!_rwFrameListStreamWrite(&streamStatus.fl, stream))
    {
        _rwFrameListDeinitialize(&streamStatus.fl);
        return NULL;
    }

    streamStatus.gl.numGeoms = 0;
    if (!GeometryListInitialize(&streamStatus.gl, clump))
    {
        return NULL;
    }

    if (!GeometryListStreamWrite(&streamStatus.gl, stream))
    {
        GeometryListDeinitialize(&streamStatus.gl);
        return NULL;
    }

    streamStatus.success = TRUE;
    streamStatus.stream = stream;

    RpClumpForAllAtomics(clump, ClumpAtomicStreamWrite, &streamStatus);

    if (cl.numLights > 0 && streamStatus.success)
    {
        RpClumpForAllLights(clump, ClumpLightStreamWrite, &streamStatus);
    }

    if (cl.numCameras > 0 && streamStatus.success)
    {
        RpClumpForAllCameras(clump, ClumpCameraStreamWrite, &streamStatus);
    }

    GeometryListDeinitialize(&streamStatus.gl);
    _rwFrameListDeinitialize(&streamStatus.fl);

    if (!streamStatus.success)
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&clumpTKList, stream, clump))
    {
        return NULL;
    }

    return clump;
}

/* Inlined into RpClumpStreamRead below (0x378810, 0x378A78, 0x378BB8, 0x378D18) but called by RpClumpCreateSpace and
   RpClumpClone, which come before them */
inline RpClump *RpClumpCreate(void)
{
    RpClump *clump;

    clump = (RpClump *)RWSRCGLOBAL(memoryAlloc)(RWCLUMPGLOBAL(clumpFreeList), rwMEMHINTDUR_EVENT | rwID_CLUMP);
    if (!clump)
    {
        return NULL;
    }

    rwObjectInitialize(clump, rpCLUMP, 0);

    rwLLLinkInitialize(&clump->inWorldLink);

    rwLinkListInitialize(&clump->atomicList);
    rwLinkListInitialize(&clump->lightList);
    rwLinkListInitialize(&clump->cameraList);

    clump->callback = ClumpCallBack;

    _rwPluginRegistryInitObject(&clumpTKList, clump);

    return clump;
}

inline RpClump *RpClumpAddLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    RwLLLink *link = &lightExt->inClumpLink;
    RwLLLink *list = &clump->lightList.link;

    link->next = list->next;
    lightExt->inClumpLink.prev = list;
    lightExt->clump = clump;
    list->next->prev = link;
    list->next = link;

    return clump;
}

inline RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    RwLLLink *link = &cameraExt->inClumpLink;
    RwLLLink *list = &clump->cameraList.link;

    link->next = list->next;
    cameraExt->inClumpLink.prev = list;
    cameraExt->clump = clump;
    list->next->prev = link;
    list->next = link;

    return clump;
}

inline RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListAddLLLink(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;

    return clump;
}



extern RpLight *RpLightStreamRead(RwStream *stream);
extern RwCamera *RwCameraStreamRead(RwStream *stream);
extern rwFrameList *_rwFrameListStreamRead(RwStream *stream, rwFrameList *frameList);

/* Near-miss (456 of 469 instructions under the unit's flags, -O3): everything but the inlined RpClumpCreate's
   scheduling (0x378824-0x378860), where the game computes the callback's and TKList's addresses before the lists'
   pointers ($v1/$a2/$a3, as here) and clears inWorldLink after them; here the inWorldLink store comes first. No order of
   RpClumpCreate's statements that keeps RpClumpCreate itself matching does better */
RpClump *RpClumpStreamRead(RwStream *stream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpClump *clump;
        RpAtomic *atom;
        _rpClump cl;
        rwFrameList fl;
        rpGeometryList gl;
        RwInt32 i;
        RwUInt32 chunkversion;

        status = (RwStreamRead(stream, &cl, sizeof(cl)) == sizeof(cl));
        if (!status)
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        clump = RpClumpCreate();
        if (!clump)
        {
            return NULL;
        }

        status = RwStreamFindChunk(stream, rwID_FRAMELIST, NULL, &chunkversion);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != _rwFrameListStreamRead(stream, &fl));
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        RpClumpSetFrame(clump, fl.frames[0]);

        status = RwStreamFindChunk(stream, rwID_GEOMETRYLIST, NULL, &chunkversion);
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != GeometryListStreamRead(stream, &gl));
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        for (i = 0; i < cl.numAtomics; i++)
        {
            status = RwStreamFindChunk(stream, rwID_ATOMIC, NULL, &version);
            if (status)
            {
                atom = ClumpAtomicStreamRead(stream, &fl, &gl);
                status = (atom != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpClumpAddAtomic(clump, atom);
        }

        for (i = 0; i < cl.numLights; i++)
        {
            RpLight *light;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_LIGHT, NULL, NULL);
            }

            if (status)
            {
                light = RpLightStreamRead(stream);
                status = (light != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpLightSetFrame(light, fl.frames[frameIndex]);
            RpClumpAddLight(clump, light);
        }

        for (i = 0; i < cl.numCameras; i++)
        {
            RwCamera *camera;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_CAMERA, NULL, NULL);
            }

            if (status)
            {
                camera = RwCameraStreamRead(stream);
                status = (camera != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RwCameraSetFrame(camera, fl.frames[frameIndex]);
            RpClumpAddCamera(clump, camera);
        }

        GeometryListDeinitialize(&gl);
        _rwFrameListDeinitialize(&fl);

        status = (_rwPluginRegistryReadDataChunks(&clumpTKList, stream, clump) != NULL);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        return clump;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

#define RwRealMax2(a, b) (((a) > (b)) ? (a) : (b))
#define RwRealMax3(a, b, c) RwRealMax2(a, RwRealMax2(c, b))

void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic)
{
    RpGeometry *geom;

    geom = RpAtomicGetGeometry(atomic);
    if (geom)
    {
        RpInterpolator *interpolator = &atomic->interpolator;

        if ((interpolator->startMorphTarget == interpolator->endMorphTarget) ||
            (interpolator->startMorphTarget >= geom->numMorphTargets) ||
            (interpolator->endMorphTarget >= geom->numMorphTargets))
        {
            if ((interpolator->startMorphTarget >= geom->numMorphTargets) ||
                (interpolator->endMorphTarget >= geom->numMorphTargets))
            {
                atomic->boundingSphere = geom->morphTarget[0].boundingSphere;
            }
            else
            {
                atomic->boundingSphere = geom->morphTarget[interpolator->startMorphTarget].boundingSphere;
            }
        }
        else
        {
            RpMorphTarget *startMorphTarget;
            RpMorphTarget *endMorphTarget;
            RwReal scale;

            scale = interpolator->recipTime * interpolator->position;
            startMorphTarget = &geom->morphTarget[interpolator->startMorphTarget];
            endMorphTarget = &geom->morphTarget[interpolator->endMorphTarget];

            atomic->boundingSphere.radius =
                (endMorphTarget->boundingSphere.radius - startMorphTarget->boundingSphere.radius) * scale +
                startMorphTarget->boundingSphere.radius;

            RwV3dSub(&atomic->boundingSphere.center, &endMorphTarget->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
            RwV3dScale(&atomic->boundingSphere.center, &atomic->boundingSphere.center, scale);
            RwV3dAdd(&atomic->boundingSphere.center, &atomic->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
        }

        interpolator->flags &= ~rpINTERPOLATORDIRTYSPHERE;

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }
}

/* Near-miss (73 of 76 instructions with -ffast-math, which the unit doesn't use yet: the game's max.s and bare sqrt.s
   need it, 0x377b30): the game keeps the larger scale in $f1 for the square root (0x377b34), gcc in $f0 */
const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic)
{
    RwMatrix *matrix;
    RwFrame *frame;

    frame = RpAtomicGetFrame(atomic);

    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    if (RwFrameDirty(frame) || (rwObjectGetPrivateFlags(atomic) & rpATOMICPRIVATEWORLDBOUNDDIRTY))
    {
        matrix = RwFrameGetLTM(frame);
        RwV3dTransformPoint(&atomic->worldBoundingSphere.center, &atomic->boundingSphere.center, matrix);

        if (rwMatrixTestFlags(matrix, rwMATRIXTYPEORTHONORMAL) != rwMATRIXTYPEORTHONORMAL)
        {
            RwReal atomicXScale2;
            RwReal atomicYScale2;
            RwReal atomicZScale2;
            RwReal atomicScale;
            RwReal atomicScale2;
            RwV3d *right, *up, *at;

            right = &matrix->right;
            up = &matrix->up;
            at = &matrix->at;

            atomicXScale2 = RwV3dDotProduct(right, right);
            atomicYScale2 = RwV3dDotProduct(up, up);
            atomicZScale2 = RwV3dDotProduct(at, at);

            atomicScale2 = RwRealMax3(atomicXScale2, atomicYScale2, atomicZScale2);
            rwSqrtMacro(&atomicScale, atomicScale2);

            atomic->worldBoundingSphere.radius = atomicScale * atomic->boundingSphere.radius;
        }
        else
        {
            atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius;
        }

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }

    return &atomic->worldBoundingSphere;
}
