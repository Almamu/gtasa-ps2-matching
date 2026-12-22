#include "PC_PlantsMgr.h"
#include "PC_GrassRenderer.h"
#include "MBR/CustomBuildingDNPipeline.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
// AtomicModelInfo.h after the Collision headers: the original's layout places CAtomicModelInfo's GetIsPlantFriendly and
// SetIsPlantFriendly copies (5db260, 5db270) first, ahead of PC_PlantsMgr.h's (5db290-5db2e0). From here up to
// ColModel.h the line gives that; above ColModel.h the static _IsLocTriVisible (5db4e0) goes after MoveColEntToList,
// and below Collision.h the two copies stay after PC_PlantsMgr.h's
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/Placeable.h"
#include "../Core/Camera.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Maths/VuVector.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/ProcObjects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../VU/CustomGrassPipe/PlantSurfPropMgr.h"
#include <stdio.h>

// The numbers left bare in this file (PC #4452) are Android's literals too: the wind's bending (its 0.005f amount and
// the 4096 ms sine period), the ambient colour's scale and floor (2.5f, + 64,
// clamped to 255), the lighting's 4-bit day and night halves over 30.0f, a triangle's 3 corners and its sphere's
// 1.75f, the entity cache's update every 32 frames, the four model sets' cases and a plant count rounded up to 8

// Android's definitions in Android's order. The original's .bss (c03980-c09168) has the plain ones in that order, not
// reversed, from m_scanCode to PC_PlantModelSlotTab, then the header constants and the constructed ones. The zero
// initialisers stand for that: under /Yu, a zero-initialised global comes after the plain ones, in definition order
// (docs/symptoms/2026-11-20-1342-*). Android's have none (K, PC #3296).
uint16 CPlantMgr::m_scanCode = 0;
CRGBA CPlantMgr::m_AmbientColor(255, 255, 255, 255);
CPlantLocTri *CPlantMgr::m_UnusedLocTriListHead = NULL;
CPlantLocTri *CPlantMgr::m_CloseLocTriListHead[NUM_PLANT_SLOTS] = {NULL};
CPlantLocTri CPlantMgr::m_LocTrisTab[MAX_NUM_PLANT_LOCTRIS];
CPlantColEntEntry *CPlantMgr::m_UnusedColEntListHead = NULL;
CPlantColEntEntry *CPlantMgr::m_CloseColEntListHead = NULL;
CPlantColEntEntry CPlantMgr::m_ColEntCacheTab[MAX_NUM_PLANT_COLENTRIES];
RwTexture *CPlantMgr::PC_PlantTextureTab0[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab1[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab2[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab3[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture **CPlantMgr::PC_PlantSlotTextureTab[NUM_PLANT_SLOTS] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab0[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab1[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab2[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab3[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic **CPlantMgr::PC_PlantModelSlotTab[NUM_PLANT_SLOTS] = {NULL};

#define SAFE_DESTROY_ATOMIC(a) \
    if (a) \
    { \
        RwFrame *f = RpAtomicGetFrame(a); \
        if (f) \
        { \
            RpAtomicSetFrame(a, NULL); \
            RwFrameDestroy(f); \
        } \
        RpAtomicDestroy(a); \
        a = NULL; \
    }

#define SAFE_DESTROY_TEXTURE(t) \
    if (t) \
    { \
        RwTextureDestroy(t); \
        t = NULL; \
    }

CPlantMgr::CPlantMgr()
{
}

CPlantMgr::~CPlantMgr()
{
}

void CPlantMgr::Shutdown()
{
    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }

    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; i++)
    {
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab0[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab1[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab2[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab3[i]);
    }

    for (int32 i = 0; i < NUM_PLANT_TEXTURES_PER_SET; i++)
    {
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab0[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab1[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab2[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab3[i]);
    }

    UInt32 grassTxdId = CTxdStore::FindTxdSlot("grass_pc");
    if (grassTxdId != -1)
        CTxdStore::RemoveTxdSlot(grassTxdId);
}

// The PS2 plant update shares these values with the cache warm-up (0x489130).
float gPlantTriangleMinDistanceSquared = 65.0f * 65.0f; // invented name
uint8 nUpdateEntCache = 0;

bool8 CPlantMgr::PreUpdateOnceForNewCameraPos(const CVector &newCameraPos)
{
    gPlantTriangleMinDistanceSquared = 0.0f;
    nUpdateEntCache = 31;
    for (int32 i = 0; i < 8; ++i)
        Update(newCameraPos);

    nUpdateEntCache = 31;
    gPlantTriangleMinDistanceSquared = 65.0f * 65.0f;
    return true;
}

// Invented names. The PS2 plant update calls wrappers for the grass renderer (0x0048C9E0 and 0x0048CA00).
extern void SetPlantCameraPosition(const CVector &cameraPos);
extern void SetPlantWindBending(float bending);

bool8 CPlantMgr::Update(const CVector &cameraPos)
{
    static uint8 nLocTriSkipCounter = 0;
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    SetPlantCameraPosition(cameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    SetPlantWindBending(bending);

    if ((++nUpdateEntCache & 31) == 0)
        _ColEntityCache_Update(cameraPos, false);
    else
        _ColEntityCache_Update(cameraPos, true);
    const int32 iTriProcessSkipMask = nLocTriSkipCounter++ & PLANTMGR_TRI_SKIP_MASK;
    _UpdateLocTris(cameraPos, iTriProcessSkipMask);

    return true;
}

void CPlantMgr::UpdateAmbientColor()
{
    CVector vecAmbientColor;

    vecAmbientColor.x = CTimeCycle::GetAmbientRed();
    vecAmbientColor.y = CTimeCycle::GetAmbientGreen();
    vecAmbientColor.z = CTimeCycle::GetAmbientBlue();
    // The PS2 uses an ambient multiplier of 1.0 (0x00489274).
    vecAmbientColor *= 1.0f;

    uint16 ambientColorRed = (uint16)(vecAmbientColor.x * 255.0f);
    uint16 ambientColorGreen = (uint16)(vecAmbientColor.y * 255.0f);
    uint16 ambientColorBlue = (uint16)(vecAmbientColor.z * 255.0f);

    if (ambientColorRed > 255)
        ambientColorRed = 255;
    if (ambientColorGreen > 255)
        ambientColorGreen = 255;
    if (ambientColorBlue > 255)
        ambientColorBlue = 255;

    m_AmbientColor.red = ambientColorRed;
    m_AmbientColor.green = ambientColorGreen;
    m_AmbientColor.blue = ambientColorBlue;
}

// Name invented. A named constant, not a literal: the PS2 builds it in a register of its own before the literal
// 0.005f (lui $v0, ori $v1 at 0x00489434)
static const float PLANT_WIND_BENDING_SCALE = 0.01f;

// The PS2 drops PC's gusts: the plants sway by a sine wave whose amplitude grows with the wind (0x004893E0).
float CPlantMgr::CalculateWindBending()
{
    return (0.005f + PLANT_WIND_BENDING_SCALE * CWeather::Wind) *
           CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
}

extern "C" RwBool GetSkyRenderState(int32 state, void *value);
extern "C" RwBool SetSkyRenderState(int32 state, void *value);
// (PC_PlantsMgr.h) The INIT plant loader writes the texture rasters at 0x0089c16c and 0x0089c17c.
RwRaster *gGrassSlotRasters[NUM_PLANT_SLOTS];
PS2GrassMesh gGrassModelsTab0[NUM_PLANT_MODELS_PER_SET * 8];
PS2GrassMesh gGrassModelsTab1[NUM_PLANT_MODELS_PER_SET * 8];
PS2GrassMesh *gGrassModelSlotTab[NUM_PLANT_SLOTS];
static const int32 gsAlphaTestState = 3;

static inline bool _IsLocTriVisible(CPlantLocTri *pLocTri)
{
    // TODO(#548): The standard and mirror checks use the shared VU0 point transform.
    if (TheCamera.IsSphereVisible(pLocTri->m_Center, pLocTri->m_SphereRadius))
        return true;
    return false;
}

// The PS2 inlines the standard and mirror frustum checks (0x4895e8 and 0x48975c).
#pragma push
#pragma inline_depth(6)
void CPlantMgr::Render()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    uint32 alphaTest;
    GetSkyRenderState(gsAlphaTestState, &alphaTest);

    for (int32 slot = 0; slot < NUM_PLANT_SLOTS; slot++)
    {
        CPlantLocTri *pLocTri = m_CloseLocTriListHead[slot];
        if (pLocTri)
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, gGrassSlotRasters[slot]);
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        }
        int32 ePlantModelSet = PPPLANTBUF_MODEL_SET0;

        switch (slot)
        {
        case 0:
            ePlantModelSet = PPPLANTBUF_MODEL_SET0;
            break;
        case 1:
            ePlantModelSet = PPPLANTBUF_MODEL_SET1;
            break;
        case 2:
            ePlantModelSet = PPPLANTBUF_MODEL_SET2;
            break;
        case 3:
            ePlantModelSet = PPPLANTBUF_MODEL_SET3;
            break;
        }

        while (pLocTri)
        {
            if (pLocTri->m_createsPlants)
            {
                CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(pLocTri->m_nSurfaceType);

                for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
                {
                    if (!_IsLocTriVisible(pLocTri))
                        continue;

                    if (pSurfProp->m_PlantData[n].m_nModelID != 0xFFFF)
                    {
                        PPTriPlant plant;

                        plant.V1 = pLocTri->m_V1;
                        plant.V2 = pLocTri->m_V2;
                        plant.V3 = pLocTri->m_V3;
                        plant.model_id = pSurfProp->m_PlantData[n].m_nModelID;
                        plant.num_plants = (pLocTri->m_nMaxNumPlants[n] + 8) & ~7;
                        plant.scale.x = pSurfProp->m_PlantData[n].m_fScaleXY;
                        plant.scale.y = pSurfProp->m_PlantData[n].m_fScaleZ;
                        plant.texture_offset = pSurfProp->m_PlantData[n].m_textureOffset;
                        plant.color = pSurfProp->m_PlantData[n].m_rgbaColor;

                        uint8 light = 255.0f * CColTriangle::CalculateLighting(pLocTri->m_nLighting, 0.5f);
                        uint16 red = m_AmbientColor.red + (uint16)((uint32)plant.color.red * light >> 8);
                        uint16 green = m_AmbientColor.green + (uint16)((uint32)plant.color.green * light >> 8);
                        uint16 blue = m_AmbientColor.blue + (uint16)((uint32)plant.color.blue * light >> 8);

                        if (red > 255)
                            red = 255;
                        if (green > 255)
                            green = 255;
                        if (blue > 255)
                            blue = 255;
                        plant.color.red = red;
                        plant.color.green = green;
                        plant.color.blue = blue;

                        plant.intensity = pSurfProp->m_PlantData[n].m_nIntensity;
                        plant.intensity_var = pSurfProp->m_PlantData[n].m_nIntensityVar;
                        plant.seed = pLocTri->m_Seed[n];
                        plant.scale_var_xy = pSurfProp->m_PlantData[n].m_fScaleVarXY;
                        plant.scale_var_z = pSurfProp->m_PlantData[n].m_fScaleVarZ;
                        plant.wind_bend_scale = pSurfProp->m_PlantData[n].m_fWindBendScale;
                        plant.wind_bend_var = pSurfProp->m_PlantData[n].m_fWindBendVar;

                        CGrassRenderer::AddTriPlant(&plant, ePlantModelSet);
                    }
                }
            }

            pLocTri = pLocTri->m_pNextTri;
        }

        CGrassRenderer::FlushTriPlantBuffer();
    }

    SetSkyRenderState(gsAlphaTestState, (void *)alphaTest);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

static inline float _CalcDistanceSqrToEntity(CEntity *pEntity, const CVector &pos)
{
    CColModel *pColModel = &pEntity->GetColModel();
    CVector vecSphereCenter;

    pEntity->TransformIntoWorldSpace(vecSphereCenter, pColModel->GetBoundOffset());

    CVector distVec = pos - vecSphereCenter;

    const float colRadius = pColModel->GetBoundRadius();
    // TODO(#325): Magnitude uses the shared PS2 accumulator and square-root sequence.
    float colDist = distVec.Magnitude();

    if (colDist > colRadius)
        colDist -= colRadius;

    const float colDistSqr = colDist * colDist;

    return colDistSqr;
}

#pragma pop

// The PS2 inlines the complete collision-sphere distance calculation in both passes (0x489c88 and 0x48a1b0).
#pragma push
#pragma inline_depth(5)
bool8 CPlantMgr::_ColEntityCache_Update(const CVector &camPos, bool8 bQuickUpdate)
{
    if (bQuickUpdate)
    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            if (!pEntry->m_pEntity)
                pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }
    else
    {
        // libGTASA's DWARF has this loop's pEntry and the grid's locals in two sibling blocks (no block around both),
        // and its rows put this loop a tab deeper than the else arm (the while at :4)
        {
            CPlantColEntEntry *pEntry = m_CloseColEntListHead;
            while (pEntry)
            {
                CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
                if (!pEntry->m_pEntity)
                {
                    pEntry->ReleaseEntry();
                }
                else
                {
                    const float distSqr = _CalcDistanceSqrToEntity(pEntry->m_pEntity, camPos);
                    if (distSqr > PLANTMGR_COLENTITY_RANGE_SQR || !pEntry->m_pEntity->IsInCurrentArea())
                        pEntry->ReleaseEntry();
                }
                pEntry = pNextEntry;
            }
        }

        if (m_UnusedColEntListHead)
        {
            const CVector vecCentre = camPos;
            const float Left = vecCentre.x - PLANTMGR_COLENTITY_RANGE;
            const float Bottom = vecCentre.y - PLANTMGR_COLENTITY_RANGE;
            const float Right = vecCentre.x + PLANTMGR_COLENTITY_RANGE;
            const float Top = vecCentre.y + PLANTMGR_COLENTITY_RANGE;

            const int32 nLeft = MAX((int32)SECTOR_FROM_COORD(Left), 0);
            const int32 nBottom = MAX((int32)SECTOR_FROM_COORD(Bottom), 0);
            const int32 nRight = MIN((int32)SECTOR_FROM_COORD(Right), NUM_SECTORS_X - 1);
            const int32 nTop = MIN((int32)SECTOR_FROM_COORD(Top), NUM_SECTORS_Y - 1);

            CWorld::AdvanceCurrentScanCode();

            for (int32 Y = nBottom; Y <= nTop; Y++)
            {
                for (int32 X = nLeft; X <= nRight; X++)
                {
                    CSector &Sector = CWorld::GetSector(X, Y);
                    CPtrList &List = Sector.GetOverlapBuildingPtrList();
                    CPtrNode *pNode = List.GetHeadPtr();

                    while (pNode)
                    {
                        CEntity *pEntity = (CEntity *)pNode->GetPtr();
                        if (pEntity->m_nFlags.bIsProcObject)
                        {
                            pNode = pNode->GetNextPtr();
                            continue;
                        }

                        pNode = pNode->GetNextPtr();

                        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                        {
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                            if (!pEntity->IsInCurrentArea())
                                continue;

                            CBaseModelInfo *pBaseModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());

                            // libGTASA's DWARF has pBaseModelInfo and pAtomicModelInfo in a block from SetScanCode on (+0x20a), and its
                            // rows put this test and the IsInCurrentArea one a column deeper than the scan-code test (779:11, 792:11);
                            // pAtomicModelInfo shares pBaseModelInfo's range (r6 from +0x224), which an r15c splice gives for this if, not
                            // for Android's ?: (no location). An else arm and a NULL initialiser give the same DWARF and bytes
                            CAtomicModelInfo *pAtomicModelInfo = NULL;
                            if (pBaseModelInfo->GetModelType() == MI_TYPE_ATOMIC)
                                pAtomicModelInfo = (CAtomicModelInfo *)pBaseModelInfo;

                            if (pAtomicModelInfo && pAtomicModelInfo->GetIsPlantFriendly())
                            {
                                CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
                                if (!pEntry)
                                {
                                    const float distSqr = _CalcDistanceSqrToEntity(pEntity, camPos);
                                    if (distSqr <= PLANTMGR_COLENTITY_RANGE_SQR)
                                    {
                                        _ColEntityCache_Add(pEntity, false);
                                        if (!m_UnusedColEntListHead)
                                            return false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

// inline: the PS2's _ColEntityCache_Add (0x48A390) has its own copy of it
inline CPlantColEntEntry *CPlantMgr::_ColEntityCache_FindInCache(CEntity *pEntity)
{
    // the PS2 tests the head before the loop's own test (0x48A340: beqz v0 twice)
    if (m_CloseColEntListHead)
    {
        for (CPlantColEntEntry *pEntry = m_CloseColEntListHead; pEntry; pEntry = pEntry->m_pNextEntry)
        {
            if (pEntry->m_pEntity == pEntity)
                return pEntry;
        }
    }

    return NULL;
}

#pragma pop

CPlantColEntEntry *CPlantMgr::_ColEntityCache_Add(CEntity *pEntity, bool8 bCheckCacheFirst)
{
    CPlantColEntEntry *pEntry;

    if (bCheckCacheFirst)
    {
        pEntry = _ColEntityCache_FindInCache(pEntity);
        if (pEntry)
            return pEntry;
    }

    // the list head tested before it's taken (Android takes it first): the copy inlined into _ColEntityCache_Update
    // then reloads the head into eax afterwards, as the original does
    if (m_UnusedColEntListHead)
    {
        pEntry = m_UnusedColEntListHead;
        if (pEntry->AddEntry(pEntity))
            return pEntry;
    }

    return NULL;
}

void CPlantMgr::_ColEntityCache_Remove(CEntity *pEntity)
{
    CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
    if (pEntry)
        pEntry->ReleaseEntry();
}

// PC's takes the count from the entry, where Android's takes it from the collision data: the original loads
// pEntry->m_nNumTris into the register it then decrements for the calls
bool8 CPlantMgr::_ProcessEntryCollisionDataSections(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                    int32 iTriProcessSkipMask)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return false;

    const int32 numEntryColTris = pEntry->m_nNumTris;

    _ProcessEntryCollisionDataSections_RemoveLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);

    if (pColData->m_useColModelSections)
    {
        const int32 numSections = pColData->GetNoOfColModelSections();
        for (int32 i = 0; i < numSections; i++)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            CVector bb[2] = {section.bb.m_vecMin, section.bb.m_vecMax};
            CVuVector tBB[2];

            TransformPoints(tBB, 2, pEntity->GetMatrix(), bb, sizeof(CVector));

            CSphere rangeCamSphere;
            CBox sectionBBox;
            sectionBBox.Set(CVector(tBB[0]), CVector(tBB[1]));
            sectionBBox.Recalc();
            // The PS2 checks plant sections within 80 units of the camera (0x0048A5DC).
            rangeCamSphere.Set(80.0f, camPos);

            if (CCollision::TestSphereBox(rangeCamSphere, sectionBBox))
                _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, section.startIndex,
                                                              section.endIndex);
        }
    }
    else
    {
        _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);
    }

    return true;
}

// Each triangle pointer is tested in the array and then read into a block's local, as libGTASA's DWARF has it: both
// pLocTri scopes start after the null test's branch (+0x40 and +0x80), whose load carries the line before the
// declaration (996 and 1019 against 998 and 1025). The second read is then the IR optimiser's common subexpression,
// numbered after the strength-reduced offset, so the first pointer takes $s0 and the offset $s1 (0x0048A6D8, matched
// 2026-12-22); a local tested itself gives them the other way round
void CPlantMgr::_ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                                 int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (pEntry->m_LocTriArray[i])
        {
            CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
            if (pLocTri->m_createsObjects && !pLocTri->m_createdObjects)
            {
                if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                    pLocTri->m_createdObjects = true;
            }
        }

        // The PS2 has no PLANTMGR_PROCESS_ALL_TRIS pass here (0x0048A740)
        if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
            continue;

        if (pEntry->m_LocTriArray[i])
        {
            CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
            // The PS2 measures the ranges in 2D, within 80 units (0x0048A760)
            const CVector2D colDistV1 = camPos - pLocTri->m_V1;
            const CVector2D colDistV2 = camPos - pLocTri->m_V2;
            const CVector2D colDistV3 = camPos - pLocTri->m_V3;
            const CVector2D colDistV4 = camPos - pLocTri->m_Center;

            const float colDistSqr1 = colDistV1.MagnitudeSqr();
            const float colDistSqr2 = colDistV2.MagnitudeSqr();
            const float colDistSqr3 = colDistV3.MagnitudeSqr();
            const float colDistSqr4 = colDistV4.MagnitudeSqr();

            const CVector2D colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
            const CVector2D colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
            const CVector2D colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

            const float colDistSqr5 = colDistMV12.MagnitudeSqr();
            const float colDistSqr6 = colDistMV23.MagnitudeSqr();
            const float colDistSqr7 = colDistMV31.MagnitudeSqr();

            const float rangeSqr = 80.0f * 80.0f;
            if (colDistSqr1 >= rangeSqr && colDistSqr2 >= rangeSqr && colDistSqr3 >= rangeSqr &&
                colDistSqr4 >= rangeSqr && colDistSqr5 >= rangeSqr && colDistSqr6 >= rangeSqr &&
                colDistSqr7 >= rangeSqr)
            {
                pLocTri->Release();
                pEntry->m_LocTriArray[i] = NULL;
            }
        }
    }
}

// Inline the vector conversions after the strided transform at 0x0048A9C8.
#pragma inline_depth(5)
void CPlantMgr::_ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                              int32 iTriProcessSkipMask, int32 colStartIndex,
                                                              int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    const float minimumDistanceSquared = gPlantTriangleMinDistanceSquared;
    const float maximumDistanceSquared = 80.0f * 80.0f;
    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
            continue;

        if (pEntry->m_LocTriArray[i])
            continue;

        if (!m_UnusedLocTriListHead)
            continue;

        CVector v[3];
        CVuVector tv[3];
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        pColData->GetTrianglePoint(v[0], pColTri->m_nIndex1);
        pColData->GetTrianglePoint(v[1], pColTri->m_nIndex2);
        pColData->GetTrianglePoint(v[2], pColTri->m_nIndex3);

        TransformPoints(tv, 3, pEntity->GetMatrix(), v, sizeof(CVector));

        CVector colCenter = (1.0f / 3.0f) * (CVector(tv[0]) + CVector(tv[1]) + CVector(tv[2]));

        CVector2D colDistV1;
        colDistV1 = CVector2D(camPos) - CVector2D(tv[0]);
        CVector2D colDistV2;
        colDistV2 = CVector2D(camPos) - CVector2D(tv[1]);
        CVector2D colDistV3;
        colDistV3 = CVector2D(camPos) - CVector2D(tv[2]);
        CVector2D colDistV4;
        colDistV4 = CVector2D(camPos) - CVector2D(colCenter);

        const float colDistSqr1 = colDistV1.MagnitudeSqr();
        const float colDistSqr2 = colDistV2.MagnitudeSqr();
        const float colDistSqr3 = colDistV3.MagnitudeSqr();
        const float colDistSqr4 = colDistV4.MagnitudeSqr();

        const CVector2D colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
        const CVector2D colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
        const CVector2D colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

        const float colDistSqr5 = colDistMV12.MagnitudeSqr();
        const float colDistSqr6 = colDistMV23.MagnitudeSqr();
        const float colDistSqr7 = colDistMV31.MagnitudeSqr();

        if ((colDistSqr1 > minimumDistanceSquared && colDistSqr1 < maximumDistanceSquared) ||
            (colDistSqr2 > minimumDistanceSquared && colDistSqr2 < maximumDistanceSquared) ||
            (colDistSqr3 > minimumDistanceSquared && colDistSqr3 < maximumDistanceSquared) ||
            (colDistSqr4 > minimumDistanceSquared && colDistSqr4 < maximumDistanceSquared) ||
            (colDistSqr5 > minimumDistanceSquared && colDistSqr5 < maximumDistanceSquared) ||
            (colDistSqr6 > minimumDistanceSquared && colDistSqr6 < maximumDistanceSquared) ||
            (colDistSqr7 > minimumDistanceSquared && colDistSqr7 < maximumDistanceSquared))
        {
            bool8 createsPlants = g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType);
            bool8 createsObjects = g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType);

            if (createsPlants || createsObjects)
            {
                CPlantLocTri *pLocTri = m_UnusedLocTriListHead;
                if (pLocTri->Add(tv[0], tv[1], tv[2], pColTri->m_nSurfaceType, pColTri->m_nLighting, createsPlants,
                                 createsObjects))
                {
                    pEntry->m_LocTriArray[i] = pLocTri;

                    if (pLocTri->m_createsObjects)
                    {
                        if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                        {
                            pLocTri->m_createdObjects = true;
                        }
                        else if (!pLocTri->m_createsPlants)
                        {
                            pLocTri->Release();
                            pEntry->m_LocTriArray[i] = NULL;
                        }
                    }
                }
            }
        }
    }
}

#pragma inline_depth(reset)

bool8 CPlantMgr::_UpdateLocTris(const CVector &camPos, int32 iTriProcessSkipMask)
{
    CPlantColEntEntry *pEntry = m_CloseColEntListHead;

    while (pEntry)
    {
        _ProcessEntryCollisionDataSections(pEntry, camPos, iTriProcessSkipMask);
        pEntry = pEntry->m_pNextEntry;
    }

    return true;
}

bool8 CPlantMgr::DbgRenderLocTris()
{
    return true;
}

bool8 CPlantMgr::DbgRenderCachedEntities(uint32 *pCountAll)
{
    return true;
}

bool8 CPlantMgr::DbgCountLocTrisAndPlants(uint32 groupID, uint32 *pCountLocTris, uint32 *pCountPlants)
{
    return true;
}

bool8 CPlantMgr::DbgCountCachedEntities(uint32 *pCountAll)
{
    return true;
}

CPlantLocTri *CPlantMgr::MoveLocTriToList(CPlantLocTri **ppCurrentList, CPlantLocTri **ppNewList, CPlantLocTri *pTri)
{
    if (!pTri->m_pPrevTri)
    {
        *ppCurrentList = pTri->m_pNextTri;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevTri = NULL;
    }
    else if (!pTri->m_pNextTri)
    {
        pTri->m_pPrevTri->m_pNextTri = NULL;
    }
    else
    {
        pTri->m_pNextTri->m_pPrevTri = pTri->m_pPrevTri;
        pTri->m_pPrevTri->m_pNextTri = pTri->m_pNextTri;
    }

    pTri->m_pNextTri = *ppNewList;
    pTri->m_pPrevTri = NULL;
    *ppNewList = pTri;

    if (pTri->m_pNextTri)
        pTri->m_pNextTri->m_pPrevTri = pTri;

    return pTri;
}

CPlantColEntEntry *CPlantMgr::MoveColEntToList(CPlantColEntEntry **ppCurrentList, CPlantColEntEntry **ppNewList,
                                               CPlantColEntEntry *pEntry)
{
    if (!pEntry->m_pPrevEntry)
    {
        *ppCurrentList = pEntry->m_pNextEntry;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevEntry = NULL;
    }
    else if (!pEntry->m_pNextEntry)
    {
        pEntry->m_pPrevEntry->m_pNextEntry = NULL;
    }
    else
    {
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry->m_pPrevEntry;
        pEntry->m_pPrevEntry->m_pNextEntry = pEntry->m_pNextEntry;
    }

    pEntry->m_pNextEntry = *ppNewList;
    pEntry->m_pPrevEntry = NULL;
    *ppNewList = pEntry;

    if (pEntry->m_pNextEntry)
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry;

    return pEntry;
}

bool8 CPlantMgr::SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo *pModelInfo)
{
    CColModel *pColModel = &pModelInfo->GetColModel();
    // read before the flag's cleared on the PS2 (0x48AF70)
    CCollisionData *pColData = pColModel->GetCollisionData();

    pModelInfo->SetIsPlantFriendly(false);

    if (!pColData)
        return false;

    // libGTASA's count, with no local of ours (fmrn, 2026-11-20; was FAKEMATCH PC #3489's numTris). The zero test is a
    // statement the asm executes (class S1, maintainer 2026-11-20 on PC #3296; docs/decompiling.md, "Statements the asm
    // shows"): PC tests the count before the loop, and without the test it's 72 bytes off. Mobile's revision has none
    // (libGTASA's row for the for, 1853, is the one Android's text gives without it)
    if (pColData->m_nNoOfTriangles == 0)
        return false;

    const int32 count = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < count; i++)
    {
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        if (g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }

        if (g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }
    }

    return false;
}

// Inline the vector copies and the triangle area calculation used by Add.
#pragma inline_depth(5)
static inline float _CalcLocTriArea(CPlantLocTri *pLocTri)
{
    const CVector V1 = pLocTri->m_V2 - pLocTri->m_V1;
    const CVector V2 = pLocTri->m_V3 - pLocTri->m_V1;
    const CVector c = CrossProduct(V1, V2);
    const float area2 = c.Magnitude(); // TODO(#325): Recover the shared PS2 square root in C++.
    return area2 * 0.5f;
}

CPlantLocTri *CPlantLocTri::Add(const RwV3d &v1, const RwV3d &v2, const RwV3d &v3, uint8 nSurfaceType, uint8 nLighting,
                                bool8 createsPlants, bool8 createsObjects)
{
    m_V1 = v1;
    m_V2 = v2;
    m_V3 = v3;
    m_nSurfaceType = nSurfaceType;
    m_nLighting = nLighting;
    m_createsPlants = createsPlants;
    m_createsObjects = createsObjects;
    m_createdObjects = false;

    const float _1_3 = 1.0f / 3.0f;
    m_Center = CVector(v1) + CVector(v2) + CVector(v3);
    m_Center *= _1_3;

    CVector vecSphRadius = m_Center - m_V1;
    m_SphereRadius = vecSphRadius.Magnitude(); // TODO(#325): Recover the shared PS2 square root in C++.
    m_SphereRadius *= 1.75f;

    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead,
                                    &CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY], this);
        return this;
    }
    else
    {
        CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(nSurfaceType);
        const float triArea = _CalcLocTriArea(this);

        const uint16 maxNumPlants0 = triArea * pSurfProp->m_PlantData[0].m_fDensity;
        const uint16 maxNumPlants1 = triArea * pSurfProp->m_PlantData[1].m_fDensity;
        const uint16 maxNumPlants2 = triArea * pSurfProp->m_PlantData[2].m_fDensity;

        if (maxNumPlants0 + maxNumPlants1 + maxNumPlants2 > 0)
        {
            m_Seed[0] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[1] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[2] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

            m_nMaxNumPlants[0] = maxNumPlants0;
            m_nMaxNumPlants[1] = maxNumPlants1;
            m_nMaxNumPlants[2] = maxNumPlants2;

            const uint32 slotID = pSurfProp->m_nPlantSlotID;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[slotID],
                                        this);
            return this;
        }

        if (m_createsObjects)
        {
            m_createsPlants = false;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead,
                                    &CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY], this);
            return this;
        }

        return NULL;
    }
}

#pragma inline_depth(reset)

void CPlantLocTri::Release()
{
    for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
        m_nMaxNumPlants[n] = 0;

    if (m_createdObjects)
        g_procObjMan.ProcessTriangleRemoved(this);

    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY],
                                    &CPlantMgr::m_UnusedLocTriListHead, this);
        m_nSurfaceType = 0xFE;
    }
    else
    {
        CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(m_nSurfaceType);
        const uint32 slotID = pSurfProp->m_nPlantSlotID;
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[slotID], &CPlantMgr::m_UnusedLocTriListHead,
                                    this);
        m_nSurfaceType = 0xFF;
    }

    m_createsPlants = false;
    m_createsObjects = false;
    m_createdObjects = false;
}

CPlantColEntEntry *CPlantColEntEntry::AddEntry(CEntity *pEntity)
{
    // the PS2's (48b710): the collision data tested first, the triangle array allocated under memory id 7
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (pColData == NULL)
        return NULL;

    m_pEntity = pEntity;
    REGREF(m_pEntity, &m_pEntity);

    const int32 numTris = pColData->m_nNoOfTriangles;
    if (numTris > 0)
    {
        m_nNumTris = numTris;
        CMemoryMgr::PushMemId(7);
        m_LocTriArray = (CPlantLocTri **)CMemoryMgr::Malloc(numTris * sizeof(CPlantLocTri *), 0);
        CMemoryMgr::PopMemId();

        for (int32 i = 0; i < numTris; i++)
            m_LocTriArray[i] = NULL;

        CPlantMgr::MoveColEntToList(&CPlantMgr::m_UnusedColEntListHead, &CPlantMgr::m_CloseColEntListHead, this);
        return this;
    }

    return NULL;
}

void CPlantColEntEntry::ReleaseEntry()
{
    if (m_LocTriArray)
    {
        for (int32 i = 0; i < m_nNumTris; i++)
        {
            CPlantLocTri *pTri = m_LocTriArray[i];
            if (pTri)
                pTri->Release();
        }

        CMemoryMgr::Free(m_LocTriArray);
        m_LocTriArray = NULL;
        m_nNumTris = 0;
    }

    if (m_pEntity)
    {
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
        m_pEntity = NULL;
    }

    CPlantMgr::MoveColEntToList(&CPlantMgr::m_CloseColEntListHead, &CPlantMgr::m_UnusedColEntListHead, this);
}
