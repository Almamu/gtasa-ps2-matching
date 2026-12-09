#pragma once

#include "../Maths/VuVector.h"

// 0x2c bytes on PC (CVehicle's two are 0x2c apart, each with its lighting at 0x28). The PS2's is 0x40 and 16-aligned,
// each vertex in a quadword: CCollision::ProcessVerticalLine (122d30) stores them with sq at 0, 0x10 and 0x20,
// bValidPolyStored at 0x30 and lighting at 0x34, and CPed's constructor clears bValidPolyStored at 0x490 (0x460 + 0x30)
class CStoredCollPoly
{
public:
    // CVuVectors: copying the poly copies each with lq/sq (122fe0)
    CVuVector V1;
    CVuVector V2;
    CVuVector V3;
    bool bValidPolyStored;
    uint32 lighting;
} __attribute__((aligned(16)));
