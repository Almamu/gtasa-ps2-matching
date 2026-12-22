#include <rwcore.h>

struct SkyDisplayMode;

extern RwBool skyDeviceStarted;
extern RwInt32 skyZBufferDepth;
extern RwInt32 skyFrameBufferWidth;
extern SkyDisplayMode skyDisplayMode;
extern RwDevice dGSkyDevice;

extern "C" RwDevice *_rwDeviceGetHandle()
{
    return &dGSkyDevice;
}

// Selects 32-bit or 16-bit depth storage before the graphics device opens.
extern "C" RwBool RpSkySelectDeepZBuffer(RwBool enabled)
{
    if (!skyDeviceStarted)
    {
        if (enabled)
        {
            skyZBufferDepth = 32;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 16777215.0f;
        }
        else
        {
            skyZBufferDepth = 16;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 65535.0f;
        }
        return TRUE;
    }
    return FALSE;
}

RwBool SetSkyFrameBufferWidth(RwInt32 width)
{
    RwBool valid = FALSE;
    if (!skyDeviceStarted)
        valid = width == 256 || width == 320 || width == 384 || width == 512 || width == 640;

    if (valid)
        skyFrameBufferWidth = width;
    return valid;
}

// Returns the current Sky display mode (name invented, as RpSkySelectDeepZBuffer's neighbour).
extern "C" const SkyDisplayMode *RpSkyGetDisplayMode()
{
    return &skyDisplayMode;
}
