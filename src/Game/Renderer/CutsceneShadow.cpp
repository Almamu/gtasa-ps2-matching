#include "CutsceneShadow.h"

extern void SetRasterCacheLock(RwRaster *pRaster, int lock);
extern RpAtomic *GetFirstAtomic(RpClump *pClump);
extern RwBool Im2DRenderQuad(float x1, float y1, float x2, float y2, float screenZ, float recipCamZ, float uvOffset);
static RwBool Im2DRenderGradientQuad(int topAlpha, int bottomAlpha, float x1, float y1, float x2, float y2,
                                   float screenZ, float recipCamZ, float uvOffset);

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

bool CCutsceneShadow::IsCreated() const
{
    return m_pObject != NULL;
}

RwTexture *CCutsceneShadow::GetShadowRwTexture()
{
    if (m_bResample)
        return m_resampleCamera.pTexture;

    return m_shadowCamera.pTexture;
}

RwRaster *CutsceneShadowCamera::GetRwRenderRaster()
{
    return RwCameraGetRaster(pCamera);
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

RwTexture *CCutsceneShadow::Update()
{
    UpdateShadow();
    return GetShadowRwTexture();
}

void CCutsceneShadow::DrawBorderAroundTexture(const RwRGBA &color)
{
    if (m_bResample)
        m_resampleCamera.DrawOutlineBorder(color);
    else
        m_shadowCamera.DrawOutlineBorder(color);
}

inline CutsceneShadowCamera::~CutsceneShadowCamera()
{
    Destroy();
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
            SetRasterCacheLock(raster, 0);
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

CCutsceneShadow::~CCutsceneShadow()
{
    Destroy();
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
            SetRasterCacheLock(raster, 1);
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

static inline void SetShadowAtomicRenderCallback(RpAtomic *pAtomic, RpAtomicCallBackRender renderCB)
{
    pAtomic->renderCallBack = renderCB;
    if (pAtomic->renderCallBack == NULL)
        pAtomic->renderCallBack = AtomicDefaultRenderCallBack;
}

// Local callback name inferred from the shadow render path.
static inline RpAtomic *RenderShadowAtomicCB(RpAtomic *pAtomic, void *)
{
    RpAtomicCallBackRender oldCB = RpAtomicGetRenderCallBack(pAtomic);
    SetShadowAtomicRenderCallback(pAtomic, AtomicDefaultRenderCallBack);
    RpAtomicRender(pAtomic);
    SetShadowAtomicRenderCallback(pAtomic, oldCB);
    return pAtomic;
}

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

    RwFrame *frame = RwCameraGetFrame(m_shadowCamera.pCamera);
    RwMatrix *matrix = RwFrameGetMatrix(frame);
    matrix->pos = m_worldBounds.center;
    RwV3dIncrementScaled(&matrix->pos, &matrix->at, -0.5f * RwCameraGetFarClipPlane(m_shadowCamera.pCamera));
    RwMatrixUpdate(matrix);
    RwFrameUpdateObjects(frame);
    RwFrameOrthoNormalize(frame);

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
    {
        RwFrame *cameraFrame = RwCameraGetFrame(m_shadowCamera.pCamera);
        RwFrame *lightFrame = RpLightGetFrame(m_pLight);
        RwMatrix *cameraMatrix = RwFrameGetMatrix(cameraFrame);
        RwMatrix *lightMatrix = RwFrameGetMatrix(lightFrame);
        cameraMatrix->right = lightMatrix->right;
        cameraMatrix->up = lightMatrix->up;
        cameraMatrix->at = lightMatrix->at;
        RwMatrixUpdate(cameraMatrix);
        RwFrameUpdateObjects(cameraFrame);
    }

    return frame;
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
