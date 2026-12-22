#include "Game/RwStuff/PS2GSState.h"

extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwRaster *skyDisplayBufferRaster;
extern RwRaster *skyGalleryRaster;

extern "C" RwBool RpSkySelectTrueTSClipper(RwBool enabled)
{
    skyTSClipperMode = enabled;
    return TRUE;
}

extern "C" RwBool RpSkyGetTrueTSClipper()
{
    return skyTSClipperMode;
}

extern "C" RwBool RpSkySelectTrueTLClipper(RwBool enabled)
{
    skyTLClipperMode = enabled;
    return TRUE;
}

// Returns the flag set by RpSkySelectTrueTLClipper (named as RpSkyGetTrueTSClipper).
extern "C" RwBool RpSkyGetTrueTLClipper()
{
    return skyTLClipperMode;
}

// The Sky SDK's display-buffer getter is just before the draw-buffer getter at 0x0035B020.
extern "C" RwRaster *RpSkyGetDisplayBufferRaster()
{
    return skyDisplayBufferRaster;
}

RwRaster *GetGalleryRaster()
{
    return skyGalleryRaster;
}

extern const RwVideoMode *skyCurrentVideoMode;
extern RwBool skyDeviceStarted;
extern RwUInt32 skyDither;
extern long skyAlpha_1;
extern RwBool skyFogDistanceIsFarPlane;
extern RwReal skyFogDistance;
extern RwInt32 skyMaxMipLevels;

// The names of these Sky state selectors are inferred.
enum SkyRenderState
{
    skyRENDERSTATEDITHER = 1,
    skyRENDERSTATEALPHABLEND,
    skyRENDERSTATEALPHATEST,
    skyRENDERSTATEFOGDISTANCE,
    skyRENDERSTATEMIPMAPLEVELS
};

extern "C" RwBool GetSkyRenderState(RwInt32 state, void *value)
{
    switch (state)
    {
    case skyRENDERSTATEDITHER:
        if (skyCurrentVideoMode->depth == 32 || !skyDeviceStarted)
            return FALSE;
        *static_cast<RwUInt32 *>(value) = skyDither;
        break;
    case skyRENDERSTATEALPHABLEND:
        *static_cast<RwInt32 *>(value) = (skyAlpha_1 & 0xFF) | ((skyAlpha_1 >> 8) & 0xFF000000);
        break;
    case skyRENDERSTATEALPHATEST:
        *static_cast<RwInt32 *>(value) = skyTest_1;
        break;
    case skyRENDERSTATEFOGDISTANCE:
        if (skyFogDistanceIsFarPlane)
            *static_cast<RwReal *>(value) = 0.0f;
        else
            *static_cast<RwReal *>(value) = skyFogDistance;
        break;
    case skyRENDERSTATEMIPMAPLEVELS:
        *static_cast<RwInt32 *>(value) = skyMaxMipLevels;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}
