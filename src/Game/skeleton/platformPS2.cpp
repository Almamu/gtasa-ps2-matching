#include "platform.h"
#include "../RwStuff/MemoryMgr.h"

// The PS2 wrapper calls the exported RenderWare function (0x0039B378).
#undef RwCameraBeginUpdate
extern "C" RwCamera *RwCameraBeginUpdate(RwCamera *camera);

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

// Platform termination is a no-op on PS2 (0x0039B3B0).
void psTerminate()
{
}

// RenderWare's memory functions: the game's memory manager's (name unknown)
static RwMemoryFunctions memoryFunctions = {
    CMemoryMgr::Malloc, CMemoryMgr::Free, CMemoryMgr::Realloc, CMemoryMgr::Calloc
};

RwMemoryFunctions *psGetMemoryFunctions()
{
    return &memoryFunctions;
}

extern RwBool SkyInstallFileSystem();

// The PS2's file system is skyfs.cpp's RenderWare plugin (0x0039B3D8).
RwBool psInstallFileSystem()
{
    return SkyInstallFileSystem() != FALSE;
}
