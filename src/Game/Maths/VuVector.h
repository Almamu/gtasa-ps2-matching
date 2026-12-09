// The PS2's 16-byte aligned vector, which its code copies a CVector into with one quadword store and works on with
// VU0 macro code. Not in the PC or Android sources: the name is re3's (its PS2 code for the later games has
// CVuVector, a CVector with w); this game's isn't known.
#pragma once

#include "Vector.h"

// Not a CVector on the PS2: an RwV3d, so where a CVector is wanted the game copies it into one first, through
// CVector(const RwV3d &) (CEntity::GetIsOnScreen's centre 231594, CRenderer::ScanSectorList's camera position for
// ShouldModelBeStreamed, CCollision::ProcessVerticalLine's stored poly 1231a0)
class CVuVector : public RwV3d
{
public:
    float w;

    CVuVector() {}
    CVuVector(const CVector &v);
    CVuVector &operator=(const CVuVector &v);
    void operator-=(const CVuVector &v);
    float Magnitude() const { return ((const CVector *)this)->Magnitude(); }
    float MagnitudeSqr() const { return ((const CVector *)this)->MagnitudeSqr(); }
} __attribute__((aligned(16)));

// the CVector read unaligned (ldr/ldl and lw) into one quadword (CRenderer::ShouldModelBeStreamed, 273cc0)
inline CVuVector::CVuVector(const CVector &v)
{
    CVuVector *pDst = this;  // ahead of the source: CCamera::CalculateFrustumPlanes's registers (21ee04)
    const CVector *pSrc = &v;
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

class CMatrix;

// VU0's transform of a point by a matrix (its rows and the translation, w = 1), the point read unaligned
// (CCamera::IsSphereVisible inlined in CEntity::GetIsOnScreen, 2315d8)
inline void TransformPoint(CVuVector &out, const CMatrix &mat, const CVector &in)
{
    CVuVector *pOut = &out;
    const CMatrix *pM = &mat;
    const CVector *pIn = &in;
    asm volatile
    {
        ldr t0, 0(pIn)
        ldl t0, 7(pIn)
        lw t1, 8(pIn)
        pcpyld t2, t1, t0
        qmtc2.ni t2, vf1
        lqc2 vf2, 0(pM)
        lqc2 vf3, 0x10(pM)
        lqc2 vf4, 0x20(pM)
        lqc2 vf5, 0x30(pM)
        vmulax.xyz ACC, vf2, vf1x
        vmadday.xyz ACC, vf3, vf1y
        vmaddaz.xyz ACC, vf4, vf1z
        vmaddw.xyz vf6, vf5, vf0w
        sqc2 vf6, 0(pOut)
    }
}

// Real name unknown: VU0 code (hand-written: 322900, after CMaths::InitMathsTables) transforming num quadword vectors
// by the matrix's rotation, as CCamera::CalculateFrustumPlanes does all four frustum normals at once (21ef24)
void TransformVectors(CVuVector *pResult, int32 num, const CMatrix &m, const CVuVector *pSource);

// Real name unknown: VU0 code (hand-written: 322940, after TransformVectors) transforming num points by the matrix
// (w = 1), each read unaligned stride bytes after the last (a CColLine's two at 16, a CColSphere array's centres at 20)
// and written as a quadword. The collision code's (CCollision::TestLineOfSight, 1217d4)
void TransformPoints(CVuVector *pResult, int32 num, const CMatrix &m, const void *pSource, int32 stride);
