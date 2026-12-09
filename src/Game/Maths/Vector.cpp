#include "Vector.h"
#include "matrix.h"

CVector CrossProduct(const CVector &v1, const CVector &v2)
{
    CVector vec;
    vec.x = v1.y * v2.z - v1.z * v2.y;
    vec.y = -v1.x * v2.z + v1.z * v2.x;  // negated first on the PS2 (110088: neg.s, then the products' sum)
    vec.z = v1.x * v2.y - v1.y * v2.x;
    return vec;
}

// VU0 macro code on the PS2 (1100d0), as operator* below without the translation
CVector Multiply3x3(const CMatrix &m, const CVector &v)
{
    CVector vec;
    CVector *pVec = &vec;
    const CVector *pV = &v;
    const CMatrix *pM = &m;
    asm volatile
    {
        ldr t0, 0(pV)
        ldl t0, 7(pV)
        lw t1, 8(pV)
        pcpyld t2, t1, t0
        qmtc2.ni t2, vf1
        lqc2 vf2, 0(pM)
        lqc2 vf3, 0x10(pM)
        lqc2 vf4, 0x20(pM)
        vmulax.xyz ACC, vf2, vf1x
        vmadday.xyz ACC, vf3, vf1y
        vmaddz.xyz vf6, vf4, vf1z
        qmfc2.ni t0, vf6
        sw t0, 0(pVec)
        prot3w t1, t0
        sw t1, 4(pVec)
        prot3w t0, t1
        sw t0, 8(pVec)
    }
    return vec;
}

CVector Multiply3x3(const CVector &v, const CMatrix &m)
{
    CVector vec;
    vec.x = m.xx * v.x + m.yx * v.y + m.zx * v.z;
    vec.y = m.xy * v.x + m.yy * v.y + m.zy * v.z;
    vec.z = m.xz * v.x + m.yz * v.y + m.zz * v.z;
    return vec;
}

void CVector::FromMultiply(const CMatrix &m, const CVector &v)
{
    x = m.tx + m.xx * v.x + m.xy * v.y + m.xz * v.z;
    y = m.ty + m.yx * v.x + m.yy * v.y + m.yz * v.z;
    z = m.tz + m.zx * v.x + m.zy * v.y + m.zz * v.z;
}

void CVector::FromMultiply3X3(const CMatrix &m, const CVector &v)
{
    x = m.xx * v.x + m.xy * v.y + m.xz * v.z;
    y = m.yx * v.x + m.yy * v.y + m.yz * v.z;
    z = m.zx * v.x + m.zy * v.y + m.zz * v.z;
}

// VU0 macro code on the PS2 (110310): v loaded unaligned into vf1, the matrix's rows through it with w = 1 for the
// translation, the result's three words stored from the EE with prot3w
CVector operator*(const CMatrix &m, const CVector &v)
{
    CVector vec;
    CVector *pVec = &vec;
    const CVector *pV = &v;
    const CMatrix *pM = &m;
    asm volatile
    {
        ldr t0, 0(pV)
        ldl t0, 7(pV)
        lw t1, 8(pV)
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
        qmfc2.ni t0, vf6
        sw t0, 0(pVec)
        prot3w t1, t0
        sw t1, 4(pVec)
        prot3w t0, t1
        sw t0, 8(pVec)
    }
    return vec;
}

void CVector::Normalise()
{
    float MagSqr;

    MagSqr = MagnitudeSqr();
    if (MagSqr <= 0.0f)
        x = 1.0f;
    else
        *this *= CMaths::RecipSqrt(MagSqr);
}

float CVector::NormaliseAndMag()
{
    float MagSqr;

    MagSqr = MagnitudeSqr();
    if (MagSqr <= 0.0f)
    {
        x = 1.0f;
        return 1.0f;
    }
    float rsqr = CMaths::RecipSqrt(MagSqr);
    *this *= rsqr;
    return 1.0f / rsqr;
}
