#include "platform.h"

// The PS2 wrapper calls the exported RenderWare function (0x0039B378).
#undef RwCameraBeginUpdate
extern "C" RwCamera *RwCameraBeginUpdate(RwCamera *camera);
extern RwMemoryFunctions D_00601620;  // The memory manager callbacks at 0x00601620.

RwBool psCameraBeginUpdate(RwCamera *camera)
{
    return RwCameraBeginUpdate(camera) != NULL;
}

void psCameraShowRaster(RwCamera *camera)
{
    RwCameraShowRaster(camera, NULL, 0);
}

RwBool psInitialize()
{
    return TRUE;
}

RwMemoryFunctions *psGetMemoryFunctions()
{
    return &D_00601620;
}
