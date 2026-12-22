#include "Shadows.h"

#include <rwcore.h>

#include "CutsceneShadow.h"
#include "Sprite.h"
#include "pointlights.h"
#include "specialfx.h"
#include "weather.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Fire.h"
#include "../Core/Physical.h"
#include "../Core/PtrList.h"
// the collision headers after PtrList.h, ahead of TimeCycle.h: the original's copies of ColTriangle.h's GetNormalX and
// GetNormalY (706c30, 706c50) come between RealTimeShadow.h's (706c10, 706c20) and TimeCycle.h's (706c70, 706c80), in
// place; parsed earlier, they wait on the precompiled DecompressNormalFloat to the end of the unit
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Core/player.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
#include "../Core/ModelIds.h"

// Android's (its Shadows.cpp:31; libGTASA's DWARF has it): nothing on PC reads it, the first of this file's .data (8d5220)
UInt32 Colours[8] = {0xffffffff, 0xff0000ff, 0x00ff00ff, 0x0000ffff, 0xffff00ff, 0xff00ffff, 0x00ffffff, 0x000000ff};

// defined last to first of the original's .bss (c403d8-c40418): the precompiled header lays out the last defined first
Int32 RenderBuffer::VerticesToBeStored;
Int32 RenderBuffer::IndicesToBeStored;
RwTexture *gpPostShadowTex;
RwTexture *gpCrackedGlassTex;
RwTexture *gpHandManTex;
RwTexture *gpBloodPoolTex;
RwTexture *gpShadowHeadLightsTex2;
RwTexture *gpShadowHeadLightsTex;
RwTexture *gpShadowExplosionTex;
RwTexture *gpShadowBaronTex;
RwTexture *gpShadowBikeTex;
RwTexture *gpShadowHeliTex;
RwTexture *gpShadowPedTex;
RwTexture *gpShadowCarTex;
UInt16 CShadows::ShadowsStoredToBeRendered;
CPolyBunch *CShadows::pEmptyBunchList;

CStoredShadow CShadows::asShadowsStored[MAX_STORED_SHADOWS];
CPolyBunch CShadows::aPolyBunches[MAX_POLYBUNCHES];
CStaticShadow CShadows::aStaticShadows[MAX_STATIC_SHADOWS];
CPermanentShadow CShadows::aPermanentShadows[MAX_PERMANENT_SHADOWS];

// Android's static (its Shadows.cpp:53), defined last, so the precompiled header puts it first: c403a8, ahead of
// pEmptyBunchList
static RwImVertexIndex ShadowIndexList[SHADOW_INDEX_LIST_SIZE];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Shadows.cpp has 79 of their 87 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: shadow intensities (128, two thirds of the strength), the render buffers' 6
// indices and 4 vertices a quad (and 3 indices a triangle of a fan), the four corners of a shadow's quad, a permanent
// shadow's fade over the last quarter of its duration, and the mission marker's 2048 ms pulse

void CShadows::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpShadowCarTex = RwTextureRead("shad_car", NULL);
    gpShadowPedTex = RwTextureRead("shad_ped", NULL);
    gpShadowHeliTex = RwTextureRead("shad_heli", NULL);
    gpShadowBikeTex = RwTextureRead("shad_bike", NULL);
    gpShadowBaronTex = RwTextureRead("shad_rcbaron", NULL);
    gpShadowExplosionTex = RwTextureRead("shad_exp", NULL);
    gpShadowHeadLightsTex = RwTextureRead("headlight", NULL);
    gpShadowHeadLightsTex2 = RwTextureRead("headlight1", NULL);
    gpBloodPoolTex = RwTextureRead("bloodpool_64", NULL);
    gpHandManTex = RwTextureRead("handman", NULL);
    gpCrackedGlassTex = RwTextureRead("wincrack_32", NULL);
    gpPostShadowTex = RwTextureRead("lamp_shad_64", NULL);

    CTxdStore::PopCurrentTxd();

    for (int32 C = 0; C < NUM_SHADOW_FAN_TRIANGLES; C++)
    {
        ShadowIndexList[C * 3] = 0;
        ShadowIndexList[C * 3 + 1] = C + 2;
        ShadowIndexList[C * 3 + 2] = C + 1;
    }

    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        aStaticShadows[C].ID = 0;
        aStaticShadows[C].pFirstBunch = NULL;
    }

    pEmptyBunchList = &aPolyBunches[0];
    for (int32 C = 0; C < MAX_POLYBUNCHES - 1; C++)
        aPolyBunches[C].pNext = &aPolyBunches[C + 1];
    aPolyBunches[MAX_POLYBUNCHES - 1].pNext = NULL;

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

void CShadows::Shutdown()
{
    RwTextureDestroy(gpShadowCarTex);
    RwTextureDestroy(gpShadowPedTex);
    RwTextureDestroy(gpShadowHeliTex);
    RwTextureDestroy(gpShadowBikeTex);
    RwTextureDestroy(gpShadowBaronTex);
    RwTextureDestroy(gpShadowExplosionTex);
    RwTextureDestroy(gpShadowHeadLightsTex);
    RwTextureDestroy(gpShadowHeadLightsTex2);
    RwTextureDestroy(gpBloodPoolTex);
    RwTextureDestroy(gpHandManTex);
    RwTextureDestroy(gpCrackedGlassTex);
    RwTextureDestroy(gpPostShadowTex);
}

void CShadows::AddPermanentShadow(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                  float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                  float ShadowDepth, UInt32 Duration, float TextureScale)
{
    // the PS2 tests the count first (113580)
    int32 C = 0;
    while (C < MAX_PERMANENT_SHADOWS && aPermanentShadows[C].Type != SHAD_TYPE_NONE)
        C++;

    if (C >= MAX_PERMANENT_SHADOWS)
    {
        UInt32 TimeOldestFootStep = 0xffffffff;
        for (Int32 TestC = 0; TestC < MAX_PERMANENT_SHADOWS; TestC++)
        {
            if (aPermanentShadows[TestC].ForwardX * aPermanentShadows[TestC].ForwardX +
                        aPermanentShadows[TestC].ForwardY * aPermanentShadows[TestC].ForwardY <
                    0.25f &&
                aPermanentShadows[TestC].SideX * aPermanentShadows[TestC].SideX +
                        aPermanentShadows[TestC].SideY * aPermanentShadows[TestC].SideY <
                    0.25f &&
                aPermanentShadows[TestC].StartTime < TimeOldestFootStep)
            {
                C = TestC;
                TimeOldestFootStep = aPermanentShadows[TestC].StartTime;
            }
        }
    }

    if (C < MAX_PERMANENT_SHADOWS)
    {
        aPermanentShadows[C].Type = Type;
        aPermanentShadows[C].pTex = pTexture;
        aPermanentShadows[C].Coors = *pCoors;
        aPermanentShadows[C].ForwardX = ForwardX;
        aPermanentShadows[C].ForwardY = ForwardY;
        aPermanentShadows[C].SideX = SideX;
        aPermanentShadows[C].SideY = SideY;
        aPermanentShadows[C].Brightness = Brightness;
        aPermanentShadows[C].Red = Red;
        aPermanentShadows[C].Green = Green;
        aPermanentShadows[C].Blue = Blue;
        aPermanentShadows[C].ShadowDepth = ShadowDepth;
        aPermanentShadows[C].Duration = Duration;
        aPermanentShadows[C].TextureScale = TextureScale;
        aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
    }
}

bool CShadows::StoreStaticShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                 float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green,
                                 UInt8 Blue, float ShadowDepth, float TextureScale, float MaxDist, bool bFromTree,
                                 float Margin)
{
    Int16 ShadowNum;
    float DistSqr, Dist, ShadowStrength;

    DistSqr = (pCoors->x - TheCamera.GetPosition().x) * (pCoors->x - TheCamera.GetPosition().x) +
              (pCoors->y - TheCamera.GetPosition().y) * (pCoors->y - TheCamera.GetPosition().y);

    // the distance first on the PS2 (0x1138AC: c.lt.s $f1, $f0)
    if (DistSqr < MaxDist * MaxDist || MaxDist == 0.0f)
    {
        if (MaxDist != 0.0f)
        {
            Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < MaxDist * 0.75f))
            {
                ShadowStrength = (1.0f - (Dist - MaxDist * 0.75f) * (4.0f / MaxDist));
                Brightness *= ShadowStrength;
                Red *= ShadowStrength;
                Green *= ShadowStrength;
                Blue *= ShadowStrength;
            }
        }

        ShadowNum = 0;
        while (ShadowNum < MAX_STATIC_SHADOWS &&
               (ID != aStaticShadows[ShadowNum].ID || aStaticShadows[ShadowNum].pFirstBunch == NULL))
        {
            ShadowNum++;
        }

        if (ShadowNum < MAX_STATIC_SHADOWS)
        {
            if ((CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < Margin &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < Margin) ||
                (CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < 0.05f &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < 0.05f &&
                 CMaths::Abs(pCoors->z - aStaticShadows[ShadowNum].Coors.z) < 2.0f &&
                 ForwardX == aStaticShadows[ShadowNum].ForwardX && ForwardY == aStaticShadows[ShadowNum].ForwardY &&
                 SideX == aStaticShadows[ShadowNum].SideX && SideY == aStaticShadows[ShadowNum].SideY))
            {
                aStaticShadows[ShadowNum].UpdatedThisFrame = true;
                aStaticShadows[ShadowNum].Type = Type;
                aStaticShadows[ShadowNum].pTex = pTexture;
                aStaticShadows[ShadowNum].Brightness = Brightness;
                aStaticShadows[ShadowNum].Red = Red;
                aStaticShadows[ShadowNum].Green = Green;
                aStaticShadows[ShadowNum].Blue = Blue;
                aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
                aStaticShadows[ShadowNum].TextureScale = TextureScale;
                aStaticShadows[ShadowNum].bFromTree = bFromTree;
                aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
                return true;
            }
            aStaticShadows[ShadowNum].Free();
        }
        else
        {
            ShadowNum = 0;
            while (ShadowNum < MAX_STATIC_SHADOWS && aStaticShadows[ShadowNum].pFirstBunch)
            {
                ShadowNum++;
            }
            if (ShadowNum == MAX_STATIC_SHADOWS)
                return true;
        }

        {
            aStaticShadows[ShadowNum].ID = ID;
            aStaticShadows[ShadowNum].Type = Type;
            aStaticShadows[ShadowNum].pTex = pTexture;
            aStaticShadows[ShadowNum].Brightness = Brightness;
            aStaticShadows[ShadowNum].Red = Red;
            aStaticShadows[ShadowNum].Green = Green;
            aStaticShadows[ShadowNum].Blue = Blue;
            aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
            aStaticShadows[ShadowNum].TextureScale = TextureScale;
            aStaticShadows[ShadowNum].Coors = *pCoors;
            aStaticShadows[ShadowNum].ForwardX = ForwardX;
            aStaticShadows[ShadowNum].ForwardY = ForwardY;
            aStaticShadows[ShadowNum].SideX = SideX;
            aStaticShadows[ShadowNum].SideY = SideY;
            aStaticShadows[ShadowNum].UpdatedThisFrame = true;
            aStaticShadows[ShadowNum].bFromTree = bFromTree;
            aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
            GeneratePolysForStaticShadow(ShadowNum);
            if (aStaticShadows[ShadowNum].pFirstBunch == NULL)
                return false;
        }
    }
    return true;
}

void CShadows::StoreShadowToBeRendered(UInt8 Type, CVector *pCoors, float ForwardX, float ForwardY, float SideX,
                                       float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue)
{
    switch (Type)
    {
    case 0:
        return;
    case SHADOWTEX_CAR:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_PED:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_EXPLOSION:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_HELI:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowHeliTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_HEADLIGHTS:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowHeadLightsTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_BLOODPOOL:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpBloodPoolTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    }
}

// libGTASA's braced form: its DWARF puts pStoredShadow in a block (564), and its declaration's row (564:35) and the
// count's (582:28) are one tab deeper, as an r15c splice of this form into Android's file gives them. The body starts
// two lines after the test (562), so no `return;` line sits between. The test's column (562:5) is an `if(` spelling
void CShadows::StoreShadowToBeRendered(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                       float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                       float ShadowDepth, bool OnWater, float TextureScale,
                                       CCutsceneShadow *pRealTimeShadow, bool bIsPlayer)
{
    if (ShadowsStoredToBeRendered < MAX_STORED_SHADOWS)
    {
        CStoredShadow *pStoredShadow = &asShadowsStored[ShadowsStoredToBeRendered];
        pStoredShadow->Type = Type;
        pStoredShadow->pTex = pTexture;
        pStoredShadow->Coors = *pCoors;
        pStoredShadow->ForwardX = ForwardX;
        pStoredShadow->ForwardY = ForwardY;
        pStoredShadow->SideX = SideX;
        pStoredShadow->SideY = SideY;
        pStoredShadow->Brightness = Brightness;
        pStoredShadow->Red = Red;
        pStoredShadow->Green = Green;
        pStoredShadow->Blue = Blue;
        pStoredShadow->ShadowDepth = ShadowDepth;
        pStoredShadow->OnWater = OnWater;  // before bIsPlayer on the PS2 (0x1141D0)
        pStoredShadow->bIsPlayer = bIsPlayer;
        pStoredShadow->TextureScale = TextureScale;
        pStoredShadow->pRealTimeShadow = pRealTimeShadow;
        ShadowsStoredToBeRendered++;
    }
}

// AreStencilShadowsEnabled (70f9b0, filed under Sprite.cpp): true when the effects quality is at least 1 and the
// camera's raster has 32 bits or more. Its name is invented
#include "StencilShadows.h"

// PC starts with AreStencilShadowsEnabled, which the PS2 doesn't (1142a0); it has no realtime shadows for cars, fades the
// shadow its own way and has a model -2 that Android doesn't. The model indices' names aren't in the headers. It only matches with StoreStaticShadow's body
// earlier in the file
// Also tried (nr2): both parentheses searches (call arguments and product terms too) and 1-3 levels of
// parentheses at each site.
void CShadows::StoreShadowForVehicle(CVehicle *pVehicle, VEH_SHD_TYPE VehicleShadowType)
{
    RwTexture *pShadowTexture = gpShadowCarTex;

    if (CTimeCycle::GetShadowStrength())
    {
        float ShadowDepth = VEHICLE_SHADOW_DEPTH;
        CVector ShadowPos = pVehicle->GetPosition();
        CVector CamPos = TheCamera.GetPosition();

        float DistSqr =
            (ShadowPos.x - CamPos.x) * (ShadowPos.x - CamPos.x) + (ShadowPos.y - CamPos.y) * (ShadowPos.y - CamPos.y);
        if (CCutsceneMgr::IsCutsceneRunning())
            DistSqr /= TheCamera.LODDistMultiplier * TheCamera.LODDistMultiplier * 4.0f;

        float fMAX_SHADOW_DISTANCE;
        bool bDrawShadow = false;
        switch (VehicleShadowType)
        {
        case VEHICLE_SHADOW_PLANE:
        case VEHICLE_SHADOW_RCBARON:
            if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
            break;
        case VEHICLE_SHADOW_HUGEPLANE:
            if (DistSqr < VEHICLE_SHADOW_HUGEPLANE_DIST * VEHICLE_SHADOW_HUGEPLANE_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_HUGEPLANE_DIST;
            break;
        case VEHICLE_SHADOW_HELI:
            if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
            break;
        default:
            if (DistSqr < VEHICLE_SHADOW_DIST * VEHICLE_SHADOW_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_DIST;
            break;
        }

        if (bDrawShadow)
        {
            const float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength;
            if (Dist < fMAX_SHADOW_DISTANCE * 0.75f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() *
                                 (1.0f - (Dist - fMAX_SHADOW_DISTANCE * 0.75f) / (fMAX_SHADOW_DISTANCE * 0.25f));

            const uint32 ModelIndex = pVehicle->GetModelIndex();
            CColModel *pColModel = &pVehicle->GetColModel();
            float ShadowLength = pColModel->GetBoundBoxMax().y - pColModel->GetBoundBoxMin().y;
            float ShadowWidth = pColModel->GetBoundBoxMax().x - pColModel->GetBoundBoxMin().x;
            float DisplaceScale = 1.0f;

            // the PS2 compares from the copbike up to the vortex (11453c), so the cases come in the reverse of that
            switch (ModelIndex)
            {
            case MODEL_VORTEX:
                return;
            case (UInt32)-2:
                ShadowLength *= 0.9f;
                ShadowWidth *= 0.4f;
                break;
            case MODEL_RCGOBLIN:
            case MODEL_RCRAIDER:
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.0f;
                DisplaceScale = 0.2f;
                break;
            case MODEL_MAVERICK:
            case MODEL_SPARROW:
            case MODEL_SEASPAR:
            case MODEL_HUNTER:
            case MODEL_POLMAV:
            case MODEL_LEVIATHN:
                ShadowWidth *= 3.0f;
                ShadowLength *= 1.4f;
                DisplaceScale *= 0.5f;  // a product on the PS2 (114684)
                break;
            case MODEL_PIZZABOY:
            case MODEL_PCJ600:
            case MODEL_FAGGIO:
            case MODEL_FCR900:
            case MODEL_NRG500:
            case MODEL_BMX:
            case MODEL_BIKE:
            case MODEL_MTBIKE:
                ShadowLength *= 1.2f;
                DisplaceScale = 0.05f;
                break;
            case MODEL_SANCHEZ:
            case MODEL_FREEWAY:
            case MODEL_COPBIKE:
                ShadowLength *= 1.5f;
                DisplaceScale = 0.03f;
                break;
            }

            float Displace = (ShadowLength * 0.5f - pColModel->GetBoundBoxMax().y) * DisplaceScale;
            ShadowPos.x -= pVehicle->GetMatrix().GetForward().x * Displace;
            ShadowPos.y -= pVehicle->GetMatrix().GetForward().y * Displace;

            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
            {
                const float _1_8_rad = 16.0f / PI;
                CBike *pBike = (CBike *)pVehicle;
                float scale = 1.0f;
                scale += CMaths::Abs(pBike->RideAnimData.m_fLeanAngle) * _1_8_rad;
                // a bike left lying on its side: its shadow stretches with the tilt
                if (pVehicle->GetStatus() == STATUS_ABANDONED)
                {
                    float fZet = CMaths::Abs(pVehicle->GetMatrix().GetRight().z);
                    if (fZet > 0.6f)
                        scale = scale + fZet * 4.0f;
                }
                ShadowWidth *= scale;
                pShadowTexture = gpShadowBikeTex;
                break;
            }
            case VEHICLE_SHADOW_HELI:
                pShadowTexture = gpShadowHeliTex;
                if (pVehicle == FindPlayerVehicle())
                    ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                break;
            case VEHICLE_SHADOW_PLANE:
            case VEHICLE_SHADOW_HUGEPLANE:
                pShadowTexture = gpShadowBaronTex;
                ShadowStrength = CTimeCycle::GetShadowStrength();
                if (pVehicle == FindPlayerVehicle())
                    ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                break;
            case VEHICLE_SHADOW_RCBARON:
                pShadowTexture = gpShadowBaronTex;
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.2f;
                break;
            case VEHICLE_SHADOW_CAR:
                pShadowTexture = gpShadowCarTex;
                break;
            }

            CVector2D ParamL, ParamW;
            ParamL.x = pVehicle->GetMatrix().GetForward().x;
            ParamL.y = pVehicle->GetMatrix().GetForward().y;

            CVector worldUpVec(0.0f, 0.0f, 1.0f);
            CVector carRightVec = CrossProduct(pVehicle->GetMatrix().GetForward(), worldUpVec);

            ParamW.x = carRightVec.x;
            ParamW.y = carRightVec.y;

            float lengthParamW = CMaths::Sqrt(ParamW.x * ParamW.x + ParamW.y * ParamW.y);
            if (lengthParamW < 0.5f)
            {
                ParamW.x = ParamW.x / lengthParamW * 0.5f;
                ParamW.y = ParamW.y / lengthParamW * 0.5f;
            }
            if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            {
                ParamW.x = -ParamW.x;
                ParamW.y = -ParamW.y;
            }

            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.6f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            case VEHICLE_SHADOW_HELI:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.57f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                if (CMaths::Abs(pVehicle->GetMatrix().GetForward().z) > 0.57f)
                {
                    ParamL.x = pVehicle->GetMatrix().GetUp().x;
                    ParamL.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            default:
                break;
            }

            bool bIsPlayerVehicle = false;
            if (pVehicle->m_nVehicleFlags.bIsRCVehicle)
                bIsPlayerVehicle = true;
            else
                bIsPlayerVehicle = (pVehicle == FindPlayerVehicle());

            if (pVehicle->m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep() > 0.1f || bIsPlayerVehicle)
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f),
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
                else
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            -ParamW.x * (ShadowWidth * 0.5f), -ParamW.y * (ShadowWidth * 0.5f),
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
            }
            else
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f), ShadowStrength,
                                      ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f, false, 0.1f);
                }
                else
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      -ParamW.x * (ShadowWidth * 0.5f), -ParamW.y * (ShadowWidth * 0.5f),
                                      ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f,
                                      false, 0.1f);
                }
            }
        }
    }
}

// PC's isn't Android's: it fades by distance itself, skips the camera test from the top-down cameras and in cutscenes,
// and a moving car or the player's gets its light stored to be rendered rather than as a static shadow
void CShadows::StoreCarLightShadow(CVehicle *pCar, s_native ID, RwTexture *pTexture, CVector *pShadowPos, float ForwardX,
                                   float ForwardY, float SideX, float SideY, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float Radius)
{
    CVector CamPos = TheCamera.GetPosition();
    float DistSqr = (pShadowPos->x - CamPos.x) * (pShadowPos->x - CamPos.x) +
                    (pShadowPos->y - CamPos.y) * (pShadowPos->y - CamPos.y);
    bool bRenderAlways;
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED || CCutsceneMgr::IsCutsceneRunning())
        bRenderAlways = true;
    else
        bRenderAlways = false;

    if (DistSqr < CAR_LIGHT_SHADOW_DIST * CAR_LIGHT_SHADOW_DIST || bRenderAlways)
    {
        if (bRenderAlways || (pShadowPos->x - TheCamera.GetPosition().x) * TheCamera.CamFrontXNorm +
                                   (pShadowPos->y - TheCamera.GetPosition().y) * TheCamera.CamFrontYNorm >
                               -Radius)
        {
            float Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < 27.0f * 0.75f) && !bRenderAlways)
            {
                float Strength = 1.0f - (Dist - 18.0f) / 9.0f;  // a division on the PS2 (114eb0)
                Red = Red * Strength;
                Green = Green * Strength;
                Blue = Blue * Strength;
            }

            if (pCar->m_vecMoveSpeed.Magnitude() * CTimer::GetTimeStep() > 0.4f || pCar == FindPlayerVehicle())
            {
                StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY, SideX, SideY,
                                        128, Red, Green, Blue, 6.0f, false, 1.0f, NULL,
                                        pCar == FindPlayerVehicle());
            }
            else
            {
                StoreStaticShadow((u_native)pCar + ID, SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY,
                                  SideX, SideY, 128, Red, Green, Blue, 6.0f, 1.0f, 0.0f, false, 0.4f);
            }
        }
    }
}

#pragma push
#pragma inline_depth(3)  // The PS2 inlines the camera frustum tests here.
// Invented name. The PS2 calls this from the ped shadow visibility check (0x1151E8).
void StoreVisiblePedShadow(CEntity *pPed, float ShadowDisplacementX, float ShadowDisplacementY,
                           float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
    const float maxShadowDistance = 13.0f;
    CVector ShadowPos;
    ((CPed *)pPed)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);
    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < (maxShadowDistance * maxShadowDistance))
    {
        CEntity *pPlayer = FindPlayerPed();
        bool bIsPlayer = pPlayer == pPed;
        // the original compares again here rather than testing bIsPlayer
        if (pPed == pPlayer || TheCamera.IsSphereVisible(pPed->GetPosition(), 2.0f))
        {
            float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength;
            if (Dist < maxShadowDistance * 0.5f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() *
                                 (1.0f - (Dist - maxShadowDistance * 0.5f) / (maxShadowDistance * 0.5f));

            ShadowPos.x += ShadowDisplacementX;
            ShadowPos.y += ShadowDisplacementY;

            CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &ShadowPos, ShadowFrontX, ShadowFrontY,
                                             ShadowSideX, ShadowSideY, ShadowStrength, ShadowStrength, ShadowStrength,
                                             ShadowStrength, 4.0f, false, 1.0f, NULL, bIsPlayer);
        }
    }
}

void CShadows::StoreShadowForPedObject(CEntity *pPed, float ShadowDisplacementX, float ShadowDisplacementY,
                                       float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
    CPed *ped = static_cast<CPed *>(pPed);
    // The PS2 keeps shadows for vehicle occupants who are leaving or being dragged out (0x1151AC).
    if (ped->GetIsVisible() &&
        (!ped->m_nPedFlags.bInVehicle || ped->GetPedState() == PED_DRAGGED_FROM_CAR ||
         ped->GetPedState() == PED_EXIT_CAR) &&
        CTimeCycle::GetShadowStrength())
    {
        StoreVisiblePedShadow(pPed, ShadowDisplacementX, ShadowDisplacementY, ShadowFrontX, ShadowFrontY, ShadowSideX,
                              ShadowSideY);
    }
}
#pragma pop

#pragma push
#pragma inline_depth(4)  // The PS2 inlines the nested position and clock accessors here.
void StoreCutsceneShadow(CEntity *entity, float displacementX, float displacementY, float frontX, float frontY,
                         float sideX, float sideY)
{
    CCutsceneShadow *shadow = ((CCutsceneObject *)entity)->GetCutsceneShadow();
    if (!shadow)
        return;
    if (!shadow->IsCreated())
        return;

    CVector shadowPos = entity->GetPosition();
    const float distSqr = (shadowPos.x - TheCamera.GetPosition().x) * (shadowPos.x - TheCamera.GetPosition().x) +
                          (shadowPos.y - TheCamera.GetPosition().y) * (shadowPos.y - TheCamera.GetPosition().y);
    const float maxDistance = 50.0f;
    if (distSqr < maxDistance * maxDistance &&
        (entity == FindPlayerPed() || TheCamera.IsSphereVisible(entity->GetPosition(), 2.0f)))
    {
        const float dist = CMaths::Sqrt(distSqr);
        Int16 strength;
        if (dist < maxDistance * 0.5f)
            strength = CTimeCycle::GetShadowStrength();
        else
            strength = CTimeCycle::GetShadowStrength() *
                       (1.0f - (dist - maxDistance * 0.5f) / (maxDistance * 0.5f));

        strength *= 0.8f;
        shadowPos.x += displacementX;
        shadowPos.y += displacementY;
        RwTexture *texture = shadow->GetShadowRwTexture();

        RwRGBA borderColor = {0, 0, 0, 0};
        shadow->DrawBorderAroundTexture(borderColor);
        shadowPos.x -= displacementX;
        shadowPos.y -= displacementY;

        const int hourMinutes = CClock::GetGameClockHours() * CLOCK_MINUTES_PER_HOUR;
        int wholeMinutes = CClock::GetGameClockMinutes();
        wholeMinutes += hourMinutes;
        const float baseMinutes = wholeMinutes;
        const float minutes = CClock::ms_nGameClockSeconds / 60.0f + baseMinutes;
        const float angle = 360.0f - RADTODEG(minutes * (2.0f * PI / (24.0f * 60.0f)));
        RwFrame *lightFrame = shadow->SetLightProperties(angle, -90.0f, true);
        CVector direction(RwFrameGetMatrix(lightFrame)->at);
        direction.Normalise();

        CShadows::CalcPedShadowValues(direction, &frontX, &frontY, &sideX, &sideY, &displacementX, &displacementY);
        shadowPos.x -= 2.5f * displacementX;
        shadowPos.y -= 2.5f * displacementY;

        CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, texture, &shadowPos, 1.5f * frontX, 1.5f * frontY, 1.5f * sideX,
                                         1.5f * sideY, strength, strength, strength, strength, 4.0f, false, 1.0f,
                                         shadow, false);
    }
}

void CShadows::StoreShadowForTree(CEntity *pTree)
{
}
#pragma pop

void CShadows::StoreShadowForPole(CEntity *pPole, float OffsetX, float OffsetY, float ShiftUp, float Length,
                                  float Width, UInt32 Number)
{
    if (CTimeCycle::GetPoleShadowStrength() == 0)
        return;

    {
        CVector ShadowPos;
        float DisplacementX, DisplacementY;
        Int32 ShadowStrength;

        if (pPole->HasFullTransform() && pPole->GetMatrix().GetUp().z < 0.5f)
            return;

        ShadowStrength = CTimeCycle::GetPoleShadowStrength() * (pPole->GetMatrix().GetUp().z - 0.5f) * 2.0f;

        ShadowPos = pPole->GetPosition();

        ShadowPos.x += pPole->GetMatrix().GetForward().x * OffsetY + pPole->GetMatrix().GetRight().x * OffsetX;
        ShadowPos.y += pPole->GetMatrix().GetForward().y * OffsetY + pPole->GetMatrix().GetRight().y * OffsetX;
        ShadowPos.z += ShiftUp;

        DisplacementX = (Length * 0.5f) * -CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].x;
        DisplacementY = (Length * 0.5f) * -CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].y;
        ShadowPos.x += DisplacementX;
        ShadowPos.y += DisplacementY;

        StoreStaticShadow((u_native)pPole + POLE_SHADOW_ID_OFFSET + Number, SHAD_TYPE_DARK, gpPostShadowTex, &ShadowPos,
                          DisplacementX, DisplacementY, CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue] * Width,
                          CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue] * Width,
                          (Int16)(2 * ShadowStrength / 3), 0, 0, 0, 9.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false,
                          0.0f);
    }
}

static inline void SetRenderModeForShadow(UInt8 ShadowType)
{
    switch (ShadowType)
    {
    case SHAD_TYPE_DARK:
    case SHAD_TYPE_OIL:
    case SHAD_TYPE_OIL_BURNING:
    case SHAD_TYPE_OIL_DONE_BURNING:
    case SHAD_TYPE_SCRIPT_OIL:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        break;
    case SHAD_TYPE_ADDITIVE:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        break;
    case SHAD_TYPE_MASKCOLOR:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCCOLOR);
        break;
    }
}

void CShadows::SetRenderModeForShadowType(UInt8 ShadowType)
{
    SetRenderModeForShadow(ShadowType);
}

// Name inferred from the PS2 sprite buffer routine at 0x003C4CB0.
extern void AddPS2SpriteTriangleWithVertexColors(const RwV3d *positions, const RwTexCoords *uv, const RwRGBA *colors,
                                                 bool translucent);

// One corner of a quad on the water
#define WATER_SHADOW_VERTEX(N, VX, VY) \
    { \
        const float vertexX = (float)(VX); \
        const float vertexY = (float)(VY); \
        U = 0.5f + 0.5f * DotProduct(CVector(vertexX, vertexY, 0.0f) - asShadowsStored[ShadowNum].Coors, CVector(asShadowsStored[ShadowNum].SideX, asShadowsStored[ShadowNum].SideY, 0.0f)) / SideSqr; \
        V = 0.5f - 0.5f * DotProduct(CVector(vertexX, vertexY, 0.0f) - asShadowsStored[ShadowNum].Coors, CVector(asShadowsStored[ShadowNum].ForwardX, asShadowsStored[ShadowNum].ForwardY, 0.0f)) / ForwardSqr; \
        positions[N].x = vertexX; \
        positions[N].y = vertexY; \
        positions[N].z = Z + 0.03f; \
        texCoords[N].u = U; \
        texCoords[N].v = V; \
    }

// PC has no skipDraw or useFullAlpha and takes no argument (Android's renderAdditive; Main.cpp's calls push nothing):
// every shadow is drawn and the list is always emptied.
// It adds a pass that draws each shadow stored OnWater onto the water's waves, in 2 by 2 quads; the PS2 sends both
// passes to its sprite buffer.
// Near miss (2026-12-15): 1277 of 1375 instructions in place. The main pass and water corners 0 and 3 match, and so do
// the triangle copies (each position copied next to its uv, as in CCoronas::RenderSunReflection). In corners 1 and 2
// the shadow's member addresses are worked out in another order (SideX before SideY), which reorders those two
// corners' loads; where nextX/nextY are declared, the locals' scope and the dot products' term order don't change it.
// The cause is one interference edge per corner (2026-12-22): nextY's `addiu`, issued mid-block by the first schedule,
// meets corner 1's &Coors.z, whose 27 neighbours keep it from simplifying in sweep 1. `tools/mwcc-regalloc.py
// RenderStoredShadows --drop-edge 674,50` gives corner 1 the game's registers. In the first schedule nextY's `addiu`
// (generated last but for the call's argument moves) issues at cycle 16, the first cycle with nothing earlier in the
// list ready, and corner 1's second dot product reads &Coors.z until cycle 56: only a dependence could hold it back.
// Passing `Y + 2` to the corner 2 call with nextY declared after it gives corner 1 exactly the game's code (125
// differ), but the game copies nextY's $s0 into $a1 there (0x117060), so nextY is computed in corner 1's block
// (2026-12-22). Corners 0 and 1 have the same neighbours but for nextY, which corner 2 has live throughout too.
// Corner 2 needs one edge fewer as well: `--drop-edge 674,50 --drop-edge 741,50` gives both corners exactly the game's
// registers (741 is corner 2's ShadowNum * 52, 25 neighbours where corner 1's has 24, so it waits for sweep 2; the
// game's corner 2 has &Coors.z alone in $v0). Any long-lived value's edge does it, since those all take saved
// registers, but all eight (s0-s7) are live in both blocks in the game too, so the game's graph differs in a
// temporary: the only one of corner 2's that can miss its ShadowNum * 52 is the 0.5f's `lui` (issued at cycle 9, the
// offset dies at 12). In corner 1 none can miss &Coors.z (cycles 6-56) without a dependence. Every same-text change
// to the macro tried (U and V's statement order, positions first, the dots into locals, named differences, `+=`,
// the products' order) moves corner 0 too (2026-12-22). Corner 1 alone with its vertexY converted first aligns as
// 104 differ but has fewer instructions in place (1272); the four corners as a 2 by 2 loop isn't unrolled (2026-12-22).
// Also ruled out: `nextY = Y + 2` inside the call's argument list, or declared after `Z = WaterZ` (both the same code,
// 239); `Y + 2` in corner 2's call and macro with nextY declared before corner 3 (corner 1 as the game's but for
// `addiu $a1, $s2, 2` in place of the copy, 1215 in place); nextX/nextY declared before any later corner, or written
// out at each use (1050-1277 in place, 358 written out everywhere) (2026-12-22).
// All 98 words that differ are in corners 1 and 2 (0x00116FB0-0x001172FF). With registers masked, the game's corner 1
// is corner 0's 118 instructions in the same order, only the stack offsets differing, with nextY's `addiu` where
// corner 0 has nextX's: the corners were written alike, as here. None of these change the declarations' effect (239
// unless noted): nextX/nextY as int, RwInt32 or non-const (UInt32 447; int16 or short sign-extend, 1381
// instructions); X and Y declared ahead of the loops in either order; Z, U and V declared at the loop's top, the
// outer loop's, the water block's or the function's, or as `U, V, Z` or Z apart; nextX/nextY (or nextY alone)
// declared at the water block's or the function's top and assigned where they are now (246-256); each corner in a
// block of its own with its own Z, U and V (331); the corner as an inline function (624) (2026-12-22)
void CShadows::RenderStoredShadows()
{
    CVector ShadowPos;
    CColPoint TestColPoint;
    UInt8 lightingMult;

    InitPS2SpriteBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
        asShadowsStored[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
    {
        if (asShadowsStored[ShadowNum].bRendered == false)
        {
            SetRenderModeForShadow(asShadowsStored[ShadowNum].Type);

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(asShadowsStored[ShadowNum].pTex));

            for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < ShadowsStoredToBeRendered; RenderShadowNum++)
            {
                if (asShadowsStored[ShadowNum].Type == asShadowsStored[RenderShadowNum].Type &&
                    asShadowsStored[ShadowNum].pTex == asShadowsStored[RenderShadowNum].pTex)
                {
                    float MaxDeltaX = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardX) +
                                      CMaths::Abs(asShadowsStored[RenderShadowNum].SideX);
                    float MaxDeltaY = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardY) +
                                      CMaths::Abs(asShadowsStored[RenderShadowNum].SideY);

                    ShadowPos = asShadowsStored[RenderShadowNum].Coors;

                    float XMin = ShadowPos.x - MaxDeltaX;
                    float XMax = ShadowPos.x + MaxDeltaX;
                    float YMin = ShadowPos.y - MaxDeltaY;
                    float YMax = ShadowPos.y + MaxDeltaY;

                    int32 nLeft = MAX((Int32)SECTOR_FROM_COORD(XMin), 0);
                    int32 nBottom = MAX((Int32)SECTOR_FROM_COORD(YMin), 0);
                    int32 nRight = MIN((Int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
                    int32 nTop = MIN((Int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

                    CWorld::AdvanceCurrentScanCode();

                    for (int32 LoopY = nBottom; LoopY <= nTop; LoopY++)
                    {
                        for (int32 LoopX = nLeft; LoopX <= nRight; LoopX++)
                        {
                            CSector &sector = CWorld::GetSector(LoopX, LoopY);
                            CStoredShadow *pShadow = &asShadowsStored[RenderShadowNum];
                            if (pShadow->pRealTimeShadow)
                            {
                                CastRealTimeShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                             &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                             pShadow->SideX, pShadow->SideY, pShadow->Brightness,
                                                             pShadow->Red, pShadow->Green, pShadow->Blue,
                                                             pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                             pShadow->pRealTimeShadow, &lightingMult);
                            }
                            else if (pShadow->bIsPlayer)
                            {
                                CastPlayerShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                           &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                           pShadow->SideX, pShadow->SideY, pShadow->Brightness,
                                                           pShadow->Red, pShadow->Green, pShadow->Blue,
                                                           pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                           &lightingMult, asShadowsStored[ShadowNum].Type);
                            }
                            else
                            {
                                CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                     &ShadowPos, pShadow->ForwardX, pShadow->ForwardY, pShadow->SideX,
                                                     pShadow->SideY, pShadow->Brightness, pShadow->Red,
                                                     pShadow->Green, pShadow->Blue, pShadow->ShadowDepth,
                                                     pShadow->TextureScale, NULL, &lightingMult,
                                                     asShadowsStored[ShadowNum].Type);
                            }
                        }
                    }
                    asShadowsStored[RenderShadowNum].bRendered = true;
                }
            }
            FlushPS2SpriteBuffer();
        }

        if (asShadowsStored[ShadowNum].OnWater)
        {
            float WaterZ, BigWaves, SmallWaves;
            if (CWaterLevel::GetWaterLevelNoWaves(ShadowPos.x, ShadowPos.y, ShadowPos.z, &WaterZ, &BigWaves,
                                                  &SmallWaves) &&
                WaterZ < asShadowsStored[ShadowNum].Coors.z)
            {
                float MaxDeltaX = CMaths::Abs(asShadowsStored[ShadowNum].ForwardX) +
                                  CMaths::Abs(asShadowsStored[ShadowNum].SideX);
                float MaxDeltaY = CMaths::Abs(asShadowsStored[ShadowNum].ForwardY) +
                                  CMaths::Abs(asShadowsStored[ShadowNum].SideY);

                Int32 MinX = (Int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.x - MaxDeltaX) / 2.0f) * 2;
                Int32 MinY = (Int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.y - MaxDeltaY) / 2.0f) * 2;
                Int32 MaxX = (Int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.x + MaxDeltaX) / 2.0f) * 2;
                Int32 MaxY = (Int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.y + MaxDeltaY) / 2.0f) * 2;

                float ForwardSqr = asShadowsStored[ShadowNum].ForwardX * asShadowsStored[ShadowNum].ForwardX +
                                   asShadowsStored[ShadowNum].ForwardY * asShadowsStored[ShadowNum].ForwardY;
                float SideSqr = asShadowsStored[ShadowNum].SideX * asShadowsStored[ShadowNum].SideX +
                                asShadowsStored[ShadowNum].SideY * asShadowsStored[ShadowNum].SideY;

                RwRGBA colors[3];
                colors[0].red = colors[1].red = colors[2].red = asShadowsStored[ShadowNum].Red;
                colors[0].green = colors[1].green = colors[2].green = asShadowsStored[ShadowNum].Green;
                colors[0].blue = colors[1].blue = colors[2].blue = asShadowsStored[ShadowNum].Blue;
                colors[0].alpha = colors[1].alpha = colors[2].alpha = asShadowsStored[ShadowNum].Brightness * 0.6f;

                for (Int32 X = MinX; X <= MaxX; X += 2)
                {
                    for (Int32 Y = MinY; Y <= MaxY; Y += 2)
                    {
                        RwV3d triangle[3];
                        RwTexCoords uv[3];
                        RwV3d positions[4];
                        RwTexCoords texCoords[4];

                        float Z, U, V;
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(0, X, Y);
                        const Int32 nextX = X + 2;
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(nextX, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(1, nextX, Y);
                        const Int32 nextY = Y + 2;
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, nextY, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(2, X, nextY);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(nextX, nextY, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(3, nextX, nextY);

                        triangle[0] = positions[0];
                        uv[0] = texCoords[0];
                        triangle[1] = positions[1];
                        uv[1] = texCoords[1];
                        triangle[2] = positions[2];
                        uv[2] = texCoords[2];
                        AddPS2SpriteTriangleWithVertexColors(triangle, uv, colors, true);

                        triangle[0] = positions[1];
                        uv[0] = texCoords[1];
                        triangle[1] = positions[3];
                        uv[1] = texCoords[3];
                        triangle[2] = positions[2];
                        uv[2] = texCoords[2];
                        AddPS2SpriteTriangleWithVertexColors(triangle, uv, colors, true);
                    }
                }
                FlushPS2SpriteBuffer();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

    ShadowsStoredToBeRendered = 0;
}

void CShadows::RenderStaticShadows()
{
    InitPS2SpriteBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
        aStaticShadows[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
    {
        if (!aStaticShadows[ShadowNum].pFirstBunch || aStaticShadows[ShadowNum].bRendered)
            continue;

        SetRenderModeForShadow(aStaticShadows[ShadowNum].Type);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(aStaticShadows[ShadowNum].pTex));

        for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < MAX_STATIC_SHADOWS; RenderShadowNum++)
        {
            CPolyBunch *pBunch = aStaticShadows[RenderShadowNum].pFirstBunch;
            if (!pBunch)
                continue;
            if (aStaticShadows[ShadowNum].Type != aStaticShadows[RenderShadowNum].Type)
                continue;
            if (aStaticShadows[ShadowNum].pTex == aStaticShadows[RenderShadowNum].pTex)
            {
                for (; pBunch; pBunch = pBunch->pNext)
                {
                    RwV3d positions[3];
                    RwTexCoords texCoords[3];
                    RwRGBA colors[3];
                    uint8 colR, colG, colB;
                    AffectColourWithLighting(aStaticShadows[RenderShadowNum].Type, aStaticShadows[RenderShadowNum].lightingMult,
                                             aStaticShadows[RenderShadowNum].Red, aStaticShadows[RenderShadowNum].Green,
                                             aStaticShadows[RenderShadowNum].Blue, &colR, &colG, &colB);
                    colors[0].red = colors[1].red = colors[2].red = colR;
                    colors[0].green = colors[1].green = colors[2].green = colG;
                    colors[0].blue = colors[1].blue = colors[2].blue = colB;
                    Int32 alpha = aStaticShadows[RenderShadowNum].Brightness * (1.0f - CWeather::Foggyness * 0.5f);

                    const int32 triangleCount = pBunch->NumPoints - 2;
                    for (int32 triangle = 0; triangle < triangleCount; triangle++)
                    {
                        const RwImVertexIndex *indices = &ShadowIndexList[triangle * 3];
                        const int32 first = indices[0];
                        const int32 second = indices[1];
                        const int32 third = indices[2];

                        positions[0] = pBunch->Coors[first];
                        texCoords[0].u = pBunch->nTextureX[first] * 0.005f;
                        texCoords[0].v = pBunch->nTextureY[first] * 0.005f;
                        colors[0].alpha = alpha;

                        positions[1] = pBunch->Coors[second];
                        texCoords[1].u = pBunch->nTextureX[second] * 0.005f;
                        texCoords[1].v = pBunch->nTextureY[second] * 0.005f;
                        colors[1].alpha = alpha;

                        positions[2] = pBunch->Coors[third];
                        texCoords[2].u = pBunch->nTextureX[third] * 0.005f;
                        texCoords[2].v = pBunch->nTextureY[third] * 0.005f;
                        colors[2].alpha = alpha;

                        AddPS2SpriteTriangleWithVertexColors(positions, texCoords, colors, true);
                    }
                }
                aStaticShadows[RenderShadowNum].bRendered = true;
            }
        }
        FlushPS2SpriteBuffer();
    }

    FlushPS2SpriteBuffer();
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

void CShadows::GeneratePolysForStaticShadow(Int16 ShadowNum)
{
    CVector ShadowPos;
    float MaxDeltaX, MaxDeltaY;
    // in the order the PS2 allocates them (0x117F84: nBottom in $s2, nTop in $s0)
    Int32 nLeft, nBottom, nRight, nTop, LoopX, LoopY;
    float XMin, XMax, YMin, YMax;

    MaxDeltaX = CMaths::Abs(aStaticShadows[ShadowNum].ForwardX) + CMaths::Abs(aStaticShadows[ShadowNum].SideX);
    MaxDeltaY = CMaths::Abs(aStaticShadows[ShadowNum].ForwardY) + CMaths::Abs(aStaticShadows[ShadowNum].SideY);

    ShadowPos = aStaticShadows[ShadowNum].Coors;

    XMin = ShadowPos.x - MaxDeltaX;
    XMax = ShadowPos.x + MaxDeltaX;
    YMin = ShadowPos.y - MaxDeltaY;
    YMax = ShadowPos.y + MaxDeltaY;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(XMin), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(YMin), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos,
                                 aStaticShadows[ShadowNum].ForwardX, aStaticShadows[ShadowNum].ForwardY,
                                 aStaticShadows[ShadowNum].SideX, aStaticShadows[ShadowNum].SideY, 0, 0, 0, 0,
                                 aStaticShadows[ShadowNum].ShadowDepth, aStaticShadows[ShadowNum].TextureScale,
                                 &aStaticShadows[ShadowNum].pFirstBunch, &aStaticShadows[ShadowNum].lightingMult, 0);
        }
    }
}

void CShadows::CastShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                    float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness,
                                    UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale,
                                    CPolyBunch **ppBunch, UInt8 *lightingMult, Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea() &&
                pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        // compared this way round on the PS2 (c.le.s, 118500)
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastPlayerShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                          CVector *pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                          Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth,
                                          float TextureScale, CPolyBunch **ppBunch, UInt8 *lightingMult,
                                          Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && pEntity->IsInCurrentArea() && pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastRealTimeShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                            CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                            float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                            float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                            CCutsceneShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea())
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pShadowPos->z > pEntity->GetPosition().z +
                                            CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z)
                    {
                        CastShadowEntityXYZ(pEntity, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red,
                                            Green, Blue, ShadowDepth, TextureScale, ppBunch, pRealTimeShadow,
                                            lightingMult);
                    }
                }
            }
        }
    }
}

// (last2, 2026-11-15) MATCHED, with ten redundant brackets that only set C2's late-temporary numbers (#2735: accepted
// as readable 2026-11-24; the plane-z loop's nest of four is single pairs since sch, 2026-11-26, see the loop;
// rank arithmetic of #2727, tvhook): ForwardTX's and SideTX's right-hand sides (+1 each to the function walk ahead of the
// plane read, so the plane's array pointer [tv+0] ranks above Tri*10's temp), the first product of the first two
// closing cuts' Distance (+1 each after it, so the edges' net shift stays 0 mod 4), four in the plane-z loop (52
// unroller temps each before the bunch loop, so C*12's temp passes pOurBunch's rank), and two in the second closing cut.
// That cut now stores x before y, as Android's does: the y-first order (orret) gave the same bytes with the members
// swapped, which only the relocations (masked by rank-drafts) show. wl12a's dead `pFromList[Point].z` read and bDebug
// local are no longer needed and are gone.
// (lev, 2026-11-21) Re-measured on main 2abe17a76: without the brackets round ForwardTX's, SideTX's and Points[0]'s
// right-hand sides (Android's text; libGTASA's columns for Points[0]) the function matches; either pair alone, or with
// any of the other six brackets also gone, still differs, so the four are gone and the other six stay tagged.
// (wl12a, 2026-11-15) 19 -> 2 masked instructions with two dead-read probes (since dropped, see above). The plane
// read's `movsx eax, [edx + eax + 4]` needs the array pointer ([tv3629+0], rank 4008h) ranked above Tri*10 (tv3632,
// 8c00h); the bunch copy's `lea ecx, [esi + ebx]` needs C*12's temp (tv8227, 08c0h) above pOurBunch ($477, 3ba0h).
// (num2, 2026-11-15) The triangle test is Android's `CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ())`
// now: the DWARF's Tri block declares only Tri and tri (no plane reference) and inlines CColTrianglePlane::GetNormalZ
// at its line 2674. It gives the same 19 masked instructions as nbix's plane reference did. line-diff pairs every line
// of the three edges and the closing cuts with Android's text at libGTASA's columns ('=' throughout), so no operand
// order or bracket in them has backing; the relative list x / list y shift the rank model below asks for is still
// without a backed source.
// (wl11, 2026-11-15) The tv shift is not enough. tvhook: each edge's loop pointers are strength-reduction temps
// (list x tv6203/6212, list y tv6193/6202, texture tv6186-6208; second edge tv6738-6765, third tv7283-7308), and
// (1 - Interp) is tv3705 (function VN). A list x sum turns round for a shift of 1 or 2 (mod 4) of its pair, but a
// whole-edge shift turns that edge's list y or texture sums too: one whole-right-hand-side bracket moves its edge's
// temps alike (+9 in its own edge, +3 or +11 in the others; +1 everywhere before the loops, +12 after them), and none
// of the 76 single brackets lowers the masked count (19). A rank model, checked against those logs,
// says the original needs, inside the first and third edges, the list x pair moved 1 or 2 past the list y pair (an
// extra strength-reduced temp between them), with the second edge's net shift 0 mod 4. No natural form found.
// (solo101, 2026-11-15) 41 -> 19 instructions (the frame's slots all the original's now): the world transform's x line
// reads pToList[C].x, not TempListX, as libGTASA's columns have it (3040: the first `*` 15 columns after the `=`, 12
// characters of operand, where 3041's y line has TempListX's), and as the original's asm does; TempListX's third
// reference was what put it a slot below EndTri and NumSect. Left: the four Point-first list x sums (708f23, 708fd8,
// 7094a5, 70955e) are C2's second commute of the sum, ranked by its two address temporaries (line 1391: the
// (1 - Interp) product over tv6203 at 103.fcb8 goes before Interp's over tv6212 at 103.3a20), so it's their numbers,
// not the text; the second edge's fxch pair, the plane's [edx + eax] and the bunch copy's lea are operand order too.
// (s24, 2026-11-13) S4 (macro vs CMaths::Min/Max) doesn't apply: the twelve CMaths::Min/Max calls are Android's and
// their code already matches; a sequence diff leaves only the slot pair, the plane's [eax + edx] and the world
// transform's fld st(1)/st(0) choice. Unchanged.
// (ch5, 2026-11-13) 1 to 32 dead locals at the top: none better than none (229 bytes at 1-5, 14 and 32; 2076 to 2570
// at 17-31), so it isn't the function's count of locals.
// (orret, 2026-11-12) 488 -> 229 bytes (28 -> 14 normalised instructions): the second of the three cut points that
// close an edge's loop (Points[] edges two and three) stores the list's y before its x, with the ++ on the x (meaning
// unchanged). y first at the other two, either order at all three, the list lines before the texture ones or the step
// on its own line are worse. Left: the slot pair (esp+48h/44h against 44h/40h), the [eax+edx] vs [edx+eax] order and
// the fld st(1)/st(0) choice in the world transform. Splitting `!pColData || ... == 0` into two returns, dropping
// returns, and gen.py's other generators (one greedy round from here) changed nothing else.
// Android's, but for the normal's compressed z, PointsOnToList zeroed before InOrOut, and Distance tested before InOrOut
// when closing each edge. 0x15 bytes short of the original (0x25 without the parentheses round Points[0]'s two sums), a
// local placed 4 bytes higher (esp+48h against 44h) from +4a8, and the x87 code that interpolates a cut point: in the
// first and third edges' cases the original works out the list's x as Point's term first (fld st(1) twice), where this
// and every texture line take Point - 1's first, and in the second edge it schedules one store pair earlier, with an
// fxch more; the loop paddings after them then differ. Writing the terms the other way round, either factor first, or
// the list lines before the texture ones changed nothing. With Android's InOrOut-first test in the third edge it comes
// out the original's size, but that block then sits after the loop instead of inside it.
// (nbix; num2 replaced the reference with Android's GetNormalZ read, same result) Reading the plane through a
// reference, as the triangle is, took it from 2084 bytes to 488 (the first and
// second edges' interpolation now match, and the size is the original's). Left: a local 4 bytes lower than the
// original's in several slots (TempListX at esp+40h against 4ch), the third edge's interpolation, the x line of the
// world transform (the original multiplies pToList[C].x read from memory, not TempListX), and two base/index orders:
// the plane's [Tri*10 + array] (original [array + Tri*10]) and the bunch loop's Coors[C] lea. Tried without effect:
// each loop's counter shared or block-scoped (one at a time and all), Tri/StartTri/EndTri at the top, a counter of its
// own for the sections loop, the plane as a pointer/const reference/pointer sum, GetNormal through the plane
// (2587 bytes), a NumIndices local for StartStoring (fixes the lea in its inlined test but 2084 bytes), TempListX and
// NormOffSet non-const or at the top, the bunch copy by component or written as pointer sums, valued-locals probes 1-5,
// and the parentheses search (its one keep, ((ShadowZXFormed - ShadowDepth)), is fewer bytes but more instructions)
void CShadows::CastShadowEntityXY(CEntity *pEntity, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                  float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red,
                                  UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                  UInt8 *lightingMult, Int32 ShadowType)
{
    static CVector List[2][SHADOW_CLIP_MAX_POINTS];
    static CVector Texture[2][SHADOW_CLIP_MAX_POINTS];
    static CVector Points[4];
    CVector *pToList, *pFromList, *pToTexture, *pFromTexture;
    RwRGBA colors[3];
    CVector Vtx1, Vtx2, Vtx3;
    Int32 i, PointsOnToList, PointsOnFromList;
    float DeltaX, DeltaY, Distance, OldDistance, Interp;
    Int16 InOrOut, FromList, ToList;
    // InOrOut's values: the DWARF's anonymous enum, declared in this function (Shadows.cpp:2579)
    enum
    {
        INOROUT_FIRST,  // the polygon's first point
        INOROUT_IN,
        INOROUT_OUT,
    };

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();
    if (!pColData || pColData->m_nNoOfTriangles == 0)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    const float ForwardTX = ForwardX * pEntity->GetMatrix().GetRight().x + ForwardY * pEntity->GetMatrix().GetRight().y;
    const float ForwardTY =
        ForwardX * pEntity->GetMatrix().GetForward().x + ForwardY * pEntity->GetMatrix().GetForward().y;
    const float SideTX = SideX * pEntity->GetMatrix().GetRight().x + SideY * pEntity->GetMatrix().GetRight().y;
    const float SideTY = SideX * pEntity->GetMatrix().GetForward().x + SideY * pEntity->GetMatrix().GetForward().y;
    const float BaseX = pShadowPos->x - pEntity->GetPosition().x;
    const float BaseY = pShadowPos->y - pEntity->GetPosition().y;
    const float BaseTX = BaseX * pEntity->GetMatrix().GetRight().x + BaseY * pEntity->GetMatrix().GetRight().y;
    const float BaseTY = BaseX * pEntity->GetMatrix().GetForward().x + BaseY * pEntity->GetMatrix().GetForward().y;

    Points[0].x = BaseTX + ForwardTX - SideTX;
    Points[0].y = BaseTY + ForwardTY - SideTY;
    Points[1].x = BaseTX + ForwardTX + SideTX;
    Points[1].y = BaseTY + ForwardTY + SideTY;
    Points[2].x = BaseTX - ForwardTX + SideTX;
    Points[2].y = BaseTY - ForwardTY + SideTY;
    Points[3].x = BaseTX - ForwardTX - SideTX;
    Points[3].y = BaseTY - ForwardTY - SideTY;

    const float ShadowZXFormed = pShadowPos->z - pEntity->GetPosition().z;

    float MinTX, MinTY, MaxTX, MaxTY;

    MinTX = CMaths::Min(CMaths::Min(Points[0].x, Points[1].x), CMaths::Min(Points[2].x, Points[3].x));
    MaxTX = CMaths::Max(CMaths::Max(Points[0].x, Points[1].x), CMaths::Max(Points[2].x, Points[3].x));
    MinTY = CMaths::Min(CMaths::Min(Points[0].y, Points[1].y), CMaths::Min(Points[2].y, Points[3].y));
    MaxTY = CMaths::Max(CMaths::Max(Points[0].y, Points[1].y), CMaths::Max(Points[2].y, Points[3].y));

    Int32 NumSect = pColData->m_useColModelSections ? pColData->GetNoOfColModelSections() : 1;

    for (i = 0; i < NumSect; i++)
    {
        bool bDoThisSegment = false;
        Int32 StartTri, EndTri;
        if (pColData->m_useColModelSections)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            if (MaxTX > section.bb.m_vecMin.x && MinTX < section.bb.m_vecMax.x && MaxTY > section.bb.m_vecMin.y &&
                MinTY < section.bb.m_vecMax.y)
            {
                StartTri = section.startIndex;
                EndTri = section.endIndex + 1;
                bDoThisSegment = true;
            }
        }
        else
        {
            StartTri = 0;
            EndTri = pColData->m_nNoOfTriangles;
            bDoThisSegment = true;
        }

        if (bDoThisSegment)
        {
            for (int32 Tri = StartTri; Tri < EndTri; Tri++)
            {
                if (CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ()) > 0.1f)
                {
                    CColTriangle &tri = pColData->m_pTriangleArray[Tri];
                    pColData->GetTrianglePoint(Vtx1, tri.m_nIndex1);
                    pColData->GetTrianglePoint(Vtx2, tri.m_nIndex2);
                    pColData->GetTrianglePoint(Vtx3, tri.m_nIndex3);

                    if (Vtx1.x > MinTX || Vtx2.x > MinTX || Vtx3.x > MinTX)
                        if (Vtx1.x < MaxTX || Vtx2.x < MaxTX || Vtx3.x < MaxTX)
                            if (Vtx1.y > MinTY || Vtx2.y > MinTY || Vtx3.y > MinTY)
                                if (Vtx1.y < MaxTY || Vtx2.y < MaxTY || Vtx3.y < MaxTY)
                                    if (Vtx1.z < ShadowZXFormed || Vtx2.z < ShadowZXFormed || Vtx3.z < ShadowZXFormed)
                                        if (Vtx1.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx2.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx3.z > (ShadowZXFormed - ShadowDepth))
                                        {
                                            List[0][0].x = Points[0].x;
                                            List[0][0].y = Points[0].y;
                                            List[0][1].x = Points[1].x;
                                            List[0][1].y = Points[1].y;
                                            List[0][2].x = Points[2].x;
                                            List[0][2].y = Points[2].y;
                                            List[0][3].x = Points[3].x;
                                            List[0][3].y = Points[3].y;
                                            Texture[0][0].x = 0.0f;
                                            Texture[0][0].y = 0.0f;
                                            Texture[0][1].x = 1.0f;
                                            Texture[0][1].y = 0.0f;
                                            Texture[0][2].x = 1.0f;
                                            Texture[0][2].y = 1.0f;
                                            Texture[0][3].x = 0.0f;
                                            Texture[0][3].y = 1.0f;

                                            ToList = 1;
                                            FromList = 0;
                                            PointsOnFromList = 4;
                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;

                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];

                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx2.x - Vtx1.x;
                                                DeltaY = Vtx2.y - Vtx1.y;
                                                Distance = (pFromList[Point].x - Vtx1.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx1.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        break;
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    case INOROUT_OUT:
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            // the brackets round the first product order the loads
                                            Distance =
                                                ((pFromList[0].x - Vtx1.x) * DeltaY) - (pFromList[0].y - Vtx1.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx1.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx1.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x =
                                                    pFromList[0].x * Interp +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            FromList = (FromList + 1) % 2;
                                            ToList = (ToList + 1) % 2;
                                            PointsOnFromList = PointsOnToList;
                                            PointsOnToList = 0;
                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];
                                            InOrOut = INOROUT_FIRST;

                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx3.x - Vtx2.x;
                                                DeltaY = Vtx3.y - Vtx2.y;
                                                Distance = (pFromList[Point].x - Vtx2.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx2.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        break;
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    case INOROUT_OUT:
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            // the brackets round the first product order the loads
                                            Distance =
                                                ((pFromList[0].x - Vtx2.x) * DeltaY) - (pFromList[0].y - Vtx2.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx2.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx2.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                // the brackets round the x line's first product and the y line's second order the loads
                                                pToList[PointsOnToList].x =
                                                    (pFromList[0].x * Interp) +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            FromList = (FromList + 1) % 2;
                                            ToList = (ToList + 1) % 2;
                                            PointsOnFromList = PointsOnToList;
                                            PointsOnToList = 0;
                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];
                                            InOrOut = INOROUT_FIRST;

                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx1.x - Vtx3.x;
                                                DeltaY = Vtx1.y - Vtx3.y;
                                                Distance = (pFromList[Point].x - Vtx3.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx3.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        break;
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    case INOROUT_OUT:
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance =
                                                (pFromList[0].x - Vtx3.x) * DeltaY - (pFromList[0].y - Vtx3.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx3.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx3.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x =
                                                    pFromList[0].x * Interp +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            if (PointsOnToList >= 3)
                                            {
                                                CVector normal;
                                                pColData->m_pTrianglePlaneArray[Tri].GetNormal(normal);
                                                const float NormOffSet = DotProduct(normal, Vtx1);
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C].z = -(pToList[C].x * normal.x + pToList[C].y * normal.y - NormOffSet) /
                                                                 normal.z;

                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                {
                                                    const float TempListX = pToList[C].x;
                                                    pToList[C].x = pToList[C].x * pEntity->GetMatrix().GetRight().x +
                                                                   pToList[C].y * pEntity->GetMatrix().GetForward().x +
                                                                   pEntity->GetPosition().x;
                                                    pToList[C].y = TempListX * pEntity->GetMatrix().GetRight().y +
                                                                   pToList[C].y * pEntity->GetMatrix().GetForward().y +
                                                                   pEntity->GetPosition().y;
                                                    // libGTASA's 3042 keeps the load, the add and the store on
                                                    // the `+=` (27), GetPosition().z's member at 53
                                                    pToList[C].z += pEntity->GetPosition().z;
                                                }

                                                *lightingMult = pColData->m_pTriangleArray[Tri].m_nLighting;

                                                if (ppBunch)
                                                {
                                                    if (pEmptyBunchList)
                                                    {
                                                        CPolyBunch *pOurBunch = pEmptyBunchList;
                                                        pEmptyBunchList = pEmptyBunchList->pNext;
                                                        pOurBunch->pNext = *ppBunch;
                                                        *ppBunch = pOurBunch;
                                                        pOurBunch->NumPoints = PointsOnToList;
                                                        for (int32 C = 0; C < PointsOnToList; C++)
                                                        {
                                                            pOurBunch->Coors[C] = pToList[C];
                                                            pOurBunch->nTextureX[C] = pToTexture[C].x * 200.0f;
                                                            pOurBunch->nTextureY[C] = pToTexture[C].y * 200.0f;
                                                        }
                                                    }
                                                }
                                                else
                                                {
                                                    uint8 colR, colG, colB;
                                                    AffectColourWithLighting(ShadowType, *lightingMult, Red, Green, Blue, &colR, &colG, &colB);
                                                    colors[0].alpha = colors[1].alpha = colors[2].alpha = Brightness;
                                                    colors[0].red = colors[1].red = colors[2].red = colR;
                                                    colors[0].green = colors[1].green = colors[2].green = colG;
                                                    colors[0].blue = colors[1].blue = colors[2].blue = colB;

                                                    const int32 triangleCount = PointsOnToList - 2;
                                                    for (int32 C = 0; C < triangleCount; C++)
                                                    {
                                                        RwV3d positions[3];
                                                        RwTexCoords uv[3];
                                                        const int32 first = ShadowIndexList[C * 3];
                                                        const int32 second = ShadowIndexList[C * 3 + 1];
                                                        const int32 third = ShadowIndexList[C * 3 + 2];

                                                        positions[0] = pToList[first];
                                                        uv[0].u = TextureScale * pToTexture[first].x;
                                                        uv[0].v = TextureScale * pToTexture[first].y;
                                                        positions[1] = pToList[second];
                                                        uv[1].u = TextureScale * pToTexture[second].x;
                                                        uv[1].v = TextureScale * pToTexture[second].y;
                                                        positions[2] = pToList[third];
                                                        uv[2].u = TextureScale * pToTexture[third].x;
                                                        uv[2].v = TextureScale * pToTexture[third].y;
                                                        AddPS2SpriteTriangleWithVertexColors(positions, uv, colors, true);
                                                    }
                                                }
                                            }
                                        }
                }
            }
        }
    }
}

struct ProjectionParam
{
    RwV3d at;  // 0x0
    RwMatrix invShdMatrix;  // 0x10
    RwUInt8 shadowValue;  // 0x50
    RwBool fade;  // 0x54
    RwUInt32 numIm3DBatch;  // 0x58
    RwMatrix AtomicLTM;  // 0x60
};

static inline void SetShadowVertexColor(RwRGBA &color, RwUInt8 value)
{
    color.red = value;
    color.green = value;
    color.blue = value;
    color.alpha = value;
}

static CVector *IntersectEntityRenderTriangleCB(CVector *collTriangle, CVector *collNormal, void *data)
{
    ProjectionParam *param = (ProjectionParam *)data;
    RwRGBA colors[3];
    RwV3d collVerts[3];

    RwV3dTransformPoints(collVerts, collTriangle, 3, &param->AtomicLTM);

    if (DotProduct(*collNormal, CVector(param->at)) > 0.0f)
        return collTriangle;

    RwV3d vShad[3];
    RwV3dTransformPoints(vShad, collVerts, 3, &param->invShdMatrix);

    const float ZCLIP = 0.0f;
    if ((vShad[0].z < ZCLIP && vShad[1].z < ZCLIP && vShad[2].z < ZCLIP) ||
        (vShad[0].x < 0.0f && vShad[1].x < 0.0f && vShad[2].x < 0.0f) ||
        (vShad[0].x > 1.0f && vShad[1].x > 1.0f && vShad[2].x > 1.0f) ||
        (vShad[0].y < 0.0f && vShad[1].y < 0.0f && vShad[2].y < 0.0f) ||
        (vShad[0].y > 1.0f && vShad[1].y > 1.0f && vShad[2].y > 1.0f))
        return collTriangle;

    RwV3d vertices[3];
    RwTexCoords uv[3];
    uv[0].u = vShad[0].x;
    uv[0].v = vShad[0].y;
    vertices[0] = collVerts[0];
    vertices[1] = collVerts[1];
    uv[1].u = vShad[1].x;
    uv[1].v = vShad[1].y;
    vertices[2] = collVerts[2];
    uv[2].u = vShad[2].x;
    uv[2].v = vShad[2].y;

    if (param->fade)
    {
        RwReal fadeVal = 1.0f - vShad[0].z * vShad[0].z;
        RwUInt8 val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
        SetShadowVertexColor(colors[0], val);

        fadeVal = 1.0f - vShad[1].z * vShad[1].z;
        val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
        SetShadowVertexColor(colors[1], val);

        fadeVal = 1.0f - vShad[2].z * vShad[2].z;
        val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
        SetShadowVertexColor(colors[2], val);
    }
    else
    {
        RwUInt8 val = param->shadowValue;
        SetShadowVertexColor(colors[0], val);
        SetShadowVertexColor(colors[1], val);
        SetShadowVertexColor(colors[2], val);
    }
    AddPS2SpriteTriangleWithVertexColors(vertices, uv, colors, true);
    return collTriangle;
}

// PC tilts the shadow camera's matrix by -45 degrees about x first, scales x and y by 0.9 of the view window and z by
// 0.8 of it, translates by 0.5 in x only, and tests a sphere of 2 placed 1.1 times the shadow's forward vector back from
// the clump's centre and 0.5 down
void CShadows::CastShadowEntityXYZ(CEntity *pEntity, CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                   float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                   CCutsceneShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    if (!pRealTimeShadow)
        return;

    CutsceneShadowCamera *shadowCamera = pRealTimeShadow->GetShadowCamera(0);

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    RwMatrix shadowMatrix;
    shadowMatrix = *RwFrameGetMatrix(RwCameraGetFrame(shadowCamera->pCamera));

    {
        const RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
        RwMatrixRotate(&shadowMatrix, &Xaxis, -45.0f, rwCOMBINEPRECONCAT);
    }

    ProjectionParam param;

    param.at = shadowMatrix.at;
    pEntity->GetMatrix().CopyToRwMatrix(&param.AtomicLTM);

    RwMatrixInvert(&param.invShdMatrix, &shadowMatrix);

    const float radius = shadowCamera->pCamera->viewWindow.x;

    RwV3d scl;
    scl.x = scl.y = -0.5f / (radius * 0.9f);
    scl.z = 1.0f / (radius * 0.8f);
    RwMatrixScale(&param.invShdMatrix, &scl, rwCOMBINEPOSTCONCAT);

    RwV3d tr;
    tr.x = 0.5f;
    tr.y = 0.0f;
    tr.z = 0.0f;
    RwMatrixTranslate(&param.invShdMatrix, &tr, rwCOMBINEPOSTCONCAT);

    param.shadowValue = Brightness;
    param.fade = FALSE;

    const float MAX_COLL_DIST = 2.0f;

    RwMatrix LTMmatrix;
    pEntity->GetMatrix().CopyToRwMatrix(&LTMmatrix);
    RwMatrix invLTMmatrix;
    RwMatrixInvert(&invLTMmatrix, &LTMmatrix);

    RwSphere collSphereObj;
    {
        CVector center = pRealTimeShadow->GetWorldBounds().center;
        center += CVector(1.1f * -ForwardX, 1.1f * -ForwardY, -0.5f);

        RwV3dTransformPoints(&collSphereObj.center, &center, 1, &invLTMmatrix);
        collSphereObj.radius = MAX_COLL_DIST;
    }

    CColSphere collSphereObj2;
    collSphereObj2.Set(collSphereObj.radius, CVector(collSphereObj.center), 0, 0, COL_LIGHTING_FULL);

    for (int32 Tri = 0; Tri < pColData->m_nNoOfTriangles; Tri++)
    {
        CVector collTriangle[3];

        const uint16 Index1 = pColData->m_pTriangleArray[Tri].m_nIndex1;
        const uint16 Index2 = pColData->m_pTriangleArray[Tri].m_nIndex2;
        const uint16 Index3 = pColData->m_pTriangleArray[Tri].m_nIndex3;

        pColData->GetTrianglePoint(collTriangle[0], Index1);
        pColData->GetTrianglePoint(collTriangle[1], Index2);
        pColData->GetTrianglePoint(collTriangle[2], Index3);

        if (CCollision::TestSphereTriangle(collSphereObj2, pColData->m_pTriCompressedVectorArray,
                                           pColData->m_pTriangleArray[Tri],
                                           pColData->m_pTrianglePlaneArray[Tri]))
        {
            const float NORMAL_SCALE = 0.028f;
            const CColTrianglePlane &plane = pColData->m_pTrianglePlaneArray[Tri];
            CVector collNormal(plane.GetNormalX(), plane.GetNormalY(), plane.GetNormalZ());

            CVector collNormalScaled = collNormal * NORMAL_SCALE;
            collTriangle[0] += collNormalScaled;
            collTriangle[1] += collNormalScaled;
            collTriangle[2] += collNormalScaled;

            bool stop = false;
            if (IntersectEntityRenderTriangleCB(collTriangle, &collNormal, &param) == NULL)
                stop = true;
            if (stop)
                break;
        }
    }
}

void CShadows::UpdateStaticShadows()
{
    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        if (aStaticShadows[C].pFirstBunch && !aStaticShadows[C].UpdatedThisFrame &&
            (!aStaticShadows[C].bFromTree ||
             CTimer::m_snTimeInMilliseconds > aStaticShadows[C].TimeAdded + TREE_SHADOW_KEEP_TIME))
        {
            aStaticShadows[C].Free();
        }
        aStaticShadows[C].UpdatedThisFrame = false;
    }
}

// PC has no texture reloading for Android's shadow setting
void CShadows::UpdatePermanentShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type != SHAD_TYPE_NONE)
        {
            uint32 UnderWay = CTimer::GetTimeInMilliseconds() - aPermanentShadows[C].StartTime;
            if (UnderWay >= aPermanentShadows[C].Duration)
            {
                aPermanentShadows[C].Type = SHAD_TYPE_NONE;
            }
            else if (UnderWay < aPermanentShadows[C].Duration * 3 / 4)
            {
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness,
                        aPermanentShadows[C].Red, aPermanentShadows[C].Green, aPermanentShadows[C].Blue,
                        aPermanentShadows[C].ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
            else
            {
                const float Mult = 1.0f - (float)(UnderWay - aPermanentShadows[C].Duration * 3 / 4) /
                                              (float)(aPermanentShadows[C].Duration / 4);
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness * Mult,
                        aPermanentShadows[C].Red * Mult, aPermanentShadows[C].Green * Mult,
                        aPermanentShadows[C].Blue * Mult, aPermanentShadows[C].ShadowDepth, 1.0f,
                        STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
        }
    }

    if (EVERY_N_FRAMES(4))
    {
        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type != SHAD_TYPE_OIL_BURNING)
                continue;

            aPermanentShadows[C].Type = SHAD_TYPE_OIL_DONE_BURNING;
            aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
            aPermanentShadows[C].Duration = OIL_DONE_BURNING_TIME;

            float ClosestDist = OIL_FIRE_SPREAD_DIST;
            Int32 ClosestFire = -1;
            for (int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
            {
                if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL || aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                {
                    float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                    if (Dist < ClosestDist)
                    {
                        ClosestDist = Dist;
                        ClosestFire = OtherFires;
                    }
                }
            }

            if (ClosestFire >= 0)
            {
                aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, OIL_FIRE_SIZE, false, NULL,
                                       OIL_FIRE_BURN_TIME, 0, true);

                float DirX = aPermanentShadows[ClosestFire].Coors.x - aPermanentShadows[C].Coors.x;
                float DirY = aPermanentShadows[ClosestFire].Coors.y - aPermanentShadows[C].Coors.y;
                ClosestDist = OIL_FIRE_SPREAD_DIST;
                ClosestFire = -1;
                for (Int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
                {
                    if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL ||
                        aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                    {
                        float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                        if (Dist < ClosestDist &&
                            (aPermanentShadows[OtherFires].Coors.x - aPermanentShadows[C].Coors.x) * DirX +
                                    (aPermanentShadows[OtherFires].Coors.y - aPermanentShadows[C].Coors.y) * DirY <
                                0.0f)
                        {
                            ClosestDist = Dist;
                            ClosestFire = OtherFires;
                        }
                    }
                }

                if (ClosestFire >= 0)
                {
                    aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                    gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, OIL_FIRE_SIZE, false, NULL,
                                           OIL_FIRE_BURN_TIME, 0, true);
                }
            }
        }

        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type == SHAD_TYPE_OIL_JUST_IGNITED)
                aPermanentShadows[C].Type = SHAD_TYPE_OIL_BURNING;
        }
    }
}

void CShadows::RemoveOilInArea(float MinX, float MaxX, float MinY, float MaxY)
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if ((aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL || aPermanentShadows[C].Type == SHAD_TYPE_OIL) &&
            aPermanentShadows[C].Coors.x > MinX && aPermanentShadows[C].Coors.x < MaxX &&
            aPermanentShadows[C].Coors.y > MinY && aPermanentShadows[C].Coors.y < MaxY)
        {
            aPermanentShadows[C].Type = SHAD_TYPE_NONE;
        }
    }
}

void CShadows::GunShotSetsOilOnFire(const CVector *pShotStart, const CVector *pShotEnd)
{
    float SmallestDist = 1.0f;
    Int32 NearestOilSlick = -1;
    CVector ShotStart = *pShotStart;
    CVector ShotEnd = *pShotEnd;

    ShotStart.z *= 0.27f;
    ShotEnd.z *= 0.27f;

    for (Int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_OIL || aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL)
        {
            CVector OilCoors = aPermanentShadows[C].Coors;
            OilCoors.z *= 0.27f;
            float Dist = CCollision::DistToLine(&ShotStart, &ShotEnd, &OilCoors);
            if (Dist < SmallestDist)
            {
                SmallestDist = Dist;
                NearestOilSlick = C;
            }
        }
    }

    if (NearestOilSlick >= 0)
    {
        aPermanentShadows[NearestOilSlick].Type = SHAD_TYPE_OIL_BURNING;
        gFireManager.StartFire(aPermanentShadows[NearestOilSlick].Coors, OIL_FIRE_SIZE, false, NULL,
                               OIL_FIRE_BURN_TIME, 0, true);
    }
}

void CStaticShadow::Free()
{
    CPolyBunch *pOldEmptyBunchList, *pCurrentBunch;  // in this order on the PS2 (registers at 0x11c5ec)

    if (pFirstBunch)
    {
        pOldEmptyBunchList = CShadows::pEmptyBunchList;
        CShadows::pEmptyBunchList = pFirstBunch;
        pCurrentBunch = pFirstBunch;
        while (pCurrentBunch->pNext)
            pCurrentBunch = pCurrentBunch->pNext;
        pCurrentBunch->pNext = pOldEmptyBunchList;
    }
    pFirstBunch = NULL;
    ID = 0;
}

void CShadows::PrintDebugPoly(CVector *pVect1, CVector *pVect2, CVector *pVect3)
{
}

void CShadows::CalcPedShadowValues(CVector UnitVecToLight, float *pShadowFrontX, float *pShadowFrontY,
                                   float *pShadowSideX, float *pShadowSideY, float *pShadowDisplacementX,
                                   float *pShadowDisplacementY)
{
    *pShadowFrontX = -UnitVecToLight.x;
    *pShadowFrontY = -UnitVecToLight.y;
    const float Length = CMaths::Sqrt(*pShadowFrontX * *pShadowFrontX + *pShadowFrontY * *pShadowFrontY);
    *pShadowFrontX *= (1.0f + Length) / Length;
    *pShadowFrontY *= (1.0f + Length) / Length;
    *pShadowSideX = -UnitVecToLight.y / Length;
    *pShadowSideY = UnitVecToLight.x / Length;
    *pShadowDisplacementX = -UnitVecToLight.x;
    *pShadowDisplacementY = -UnitVecToLight.y;
    const float SHADOW_SCALE_FACTOR = 0.5f;
    *pShadowFrontX *= SHADOW_SCALE_FACTOR;
    *pShadowFrontY *= SHADOW_SCALE_FACTOR;
    *pShadowSideX *= SHADOW_SCALE_FACTOR;
    *pShadowSideY *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementX *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementY *= SHADOW_SCALE_FACTOR;
}

void CShadows::RenderExtraPlayerShadows()
{
    if (CTimeCycle::GetLightShadowStrength() == 0)
        return;

    CVehicle *pVeh = FindPlayerVehicle();
    if (!pVeh)
        return;
    if (pVeh->GetModelIndex() == MODEL_RCBANDIT)
        return;
    if (pVeh->GetVehicleAppearance() == APR_BIKE)
        return;
    if (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        return;
    if (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE)
        return;
    if (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return;

    for (int32 Light = 0; Light < CPointLights::NumLights; Light++)
    {
        if (CPointLights::aLights[Light].Type == 0 && CPointLights::aLights[Light].bCastsShadowFromPlayerCarAndPed)
        {
            if (CPointLights::aLights[Light].Red != 0.0f || CPointLights::aLights[Light].Green != 0.0f ||
                CPointLights::aLights[Light].Blue != 0.0f)
            {
                CVector Diff = CPointLights::aLights[Light].Coors - FindPlayerCoors();
                const float Distance = Diff.Magnitude();
                if (Distance < CPointLights::aLights[Light].Range)
                {
                    Int16 Darkness;
                    if (Distance < CPointLights::aLights[Light].Range * 0.5f)
                        Darkness = 5 * CTimeCycle::GetLightShadowStrength() / 8;
                    else
                        Darkness = (1.0f - (Distance * 2.0f - CPointLights::aLights[Light].Range) /
                                               CPointLights::aLights[Light].Range) *
                                   (5 * CTimeCycle::GetLightShadowStrength() / 8);

                    Diff *= 1.0f / Distance;

                    CVector ShadowPos = FindPlayerVehicle()->GetPosition();
                    ShadowPos.x -= Diff.x * 1.2f;
                    ShadowPos.y -= Diff.y * 1.2f;

                    const float ShadowLength =
                        pVeh->GetColModel().GetBoundBoxMax().y - pVeh->GetColModel().GetBoundBoxMin().y;
                    const float ShadowWidth =
                        pVeh->GetColModel().GetBoundBoxMax().x - pVeh->GetColModel().GetBoundBoxMin().x;

                    const float Displace = ShadowLength * 0.5f - pVeh->GetColModel().GetBoundBoxMax().y;
                    ShadowPos.x -= pVeh->GetMatrix().GetForward().x * Displace;
                    ShadowPos.y -= pVeh->GetMatrix().GetForward().y * Displace;

                    if (pVeh->GetMatrix().GetUp().z > 0.0f)
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y,
                                                (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().x,
                                                (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().y, Darkness, 0, 0, 0,
                                                4.5f, false, 1.0f, NULL, false);
                    }
                    else
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y,
                                                (ShadowWidth * 0.5f) * -pVeh->GetMatrix().GetRight().x,
                                                (ShadowWidth * 0.5f) * -pVeh->GetMatrix().GetRight().y, Darkness, 0, 0,
                                                0, 4.5f, false, 1.0f, NULL, false);
                    }
                }
            }
        }
    }
}

void CShadows::TidyUpShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}


void RenderBuffer::ClearRenderBuffer()
{
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void RenderBuffer::StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, RwImVertexIndex **ppIndex,
                                RwIm3DVertex **ppVertex)
{
    if (IndicesWeNeed + TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE)
        RenderStuffInBuffer();
    if (VerticesWeNeed + TempBufferVerticesStored >= TEMPBUFFERVERTSIZE)
        RenderStuffInBuffer();
    *ppIndex = &TempBufferRenderIndexList[TempBufferIndicesStored];
    *ppVertex = &TempVertexBuffer->m_3d[TempBufferVerticesStored];
    IndicesToBeStored = IndicesWeNeed;
    VerticesToBeStored = VerticesWeNeed;
}

void RenderBuffer::StopStoring()
{
    for (int32 C = TempBufferIndicesStored; C < TempBufferIndicesStored + IndicesToBeStored; C++)
        TempBufferRenderIndexList[C] += TempBufferVerticesStored;
    TempBufferIndicesStored += IndicesToBeStored;
    TempBufferVerticesStored += VerticesToBeStored;
}

void RenderBuffer::RenderStuffInBuffer()
{
    if (TempBufferVerticesStored)
    {
        if (RwIm3DTransform(TempVertexBuffer->m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }
    ClearRenderBuffer();
}

// PC writes out MAX(ForwardX, -SideY) at each call, where Android keeps it in Size. libGTASA's DWARF keeps, at function
// scope: SpriteCoors (CVector, line 4383), GroundZ (float, 4384), DistX, DistY, Dist and ColourMult (floats, 4385), Red,
// Green and Blue (UInt8, 4386), and alpha (Int32, 4446, the constant 255). SpriteCoors is live: libGTASA's first row
// after the opening (4382) is 4444:14, `SpriteCoors = *pCoors`, the markers' position. The others have no location, and
// 4387-4443 have no rows
void CShadows::RenderIndicatorShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                     float ForwardY, float SideX, float SideY, Int16 Brightness)
{
    CVector SpriteCoors;
    float GroundZ;
    float DistX, DistY, Dist, ColourMult;
    UInt8 Red, Green, Blue;

    // FAKEMATCH (#4216): a dead block that holds the function in cl's emission order (the bytes are the same without
    // it), whose text is partly inferred. Backed: the StoreStaticShadow call (the original's copy, 70ccb0, comes out
    // last, after UpdatePermanentShadows, in StoreStaticShadow's pass; with no call it comes out first, after
    // RenderStuffInBuffer, and a GeneratePolysForStaticShadow call puts it a pass short), whose first nine arguments
    // are this function's parameters, the same types in the same order, and whose colour arguments are the dead
    // locals: StoreStaticShadow's own parameters are UInt8 Red, Green and Blue in libGTASA's DWARF, as these are. A
    // distance (DistX, DistY, Dist) and a colour scale (ColourMult) feeding them follow CPickups::DoCollectableEffects,
    // the game's other StoreStaticShadow that fades with distance (its depth, scale and distance arguments are reused
    // here). Inferred: the `if (0)` (what compiled it out on both is unknown), the fade's formula, and GroundZ's use
    // (none is known: a ground height, by its name)
    if (0)
    {
        DistX = pCoors->x - TheCamera.GetPosition().x;
        DistY = pCoors->y - TheCamera.GetPosition().y;
        Dist = CMaths::Sqrt(DistX * DistX + DistY * DistY);
        ColourMult = (40.0f - Dist) / 40.0f;
        Red = (UInt8)(ColourMult * 255.0f);
        Green = (UInt8)(ColourMult * 255.0f);
        Blue = (UInt8)(ColourMult * 255.0f);
        StoreStaticShadow(ID, Type, pTexture, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue,
                          4.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
    }

    SpriteCoors = *pCoors;
    Int32 alpha = 255;
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.8f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.9f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY), COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
}

void CShadows::AffectColourWithLighting(uint8 shadowType, uint8 lightingMult, uint8 origR, uint8 origG, uint8 origB,
                                        uint8 *r, uint8 *g, uint8 *b)
{
    float colMult;
    if (shadowType == SHAD_TYPE_ADDITIVE)
        colMult = 1.0f;
    else
    {
        float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
        dayNightLightingMult = 0.4f + dayNightLightingMult * 0.6f;
        float polyLightingMult = CColTriangle::CalculateLighting(lightingMult, 0.5f);
        polyLightingMult = 0.3f + polyLightingMult * 0.7f;
        colMult = MIN(dayNightLightingMult, polyLightingMult);
    }
    // the PS2's operand order (0x11CE50)
    *r = colMult * origR;
    *g = colMult * origG;
    *b = colMult * origB;
}
