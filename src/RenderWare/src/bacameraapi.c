#include <rwcore.h>
#include "plcore/batkreg.h"

#undef RwCameraBeginUpdate
#undef RwCameraEndUpdate
enum
{
    rwCAMERANUMFRUSTUMPLANES = 6,
    rwCAMERANUMFRUSTUMCORNERS = 8,
    rwMEMHINTDUR_GLOBAL = 0x40000
};

extern RwPluginRegistry cameraTKList;
extern RwModuleInfo cameraModule;
extern RwInt32 _rwCameraFreeListBlockSize;
extern RwInt32 _rwCameraFreeListPreallocBlocks;
extern RwFreeList _rwCameraFreeList;
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
extern void _rwObjectHasFrameReleaseFrame(void *object);
extern RwRaster *RwRasterShowRaster(RwRaster *raster, void *device, RwUInt32 flags);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);

extern RwCamera *CameraBuildPerspViewMatrix(RwCamera *camera);
extern void CameraBuildPerspClipPlanes(RwCamera *camera);
extern RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera);
extern void CameraBuildParallelClipPlanes(RwCamera *camera);
extern RwBBox *RwBBoxCalculate(RwBBox *bbox, const RwV3d *verts, RwInt32 count);
extern RwBool _rwFrameSyncDirty(void);
extern void _rwPipeInitForCamera(const RwCamera *camera);

#define RWCAMERAFREELIST (*RWPLUGINOFFSET(RwFreeList *, RwEngineInstance, cameraModule.globalsOffset))

void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWCAMERAFREELIST)
    {
        RwFreeListDestroy(RWCAMERAFREELIST);
        RWCAMERAFREELIST = NULL;
    }

    cameraModule.numInstances--;

    return instance;
}

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    cameraModule.globalsOffset = offset;

    RWCAMERAFREELIST =
        func_00335D38(cameraTKList.sizeOfStruct, _rwCameraFreeListBlockSize, 16,
                                            _rwCameraFreeListPreallocBlocks, &_rwCameraFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_CAMERA);
    if (!RWCAMERAFREELIST)
    {
        return NULL;
    }

    cameraModule.numInstances++;

    return instance;
}

void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwCameraFreeListBlockSize = blockSize;
    _rwCameraFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwCamera *RwCameraEndUpdate(RwCamera *camera)
{
    RwCamera *result;

    result = camera->endUpdate(camera);

    return result;
}

RwCamera *RwCameraBeginUpdate(RwCamera *camera)
{
    return camera->beginUpdate(camera);
}

RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset)
{
    RwFrame *frame;

    camera->viewOffset = *offset;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere)
{
    const RwFrustumPlane *frustumPlane;
    RwInt32 numPlanes;
    RwFrustumTestResult result;

    result = rwSPHEREINSIDE;
    frustumPlane = camera->frustumPlanes;
    numPlanes = rwCAMERANUMFRUSTUMPLANES;

    while (numPlanes--)
    {
        RwReal nDot;

        nDot = RwV3dDotProduct(&sphere->center, &frustumPlane->plane.normal);
        nDot -= frustumPlane->plane.distance;

        if (nDot > sphere->radius)
        {
            return rwSPHEREOUTSIDE;
        }

        if (nDot > -sphere->radius)
        {
            result = rwSPHEREBOUNDARY;
        }

        frustumPlane++;
    }

    return result;
}

RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 clearMode)
{
    RwStandardFunc CameraClearFunc;

    CameraClearFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERACLEAR]);

    if (CameraClearFunc((void *)camera, (void *)color, clearMode))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraShowRaster(RwCamera *camera, void *dev, RwUInt32 flags)
{
    if (RwRasterShowRaster(RwCameraGetRaster(camera), dev, flags))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow)
{
    RwFrame *frame;

    camera->viewWindow = *viewWindow;
    camera->recipViewWindow.x = 1.0f / camera->viewWindow.x;
    camera->recipViewWindow.y = 1.0f / camera->viewWindow.y;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&cameraTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&cameraTKList, pluginID);

    return offset;
}

RwBool RwCameraValidatePlugins(const RwCamera *camera)
{
    return TRUE;
}

RwBool RwCameraDestroy(RwCamera *camera)
{
    _rwPluginRegistryDeInitObject(&cameraTKList, camera);

    _rwObjectHasFrameReleaseFrame(camera);

    RWSRCGLOBAL(memoryFree)(RWCAMERAFREELIST, camera);

    return TRUE;
}

RwObjectHasFrame *CameraSync(RwObjectHasFrame *type)
{
    RwCamera *camera = (RwCamera *)type;

    if (camera->projectionType == rwPERSPECTIVE)
    {
        CameraBuildPerspViewMatrix(camera);
        CameraBuildPerspClipPlanes(camera);
    }
    else
    {
        CameraBuildParallelViewMatrix(camera);
        CameraBuildParallelClipPlanes(camera);
    }

    RwBBoxCalculate(&camera->frustumBoundBox, camera->frustumCorners, rwCAMERANUMFRUSTUMCORNERS);

    return type;
}

RwCamera *CameraEndUpdate(RwCamera *camera)
{
    RwStandardFunc CameraEndUpdateFunc;

    CameraEndUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERAENDUPDATE]);

    if (CameraEndUpdateFunc(NULL, (void *)camera, 0))
    {
        RWSRCGLOBAL(curCamera) = NULL;

        return camera;
    }

    return NULL;
}

RwCamera *CameraBeginUpdate(RwCamera *camera)
{
    RwStandardFunc CameraBeginUpdateFunc;

    RWSRCGLOBAL(curCamera) = camera;

    _rwFrameSyncDirty();

    CameraBeginUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERABEGINUPDATE]);

    if (CameraBeginUpdateFunc(NULL, (void *)camera, 0))
    {
        _rwPipeInitForCamera(camera);

        return camera;
    }

    return NULL;
}
