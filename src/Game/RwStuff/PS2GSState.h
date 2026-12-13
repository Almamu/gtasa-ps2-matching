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

// RenderWare's MAKE128: a DMA quadword from its two 64-bit halves, packed in registers (pcpyld, the high half first).
// TODO(#964) RenderWare writes this GS register-to-quadword packing as inline asm, and Metrowerks 3.0b52 has no C or
// intrinsic route to pcpyld: no shift or bitwise operator on __int128 ("illegal data size"), no __I_pcpyld, and a
// union of the halves goes through a stack temporary
#define MAKE128(RES, MSB, LSB) asm volatile("pcpyld %0, %1, %2" : "=r"(RES) : "r"(MSB), "r"(LSB))
