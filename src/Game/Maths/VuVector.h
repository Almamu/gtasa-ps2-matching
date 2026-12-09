// The PS2's 16-byte aligned vector, which its code copies a CVector into with one quadword store and works on with
// VU0 macro code. Not in the PC or Android sources: the name is re3's (its PS2 code for the later games has
// CVuVector, a CVector with w); this game's isn't known.
#pragma once

#include "Vector.h"

class CVuVector : public CVector
{
public:
    float w;

    CVuVector() {}
    CVuVector(const CVector &v);
    CVuVector &operator=(const CVuVector &v);
    void operator-=(const CVuVector &v);
} __attribute__((aligned(16)));

// the CVector read unaligned (ldr/ldl and lw) into one quadword (CRenderer::ShouldModelBeStreamed, 273cc0)
inline CVuVector::CVuVector(const CVector &v)
{
    const CVector *pSrc = &v;
    CVuVector *pDst = this;
    asm volatile
    {
        ldr t0, 0(pSrc)
        ldl t0, 7(pSrc)
        lw t1, 8(pSrc)
        pcpyld t2, t1, t0
        sq t2, 0(pDst)
    }
}

// one quadword (CStreaming::DeleteLeastUsedEntityRwObject, 2c5a68)
inline CVuVector &CVuVector::operator=(const CVuVector &v)
{
    CVuVector *pDst = this;
    const CVuVector *pSrc = &v;
    asm volatile
    {
        lq t0, 0(pSrc)
        sq t0, 0(pDst)
    }
    return *this;
}

// VU0's vsub.xyz (273cf8)
inline void CVuVector::operator-=(const CVuVector &v)
{
    CVuVector *pA = this;
    const CVuVector *pB = &v;
    asm volatile
    {
        lqc2 vf1, 0(pA)
        lqc2 vf2, 0(pB)
        vsub.xyz vf1, vf1, vf2
        sqc2 vf1, 0(pA)
    }
}
