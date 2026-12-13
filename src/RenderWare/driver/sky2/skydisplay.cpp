#include <rwcore.h>

struct SkyDisplayMode;

extern RwBool D_0066C330;
extern RwInt32 D_00667A94;
extern RwInt32 D_00667A98;
extern SkyDisplayMode D_0082A3D0;
extern RwDevice D_00600E78;

extern "C" RwDevice *_rwDeviceGetHandle()
{
    return &D_00600E78;
}

// The names of the Sky display settings and logarithm helper are inferred.
// Selects 32-bit or 16-bit depth storage before the graphics device opens.
extern "C" RwBool func_0035ACE0(RwBool enabled)
{
    if (!D_0066C330)
    {
        if (enabled)
        {
            D_00667A94 = 32;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 16777215.0f;
        }
        else
        {
            D_00667A94 = 16;
            RWSRCGLOBAL(dOpenDevice).zBufferNear = 65535.0f;
        }
        return TRUE;
    }
    return FALSE;
}

RwBool SetSkyFrameBufferWidth(RwInt32 width)
{
    RwBool valid = FALSE;
    if (!D_0066C330)
        valid = width == 256 || width == 320 || width == 384 || width == 512 || width == 640;

    if (valid)
        D_00667A98 = width;
    return valid;
}

// Returns the current Sky display mode.
extern "C" const SkyDisplayMode *func_0035AB98()
{
    return &D_0082A3D0;
}

RwInt32 SkyLog2(RwUInt32 value)
{
    RwInt32 exponent = -1;
    while (value)
    {
        value >>= 1;
        ++exponent;
    }
    return exponent;
}
