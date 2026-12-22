#include <rwcore.h>
#include <string.h>

#include "plcore/batkreg.h"

enum
{
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    E_RW_BADVERSION = 0x80000004
};

typedef struct RwCameraChunkInfo
{
    RwV2d viewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwInt32 projection;
} RwCameraChunkInfo;

extern RwPluginRegistry cameraTKList;
extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 pluginID,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                              void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               const void *object);
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *viewOffset);

#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

RwInt32 RwCameraRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&cameraTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RwCameraSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&cameraTKList, pluginID, alwaysCB);

    return plug;
}

static inline RwUInt32 CameraStreamGetSize(const RwCamera *camera)
{
    RwUInt32 size;

    size = sizeof(RwCameraChunkInfo) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&cameraTKList, camera);

    return size;
}

RwUInt32 RwCameraStreamGetSize(const RwCamera *camera)
{
    return CameraStreamGetSize(camera);
}

const RwCamera *RwCameraStreamWrite(const RwCamera *camera, RwStream *stream)
{
    RwCameraChunkInfo cam;
    const RwV2d *v2d;
    RwCameraProjection projection;

    if (!RwStreamWriteChunkHeader(stream, rwID_CAMERA, CameraStreamGetSize(camera)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RwCameraChunkInfo)))
    {
        return NULL;
    }

    v2d = &camera->viewWindow;
    cam.viewWindow = *v2d;

    v2d = &camera->viewOffset;
    cam.viewOffset = *v2d;

    cam.nearPlane = RwCameraGetNearClipPlane(camera);
    cam.farPlane = RwCameraGetFarClipPlane(camera);
    cam.fogPlane = RwCameraGetFogDistance(camera);
    projection = camera->projectionType;
    cam.projection = projection;

    if (!RwStreamWrite(stream, &cam, sizeof(cam)))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&cameraTKList, stream, camera))
    {
        return NULL;
    }

    return camera;
}

RwCamera *RwCameraStreamRead(RwStream *stream)
{
    RwCamera *camera;
    RwCameraChunkInfo cam;
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RwCameraProjection projection;

        memset(&cam, 0, sizeof(cam));
        /* reads the whole chunk into cam, past its end if the chunk is bigger than RwCameraChunkInfo (RwCameraChunkInfoRead
         * reads sizeof and skips the rest) */
        if (RwStreamRead(stream, &cam, size) != size)
        {
            return NULL;
        }

        camera = RwCameraCreate();
        if (!camera)
        {
            return NULL;
        }

        if (!_rwPluginRegistryReadDataChunks(&cameraTKList, stream, camera))
        {
            return NULL;
        }

        RwCameraSetViewWindow(camera, &cam.viewWindow);
        RwCameraSetViewOffset(camera, &cam.viewOffset);
        RwCameraSetNearClipPlane(camera, cam.nearPlane);
        RwCameraSetFarClipPlane(camera, cam.farPlane);
        projection = (RwCameraProjection)cam.projection;
        camera->fogPlane = cam.fogPlane;
        RwCameraSetProjection(camera, projection);

        return camera;
    }
    else
    {
        SetRegistryError(E_RW_BADVERSION);
        return NULL;
    }
}

RwCameraChunkInfo *RwCameraChunkInfoRead(RwStream *stream, RwCameraChunkInfo *cameraChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, readSize;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    readSize = sizeof(RwCameraChunkInfo);
    memset(cameraChunkInfo, 0, readSize);
    if (RwStreamRead(stream, cameraChunkInfo, readSize) != readSize)
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    RwStreamSkip(stream, size - readSize);

    return cameraChunkInfo;
}
