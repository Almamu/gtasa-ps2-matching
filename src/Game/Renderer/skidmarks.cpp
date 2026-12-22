#include "skidmarks.h"

#include <rwcore.h>

#include "color.h"
#include "Sprite.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855190-855230, PC #383)
#include "../Vehicles/handlingMgr.h"
#include "../Control/replay.h"

CActiveSkidmark CSkidmarks::aSkidmarks[NUM_SKIDMARKS];

static RwTexture *gpSkidTex;

void CSkidmarks::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpSkidTex = RwTextureRead("particleskid", NULL);

    CTxdStore::PopCurrentTxd();

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Shutdown()
{
    RwTextureDestroy(gpSkidTex);
    gpSkidTex = NULL;
}

void CSkidmarks::Clear()
{
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Update()
{
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        switch (pSkidmark->Status)
        {
        case CActiveSkidmark::ACTIVE:
            if (!pSkidmark->bUpdatedThisFrame)
            {
                pSkidmark->Status = CActiveSkidmark::INACTIVE;

                if (pSkidmark->NumPoints < SKIDMARK_SHORT_POINTS)
                {
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_REMOVE_TIME;
                }
                else if (pSkidmark->NumPoints < SKIDMARK_MEDIUM_POINTS)
                {
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_REMOVE_TIME;
                }
                else
                {
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                }
            }
            break;
        case CActiveSkidmark::INACTIVE:
            if (CTimer::GetTimeInMilliseconds() > pSkidmark->RemoveTime)
            {
                pSkidmark->Status = CActiveSkidmark::EMPTY;
            }
            break;
        }

        pSkidmark->bUpdatedThisFrame = false;
    }
}

// Matched (asm9, 2026-11-16). The cases are in the original's order (bloody, muddy, sandy, default; Android's reads
// the colours crossed), the alpha is stored back into the Int16 Brightness before packing, and the members are read
// through Android's pSkidmark.
// The point loop is libGTASA's: one `vert` (DWARF line 506) for both vertices, each set colour, position, U, V. cl 13
// leaves a float loop rolled when it reads as many members through pointers as it stores, before strength reduction
// (12 and 12 here: the five position reads per vertex, Status and NumPoints, against the twelve setter stores). With
// the condition reading the numPoints local it reads 11 and copies the loop four times; that's what the dead block
// and then the by-index U store of FAKEMATCH PC #2732 (asm9, c2t PC #4092, aud49 PC #4096) worked round. The switch
// reads Type through pSkidmark, as libGTASA's did: its 452:23 is `Type`'s column in `switch(pSkidmark->Type)` (clang
// gives a member read its member's column, so `aSkidmarks[C].Type` would be at 26 or 27; aud62). With that form the
// loop's NumPoints read ties the outer pointer's two best candidates, RemoveTime and NumPoints, and the pointer sits at
// +340 instead of +332 (35 bytes) (unr2, 2026-11-25).
extern void AddPS2SpriteTriangleWithVertexColors(const RwV3d *, const RwTexCoords *, const RwRGBA *, bool);

// Draw the two triangles for this segment and return the next point index.
static inline int32 RenderSkidmarkSegment(CActiveSkidmark *pSkidmark, int32 Point, int16 Brightness,
                                          int16 NextBrightness, RwRGBA *colors)
{
    int32 nextPoint = Point + 1;
    RwV3d positions[3];
    RwTexCoords texCoords[3];
    positions[0].x = pSkidmark->aPoints[Point].x + pSkidmark->SidesX[Point];
    positions[0].y = pSkidmark->aPoints[Point].y + pSkidmark->SidesY[Point];
    positions[0].z = pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[0].u = 0.0f;
    texCoords[0].v = Point * SKIDMARK_V_PER_POINT;
    colors[0].alpha = Brightness;

    positions[1].x = pSkidmark->aPoints[nextPoint].x + pSkidmark->SidesX[nextPoint];
    positions[1].y = pSkidmark->aPoints[nextPoint].y + pSkidmark->SidesY[nextPoint];
    positions[1].z = pSkidmark->aPoints[nextPoint].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[1].u = 0.0f;
    texCoords[1].v = nextPoint * SKIDMARK_V_PER_POINT;
    colors[1].alpha = NextBrightness;

    positions[2].x = pSkidmark->aPoints[Point].x - pSkidmark->SidesX[Point];
    positions[2].y = pSkidmark->aPoints[Point].y - pSkidmark->SidesY[Point];
    positions[2].z = pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[2].u = 1.0f;
    texCoords[2].v = Point * SKIDMARK_V_PER_POINT;
    colors[2].alpha = Brightness;
    AddPS2SpriteTriangleWithVertexColors(positions, texCoords, colors, false);

    positions[0].x = pSkidmark->aPoints[Point].x - pSkidmark->SidesX[Point];
    positions[0].y = pSkidmark->aPoints[Point].y - pSkidmark->SidesY[Point];
    positions[0].z = pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[0].u = 1.0f;
    texCoords[0].v = Point * SKIDMARK_V_PER_POINT;
    colors[0].alpha = Brightness;

    positions[1].x = pSkidmark->aPoints[nextPoint].x + pSkidmark->SidesX[nextPoint];
    positions[1].y = pSkidmark->aPoints[nextPoint].y + pSkidmark->SidesY[nextPoint];
    positions[1].z = pSkidmark->aPoints[nextPoint].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[1].u = 0.0f;
    texCoords[1].v = nextPoint * SKIDMARK_V_PER_POINT;
    colors[1].alpha = NextBrightness;

    positions[2].x = pSkidmark->aPoints[nextPoint].x - pSkidmark->SidesX[nextPoint];
    positions[2].y = pSkidmark->aPoints[nextPoint].y - pSkidmark->SidesY[nextPoint];
    positions[2].z = pSkidmark->aPoints[nextPoint].z + SKIDMARK_HEIGHT_ABOVE_GROUND;
    texCoords[2].u = 1.0f;
    texCoords[2].v = nextPoint * SKIDMARK_V_PER_POINT;
    colors[2].alpha = NextBrightness;
    AddPS2SpriteTriangleWithVertexColors(positions, texCoords, colors, false);
    return Point + 1;
}

void CSkidmarks::Render()
{
    InitPS2SpriteBuffer();
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpSkidTex));

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if (pSkidmark->Status != CActiveSkidmark::EMPTY && pSkidmark->NumPoints >= 1)
        {
            // The PS2 stores separate colour constants for each surface type (0x002D0278).
            RwRGBA skidColor = {0, 0, 0, 255};

            switch (pSkidmark->Type)
            {
            case SKIDMARKTYPE_BLOODY:
            {
                RwRGBA bloodColor = {32, 0, 0, 255};
                skidColor = bloodColor;
                break;
            }
            case SKIDMARKTYPE_MUDDY:
            {
                RwRGBA mudColor = {45, 31, 4, 255};
                skidColor = mudColor;
                break;
            }
            case SKIDMARKTYPE_SANDY:
            {
                RwRGBA sandColor = {69, 69, 61, 255};
                skidColor = sandColor;
                break;
            }
            case SKIDMARKTYPE_DEFAULT:
            {
                RwRGBA defaultColor = {0, 0, 0, 255};
                skidColor = defaultColor;
                break;
            }
            }

            float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
            dayNightLightingMult = dayNightLightingMult * 0.6f + 0.4f;

            float colMult = dayNightLightingMult;

            skidColor.red = colMult * skidColor.red;
            skidColor.green = colMult * skidColor.green;
            skidColor.blue = colMult * skidColor.blue;

            RwRGBA colors[3];
            colors[0] = colors[1] = colors[2] = skidColor;

            int16 OverAllI;

            if (pSkidmark->Status == CActiveSkidmark::ACTIVE ||
                CTimer::GetTimeInMilliseconds() < pSkidmark->FadeOutTime)
            {
                OverAllI = 255;
            }
            else
            {
                OverAllI = 255 * (pSkidmark->RemoveTime - CTimer::GetTimeInMilliseconds()) /
                           (pSkidmark->RemoveTime - aSkidmarks[C].FadeOutTime);
            }

            const int32 numPoints = pSkidmark->NumPoints;

            for (int32 Point = 0; Point < numPoints;)
            {
                int16 Brightness = 128;
                int16 NextBrightness = 128;
                if (Point == 0)
                    Brightness = 0;
                if (Point == numPoints - 1 && pSkidmark->Status == CActiveSkidmark::INACTIVE)
                    NextBrightness = 0;

                Brightness = (Brightness * OverAllI) >> 8;
                NextBrightness = (NextBrightness * OverAllI) >> 8;

                Point = RenderSkidmarkSegment(pSkidmark, Point, Brightness, NextBrightness, colors);
            }
        }
    }

    FlushPS2SpriteBuffer();
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, bool *pMuddy,
                             bool *pBloody, float Width)
{
    eSkidmarkType type = SKIDMARKTYPE_DEFAULT;

    if (*pBloody)
        type = SKIDMARKTYPE_BLOODY;
    else if (*pMuddy)
        type = SKIDMARKTYPE_MUDDY;

    RegisterOne(ID, Coors, CarFrontX, CarFrontY, type, pBloody, Width);
}

// The PS2 inlines the main and mirror frustum checks when recycling a skidmark (0x002D0DD0).
#pragma inline_depth(4)

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type,
                             bool *pBloody, float Width)
{
    int32 C;

    // both searches are whiles with the test in their condition, not Android's fors with a break: the original's line
    // table has each loop's exit at its keyword's column and the second's C++ on a line of its own (706:5), and its
    // bound is a 16-character name, not 32 (columns 704:11 to :30 and 714:24 to :48)
    C = 0;
    while (C < NUM_SKIDMARKS && !(aSkidmarks[C].Status == CActiveSkidmark::ACTIVE && aSkidmarks[C].ID == ID))
        C++;

    if (C < NUM_SKIDMARKS)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if ((pSkidmark->Type == SKIDMARKTYPE_BLOODY) != *pBloody)
        {
            pSkidmark->Status = CActiveSkidmark::INACTIVE;
            pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
            pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
        }
        else
        {
            pSkidmark->bUpdatedThisFrame = true;

            if (CTimer::GetTimeInMilliseconds() - pSkidmark->LastPointStoredTime > SKIDMARK_POINT_INTERVAL)
            {
                pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();

                if (pSkidmark->NumPoints < NUM_SKIDMARK_POINTS - 1)
                {
                    pSkidmark->NumPoints++;
                    pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;

                    float SideX = pSkidmark->aPoints[pSkidmark->NumPoints].y -
                                  pSkidmark->aPoints[pSkidmark->NumPoints - 1].y;
                    float SideY = -pSkidmark->aPoints[pSkidmark->NumPoints].x +
                                  pSkidmark->aPoints[pSkidmark->NumPoints - 1].x;

                    float Length = CMaths::Sqrt(SideX * SideX + SideY * SideY);

                    // the 1.0f arm first: the original's divides are six lines below each if (636, 642), and the PC
                    // code's test ah, 41h; jp is <= (libGTASA's ble would be !(Length > 0.0f), a je here)
                    if (Length <= 0.0f)
                    {
                        SideX = 1.0f;
                    }
                    else
                    {
                        SideX /= Length;
                        SideY /= Length;
                    }

                    Length = CMaths::Sqrt(CarFrontX * CarFrontX + CarFrontY * CarFrontY);

                    if (Length <= 0.0f)
                    {
                        CarFrontX = 1.0f;
                    }
                    else
                    {
                        CarFrontX /= Length;
                        CarFrontY /= Length;
                    }

                    float Dot = CMaths::Abs(SideX * CarFrontX + SideY * CarFrontY);
                    SideX *= (1.0f + Dot);
                    SideY *= (1.0f + Dot);

                    SideX *= Width;
                    SideY *= Width;

                    pSkidmark->SidesX[pSkidmark->NumPoints] = 0.5f * SideX;
                    pSkidmark->SidesY[pSkidmark->NumPoints] = 0.5f * SideY;

                    if (pSkidmark->NumPoints == 1)
                    {
                        pSkidmark->SidesX[0] = pSkidmark->SidesX[1];
                        pSkidmark->SidesY[0] = pSkidmark->SidesY[1];
                    }

                    if (pSkidmark->NumPoints > SKIDMARK_BLOODY_POINTS)
                        *pBloody = false;
                }
                else
                {
                    pSkidmark->Status = CActiveSkidmark::INACTIVE;
                    pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                    *pBloody = false;
                }
            }
            else
            {
                pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;
            }
        }
    }
    else
    {
        int32 C = 0;

        while (C < NUM_SKIDMARKS && aSkidmarks[C].Status != CActiveSkidmark::EMPTY)
        {
            C++;
        }

        if (C >= NUM_SKIDMARKS)
        {
            Int32 Test, BestTest = -1;
            UInt32 BestTime = 0xFFFFFFFF;

            for (Test = 0; Test < NUM_SKIDMARKS; Test++)
            {
                if (!aSkidmarks[Test].bUpdatedThisFrame)
                {
                    if (aSkidmarks[Test].LastPointStoredTime < BestTime)
                    {
                        CVector Center =
                            (aSkidmarks[Test].aPoints[0] + aSkidmarks[Test].aPoints[aSkidmarks[Test].NumPoints]) * 0.5f;
                        float Radius = (aSkidmarks[Test].aPoints[0] - Center).Magnitude();

                        if (!TheCamera.IsSphereVisible(Center, Radius))
                        {
                            BestTime = aSkidmarks[Test].LastPointStoredTime;
                            BestTest = Test;
                        }
                    }
                }
            }

            if (BestTest >= 0)
                C = BestTest;
        }

        if (C < NUM_SKIDMARKS)
        {
            CActiveSkidmark *pSkidmark = &aSkidmarks[C];

            pSkidmark->Status = CActiveSkidmark::ACTIVE;
            pSkidmark->ID = ID;
            pSkidmark->aPoints[0] = Coors;
            pSkidmark->SidesX[0] = 0.0f;
            pSkidmark->SidesY[0] = 0.0f;
            pSkidmark->bUpdatedThisFrame = true;
            pSkidmark->NumPoints = 0;
            pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds() - 1000;

            if (*pBloody)
                pSkidmark->Type = SKIDMARKTYPE_BLOODY;
            else
                pSkidmark->Type = Type;
        }
        else
        {
            *pBloody = false;
        }
    }
}
