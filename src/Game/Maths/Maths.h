#pragma once

#include <math.h>
#include "../Core/dma.h"

#define PI 3.1415927f
#define TWOPI (PI * 2.0f)
#define HALFPI (PI / 2.0f)

// The degree and radian conversions, with Android's bodies. libGTASA puts each one's multiply and divide in one column,
// a macro's, in every file that converts. Android's files each define them for themselves (Camera.cpp, Ped.cpp,
// PedIK.cpp, TaskAttack.cpp, TaskJumpFall.cpp, watercannon.cpp...); here they have one home, next to PI. Real names and
// home unknown. BoneNode.cpp writes its conversion out, where Android's has a DEGTORAD of its own
#define DEGTORAD(x) ((x) * PI / 180.0f)
#define RADTODEG(x) ((x) * 180.0f / PI)

// Macros: the DWARF records no inlined call where they're used (CGeneral::GetATanOfXY, LimitRadianAngle); the names
// are unconfirmed
#define ABS(a) (((a) < 0) ? (-(a)) : (a))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
// x held between lo and hi, with Android's name and argument order (its Camera.cpp and Transmission.cpp each define a
// CLAMP of their own). The body is the commonest of PC's clamp spellings, a MAX of a MIN with each bound compared
// first and the upper one inside (Transmission.cpp's among them, which Android's notes call a macro). A clamp whose
// bytes need another spelling (the MIN outside, the value compared first, CMaths::Min/Max, or Android's Camera.cpp
// one) keeps that spelling, written out
#define CLAMP(x, lo, hi) MAX(lo, MIN(hi, x))

#define SIN_TABLE_SIZE 256  // one entry per 256th of a turn; name ours, not the original's (unconfirmed)

class CMaths
{
public:
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #2968).
    // public, where Android's is private, only so that sprite2d.cpp's and WaterLevel.cpp's own table
    // lookups can read it (see SinTabel below)
    static float ms_SinTable[SIN_TABLE_SIZE];

    static void InitMathsTables();

    static float Sin(float f) { return sinf(f); }
    static float Cos(float f) { return cosf(f); }
    static float Tan(float f) { return tanf(f); }
    static float ASin(float f) { return asinf(f); }
    static float ACos(float f) { return acosf(f); }
    static float ATan(float x) { return atanf(x); }
    static float ATan2(float y, float x) { return atan2f(y, x); }

    static float Sqr(float f) { return f * f; }
    static float Sqrt(float f);
    static float RecipSqrt(float f) { return RecipSqrt(1.0f, f); }
    // sqrtf, not Sqrt: the original's copies record no CMaths::Sqrt in it (CVector::Normalise: Maths.h:191 only)
    static float RecipSqrt(float n, float d);
    static float Pow(float x, float y) { return powf(x, y); }
    static float Log10(float x) { return log10f(x); }
    static float Ceil(float f) { return ceilf(f); }
    static float Floor(float f) { return floorf(f); }
    static float Abs(float f);
    static float Min(float v1, float v2);
    static float Max(float v1, float v2);
    static float Clamp(float val, const float minval, const float maxval);
    static bool Eq(const float val1, const float val2, const float epsilon);

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH PC #2818).
    // the brackets round the product are invented (Android's is `return a * b;`). Each one leaves
    // CClouds::RenderSkyPolys (714650) one more scheduler node per inlined call, which puts its 82-node region edges
    // where the original's are; its other users compile the same either way.
    static float MultNorm(float a, float b);
    // Android's and libGTASA's declaration (no file of theirs defines it, and PC has no copy); the PS2's clears the
    // lowest bit of any float as MultNorm does its product (CTimeCycle::CalcColoursForPoint's interpolation values,
    // 2785ac)
    static float NormalizeMultErr(float f);

    // a table lookup, with the angle (radians) turned into 256ths of a turn; the cosine is the sine a quarter turn on,
    // its product bracketed as libGTASA's columns have it (Maths.h:93). The one body, Android's: the kept copies
    // (4a1340/4a1360, fxEmitter.obj's) and fxEmitter.cpp's callers take radians. sprite2d.cpp and WaterLevel.cpp read
    // the table themselves (PC #2968), as the original has no copy of another inline doing it
    static float SinTabel(float Arg) { return ms_SinTable[(Int32)(Arg * SIN_TABLE_SIZE / TWOPI) & 0xff]; }
    static float CosTabel(float Arg) { return ms_SinTable[(Int32)((Arg * SIN_TABLE_SIZE / TWOPI) + SIN_TABLE_SIZE / 4) & 0xff]; }
};

// Defined after the class, where the original's line table has their code: Sqrt's sqrtf at Maths.h:186, RecipSqrt's at
// 191, Abs's fabsf at 210:9, Min's `<` and `return v1` at 215:9 and 216:3 (an if and an else, eight lines from 213),
// Max's at 223:9 and 224:3, Clamp's at 235-238 and Eq's `-` and `<` at 246:18 and 246:26, the in-class ones being on
// 48-69 (docs/symptoms/2026-11-14-0741-cmaths-min-*)
// The PS2's Sqrt, RecipSqrt and MultNorm are the R5900's instructions, volatile asm as MagnitudeSqr's is: sqrt.s with
// the compiler's nop after it (CCollision::DistToMathematicalLine2D, 0x120598), rsqrt.s (CVector::Normalise, 0x1103d8)
// and MultNorm's product with its lowest bit cleared through t0/t1, the addi hand-written (CRenderer::
// SetupVehiclePedLights, 0x270588)
inline float CMaths::Sqrt(float f)
{
    float r;
    asm volatile("sqrt.s %0, %1" : "=f"(r) : "f"(f));
    return r;
}

// rsqrt.s on the PS2 (CVector::Normalise, 0x1103D4)
inline float CMaths::RecipSqrt(float n, float d)
{
    float r;
    asm volatile("rsqrt.s %0, %1, %2" : "=f"(r) : "f"(n), "f"(d));
    return r;
}

inline float CMaths::MultNorm(float a, float b)
{
    float r;
    float m = a * b;
    asm volatile
    {
        mfc1 t1, m
        addi t0, zero, -2
        and t1, t1, t0
        mtc1 t1, r
    }
    return r;
}

inline float CMaths::NormalizeMultErr(float f)
{
    float r;
    asm volatile
    {
        mfc1 t1, f
        addi t0, zero, -2
        and t1, t1, t0
        mtc1 t1, r
    }
    return r;
}

// The PS2's is an abs.s of its own too: GetVehicleNonDriveWheelSkidValue (0x576C18) works it out again for MIN's
// second use
inline float CMaths::Abs(float f)
{
    float r;
    asm volatile("abs.s %0, %1" : "=f"(r) : "f"(f));
    return r;
}

// The PS2's are the R5900's min.s and max.s (CPedGroup::FindDistanceToFurthestMember, 495470: max.s $f0,$f0,$f1)
// volatile, as MagnitudeSqr's asm is: CStats::DecrementStat and the like keep the dead stores around them
inline float CMaths::Min(float v1, float v2)
{
    float r;
    asm volatile("min.s %0, %1, %2" : "=f"(r) : "f"(v1), "f"(v2));
    return r;
}

inline float CMaths::Max(float v1, float v2)
{
    float r;
    asm volatile("max.s %0, %1, %2" : "=f"(r) : "f"(v1), "f"(v2));
    return r;
}

inline float CMaths::Clamp(const float val, const float minval, const float maxval)
{
    return val < minval ? minval : (val > maxval ? maxval : val);
}

inline bool CMaths::Eq(const float val1, const float val2, const float epsilon)
{
    return Abs(val1 - val2) < epsilon;
}
