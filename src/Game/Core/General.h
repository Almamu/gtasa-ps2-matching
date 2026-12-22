#pragma once

#include <stdlib.h>
#include <string.h>
#include "dma.h"

// The PS2 calls newlib's strcasecmp, as Android does: ps2_prefix.h maps the CRT's names the PC code uses (stricmp,
// _stricmp) onto it

// The numbers left bare in this file (PC #4452): align4bytes' rounding up to 4, GetRandomNumber16's 0xffff and the
// random ints' 65536.0f (Android: 1/32768)
inline int32 align4bytes(int32 value)
{
    return (value + 3) & ~3;
}

class CGeneral
{
public:
    static void SetRandomSeed(uint32 seed) { srand(seed); }
    static int32 GetRandomNumber16() { return rand() & 0xffff; }
    static int32 GetRandomNumber() { return rand(); }
    // PC's test (Android's is `& 1`), as an if and else: a stored result then goes through al as the original's
    // (setl al; mov), which Process_DW_PlaneSpotterCam and Process_DW_HeliChaseCam need, where a ternary sets the byte in
    // memory or in cl (PC #2103). As a bare comparison CFireManager::Update calls an out-of-line copy (PC #1261)
    static bool GetRandomTrueFalse()
    {
        if (GetRandomNumber() < RAND_MAX / 2)
            return true;
        else
            return false;
    }
    static float GetRandomNumberInRange(float min, float max)
    {
        // the PS2 divides by RAND_MAX, newlib's 0x7fffffff (2147483648.0f: CFireManager::StartFire at 0x29D140)
        float num = GetRandomNumber() / (float)RAND_MAX;
        return (num * (max - min)) + min;
    }
    // Android's form, with PC's multiply. CPostEffects::HeatHazeFXInit's hpS needs it (PC #40): this used to subtract
    // num * (min - max) from min, which every caller accepted before also matches with
    // The return's order is libGTASA's general.h:145: the conversion at :16, the multiply at :21 and (max - min) at
    // :23/:28 put the cast first and `+ min` after it, as in the float overload. An exact r15c splice gives every
    // column; `min + (int32)(...)` puts them 6 later, and dropping the cast makes the add a float one.
    static int32 GetRandomNumberInRange(int32 min, int32 max)
    {
        // the PS2 divides by 65536.0f (CEntity::GetRandom2dEffect at 0x232CC0): its rand() has more than 16 bits
        float num = GetRandomNumber16() / 65536.0f;
        return (int32)(num * (max - min)) + min;
    }
    static float GetAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float GetRadianAngleBetweenPoints(float fX1, float fY1, float fX2, float fY2);
    static float LimitAngle(float fLimitAngle);
    static float LimitRadianAngle(float fLimitAngle);
    static float GetATanOfXY(float X, float Y);
    static uint16 GetNodeHeadingFromVector(float x, float y);
    static int faststrcmp(const char *pString1, const char *pString2) { return strcmp(pString1, pString2); }
    static int faststrncmp(const char *pString1, const char *pString2, UInt32 Num)
    {
        return strncmp(pString1, pString2, Num);
    }
    // Android's calls strcasecmp
    static int faststricmp(const char *pString1, const char *pString2) { return stricmp(pString1, pString2); }
    static bool SolveQuadratic(const float a, const float b, const float c, float &xminus, float &xplus);
};
