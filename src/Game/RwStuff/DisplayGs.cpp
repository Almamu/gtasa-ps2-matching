#include <rwcore.h>

// GS DISPLAY register and the adjacent scanout registers.
struct GsDisplayRegister
{
    RwUInt32 horizontalOffset : 12;
    RwUInt32 verticalOffset : 11;
    RwUInt32 horizontalMagnification : 4;
    RwUInt32 verticalMagnification : 2;
    RwUInt32 : 3;
    RwUInt32 width : 12;
    RwUInt32 height : 11;
    RwUInt32 : 9;
};

struct GsDisplayBuffer
{
    RwUInt64 frameBuffer;
    GsDisplayRegister display;
};

struct GsDisplayEnvironment
{
    RwUInt64 mergeMode;
    RwUInt64 scanMode;
    GsDisplayBuffer buffer;
    RwUInt64 backgroundColor;
};

extern "C" GsDisplayEnvironment D_008299A0;
extern "C" GsDisplayEnvironment D_008299C8;
extern "C" GsDisplayEnvironment D_00829CF0;
extern "C" GsDisplayEnvironment D_00829D18;
extern "C" GsDisplayBuffer D_00829CD0[2];
extern "C" GsDisplayBuffer D_00829D40[2];
extern "C" RwInt32 D_0066C86C;
extern "C" RwInt32 D_0066C870;

void SetDisplayOffset(RwInt32 x, RwInt32 y)
{
    const RwInt32 adjustedX = x + D_0066C86C;
    RwInt32 adjustedY;
    if (adjustedX < 0 || (adjustedY = y + D_0066C870) < 0)
        return;

    D_008299C8.buffer.display.horizontalOffset = adjustedX;
    D_008299A0.buffer.display.horizontalOffset = adjustedX;
    D_00829D18.buffer.display.horizontalOffset = adjustedX;
    D_00829CF0.buffer.display.horizontalOffset = adjustedX;
    D_00829CD0[0].display.horizontalOffset = adjustedX;
    D_00829CD0[1].display.horizontalOffset = adjustedX;
    D_00829D40[0].display.horizontalOffset = adjustedX;
    D_00829D40[1].display.horizontalOffset = adjustedX;

    D_008299C8.buffer.display.verticalOffset = adjustedY;
    D_008299A0.buffer.display.verticalOffset = adjustedY;
    D_00829D18.buffer.display.verticalOffset = adjustedY;
    D_00829CF0.buffer.display.verticalOffset = adjustedY;
    D_00829CD0[0].display.verticalOffset = adjustedY;
    D_00829CD0[1].display.verticalOffset = adjustedY;
    D_00829D40[0].display.verticalOffset = adjustedY;
    D_00829D40[1].display.verticalOffset = adjustedY;
}
