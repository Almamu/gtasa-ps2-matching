#include "pointlights.h"

#include <rwcore.h>

#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../RwStuff/setup.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Timer.h"
#include "Draw.h"
#include "Sprite.h"
#include "clouds.h"
#include "weather.h"

#include "../RwStuff/lights.h"

CRegisteredPointLight CPointLights::aLights[NUM_POINTLIGHTS];
CVector CPointLights::aCachedMapReads[NUM_CACHED_MAP_READS];
Int32 CPointLights::NextCachedValue;
Int32 CPointLights::NumLights;
float CPointLights::aCachedMapReadResults[NUM_CACHED_MAP_READS];

// Android's is a static const. The original's is a global (?FogSizes@@3PAMA: not const) at the start of this file's
// .data (8d5068)
float FogSizes[8] = {1.3f, 2.0f, 1.7f, 2.0f, 1.4f, 2.1f, 1.5f, 2.3f};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PointLights.cpp has 27 of their 27 values as literals too, and no name
// is known for them, so they stay numbers (PC #4452).

void CPointLights::Init()
{
    Int32 C;

    // The PS2 sets NextCachedValue in the loop preheader and leaves an emptied block that only branches to the return
    // (0x2A39F8): Metrowerks' invariant-store hoisting out of the loop does that, where a store before or after the
    // loop is kept in place with no such block.
    // TODO(#1435): the reset inside the loop is inferred from that leftover block, not known from a source.
    for (C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        aCachedMapReads[C] = CVector(0.0f, 0.0f, 0.0f);
        aCachedMapReadResults[C] = 0.0f;
        NextCachedValue = 0;
    }
}

void CPointLights::AddLight(UInt8 Type, CVector Coors, CVector Dir, float Range, float Red, float Green, float Blue,
                            UInt8 FogEffect, bool bCastsShadowFromPlayerCarAndPed, CEntity *pArgCastingEntity)
{
    float DiffX, DiffY, Distance, Mult;

    DiffX = Coors.x - TheCamera.GetPosition().x;
    if (DiffX < Range + POINTLIGHT_CAMERA_MARGIN && DiffX > -(Range + POINTLIGHT_CAMERA_MARGIN))
    {
        DiffY = Coors.y - TheCamera.GetPosition().y;
        if (DiffY < Range + POINTLIGHT_CAMERA_MARGIN && DiffY > -(Range + POINTLIGHT_CAMERA_MARGIN))
        {
            if (NumLights < NUM_POINTLIGHTS)
            {
                Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY +
                                        (Coors.z - TheCamera.GetPosition().z) * (Coors.z - TheCamera.GetPosition().z));
                if (Distance < Range + POINTLIGHT_CAMERA_MARGIN)
                {
                    aLights[NumLights].Type = Type;
                    aLights[NumLights].FogEffect = FogEffect;
                    aLights[NumLights].Coors = Coors;
                    aLights[NumLights].Dir = Dir;
                    aLights[NumLights].Range = Range;
                    aLights[NumLights].bCastsShadowFromPlayerCarAndPed = bCastsShadowFromPlayerCarAndPed;
                    aLights[NumLights].pCastingEntity = pArgCastingEntity;

                    if (Distance < 0.75f * (Range + POINTLIGHT_CAMERA_MARGIN))
                    {
                        aLights[NumLights].Red = Red;
                        aLights[NumLights].Green = Green;
                        aLights[NumLights].Blue = Blue;
                    }
                    else
                    {
                        Mult = 1.0f - (Distance / (Range + POINTLIGHT_CAMERA_MARGIN) - 0.75f) * 4.0f;
                        // the colour first in each product on the PS2 (2a3e10)
                        aLights[NumLights].Red = Red * Mult;
                        aLights[NumLights].Green = Green * Mult;
                        aLights[NumLights].Blue = Blue * Mult;
                    }
                    NumLights++;
                }
            }
        }
    }
}

// PC: no MultNorm, the total takes a third of each colour, and the falloff is flat up to half the range. The deltas
// and the normalised direction are Android's separate floats (DeltaX/Y/Z, DirX/Y/Z), not a CVector: the original has
// them above Range, Multiplier and Distance and below LightMult, which a 12-byte local can't be, as cl packs the frame
// by size first (docs/decompiling.md#the-stack-frame), and each Dir takes its Delta's slot.
float CPointLights::GenerateLightsAffectingObject(const CVector *pCoors, float *pPointLightsTotal, CEntity *pEntity)
{
    float Range, DeltaX, DeltaY, DeltaZ, Distance, Multiplier;
    float LightMult, DistScaled, RDistance, DirX, DirY, DirZ, DotPr;
    Int16 Light;

    LightMult = 1.0f;

    for (Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].Type != PLTYPE_ONLYFOGEFFECT_ALWAYS && aLights[Light].Type != PLTYPE_ONLYFOGEFFECT)
        {
            Range = aLights[Light].Range;
            DeltaX = aLights[Light].Coors.x - pCoors->x;
            if (DeltaX > -Range && DeltaX < Range)
            {
                DeltaY = aLights[Light].Coors.y - pCoors->y;
                if (DeltaY > -Range && DeltaY < Range)
                {
                    DeltaZ = aLights[Light].Coors.z - pCoors->z;
                    if (DeltaZ > -Range && DeltaZ < Range)
                    {
                        Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);
                        if (Distance < Range)
                        {
                            if (aLights[Light].Type == PLTYPE_ANTILIGHT)
                            {
                                // The division is in both arms, where Android works DistScaled out once ahead of the
                                // test (PC #2164): the original's line table (libGTASA.so) has its one vdiv at line 0,
                                // between the distance test (PointLights.cpp:179) and the type test (181), which r15c
                                // clang gives two divisions hoisted out of the arms and not one of its own statement.
                                // Here the frame wants the extra reference to Range and Distance (Range below
                                // Multiplier, Distance below the deltas), and cl merges the two into the one ahead of the
                                // jump (docs/symptoms/2026-11-13-0710-code-cl-merges-*)
                                LightMult = CMaths::MultNorm(LightMult, Distance / Range);
                            }
                            else
                            {
                                DistScaled = Distance / Range;
                                if (pPointLightsTotal)
                                {
                                    // The PS2 normalises each channel contribution before adding it (0x002A4018).
                                    Multiplier = 1.0f - DistScaled;
                                    *pPointLightsTotal += CMaths::MultNorm(1.0f / 3.0f, Multiplier * aLights[Light].Red);
                                    *pPointLightsTotal += CMaths::MultNorm(1.0f / 3.0f, Multiplier * aLights[Light].Green);
                                    *pPointLightsTotal += CMaths::MultNorm(1.0f / 3.0f, Multiplier * aLights[Light].Blue);
                                }

                                if (DistScaled < 0.5f)
                                    Multiplier = 1.0f;
                                else
                                    Multiplier = 1.0f - (DistScaled - 0.5f) * 2.0f;

                                if (Distance != 0.0f)
                                {
                                    RDistance = 1.0f / Distance;
                                    DirX = CMaths::MultNorm(DeltaX, RDistance);
                                    DirY = CMaths::MultNorm(DeltaY, RDistance);
                                    DirZ = CMaths::MultNorm(DeltaZ, RDistance);

                                    if (aLights[Light].Type == PLTYPE_DIRECTIONAL &&
                                        aLights[Light].pCastingEntity != pEntity)
                                    {
                                        // libGTASA's DotPr has no location: the negation folds into the subtraction
                                        // below, and only with `-(` do 223's columns (66, 69) and 224's (97) put both
                                        // statements at one column. Line 224 inlines MultNorm(x, 2.0f), Max(0.0f, x)
                                        // and MultNorm(Multiplier, x), the order their parameters' locations give.
                                        DotPr = -(CMaths::MultNorm(DirX, aLights[Light].Dir.x) +
                                                  CMaths::MultNorm(DirY, aLights[Light].Dir.y) +
                                                  CMaths::MultNorm(DirZ, aLights[Light].Dir.z));
                                        Multiplier = CMaths::MultNorm(
                                            Multiplier, CMaths::Max(0.0f, CMaths::MultNorm(DotPr - 0.5f, 2.0f)));
                                    }

                                    if (Multiplier > 0.0f)
                                    {
                                        // The colour is MultNorm's first argument: libGTASA's `a` holds it (231-233)
                                        AddAnExtraDirectionalLight(Scene.world, DirX, DirY, DirZ,
                                                                   CMaths::MultNorm(aLights[Light].Red, Multiplier),
                                                                   CMaths::MultNorm(aLights[Light].Green, Multiplier),
                                                                   CMaths::MultNorm(aLights[Light].Blue, Multiplier));
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return LightMult;
}

float CPointLights::GetLightMultiplier(const CVector *pCoors)
{
    float DeltaX, DeltaY, DeltaZ;
    float Range, Multiplier;
    float Distance, DistScaled;
    float lightMult = 1.0f;
    float lightTotal = 0.0f;
    Int16 Light;

    for (Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].Type != PLTYPE_ONLYFOGEFFECT_ALWAYS && aLights[Light].Type != PLTYPE_ONLYFOGEFFECT)
        {
            Range = aLights[Light].Range;
            DeltaX = aLights[Light].Coors.x - pCoors->x;
            if (DeltaX > -Range && DeltaX < Range)
            {
                DeltaY = aLights[Light].Coors.y - pCoors->y;
                if (DeltaY > -Range && DeltaY < Range)
                {
                    DeltaZ = aLights[Light].Coors.z - pCoors->z;
                    if (DeltaZ > -Range && DeltaZ < Range)
                    {
                        Distance = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY + DeltaZ * DeltaZ);
                        if (Distance < Range)
                        {
                            DistScaled = Distance / Range;
                            if (aLights[Light].Type == PLTYPE_ANTILIGHT)
                            {
                                lightMult *= DistScaled;
                            }
                            else
                            {
                                Multiplier = 1.0f - DistScaled;

                                lightTotal += Multiplier * aLights[Light].Red * (1.0f / 3.0f);
                                lightTotal += Multiplier * aLights[Light].Green * (1.0f / 3.0f);
                                lightTotal += Multiplier * aLights[Light].Blue * (1.0f / 3.0f);
                            }
                        }
                    }
                }
            }
        }
    }

    return lightTotal + lightMult;
}

void CPointLights::RemoveLightsAffectingObject()
{
    RemoveExtraDirectionalLights(Scene.world);
}

void RenderPS2BufferedRotatedSprite(const RwV3d &, RwReal, RwReal, RwReal, RwUInt32, RwUInt32, RwUInt32, RwUInt16,
                                   RwUInt8, RwBool);

// PC's is older than Android's: the coordinates are cut to 16 bits and rounded down with a %, the sprite's index comes
// from the shifted coordinates with its low bit as the test, and the light type is tested with ifs.
// The PS2 draws through its own sprite buffer: no screen projection, each sprite goes in at its world position, sized
// from the field of view (448 * 70 / ms_fFOV, 0x2A44A4), with no fog render state, and the directional fog's strength
// is worked out as 50 * foggyness * Dot / LengthRel. A FOGEFF_ALWAYS light's point fog gets 16 added to its colour
// (0x2A4550); libGTASA's DWARF has a uint32 decreaseFogTexBanding among the locals, which this is taken to be.
// The point fog's angle adds RandomKey * 2300 to the time product first (addu v0,a0,v0 at 0x2A51B8): only with the
// product in a local of its own; written as one expression, either way round, Metrowerks puts the time first.
// The PS2 inlines Coors + Dir * 12's CVector constructor (0x2A45D0), three levels down: deeper than Metrowerks' default
#pragma push
#pragma inline_depth(8)
void CPointLights::RenderFogEffect()
{
    CVector EndPoint, ScreenCoors;
    float MinX, MaxX, MinY, MaxY;
    float RelX, RelY, RelZ, Dot, I, Dist;
    float LengthRelSqr, LengthSideSqr, LengthRel;
    float CamDist;
    float OurFoggyness;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    uint32 decreaseFogTexBanding = 0;
    float EFFECTSIZERADIUS;

    if (CCutsceneMgr::IsCutsceneRunning())
        return;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCloudTex[0]));

    const float spriteScale = 448.0f * (DEFAULT_FOV / CDraw::GetFOV());

    InitPS2SpriteBuffer();

    for (int32 Light = 0; Light < NumLights; Light++)
    {
        if (aLights[Light].FogEffect == FOGEFF_ON || aLights[Light].FogEffect == FOGEFF_ALWAYS)
        {
            if (aLights[Light].FogEffect == FOGEFF_ON)
            {
                OurFoggyness = CWeather::Foggyness;
                EFFECTSIZERADIUS = POINTLIGHT_FOG_RADIUS;
                decreaseFogTexBanding = 0;
            }
            else
            {
                OurFoggyness = POINTLIGHT_FOG_ALWAYS_FOGGYNESS;
                decreaseFogTexBanding = 16;
                EFFECTSIZERADIUS = POINTLIGHT_FOG_ALWAYS_RADIUS;
            }

            if (OurFoggyness != 0.0f)
            {
                if (aLights[Light].Type == PLTYPE_DIRECTIONAL)
                {
                    EndPoint = aLights[Light].Coors + aLights[Light].Dir * POINTLIGHT_DIRECTIONAL_FOG_LENGTH;

                    if (EndPoint.x < aLights[Light].Coors.x)
                    {
                        MinX = EndPoint.x;
                        MaxX = aLights[Light].Coors.x;
                    }
                    else
                    {
                        MinX = aLights[Light].Coors.x;
                        MaxX = EndPoint.x;
                    }
                    if (EndPoint.y < aLights[Light].Coors.y)
                    {
                        MinY = EndPoint.y;
                        MaxY = aLights[Light].Coors.y;
                    }
                    else
                    {
                        MinY = aLights[Light].Coors.y;
                        MaxY = EndPoint.y;
                    }

                    MinX -= 5.0f;
                    MaxX += 5.0f;
                    MinY -= 5.0f;
                    MaxY += 5.0f;

                    for (int32 LoopX = (Int16)MinX - (Int16)MinX % POINTLIGHT_DIRECTIONAL_FOG_GRID;
                         LoopX <= (Int16)MaxX + POINTLIGHT_DIRECTIONAL_FOG_GRID;
                         LoopX += POINTLIGHT_DIRECTIONAL_FOG_GRID)
                    {
                        for (int32 LoopY = (Int16)MinY - (Int16)MinY % POINTLIGHT_DIRECTIONAL_FOG_GRID;
                             LoopY <= (Int16)MaxY + POINTLIGHT_DIRECTIONAL_FOG_GRID;
                             LoopY += POINTLIGHT_DIRECTIONAL_FOG_GRID)
                        {
                            Int16 RandomKey = ((LoopX >> 2) ^ (LoopY >> 2)) & 15;
                            if (RandomKey & 1)
                            {
                                RandomKey >>= 1;

                                RelX = LoopX - aLights[Light].Coors.x;
                                RelY = LoopY - aLights[Light].Coors.y;
                                Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y;
                                if (Dot > 0.0f && Dot < POINTLIGHT_DIRECTIONAL_FOG_LENGTH)
                                {
                                    LengthSideSqr = RelX * RelX + RelY * RelY - Dot * Dot;
                                    if (LengthSideSqr < 25.0f)
                                    {
                                        CVector WorldCoors(LoopX, LoopY, aLights[Light].Coors.z + 10.0f);
                                        if (CWorld::ProcessVerticalLine(WorldCoors,
                                                                        WorldCoors.z - POINTLIGHT_GROUND_TEST_DEPTH,
                                                                        TestColPoint, TestEntity, true, false, false, false,
                                                                        true, false, NULL))
                                        {
                                            WorldCoors.z = TestColPoint.GetPosition().z + 1.3f;

                                            RelX = LoopX - aLights[Light].Coors.x;
                                            RelY = LoopY - aLights[Light].Coors.y;
                                            RelZ = WorldCoors.z - aLights[Light].Coors.z;
                                            Dot = RelX * aLights[Light].Dir.x + RelY * aLights[Light].Dir.y +
                                                   RelZ * aLights[Light].Dir.z;
                                            if (Dot > 0.0f && Dot < POINTLIGHT_DIRECTIONAL_FOG_LENGTH)
                                            {
                                                LengthRelSqr = RelX * RelX + RelY * RelY + RelZ * RelZ;
                                                LengthSideSqr = LengthRelSqr - Dot * Dot;

                                                if (LengthSideSqr < 25.0f)
                                                {
                                                    LengthRel = CMaths::Sqrt(LengthRelSqr);
                                                    I = 50.0f * OurFoggyness * Dot / LengthRel;
                                                    I *= 1.0f - (Dot / POINTLIGHT_DIRECTIONAL_FOG_LENGTH) *
                                                                    (Dot / POINTLIGHT_DIRECTIONAL_FOG_LENGTH);
                                                    I *= 1.0f - (CMaths::Sqrt(LengthSideSqr) / 5.0f) *
                                                                            (CMaths::Sqrt(LengthSideSqr) / 5.0f);

                                                    // The original never sets the sprite's z: it copies the slot onto
                                                    // itself (0x2A49F0, 0x2A4A00) and only x and y are written.
                                                    // TODO(#1437): the source form of that self-copy is unknown.
                                                    CVector SpritePos(LoopX, LoopY, SpritePos.z);
                                                    // TODO(#1437): Time and the colour locals are invented. The original
                                                    // reads the time before the colours' conversions and converts
                                                    // the angle after them (0x2A4A7C, 0x2A4B6C); as arguments
                                                    // Metrowerks converts the angle first.
                                                    UInt32 Time = CTimer::GetTimeInMilliseconds();
                                                    UInt32 Red = I * aLights[Light].Red;
                                                    UInt32 Green = I * aLights[Light].Green;
                                                    UInt32 Blue = I * aLights[Light].Blue;
                                                    UInt16 Intensity = (Int32)I;
                                                    RenderPS2BufferedRotatedSprite(
                                                        SpritePos, spriteScale * FogSizes[RandomKey],
                                                        spriteScale * FogSizes[RandomKey],
                                                        (Time & 8191) * (6.28f / 8192.0f),
                                                        Red, Green, Blue, Intensity, 255, FALSE);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                else if (aLights[Light].Type == PLTYPE_POINTLIGHT || aLights[Light].Type == PLTYPE_ONLYFOGEFFECT ||
                         aLights[Light].Type == PLTYPE_ONLYFOGEFFECT_ALWAYS)
                {
                    float ZVal;
                    if (ProcessVerticalLineUsingCache(aLights[Light].Coors, &ZVal))
                    {
                        MinX = aLights[Light].Coors.x - EFFECTSIZERADIUS;
                        MaxX = EFFECTSIZERADIUS + aLights[Light].Coors.x;
                        MinY = aLights[Light].Coors.y - EFFECTSIZERADIUS;
                        MaxY = EFFECTSIZERADIUS + aLights[Light].Coors.y;

                        for (int32 LoopX = (Int16)MinX - (Int16)MinX % POINTLIGHT_FOG_GRID;
                             LoopX <= (Int16)MaxX + POINTLIGHT_FOG_GRID; LoopX += POINTLIGHT_FOG_GRID)
                        {
                            for (int32 LoopY = (Int16)MinY - (Int16)MinY % POINTLIGHT_FOG_GRID;
                                 LoopY <= (Int16)MaxY + POINTLIGHT_FOG_GRID; LoopY += POINTLIGHT_FOG_GRID)
                            {
                                Int16 RandomKey = ((LoopX / POINTLIGHT_FOG_GRID) ^ (LoopY / POINTLIGHT_FOG_GRID)) & 15;
                                if (RandomKey & 1)
                                {
                                    RandomKey = RandomKey >> 1;

                                    Dist = CMaths::Sqrt(
                                        (LoopX - aLights[Light].Coors.x) * (LoopX - aLights[Light].Coors.x) +
                                        (LoopY - aLights[Light].Coors.y) * (LoopY - aLights[Light].Coors.y));
                                    if (Dist < EFFECTSIZERADIUS)
                                    {
                                        CamDist = CMaths::Sqrt(
                                            (LoopX - TheCamera.GetPosition().x) * (LoopX - TheCamera.GetPosition().x) +
                                            (LoopY - TheCamera.GetPosition().y) * (LoopY - TheCamera.GetPosition().y));
                                        if (CamDist < POINTLIGHT_FOG_CAMERA_DIST)
                                        {
                                            if (CamDist < POINTLIGHT_FOG_FULL_CAMERA_DIST)
                                                I = 1.0f;
                                            else
                                                I = 1.0f - (CamDist - POINTLIGHT_FOG_FULL_CAMERA_DIST) /
                                                               POINTLIGHT_FOG_FULL_CAMERA_DIST;

                                            I *= 37.0f * OurFoggyness *
                                                 (1.0f - (Dist / EFFECTSIZERADIUS) * (Dist / EFFECTSIZERADIUS));

                                            CVector SpritePos(LoopX, LoopY, ZVal + 1.6f);
                                            // TODO(#1437): invented locals (KeyOffset too), as in the directional fog
                                            UInt32 Time = CTimer::GetTimeInMilliseconds();
                                            UInt32 Red = decreaseFogTexBanding + I * aLights[Light].Red;
                                            UInt32 Green = decreaseFogTexBanding + I * aLights[Light].Green;
                                            UInt32 Blue = decreaseFogTexBanding + I * aLights[Light].Blue;
                                            UInt32 KeyOffset = RandomKey * 2300;
                                            RenderPS2BufferedRotatedSprite(
                                                SpritePos, spriteScale * FogSizes[RandomKey],
                                                spriteScale * FogSizes[RandomKey],
                                                ((KeyOffset + Time) & 32767) * (6.28f / 32768.0f), Red,
                                                Green, Blue, 255, 255, FALSE);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    FlushPS2SpriteBuffer();
}

bool CPointLights::ProcessVerticalLineUsingCache(CVector Coors, float *pResult)
{
    for (int32 C = 0; C < NUM_CACHED_MAP_READS; C++)
    {
        if (aCachedMapReads[C] == Coors)
        {
            *pResult = aCachedMapReadResults[C];
            return true;
        }
    }

    CColPoint TestColPoint;
    CEntity *TestEntity;

    if (CWorld::ProcessVerticalLine(Coors, Coors.z - POINTLIGHT_GROUND_TEST_DEPTH, TestColPoint, TestEntity, true,
                                    false, false, false, true, false, NULL))
    {
        aCachedMapReads[NextCachedValue] = Coors;
        aCachedMapReadResults[NextCachedValue] = TestColPoint.GetPosition().z;
        NextCachedValue = (NextCachedValue + 1) % NUM_CACHED_MAP_READS;
        *pResult = TestColPoint.GetPosition().z;
        return true;
    }

    return false;
}

#pragma pop
