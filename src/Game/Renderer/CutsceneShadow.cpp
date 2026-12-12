#include <rwcore.h>
#include <rpworld.h>

extern void SetRasterCacheLock(RwRaster *pRaster, int lock);
extern RpAtomic *GetFirstAtomic(RpClump *pClump);

// CutsceneShadowCamera is an inferred name for the overlay's camera wrapper.
struct CutsceneShadowCamera
{
    RwCamera *pCamera;
    RwTexture *pTexture;

    ~CutsceneShadowCamera();
    RwCamera *Create(RwInt32 res);
    void Destroy();
    RwRaster *GetRwRenderRaster();
    RwRaster *DrawOutlineBorder(const RwRGBA &color);
    RwRaster *RasterResample(RwRaster *pRaster);
    RwRaster *RasterBlur(RwRaster *pRaster, int numPasses);
    RwRaster *RasterGradient(RwRaster *pRaster);
    RwCamera *Update(RpAtomic *pAtomic);
};

// The cutscene overlay allocates 0x58 bytes for its shadow at 0x008903B4.
class CCutsceneShadow
{
    CutsceneShadowCamera m_shadowCamera;
    bool m_bResample;
    CutsceneShadowCamera m_resampleCamera;
    int m_nBlurPasses;
    CutsceneShadowCamera m_blurCamera;
    bool m_bDrawGradient;
    CutsceneShadowCamera m_gradientCamera;
    RwObject *m_pObject;
    int m_objectType;
    RpLight *m_pLight;
    RwSphere m_localBounds;
    RwSphere m_worldBounds;

public:
    CCutsceneShadow();
    ~CCutsceneShadow();
    void Destroy();
    bool IsCreated() const;  // 0x00892130, name invented
    RwFrame *SetLightProperties(float azimuth, float elevation, bool updateCamera);
    RwTexture *GetShadowRwTexture();
    CutsceneShadowCamera *GetShadowCamera(int camera);
    void UpdateShadow();  // 0x00892220, name invented
    RwTexture *Update();
    void DrawBorderAroundTexture(const RwRGBA &color);
};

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
