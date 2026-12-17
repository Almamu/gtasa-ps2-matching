#include <rwcore.h>
#include "plcore/batkreg.h"
#include "plcore/baerr.h"
#include "plcore/bamemory.h"

#undef RwCameraBeginUpdate
#undef RwCameraEndUpdate
enum
{
    rwCAMERANUMFRUSTUMPLANES = 6,
    rwCAMERANUMFRUSTUMCORNERS = 8,
    rwID_COREPLUGIN = 1,
    rwMEMHINTDUR_GLOBAL = 0x40000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwCAMERA = 4
};

#define E_RW_BADPARAM 0x80000003

extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

#define _rwerror func_003331D8
#define RwErrorSet func_003332A0

RwPluginRegistry cameraTKList = { sizeof(RwCamera), sizeof(RwCamera), 0, 0, NULL, NULL };
RwModuleInfo cameraModule;
RwInt32 _rwCameraFreeListBlockSize = 4;
RwInt32 _rwCameraFreeListPreallocBlocks = 1;
/* (0x825088; bacamera.c uses it too) */
RwFreeList _rwCameraFreeList;
extern void _rwObjectHasFrameReleaseFrame(void *object);
extern RwRaster *RwRasterShowRaster(RwRaster *raster, void *device, RwUInt32 flags);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *registry, void *object);

extern void CameraBuildPerspClipPlanes(RwCamera *camera);
extern void CameraBuildParallelClipPlanes(RwCamera *camera);
extern RwBBox *RwBBoxCalculate(RwBBox *bbox, const RwV3d *verts, RwInt32 count);
extern RwBool _rwFrameSyncDirty(void);
extern void _rwPipeInitForCamera(const RwCamera *camera);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *registry, void *dstObject,
                                                           const void *srcObject);

RwObjectHasFrame *CameraSync(RwObjectHasFrame *type);
RwCamera *CameraBeginUpdate(RwCamera *camera);
RwCamera *CameraEndUpdate(RwCamera *camera);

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
        RwFreeListCreateAndPreallocateSpace(cameraTKList.sizeOfStruct, _rwCameraFreeListBlockSize, 16,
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

/* The camera's z shift and scale map its clip planes (1/z for a perspective camera) to the device's z buffer range,
   pulled in at each end by this fraction of it (real name unknown) */
#define RWZBUFFERFUDGE ((RwReal)0.0001)

/* Inlined into RwCameraSetProjection, RwCameraSetNearClipPlane and RwCameraSetFarClipPlane (no copy of its own).
   TODO(#879): not matching yet. The original spills (farZ - nearZ) to a stack slot (0x0033DBB0, 0x0033DC9C,
   0x0033DD6C) and reloads it as the divisor: going through a RwSplitBits in memory gives that frame and those
   instructions (RwCameraSetProjection 57 of 68 in place, was 26). Left: the fudge is multiplied into the constant's
   register and added to the near z first in the original (0x0033DBA8), into the difference's register here, so the
   FP registers after it differ; the union may not be the original's form either. */
static inline void CameraUpdateZShiftScale(RwCamera *camera)
{
    RwReal nearScreenZ, farScreenZ, fudge;
    RwReal nearZ, farZ;

    nearScreenZ = RwIm2DGetNearScreenZ();
    farScreenZ = RwIm2DGetFarScreenZ();

    switch (camera->projectionType)
    {
        case rwPARALLEL:
            farZ = camera->farPlane;
            nearZ = camera->nearPlane;
            break;
        case rwPERSPECTIVE:
        default:
            farZ = 1.0f / camera->farPlane;
            nearZ = 1.0f / camera->nearPlane;
            break;
    }

    fudge = (farScreenZ - nearScreenZ) * RWZBUFFERFUDGE;
    nearScreenZ += fudge;
    farScreenZ -= fudge;

    {
        RwSplitBits zRange;

        zRange.nReal = farZ - nearZ;
        camera->zScale = (farScreenZ - nearScreenZ) / zRange.nReal;
    }
    camera->zShift = ((farScreenZ + nearScreenZ) - camera->zScale * (farZ + nearZ)) * 0.5f;
}

RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection)
{
    switch (projection)
    {
        case rwPERSPECTIVE:
        case rwPARALLEL:
        {
            RwFrame *frame;

            camera->projectionType = projection;

            frame = RwCameraGetFrame(camera);
            if (frame)
            {
                RwFrameUpdateObjects(frame);
            }

            CameraUpdateZShiftScale(camera);

            return camera;
        }
        default:
            break;
    }

    RWERRORCORE((E_RW_BADPARAM, "Invalid projection type specified"));

    return NULL;
}

RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip)
{
    RwFrame *frame;

    camera->nearPlane = nearClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip)
{
    RwFrame *frame;

    camera->farPlane = farClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

#define RwFrameGetLTMMacro(_f) (&(_f)->ltm)

/* bacamera.h's (real names unknown): frustumCorners has the near plane's four corners, then the far plane's in the
   same order; frustumPlanes the far plane, the near one, then the sides by the camera's right and up vectors */
#define rwCAMERANUMFRUSTUMPLANECORNERS 4
#define rwCAMERAFRUSTUMFAR 0
#define rwCAMERAFRUSTUMNEAR 1
#define rwCAMERAFRUSTUMNEGRIGHT 2
#define rwCAMERAFRUSTUMPOSUP 3
#define rwCAMERAFRUSTUMPOSRIGHT 4
#define rwCAMERAFRUSTUMNEGUP 5

/* a plane's closest corner flags: the sign bit of each normal component, read as an RwInt32 */
#define rwFrustumPlaneSetClosest(p)                                                                                    \
    {                                                                                                                  \
        (p)->closestX = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.x >> 31));                                 \
        (p)->closestY = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.y >> 31));                                 \
        (p)->closestZ = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.z >> 31));                                 \
    }

/* bacamera.c's (the PC's, which the PS2 never built), as the PS2 has it: the vectors declared in their stack order
   (vTmp at 0($sp), vCOP at 0x40), the side planes' distances taking the corner first, as the parallel builder's do,
   and one corner pointer per iteration, set for the near corner and then for the far one: a pointer set twice isn't
   an induction variable, so the loop keeps the corners' offsets (0x0033C6C8) and reloads vCOP and vTmp, as the game
   does */
void CameraBuildPerspClipPlanes(RwCamera *camera)
{
    RwV3d vTmp, vTmp2, vRight, vUp, vCOP;
    RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwReal recip;
    RwReal scale;
    RwInt32 i;
    RwV3d *frustumVerts;
    RwFrustumPlane *frustumPlanes;

    frustumVerts = camera->frustumCorners;
    frustumPlanes = camera->frustumPlanes;

    scale = -camera->viewOffset.x;
    RwV3dScale(&vCOP, &cameraLTM->right, scale);
    RwV3dIncrementScaled(&vCOP, &cameraLTM->up, camera->viewOffset.y);

    RwV3dScale(&vRight, &cameraLTM->right, camera->viewWindow.x);
    RwV3dAdd(&vTmp, &cameraLTM->at, &vRight);
    RwV3dScale(&vUp, &cameraLTM->up, camera->viewWindow.y);
    RwV3dAdd(&vTmp, &vTmp, &vUp);

    RwV3dScale(&vRight, &vRight, 2.0f);
    RwV3dScale(&vUp, &vUp, 2.0f);

    frustumVerts[0] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vRight);
    frustumVerts[1] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vUp);
    frustumVerts[2] = vTmp;
    RwV3dAdd(&vTmp, &vTmp, &vRight);
    frustumVerts[3] = vTmp;

    for (i = 0; i < rwCAMERANUMFRUSTUMPLANECORNERS; i++)
    {
        RwV3d *target = &frustumVerts[i];

        RwV3dSub(&vTmp, target, &vCOP);
        RwV3dAdd(target, &vCOP, &cameraLTM->pos);
        RwV3dIncrementScaled(target, &vTmp, camera->nearPlane);

        target = &frustumVerts[i + rwCAMERANUMFRUSTUMPLANECORNERS];
        RwV3dAdd(target, &vCOP, &cameraLTM->pos);
        RwV3dIncrementScaled(target, &vTmp, camera->farPlane);
    }

    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal = cameraLTM->at;
    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.distance = RwV3dDotProduct(&frustumVerts[4], &cameraLTM->at);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMFAR]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[0], &frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEAR]);

    RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.distance =
        RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.distance =
        RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSUP]);

    RwV3dSub(&vTmp, &frustumVerts[3], &frustumVerts[7]);
    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.distance =
        RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.distance =
        RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGUP]);
}

/* Not in the SDK's object, which has it inlined into CameraSync, as cl now does (early=101 at /d2inlS100).
 * The text fits libGTASA's line table for its copy (inlined into CameraSync too, bacamera.cpp 368-451; r4f, 2026-11-25,
 * #2291): each RwV3dScale/RwV3dIncrementScaled call is one row at column 5, so a macro (the SDK's: its DWARF has no


/* bacamera.c's (the PC's, which the PS2 never built), with the PS2's arithmetic: the shear is (1 - plane) * offset
   and the negative corners -width + offset (0x0033CFEC), and the side planes' distances take the corner first
   (0x0033D260) */
void CameraBuildParallelClipPlanes(RwCamera *camera)
{
    RwReal farPlane, nearPlane;
    RwReal width, height;
    RwMatrix *cameraLTM;
    RwReal offsetx, offsety;
    RwReal offset;
    RwV3d vTmp, vTmp2;
    RwReal recip;
    RwV3d *frustumVerts = camera->frustumCorners;
    RwFrustumPlane *frustumPlanes = camera->frustumPlanes;

    cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));

    width = camera->viewWindow.x;
    height = camera->viewWindow.y;

    nearPlane = camera->nearPlane;
    farPlane = camera->farPlane;

    offsetx = -camera->viewOffset.x;
    offsety = camera->viewOffset.y;

    frustumVerts[0].z = frustumVerts[1].z = frustumVerts[2].z = frustumVerts[3].z = nearPlane;
    frustumVerts[4].z = frustumVerts[5].z = frustumVerts[6].z = frustumVerts[7].z = farPlane;

    /* the view offset shears the box: none at the camera's plane (z = 1), more the further a plane is from it */
    offset = (1.0f - nearPlane) * offsetx;
    frustumVerts[0].x = frustumVerts[3].x = width + offset;
    frustumVerts[1].x = frustumVerts[2].x = -width + offset;

    offset = (1.0f - farPlane) * offsetx;
    frustumVerts[4].x = frustumVerts[7].x = width + offset;
    frustumVerts[5].x = frustumVerts[6].x = -width + offset;

    offset = (1.0f - nearPlane) * offsety;
    frustumVerts[0].y = frustumVerts[1].y = height + offset;
    frustumVerts[2].y = frustumVerts[3].y = -height + offset;

    offset = (1.0f - farPlane) * offsety;
    frustumVerts[4].y = frustumVerts[5].y = height + offset;
    frustumVerts[6].y = frustumVerts[7].y = -height + offset;

    RwV3dTransformPoints(frustumVerts, frustumVerts, rwCAMERANUMFRUSTUMCORNERS, cameraLTM);

    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal = cameraLTM->at;
    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[4], &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMFAR]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[0], &frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEAR]);

    RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.distance =
        RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.distance =
        RwV3dDotProduct(&frustumVerts[1], &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSUP]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal,
                &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.distance =
        RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.distance =
        RwV3dDotProduct(&frustumVerts[3], &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGUP]);
}

RwCamera *CameraBuildPerspViewMatrix(RwCamera *camera)
{
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;
    RwV3d vVector;
    RwReal scale;

    scale = camera->recipViewWindow.x * (RwReal)-0.5;
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = (RwReal)0.5 - scale * camera->viewOffset.x;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    viewMatrix->pos.x = (RwReal)0.5 - (scale + RwV3dDotProduct(&cameraLTM->pos, &vVector));

    scale = camera->recipViewWindow.y * (RwReal)-0.5;
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = scale * camera->viewOffset.y + (RwReal)0.5;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    viewMatrix->pos.y = (RwReal)0.5 - (scale + RwV3dDotProduct(&cameraLTM->pos, &vVector));

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}

RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera)
{
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;
    RwV3d vVector;
    RwReal scale;

    scale = camera->recipViewWindow.x * (RwReal)-0.5;
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = -(scale * camera->viewOffset.x);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    viewMatrix->pos.x = (RwReal)0.5 - (scale + RwV3dDotProduct(&cameraLTM->pos, &vVector));

    scale = camera->recipViewWindow.y * (RwReal)-0.5;
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = scale * camera->viewOffset.y;
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    viewMatrix->pos.y = (RwReal)0.5 - (scale + RwV3dDotProduct(&cameraLTM->pos, &vVector));

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}

/* a new camera's clip and fog planes (real names unknown) */
#define rwCAMERADEFAULTNEARPLANE ((RwReal)0.05)
#define rwCAMERADEFAULTFARPLANE ((RwReal)10.0)
#define rwCAMERADEFAULTFOGPLANE ((RwReal)5.0)

#define rwObjectHasFrameInitialize(o, t, s, syncFunc) \
    MACRO_START \
    { \
        rwObjectInitialize(o, t, s); \
        ((RwObjectHasFrame *)(o))->sync = (syncFunc); \
    } \
    MACRO_STOP

/* Near-miss (48 of 83 instructions): the code is the original's but for the order gcc schedules the new camera's
   member stores in (the original stores the view offset and the clip planes first, 0x33d73c, and the update callbacks
   after the screen z reads, 0x33d780) */
RwCamera *RwCameraCreate(void)
{
    RwCamera *camera;

    camera = (RwCamera *)RWSRCGLOBAL(memoryAlloc)(RWCAMERAFREELIST, rwMEMHINTDUR_EVENT | rwID_CAMERA);
    if (!camera)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(camera, rwCAMERA, 0, CameraSync);

    camera->beginUpdate = CameraBeginUpdate;
    camera->endUpdate = CameraEndUpdate;

    camera->viewWindow.x = camera->viewWindow.y = (RwReal)1.0;
    camera->recipViewWindow.x = camera->recipViewWindow.y = (RwReal)1.0;

    camera->viewOffset.x = camera->viewOffset.y = (RwReal)0.0;
    camera->nearPlane = rwCAMERADEFAULTNEARPLANE;
    camera->farPlane = rwCAMERADEFAULTFARPLANE;
    camera->fogPlane = rwCAMERADEFAULTFOGPLANE;

    camera->frameBuffer = NULL;
    camera->zBuffer = NULL;

    camera->projectionType = rwPERSPECTIVE;
    CameraUpdateZShiftScale(camera);

    camera->viewMatrix.flags = 0;

    _rwPluginRegistryInitObject(&cameraTKList, camera);

    return camera;
}

/* Not matching yet (76 of 88 instructions in place): all that's left is the inlined CameraUpdateZShiftScale's fudge
   register (0x33d8e8), as in RwCameraSetProjection (TODO(#879)) */
RwCamera *RwCameraClone(RwCamera *camera)
{
    RwCamera *newCamera;

    newCamera = RwCameraCreate();
    if (!newCamera)
    {
        return NULL;
    }

    RwCameraSetFrame(newCamera, RwCameraGetFrame(camera));

    newCamera->beginUpdate = camera->beginUpdate;
    newCamera->endUpdate = camera->endUpdate;

    newCamera->viewWindow.x = camera->viewWindow.x;
    newCamera->viewWindow.y = camera->viewWindow.y;

    newCamera->recipViewWindow.x = camera->recipViewWindow.x;
    newCamera->recipViewWindow.y = camera->recipViewWindow.y;

    newCamera->viewOffset.x = camera->viewOffset.x;
    newCamera->viewOffset.y = camera->viewOffset.y;

    newCamera->nearPlane = camera->nearPlane;
    newCamera->farPlane = camera->farPlane;
    newCamera->fogPlane = camera->fogPlane;

    newCamera->frameBuffer = camera->frameBuffer;
    newCamera->zBuffer = camera->zBuffer;

    newCamera->projectionType = camera->projectionType;

    CameraUpdateZShiftScale(newCamera);

    _rwPluginRegistryCopyObject(&cameraTKList, newCamera, camera);

    return newCamera;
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
