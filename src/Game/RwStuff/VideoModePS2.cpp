#include <rwcore.h>

#include "../Core/dma.h"

// RenderWare extends its raster mode with CRT dimensions and GS buffer settings. Type name invented.
struct Ps2VideoMode
{
    RwVideoMode raster;
    RwInt32 displayWidth;
    RwInt32 displayHeight;
    RwInt32 displayDepth;
    RwInt32 displayFlags;
    RwUInt32 displayModeData;  // (SkyDisplayMode names these two in skygraphics.cpp)
    RwUInt32 displayRasterFormat;
    RwUInt8 drawBuffers;
    RwUInt8 displayBuffers;
    RwUInt8 displayMode;
    RwUInt8 reserved;
};

extern "C" Ps2VideoMode *RpSkyGetDisplayMode();

extern "C" void SelectDefaultVideoMode()
{
    Ps2VideoMode *mode = RpSkyGetDisplayMode();
    mode->raster.width = DEFAULT_SCREEN_WIDTH;
    mode->raster.height = DEFAULT_SCREEN_HEIGHT;
    mode->raster.depth = 32;
    mode->raster.flags = (RwVideoModeFlag)0;
    mode->raster.format = 0;
    mode->displayWidth = DEFAULT_SCREEN_WIDTH;
    mode->displayHeight = 512;
    mode->displayDepth = 16;
    mode->displayFlags = rwVIDEOMODEINTERLACE;
    mode->displayRasterFormat = 0;
    mode->drawBuffers = 1;
    mode->displayBuffers = 1;
    mode->displayMode = 0;
    mode->reserved = 0;
    RwEngineSetVideoMode(-1);
}
