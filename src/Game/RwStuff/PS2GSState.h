#pragma once

#include <rwcore.h>

// RenderWare Sky's GS register shadows use the EE's signed 64-bit long.
extern "C"
{
extern long skyTest_1;
extern long skyClamp_1;
extern long skyPrim_State;
extern RwBool skyAlphaTex;
}
