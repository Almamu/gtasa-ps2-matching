#pragma once

#include <rpworld.h>
#include <rwcore.h>

// CutsceneShadowCamera is an inferred name for the overlay's camera wrapper.
struct CutsceneShadowCamera
{
    RwCamera *pCamera;
    RwTexture *pTexture;

    ~CutsceneShadowCamera();
    RwCamera *Create(RwInt32 res);
    RwRaster *MakeGradientRaster();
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
    bool Create(RwObject *object, int resolution, bool resample, int blurPasses, bool gradient);
    ~CCutsceneShadow();
    void Destroy();
    bool IsCreated() const;  // 0x00892130, name invented
    RwFrame *SetLightProperties(float azimuth, float elevation, bool updateCamera);
    RwTexture *GetShadowRwTexture();
    CutsceneShadowCamera *GetShadowCamera(int camera);
    const RwSphere &GetWorldBounds() const { return m_worldBounds; }
    void UpdateShadow();  // 0x00892220, name invented
    RwTexture *Update();
    void DrawBorderAroundTexture(const RwRGBA &color);
};
