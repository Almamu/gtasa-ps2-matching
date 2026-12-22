#include "Game/RwStuff/PS2GSState.h"

extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwRaster *D_00667A60;
extern RwRaster *D_00667A64;

extern "C" RwBool RpSkySelectTrueTSClipper(RwBool enabled)
{
    skyTSClipperMode = enabled;
    return TRUE;
}

extern "C" RwBool RpSkyGetTrueTSClipper()
{
    return skyTSClipperMode;
}

extern "C" RwBool SetPipelineClippingEnabled(RwBool enabled)
{
    skyTLClipperMode = enabled;
    return TRUE;
}

// Returns the flag set by SetPipelineClippingEnabled.
extern "C" RwBool func_0035AF60()
{
    return skyTLClipperMode;
}

// The Sky SDK's display-buffer getter is just before the draw-buffer getter at 0x0035B020.
extern "C" RwRaster *RpSkyGetDisplayBufferRaster()
{
    return D_00667A60;
}

RwRaster *GetGalleryRaster()
{
    return D_00667A64;
}

extern const RwVideoMode *D_006679F8;
extern RwBool D_0066C330;
extern RwUInt32 D_0066C334;
extern long D_00667A58;
extern RwBool skyFogDistanceIsFarPlane;
extern RwReal skyFogDistance;
extern RwInt32 D_00667A78;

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
        if (D_006679F8->depth == 32 || !D_0066C330)
            return FALSE;
        *static_cast<RwUInt32 *>(value) = D_0066C334;
        break;
    case skyRENDERSTATEALPHABLEND:
        *static_cast<RwInt32 *>(value) = (D_00667A58 & 0xFF) | ((D_00667A58 >> 8) & 0xFF000000);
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
        *static_cast<RwInt32 *>(value) = D_00667A78;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}
