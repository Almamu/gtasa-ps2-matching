// FAKEMATCH (PC #4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of
// its own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (PC #4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "Quaternion.h"


void CQuaternion::Get(float *pax, float *pay, float *paz) const
{
    RwMatrix mat;
    Get(&mat);

    *paz = CMaths::ATan2(mat.right.y, mat.up.y);
    if (*paz < 0.0f)
        *paz += TWOPI;
    float saz = CMaths::Sin(*paz);
    float caz = CMaths::Cos(*paz);

    *pax = CMaths::ATan2(-mat.at.y, mat.up.y * caz + mat.right.y * saz);
    if (*pax < 0.0f)
        *pax += TWOPI;

    *pay = CMaths::ATan2(-(mat.right.z * caz - mat.up.z * saz), mat.right.x * caz - mat.up.x * saz);
    if (*pay < 0.0f)
        *pay += TWOPI;
}

void CQuaternion::Get(RwV3d *pVec, float *fRotation) const
{
    *fRotation = CMaths::ACos(2.0f * w);
    float fOOSinRotation = 1.0f / CMaths::Sin(*fRotation);
    pVec->x = x * fOOSinRotation;
    pVec->y = y * fOOSinRotation;
    pVec->z = z * fOOSinRotation;
}

void CQuaternion::Multiply(const CQuaternion &quat1, const CQuaternion &quat2)
{
    x = quat1.y * quat2.z - quat2.y * quat1.z;
    y = quat1.z * quat2.x - quat2.z * quat1.x;
    z = quat1.x * quat2.y - quat2.x * quat1.y;
    x += quat1.x * quat2.w + quat2.x * quat1.w;
    y += quat1.y * quat2.w + quat2.y * quat1.w;
    z += quat1.z * quat2.w + quat2.z * quat1.w;
    w = quat1.w * quat2.w - (quat1.x * quat2.x + quat1.y * quat2.y + quat1.z * quat2.z);
}

void CQuaternion::Set(const RwMatrix &mat)
{
    // libGTASA's DWARF: t (9) then rs (10), declared before the first test; each test assigns t on its row (12, 23, 34:
    // the third's operators sit at -mat.right.x + mat.up.y's columns), as an r15c splice of this form shows
    float t;
    float rs;

    if ((t = mat.right.x + mat.up.y + mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        w = rs * 0.5f;
        rs = 0.5f / rs;
        x = (mat.up.z - mat.at.y) * rs;
        y = (mat.at.x - mat.right.z) * rs;
        z = rs * (mat.right.y - mat.up.x);
    }
    else if ((t = mat.right.x - mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        x = rs * 0.5f;
        rs = 0.5f / rs;
        y = (mat.up.x + mat.right.y) * rs;
        z = (mat.at.x + mat.right.z) * rs;
        w = (mat.up.z - mat.at.y) * rs;
    }
    else if ((t = -mat.right.x + mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        y = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.at.x - mat.right.z) * rs;
        x = (mat.up.x - mat.right.y) * rs;
        z = rs * (mat.at.y + mat.up.z);
    }
    else
    {
        t = -mat.right.x - mat.up.y + mat.at.z;  // through t on the PS2 (107498)
        rs = CMaths::Sqrt(t + 1.0f);
        z = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.right.y - mat.up.x) * rs;
        x = (mat.at.x + mat.right.z) * rs;
        y = (mat.at.y + mat.up.z) * rs;
    }
}

void CQuaternion::Set(float ax, float ay, float az)
{
    float cx = CMaths::Cos(ax * 0.5f);
    float cy = CMaths::Cos(ay * 0.5f);
    float cz = CMaths::Cos(az * 0.5f);

    float sx = CMaths::Sin(ax * 0.5f);
    float sy = CMaths::Sin(ay * 0.5f);
    float sz = CMaths::Sin(az * 0.5f);

    float cxcy = cx * cy;
    float sxsy = sx * sy;
    float sxcy = sx * cy;
    float cxsy = cx * sy;

    w = cz * cxcy + sz * sxsy;
    x = sz * cxcy - cz * sxsy;
    y = cz * sxcy + sz * cxsy;
    z = cz * cxsy - sz * sxcy;
}

void CQuaternion::Set(RwV3d *pVec, float fRotation)
{
    // The PS2 divides by 2.0f once and uses the half-angle for both calls (0x00107534).
    float fHalfRotation = fRotation / 2.0f;
    float fCosRotation = CMaths::Cos(fHalfRotation);
    float fSinRotation = CMaths::Sin(fHalfRotation);

    x = pVec->x * fSinRotation;
    y = pVec->y * fSinRotation;
    z = pVec->z * fSinRotation;
    w = fCosRotation;
}

// Hand-written on the PS2 (1075a0), as CMatrix::SetRotate (10f310) with the RwMatrix's columns
asm void CQuaternion::Get(RwMatrix *pmat) const
{
    .set noreorder
    lwc1 f1, 0x0(a0)
    lwc1 f2, 0x4(a0)
    lwc1 f3, 0x8(a0)
    lwc1 f4, 0xC(a0)
    add.s f5, f1, f1
    add.s f6, f2, f2
    add.s f7, f3, f3
    lui t0, 0x3f80
    mtc1 t0, f8
    mula.s f8, f8
    msuba.s f2, f6
    msub.s f9, f3, f7
    mula.s f1, f6
    msub.s f10, f4, f7
    mula.s f1, f7
    madd.s f11, f4, f6
    swc1 f9, 0x0(a1)
    swc1 f10, 0x10(a1)
    swc1 f11, 0x20(a1)
    mula.s f1, f6
    madd.s f9, f4, f7
    mula.s f8, f8
    msuba.s f1, f5
    msub.s f10, f3, f7
    mula.s f2, f7
    msub.s f11, f4, f5
    swc1 f9, 0x4(a1)
    swc1 f10, 0x14(a1)
    swc1 f11, 0x24(a1)
    mula.s f1, f7
    msub.s f9, f4, f6
    mula.s f2, f7
    madd.s f10, f4, f5
    mula.s f8, f8
    msuba.s f1, f5
    msub.s f11, f2, f6
    swc1 f9, 0x8(a1)
    swc1 f10, 0x18(a1)
    swc1 f11, 0x28(a1)
    jr ra
    nop
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fTheta, float fOOSinTheta,
                        float fInterpValue)
{
    // fBeta weighs quatStart and fAlpha quatEnd: libGTASA's location lists have fAlpha in d0, the value that multiplies
    // quatEnd, and fBeta in d1, which multiplies quatStart; its rows 269, 274 and 278 put a five-letter name first
    float fAlpha, fBeta;

    if (fTheta == 0.0f)
        Copy(quatEnd);
    else
    {
        if (fTheta > PI / 2.0f)
        {
            fTheta = PI - fTheta;
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = -CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
        else
        {
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
        // the PS2 blends the two on VU0 (1076fc), the weights going through the stack to GPRs
        asm volatile("lqc2 $vf1, 0(%0)\n\tlqc2 $vf2, 0(%1)\n\tqmtc2.ni %2, $vf3\n\tqmtc2.ni %3, $vf4\n\t"
                     "vmulax.xyzw $ACC, $vf1, $vf4x\n\tvmaddx.xyzw $vf1, $vf2, $vf3x\n\tsqc2 $vf1, 0(%4)"
                     : : "r"(&quatStart), "r"(&quatEnd), "r"(*(int32 *)&fAlpha), "r"(*(int32 *)&fBeta), "r"(this) : "memory");
    }
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fInterpValue)
{
    float fTheta, fOOSinTheta;
    InitSlerp(quatStart, quatEnd, &fTheta, &fOOSinTheta);
    Slerp(quatStart, quatEnd, fTheta, fOOSinTheta, fInterpValue);
}
