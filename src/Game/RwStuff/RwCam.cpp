#include <rwcore.h>

#include "../skeleton/skeleton.h"

void CameraSize(RwCamera *camera, RwRect *rect, RwReal viewWindow, RwReal aspectRatio)
{
    if (camera)
    {
        RwRect origSize;
        RwV2d vw;
        RwVideoMode videoMode;
        RwRect r;

        RwEngineGetVideoModeInfo(&videoMode, RwEngineGetCurrentVideoMode());

        origSize.w = RwRasterGetWidth(RwCameraGetRaster(camera));
        origSize.h = RwRasterGetHeight(RwCameraGetRaster(camera));

        if (!rect)
        {
            if (videoMode.flags & rwVIDEOMODEEXCLUSIVE)
            {
                r.w = videoMode.width;
                r.h = videoMode.height;
            }
            else
            {
                r.w = RwRasterGetWidth(RwCameraGetRaster(camera));
                r.h = RwRasterGetHeight(RwCameraGetRaster(camera));
            }

            r.x = r.y = 0;
            rect = &r;
        }

        if (origSize.w != rect->w || origSize.h != rect->h)
        {
            RwRaster *raster = RwCameraGetRaster(camera);
            if (raster)
                RwRasterDestroy(raster);
            RwRaster *zRaster = RwCameraGetZRaster(camera);
            if (zRaster)
                RwRasterDestroy(zRaster);

            raster = RwRasterCreate(rect->w, rect->h, 0, rwRASTERTYPECAMERATEXTURE);
            zRaster = RwRasterCreate(rect->w, rect->h, 0, rwRASTERTYPEZBUFFER);
            if (raster && zRaster)
            {
                RwCameraSetRaster(camera, raster);
                RwCameraSetZRaster(camera, zRaster);
            }
            else
            {
                if (raster)
                    RwRasterDestroy(raster);
                if (zRaster)
                    RwRasterDestroy(zRaster);

                // Retail also copies the unset x and y fields when restoring the original size (0x001120A8).
                *rect = origSize;

                raster = RwRasterCreate(rect->w, rect->h, 0, rwRASTERTYPECAMERA);
                zRaster = RwRasterCreate(rect->w, rect->h, 0, rwRASTERTYPEZBUFFER);
                RwCameraSetRaster(camera, raster);
                RwCameraSetZRaster(camera, zRaster);
            }
        }

        vw.x = viewWindow;
        vw.y = viewWindow / aspectRatio;

        RwCameraSetViewWindow(camera, &vw);

        RsGlobal.screenWidth = rect->w;
        RsGlobal.screenHeight = rect->h;
    }
}

void CameraDestroy(RwCamera *camera)
{
    RwRaster *raster, *tmpRaster;
    RwFrame *frame;

    if (camera)
    {
        frame = RwCameraGetFrame(camera);
        if (frame)
        {
            RwCameraSetFrame(camera, NULL);
            RwFrameDestroy(frame);
        }

        raster = RwCameraGetRaster(camera);
        if (raster)
        {
            tmpRaster = raster->parent;

            RwRasterDestroy(raster);

            if (tmpRaster && tmpRaster != raster)
            {
                RwRasterDestroy(tmpRaster);
            }
        }

        raster = RwCameraGetZRaster(camera);
        if (raster)
        {
            tmpRaster = raster->parent;

            RwRasterDestroy(raster);

            if (tmpRaster && tmpRaster != raster)
            {
                RwRasterDestroy(tmpRaster);
            }
        }

        RwCameraDestroy(camera);
    }
}
