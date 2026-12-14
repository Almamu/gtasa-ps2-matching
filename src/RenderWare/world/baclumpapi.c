#include "baclump.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/baresour.h"
#include "../src/pipe/p2/pipelineglobals.h"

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
    rwMEMHINTDUR_GLOBAL = 0x40000
};

extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern RwUInt32 func_0037B3B0(const RpGeometry *geometry);
extern RpGeometry *RpGeometryCreateSpace(RwReal radius);
extern const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);
extern const RwCamera *RwCameraStreamWrite(const RwCamera *camera, RwStream *stream);
extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 bytes);
extern RwStream *func_00332F40(RwStream *stream, const void *data, RwUInt32 bytes);
extern RwUInt32 lastSeenRightsPluginId;
extern RwUInt32 lastSeenExtraData;

extern RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);
extern RwModuleInfo D_0066C390;
extern RpWorld *RpAtomicGetWorld(const RpAtomic *atomic);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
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

RwInt32 RpClumpGetNumAtomics(RpClump *clump)
{
    RwInt32 nNumAtomics = 0;

    RpClumpForAllAtomics(clump, CountAtomic, &nNumAtomics);

    return nNumAtomics;
}

RwInt32 RpClumpGetNumLights(RpClump *clump)
{
    RwInt32 nNumLights = 0;

    RpClumpForAllLights(clump, CountLight, &nNumLights);

    return nNumLights;
}

RwInt32 RpClumpGetNumCameras(RpClump *clump)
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

RpClump *RpClumpAddLight(RpClump *clump, RpLight *light)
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

RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    lightExt->clump = NULL;
    rwLinkListRemoveLLLink(&lightExt->inClumpLink);
    lightExt->inClumpLink.next = NULL;
    lightExt->inClumpLink.prev = NULL;

    return clump;
}

RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera)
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

RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    cameraExt->clump = NULL;
    rwLinkListRemoveLLLink(&cameraExt->inClumpLink);
    cameraExt->inClumpLink.next = NULL;
    cameraExt->inClumpLink.prev = NULL;

    return clump;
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

RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame)
{
    _rwObjectHasFrameSetFrame(atomic, frame);
    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return atomic;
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

RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListAddLLLink(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;

    return clump;
}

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
        func_00335D38(atomicTKList.sizeOfStruct, _rpAtomicFreeListBlockSize, 16,
                      _rpAtomicFreeListPreallocBlocks, &_rpAtomicFreeList,
                      rwMEMHINTDUR_GLOBAL | rwID_CLUMP);
    if (RWCLUMPGLOBAL(atomicFreeList))
    {
        RWCLUMPGLOBAL(clumpFreeList) =
            func_00335D38(clumpTKList.sizeOfStruct, _rpClumpFreeListBlockSize, 16,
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
    if (!func_00332FE0(s, &lastSeenRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!func_00332FE0(s, &lastSeenExtraData, sizeof(RwInt32)))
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

typedef struct rpGeometryList rpGeometryList;

struct rpGeometryList
{
    RpGeometry **geometries;
    RwInt32 numGeoms;
};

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

extern RpAtomic *func_00377418(RpAtomic *atomic, RpClumpStreamWriteStatus *status);
extern RpAtomic *func_00377628(RwStream *stream, rwFrameList *fl, rpGeometryList *gl);

RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic)
{
    RwUInt32 size;

    size = func_0037B3B0(atomic->geometry) + rpATOMICSTREAMSTRUCTSIZE;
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

    return func_00377418(atomic, &streamStatus);
}

RpAtomic *RpAtomicStreamRead(RwStream *stream)
{
    rwFrameList fl;
    rpGeometryList gl;

    fl.numFrames = 0;
    gl.numGeoms = 0;

    return func_00377628(stream, &fl, &gl);
}

extern const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *registry, void *destination,
                                                           const void *source);

enum { rwID_WORLDPLUGIN = 2, rpERROR_ATOMICNOFRAME = 5 };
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
