#include "CutsceneShadow.h"
#include "../RwStuff/handy.h"

#include <sky2.h>
extern RwBool Im2DRenderQuad(float x1, float y1, float x2, float y2, float screenZ, float recipCamZ, float uvOffset);
static RwBool Im2DRenderGradientQuad(int topAlpha, int bottomAlpha, float x1, float y1, float x2, float y2,
                                   float screenZ, float recipCamZ, float uvOffset);

inline CutsceneShadowCamera::~CutsceneShadowCamera()
{
    Destroy();
}

RwCamera *CutsceneShadowCamera::Create(RwInt32 res)
{
    const RwInt32 size = 1 << res;
    pCamera = RwCameraCreate();
    if (pCamera)
    {
        RwCameraSetFrame(pCamera, RwFrameCreate());
        if (RwCameraGetFrame(pCamera))
        {
            RwRaster *zRaster = RwRasterCreate(size, size, 0, rwRASTERTYPEZBUFFER);
            if (!zRaster)
            {
                Destroy();
                return NULL;
            }
            RwCameraSetZRaster(pCamera, zRaster);

            RwRaster *raster = RwRasterCreate(size, size, 32, rwRASTERTYPECAMERATEXTURE | rwRASTERFORMAT8888);
            if (!raster)
            {
                Destroy();
                return NULL;
            }
            skyTexCacheRasterLock(raster, 1);
            RwCameraSetRaster(pCamera, raster);

            pTexture = RwTextureCreate(raster);
            if (!pTexture)
            {
                Destroy();
                return NULL;
            }
            RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSCLAMP);
            RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);

            RwCameraSetProjection(pCamera, rwPARALLEL);
            return pCamera;
        }
    }

    Destroy();
    return NULL;
}

void CutsceneShadowCamera::Destroy()
{
    if (pCamera)
    {
        RwFrame *frame = RwCameraGetFrame(pCamera);
        if (frame)
        {
            RwCameraSetFrame(pCamera, NULL);
            RwFrameDestroy(frame);
        }

        RwRaster *zRaster = RwCameraGetZRaster(pCamera);
        if (zRaster)
        {
            RwCameraSetZRaster(pCamera, NULL);
            RwRasterDestroy(zRaster);
        }

        RwRaster *raster = RwCameraGetRaster(pCamera);
        if (raster)
        {
            RwCameraSetRaster(pCamera, NULL);
            skyTexCacheRasterLock(raster, 0);
            RwRasterDestroy(raster);
        }

        if (pTexture)
        {
            RwTextureSetRaster(pTexture, NULL);
            RwTextureDestroy(pTexture);
            pTexture = NULL;
        }

        RwCameraDestroy(pCamera);
        pCamera = NULL;
    }
}

static inline void SetShadowAtomicRenderCallback(RpAtomic *pAtomic, RpAtomicCallBackRender renderCB)
{
    pAtomic->renderCallBack = renderCB;
    if (pAtomic->renderCallBack == NULL)
        pAtomic->renderCallBack = AtomicDefaultRenderCallBack;
}

// Local callback name inferred from the shadow render path. Not inline: the PS2 has its own copy here (0x00890CA0,
// between Destroy and Update), and Update has it inlined
#pragma push
#pragma auto_inline on
static RpAtomic *RenderShadowAtomicCB(RpAtomic *pAtomic, void *)
{
    RpAtomicCallBackRender oldCB = RpAtomicGetRenderCallBack(pAtomic);
    SetShadowAtomicRenderCallback(pAtomic, AtomicDefaultRenderCallBack);
    RpAtomicRender(pAtomic);
    SetShadowAtomicRenderCallback(pAtomic, oldCB);
    return pAtomic;
}
#pragma pop

RwCamera *CutsceneShadowCamera::Update(RpAtomic *pAtomic)
{
    RwRGBA clearColor = {0, 0, 0, 0};
    RwCameraClear(pCamera, &clearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
    if ((RwCameraBeginUpdate)(pCamera))
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
        RwUInt32 flags = RpGeometryGetFlags(pGeometry);
        RpGeometrySetFlags(pGeometry, flags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYNORMALS |
                                               rpGEOMETRYLIGHT | rpGEOMETRYMODULATEMATERIALCOLOR |
                                               rpGEOMETRYTEXTURED2));
        RenderShadowAtomicCB(pAtomic, NULL);
        RpGeometrySetFlags(pGeometry, flags);
        (RwCameraEndUpdate)(pCamera);
    }
    return pCamera;
}

RwRaster *CutsceneShadowCamera::MakeGradientRaster()
{
    if (!pCamera)
        return NULL;

    RwIm2DVertex vertex[2];
    RwIm2DVertex *v0 = &vertex[0];
    RwIm2DVertex *v1 = &vertex[1];

    const float RecipCamZ = 1.0f / RwCameraGetNearClipPlane(pCamera);
    const float VertZ = RwIm2DGetNearScreenZ();

    RwRaster *pRaster = GetRwRenderRaster();
    const int Width = RwRasterGetWidth(pRaster);
    const int Height = RwRasterGetHeight(pRaster);

    if (Height < 1)
        return NULL;

    if ((RwCameraBeginUpdate)(pCamera))
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDINVDESTCOLOR);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

        const int startColor = 255;
        const int endColor = 64;

        const float stepColor = (float)(endColor - startColor) / Height;

        float currColor = startColor;

        for (int y = 0; y < Height; y++)
        {
            const int col = currColor;

            RwIm2DVertexSetScreenX(v0, 0.0f);
            RwIm2DVertexSetScreenY(v0, y);
            RwIm2DVertexSetScreenZ(v0, VertZ);
            RwIm2DVertexSetRecipCameraZ(v0, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v0, col, col, col, col);

            RwIm2DVertexSetScreenX(v1, Width - 1);
            RwIm2DVertexSetScreenY(v1, y);
            RwIm2DVertexSetScreenZ(v1, VertZ);
            RwIm2DVertexSetRecipCameraZ(v1, RecipCamZ);
            RwIm2DVertexSetIntRGBA(v1, col, col, col, col);

            RwIm2DRenderLine(vertex, 2, 0, 1);

            currColor += stepColor;
        }

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

        (RwCameraEndUpdate)(pCamera);
    }

    return pRaster;
}

RwRaster *CutsceneShadowCamera::GetRwRenderRaster()
{
    return RwCameraGetRaster(pCamera);
}

static inline void SetShadowLight(CutsceneShadowCamera &camera, RpLight *light)
{
    RwFrame *cameraFrame = RwCameraGetFrame(camera.pCamera);
    RwFrame *lightFrame = RpLightGetFrame(light);
    RwMatrix *cameraMatrix = RwFrameGetMatrix(cameraFrame);
    RwMatrix *lightMatrix = RwFrameGetMatrix(lightFrame);
    cameraMatrix->right = lightMatrix->right;
    cameraMatrix->up = lightMatrix->up;
    cameraMatrix->at = lightMatrix->at;
    RwMatrixUpdate(cameraMatrix);
    RwFrameUpdateObjects(cameraFrame);
}

static inline void SetShadowFrustum(CutsceneShadowCamera &camera, RwReal radius)
{
    RwCameraSetFarClipPlane(camera.pCamera, 2.0f * radius);
    RwCameraSetNearClipPlane(camera.pCamera, 0.001f * radius);
    RwV2d viewWindow;
    viewWindow.x = radius;
    viewWindow.y = radius;
    RwCameraSetViewWindow(camera.pCamera, &viewWindow);
}

static inline void SetShadowCenter(CutsceneShadowCamera &camera, const RwV3d *center)
{
    RwFrame *frame = RwCameraGetFrame(camera.pCamera);
    RwMatrix *matrix = RwFrameGetMatrix(frame);
    matrix->pos = *center;
    RwV3dIncrementScaled(&matrix->pos, &matrix->at, -0.5f * RwCameraGetFarClipPlane(camera.pCamera));
    RwMatrixUpdate(matrix);
    RwFrameUpdateObjects(frame);
    RwFrameOrthoNormalize(frame);
}

RwRaster *CutsceneShadowCamera::RasterResample(RwRaster *pSourceRaster)
{
    if (!pCamera)
        return NULL;

    RwRaster *destRaster = RwCameraGetRaster(pCamera);
    const float size = (float)RwRasterGetWidth(destRaster);
    const float uvOffset = 0.5f / size;
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(pCamera);

    if ((RwCameraBeginUpdate)(pCamera))
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pSourceRaster);
        Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, uvOffset);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        (RwCameraEndUpdate)(pCamera);
    }

    return destRaster;
}

RwRaster *CutsceneShadowCamera::RasterBlur(RwRaster *pSourceRaster, int numPasses)
{
    if (!pCamera)
        return NULL;

    RwRaster *destRaster = RwCameraGetRaster(pCamera);
    const float size = (float)RwRasterGetWidth(pSourceRaster);
    const float texel = 1.0f / size;
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(pCamera);

    for (int i = 0; i < numPasses; i++)
    {
        RwCameraSetRaster(pCamera, destRaster);
        if ((RwCameraBeginUpdate)(pCamera))
        {
            if (i == 0)
            {
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
                RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
            }

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pSourceRaster);
            Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, texel);
            (RwCameraEndUpdate)(pCamera);
        }

        RwCameraSetRaster(pCamera, pSourceRaster);
        if ((RwCameraBeginUpdate)(pCamera))
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, destRaster);
            Im2DRenderQuad(0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);
            if (i == numPasses - 1)
            {
                RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
            }
            (RwCameraEndUpdate)(pCamera);
        }
    }

    RwCameraSetRaster(pCamera, destRaster);
    return pSourceRaster;
}

RwRaster *CutsceneShadowCamera::RasterGradient(RwRaster *pSourceRaster)
{
    RwRaster *gradientRaster = RwCameraGetRaster(pCamera);
    const float size = (float)RwRasterGetWidth(pSourceRaster);
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(pCamera);

    RwCameraSetRaster(pCamera, pSourceRaster);
    if ((RwCameraBeginUpdate)(pCamera))
    {
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pSourceRaster);
        Im2DRenderGradientQuad(255, 0, 0.0f, 0.0f, size, size, RwIm2DGetNearScreenZ(), recipCamZ, 0.0f);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        (RwCameraEndUpdate)(pCamera);
    }

    RwCameraSetRaster(pCamera, gradientRaster);
    return pSourceRaster;
}
RwRaster *CutsceneShadowCamera::DrawOutlineBorder(const RwRGBA &color)
{
    RwRaster *pRaster = RwCameraGetRaster(pCamera);
    const float size = (float)RwRasterGetWidth(pRaster) - 1.0f;
    const float screenZ = RwIm2DGetNearScreenZ();
    const float recipCamZ = 1.0f / RwCameraGetNearClipPlane(pCamera);

    RwIm2DVertex verts[4];

    RwIm2DVertexSetScreenX(&verts[0], 0.0f);
    RwIm2DVertexSetScreenY(&verts[0], 0.0f);
    RwIm2DVertexSetScreenZ(&verts[0], screenZ);
    RwIm2DVertexSetIntRGBA(&verts[0], color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(&verts[0], recipCamZ);

    RwIm2DVertex *vert = &verts[1];
    RwIm2DVertexSetScreenX(vert, size);
    RwIm2DVertexSetScreenY(vert, 0.0f);
    RwIm2DVertexSetScreenZ(vert, screenZ);
    RwIm2DVertexSetIntRGBA(vert, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(vert, recipCamZ);

    vert = &verts[2];
    RwIm2DVertexSetScreenX(vert, size);
    RwIm2DVertexSetScreenY(vert, size);
    RwIm2DVertexSetScreenZ(vert, screenZ);
    RwIm2DVertexSetIntRGBA(vert, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(vert, recipCamZ);

    vert = &verts[3];
    RwIm2DVertexSetScreenX(vert, 0.0f);
    RwIm2DVertexSetScreenY(vert, size);
    RwIm2DVertexSetScreenZ(vert, screenZ);
    RwIm2DVertexSetIntRGBA(vert, color.red, color.green, color.blue, color.alpha);
    RwIm2DVertexSetRecipCameraZ(vert, recipCamZ);

    RwImVertexIndex indices[5] = {0, 1, 2, 3, 0};

    if ((RwCameraBeginUpdate)(pCamera))
    {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

        RwIm2DRenderIndexedPrimitive(rwPRIMTYPEPOLYLINE, verts, 4, indices, 5);

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

        (RwCameraEndUpdate)(pCamera);
    }

    return pRaster;
}

CCutsceneShadow::CCutsceneShadow()
{
    m_shadowCamera.pCamera = NULL;
    m_shadowCamera.pTexture = NULL;
    m_resampleCamera.pCamera = NULL;
    m_resampleCamera.pTexture = NULL;
    m_blurCamera.pCamera = NULL;
    m_blurCamera.pTexture = NULL;
    m_gradientCamera.pCamera = NULL;
    m_gradientCamera.pTexture = NULL;
    m_pObject = NULL;
    m_objectType = -1;
    m_pLight = NULL;
    m_nBlurPasses = 0;
    m_bResample = false;
    m_bDrawGradient = false;
}

CCutsceneShadow::~CCutsceneShadow()
{
    Destroy();
}

bool CCutsceneShadow::Create(RwObject *object, int resolution, bool resample, int blurPasses, bool gradient)
{
    if (!object)
        return false;
    m_pLight = RpLightCreate(rpLIGHTDIRECTIONAL);
    if (!m_pLight)
        return false;

    RwRGBAReal color;
    color.blue = 0.8f;
    color.green = 0.8f;
    color.red = 0.8f;
    color.alpha = 0.0f;
    RpLightSetColor(m_pLight, &color);
    RpLightSetFrame(m_pLight, RwFrameCreate());
    SetLightProperties(180.0f, 90.0f, false);

    m_pObject = object;
    m_objectType = RwObjectGetType(m_pObject);
    switch (m_objectType)
    {
    case rpATOMIC:
    case rpCLUMP:
        break;
    default:
        Destroy();
        return false;
    }

    switch (m_objectType)
    {
    case rpCLUMP:
    {
        RpClump *clump = (RpClump *)m_pObject;
        RpClumpGetBoundingSphere(clump, &m_localBounds, true);
        m_worldBounds.radius = m_localBounds.radius;
        RwV3dTransformPoints(&m_worldBounds.center, &m_localBounds.center, 1, RwFrameGetMatrix(RpClumpGetFrame(clump)));
        break;
    }
    case rpATOMIC:
    {
        RpAtomic *atomic = (RpAtomic *)m_pObject;
        m_localBounds = *RpAtomicGetBoundingSphere(atomic);
        m_worldBounds.radius = m_localBounds.radius;
        RwV3dTransformPoints(&m_worldBounds.center, &m_localBounds.center, 1, RwFrameGetMatrix(RpAtomicGetFrame(atomic)));
        break;
    }
    }

    if (!m_shadowCamera.Create(resolution))
    {
        Destroy();
        return false;
    }

    m_nBlurPasses = blurPasses;
    m_bResample = resample;
    m_bDrawGradient = gradient;
    if (m_bResample && !m_resampleCamera.Create(resolution - 1))
    {
        Destroy();
        return false;
    }

    if (m_nBlurPasses)
    {
        const int blurResolution = resample ? resolution - 1 : resolution;
        if (!m_blurCamera.Create(blurResolution))
        {
            Destroy();
            return false;
        }
    }

    if (m_bDrawGradient)
    {
        if (resample)
            --resolution;
        if (!m_gradientCamera.Create(resolution))
        {
            Destroy();
            return false;
        }
        m_gradientCamera.MakeGradientRaster();
    }

    SetShadowLight(m_shadowCamera, m_pLight);
    // Retail sets the same frustum separately for atomics at 0x00891E70 and clumps at 0x00891ED0.
    switch (m_objectType)
    {
    case rpATOMIC:
        SetShadowFrustum(m_shadowCamera, 1.1f * m_localBounds.radius);
        break;
    case rpCLUMP:
        SetShadowFrustum(m_shadowCamera, 1.1f * m_localBounds.radius);
        break;
    }
    SetShadowCenter(m_shadowCamera, &m_worldBounds.center);
    return true;
}

RwFrame *CCutsceneShadow::SetLightProperties(float azimuth, float elevation, bool updateCamera)
{
    const RwV3d xAxis = {1.0f, 0.0f, 0.0f};
    const RwV3d yAxis = {0.0f, 1.0f, 0.0f};

    RwFrame *frame = RpLightGetFrame(m_pLight);
    if (!frame)
        return NULL;

    RwFrameRotate(frame, &yAxis, azimuth, rwCOMBINEREPLACE);
    RwFrameRotate(frame, &xAxis, elevation, rwCOMBINEPOSTCONCAT);

    if (updateCamera)
        SetShadowLight(m_shadowCamera, m_pLight);

    return frame;
}

bool CCutsceneShadow::IsCreated() const
{
    return m_pObject != NULL;
}

void CCutsceneShadow::Destroy()
{
    m_shadowCamera.Destroy();
    m_resampleCamera.Destroy();
    m_blurCamera.Destroy();
    m_gradientCamera.Destroy();
    m_pObject = NULL;
    m_objectType = -1;
    if (m_pLight)
    {
        RwFrame *frame = RpLightGetFrame(m_pLight);
        RpLightSetFrame(m_pLight, NULL);
        RwFrameDestroy(frame);
        RpLightDestroy(m_pLight);
        m_pLight = NULL;
    }
}

CutsceneShadowCamera *CCutsceneShadow::GetShadowCamera(int camera)
{
    if (camera != 0)
    {
        switch (camera)
        {
        case 1:
            return &m_resampleCamera;
        case 2:
            return &m_blurCamera;
        case 3:
            return &m_gradientCamera;
        }
    }
    return &m_shadowCamera;
}

void CCutsceneShadow::UpdateShadow()
{
    switch (m_objectType)
    {
    case rpCLUMP:
        RwV3dTransformPoints(&m_worldBounds.center, &m_localBounds.center, 1,
                            RwFrameGetMatrix(RpClumpGetFrame((RpClump *)m_pObject)));
        break;
    case rpATOMIC:
        RwV3dTransformPoints(&m_worldBounds.center, &m_localBounds.center, 1,
                            RwFrameGetMatrix(RpAtomicGetFrame((RpAtomic *)m_pObject)));
        break;
    }

    SetShadowCenter(m_shadowCamera, &m_worldBounds.center);

    switch (m_objectType)
    {
    case rpCLUMP:
    {
        RpClump *pClump = (RpClump *)m_pObject;
        RwRGBA clearColor = {0, 0, 0, 0};
        RwCameraClear(m_shadowCamera.pCamera, &clearColor, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
        if ((RwCameraBeginUpdate)(m_shadowCamera.pCamera))
        {
            RpGeometry *pGeometry = RpAtomicGetGeometry(GetFirstAtomic(pClump));
            RwUInt32 flags = RpGeometryGetFlags(pGeometry);
            RpGeometrySetFlags(pGeometry, flags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYLIGHT |
                                                   rpGEOMETRYMODULATEMATERIALCOLOR | rpGEOMETRYTEXTURED2));
            RpClumpForAllAtomics(pClump, RenderShadowAtomicCB, NULL);
            RpGeometrySetFlags(pGeometry, flags);
            (RwCameraEndUpdate)(m_shadowCamera.pCamera);
        }
        break;
    }
    case rpATOMIC:
        m_shadowCamera.Update((RpAtomic *)m_pObject);
        break;
    }

    RwRaster *raster = RwCameraGetRaster(m_shadowCamera.pCamera);
    if (m_bResample)
        raster = m_resampleCamera.RasterResample(raster);
    if (m_nBlurPasses)
        raster = m_blurCamera.RasterBlur(raster, m_nBlurPasses);
    if (m_bDrawGradient)
        m_gradientCamera.RasterGradient(raster);
}

RwTexture *CCutsceneShadow::Update()
{
    UpdateShadow();
    return GetShadowRwTexture();
}

RwTexture *CCutsceneShadow::GetShadowRwTexture()
{
    if (m_bResample)
        return m_resampleCamera.pTexture;

    return m_shadowCamera.pTexture;
}

void CCutsceneShadow::DrawBorderAroundTexture(const RwRGBA &color)
{
    if (m_bResample)
        m_resampleCamera.DrawOutlineBorder(color);
    else
        m_shadowCamera.DrawOutlineBorder(color);
}

// the PS2 has it here, ahead of Im2DRenderGradientQuad (0x008924F0); PC has it in RealTimeShadow.cpp
RwBool Im2DRenderQuad(RwReal x1, RwReal y1, RwReal x2, RwReal y2, RwReal z, RwReal recipCamZ, RwReal uvOffset)
{
    RwIm2DVertex vx[4];

    RwIm2DVertexSetScreenX(&vx[0], x1);
    RwIm2DVertexSetScreenY(&vx[0], y1);
    RwIm2DVertexSetScreenZ(&vx[0], z);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipCamZ);
    RwIm2DVertexSetU(&vx[0], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[0], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[1], x1);
    RwIm2DVertexSetScreenY(&vx[1], y2);
    RwIm2DVertexSetScreenZ(&vx[1], z);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipCamZ);
    RwIm2DVertexSetU(&vx[1], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[1], 1.0f + uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[2], x2);
    RwIm2DVertexSetScreenY(&vx[2], y1);
    RwIm2DVertexSetScreenZ(&vx[2], z);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipCamZ);
    RwIm2DVertexSetU(&vx[2], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[2], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[3], x2);
    RwIm2DVertexSetScreenY(&vx[3], y2);
    RwIm2DVertexSetScreenZ(&vx[3], z);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, 255);
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipCamZ);
    RwIm2DVertexSetU(&vx[3], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[3], 1.0f + uvOffset, recipCamZ);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRISTRIP, vx, 4);

    return TRUE;
}

// Inferred name for the overlay's alpha-gradient quad helper.
static RwBool Im2DRenderGradientQuad(int topAlpha, int bottomAlpha, RwReal x1, RwReal y1, RwReal x2, RwReal y2, RwReal z, RwReal recipCamZ, RwReal uvOffset)
{
    RwIm2DVertex vx[4];

    RwIm2DVertexSetScreenX(&vx[0], x1);
    RwIm2DVertexSetScreenY(&vx[0], y1);
    RwIm2DVertexSetScreenZ(&vx[0], z);
    RwIm2DVertexSetIntRGBA(&vx[0], 255, 255, 255, topAlpha);
    RwIm2DVertexSetRecipCameraZ(&vx[0], recipCamZ);
    RwIm2DVertexSetU(&vx[0], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[0], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[1], x1);
    RwIm2DVertexSetScreenY(&vx[1], y2);
    RwIm2DVertexSetScreenZ(&vx[1], z);
    RwIm2DVertexSetIntRGBA(&vx[1], 255, 255, 255, bottomAlpha);
    RwIm2DVertexSetRecipCameraZ(&vx[1], recipCamZ);
    RwIm2DVertexSetU(&vx[1], uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[1], 1.0f + uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[2], x2);
    RwIm2DVertexSetScreenY(&vx[2], y1);
    RwIm2DVertexSetScreenZ(&vx[2], z);
    RwIm2DVertexSetIntRGBA(&vx[2], 255, 255, 255, topAlpha);
    RwIm2DVertexSetRecipCameraZ(&vx[2], recipCamZ);
    RwIm2DVertexSetU(&vx[2], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[2], uvOffset, recipCamZ);

    RwIm2DVertexSetScreenX(&vx[3], x2);
    RwIm2DVertexSetScreenY(&vx[3], y2);
    RwIm2DVertexSetScreenZ(&vx[3], z);
    RwIm2DVertexSetIntRGBA(&vx[3], 255, 255, 255, bottomAlpha);
    RwIm2DVertexSetRecipCameraZ(&vx[3], recipCamZ);
    RwIm2DVertexSetU(&vx[3], 1.0f + uvOffset, recipCamZ);
    RwIm2DVertexSetV(&vx[3], 1.0f + uvOffset, recipCamZ);

    RwIm2DRenderPrimitive(rwPRIMTYPETRISTRIP, vx, 4);

    return TRUE;
}
