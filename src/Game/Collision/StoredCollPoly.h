#pragma once

#include "../Maths/Vector.h"

// 0x2c bytes on PC (CVehicle's two are 0x2c apart, each with its lighting at 0x28). The PS2's is 0x40 and 16-aligned,
// each vertex in a quadword: CCollision::ProcessVerticalLine (122d30) stores them with sq at 0, 0x10 and 0x20,
// bValidPolyStored at 0x30 and lighting at 0x34, and CPed's constructor clears bValidPolyStored at 0x490 (0x460 + 0x30)
class CStoredCollPoly
{
public:
    CVector V1;
    float pad1;
    CVector V2;
    float pad2;
    CVector V3;
    float pad3;
    bool bValidPolyStored;
    uint32 lighting;
} __attribute__((aligned(16)));
