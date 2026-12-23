// FAKEMATCH (PC #4918): TaskAnims.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (PC #4885)
#include "../../../Game/Task/TaskAnims.h"
#include "CustomBuildingDNPipeline.h"
#include "../PS2VertexADC.h"
#include "PS2BuildingBridge.h"
#include "../../Renderer/weather.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../RwStuff/MemoryMgr.h"
#include "../../RwStuff/lights.h"
#include <rpadc.h>
#include "../../../RenderWare/plugin/matfx/effectPipes.h"
#include <math.h>
#include <string.h>
// (the PC's d3d9.h and d3dx9.h, under <initguid.h> for its GUIDs, are gone: Direct3D only)
// the original's file works out Camera.h's constants at startup (8507c0, PC #383). Camera.h comes in after d3dx9.h: cl
// 13 writes a unit's data in reverse definition order, so MAX_HORIZ_MOUSE_ACCEL (86bb3c) is ahead of the GUIDs only
// when it's defined after them (LINK 7 lays the object's .rdata out in that order)
#include "../../Core/Camera.h"
#include "../../RwStuff/PS2MaterialPipeline.h"

// The numbers left bare in this file (PC #4452) are Android's literals too: the vertex declaration's 5 elements (four
// and D3DDECL_END), the environment map's 4 x 4 matrix and its diagonal, the specular level's byte (255) and the
// texture factor's full alpha (0xFF000000). The day and night prelit colours are
// worked out again once the balance has moved 0.01f, for an atomic's turn of the sixteen (the address's low bits) or
// at once past 0.3f.

// name ours, not the original's (unconfirmed): the geometry's day and night colour tables
#define DNGEOMEXTENSION(_geometry) \
    ((CDNGeomExtension *)((uint8 *)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))
// the geometry's night colour table. libGTASA's rows put all of GetExtraVertColourPtr's and
// pluginExtraVertColourStreamWriteCB's read of it (the slot's address and the load) at one column, after an 8-character
// cast: a macro (PC #2777), as are pluginExtraVertColourDestructorCB's load (its row's whole read at the macro's
// column) and its NULL store (the address at the lvalue's first column, the store at the `=`). real name unknown: named
// from what it reads
#define DNGEOMNIGHTCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pNightColTable)
// the geometry's day colour table: pluginExtraVertColourDestructorCB's load and NULL store, as the night table's
// (PC #2777). real name unknown: named from what it reads (was DNGEOMEXTENSION(pGeom)->m_pDayColTable)
#define DNGEOMDAYCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pDayColTable)

// in the original's .sdata and .sbss order (m_bDeviceSupportsVS11, m_AtmDNWorkingIndex and m_bCameraChange have no
// known PS2 address)
extern "C" RwRGBA gBuildingDNAmbientColour = { 255, 255, 255, 255 };
int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;
// the materials' PDS pipeline (0x66C658). Name invented
RxPipeline *CCustomBuildingDNPipeline::MatPipeline;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
// no initialiser on the PS2: it's in its .sbss (66c660), PC's .data has 1.0f
float CCustomBuildingDNPipeline::m_fDNBalanceParam;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;

extern const RwUInt32 vu_005D8120[];

// the material pipeline's VU program table (32 slots, the first 16 the default program to begin with), in main's
// .data: BuildingPipelines_overlay.cpp's material pipeline function sets the programs it draws with
const RwUInt32 *gBuildingDNVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

// the material pipeline's clusters (BuildingPipelines_overlay.cpp sets them up)
PS2MaterialCluster gBuildingDNPositionCluster;
PS2MaterialCluster gBuildingDNTexCoordCluster;
PS2MaterialCluster gBuildingDNColourCluster;

// (the PC's Direct3D pipeline is gone: DNInstance, the reinstance and render callbacks, SetupBuildingLighting and
// CreateCustomObjPipe)

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);

#pragma push
#pragma auto_inline on
// These callbacks embed the shared mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "PS2BuildingAtomicSetup.h"

#pragma pop


CCustomBuildingDNPipeline::CCustomBuildingDNPipeline()
{
}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline()
{
}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RwBool CCustomBuildingDNPipeline::UsesThisPipeline(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline;

    pPipeline = pAtomic->pipeline;
    if (ObjPipeline == pPipeline)
        return TRUE;

    return FALSE;
}

// 0x5D6830: not in Android's source, so its name is invented
void UpdateDNWorkingIndex(uint32 index)
{
    CCustomBuildingDNPipeline::m_bCameraChange = (CCustomBuildingDNPipeline::m_bCameraChange + 1) & 0xF;
    CCustomBuildingDNPipeline::m_AtmDNWorkingIndex = index;
}

// real name unknown: named from what it does: blends the day and night tables into the prelit colours (was sub_5d6850)
// 0x5D6850: blends the night and day tables into the geometry's prelit colours. Not in Android's source, where a shader
// does it, so its name is invented. Without the parentheses round the products, the fourth copy of the loop cl unrolls
// loads day[3].red after the first fild, and moves one store past one fmul
void UpdateAtomicPrelitColours(RpAtomic *pAtomic, float fBalance)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue = fBalance;

    RwRGBA *pPrelit = pGeom->preLitLum;
    RwRGBA *pNightTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    int32 numVertices = pGeom->numVertices;
    RpGeometry *pLocked = RpGeometryLock(pGeom, rpGEOMETRYLOCKPRELIGHT);

    if (fBalance < 0.0f)
        fBalance = 0.0f;
    else if (fBalance > 1.0f)
        fBalance = 1.0f;

    float fInverse = 1.0f - fBalance;

    for (int32 i = 0; i < numVertices; i++)
    {
        pPrelit[i].red = (pDayTable[i].red * fInverse) + (pNightTable[i].red * fBalance);
        pPrelit[i].blue = (pDayTable[i].blue * fInverse) + (pNightTable[i].blue * fBalance);
        pPrelit[i].green = (pDayTable[i].green * fInverse) + (pNightTable[i].green * fBalance);
        pPrelit[i].alpha = (pDayTable[i].alpha * fInverse) + (pNightTable[i].alpha * fBalance);
    }

    RpGeometryUnlock(pLocked);
}

// Names invented. Callbacks for the day/night building material pipeline.
RwBool SetBuildingDayNightVertexADC(const RxPS2AllPipeData *pData, const RwInt8 *pADC,
                                    const RpMeshHeader *pHeader, BuildingVertex *pVertex)
{
    return ApplyPS2VertexADC(pData, pADC, pHeader, pVertex);
}

// The day/night building material pipeline's instance callback (the third callback of the template at 0x008A3020):
// BuildingInstanceCallBack's positions and texture coordinates, then each colour channel's day (prelit) and night
// (the extra vertex colours) values side by side, kept under 230 but for the alpha. Name invented
RwBool BuildingDayNightInstanceCallBack(RxPS2AllPipeData *pData, void **clusterData, RwUInt32)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    BuildingInstanceMorphTargets *pMorphTargets = (BuildingInstanceMorphTargets *)(*pData->cacheEntryRef + 1);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RwUInt32 flags = RpGeometryGetFlags(pGeometry);
    const RpMesh *pMesh = pData->mesh;
    BuildingVertex *pPositions = (BuildingVertex *)clusterData[0];
    RwInt16 *pTexCoords = (RwInt16 *)clusterData[1];
    RwUInt16 *pColours = (RwUInt16 *)clusterData[2];

    pMorphTargets->startMorphTarget = pAtomic->interpolator.startMorphTarget;
    pMorphTargets->endMorphTarget = pAtomic->interpolator.endMorphTarget;
    pMorphTargets->numMorphTargets = pGeometry->numMorphTargets;

    RwInt16 *pVertex = (RwInt16 *)pPositions;
    RpMorphTarget *pMorphTarget = &pGeometry->morphTarget[pAtomic->interpolator.startMorphTarget];
    const RwV3d *pVertices = pMorphTarget->verts;
    const RwImVertexIndex *pIndex = pMesh->indices;
    RwInt32 numIndices = pMesh->numIndices;
    for (RwInt32 i = 0; i < numIndices; i++)
    {
        const RwV3d *pPos = &pVertices[*pIndex];
        *pVertex++ = BuildingFixedPosition(pPos->x);
        *pVertex++ = BuildingFixedPosition(pPos->y);
        *pVertex++ = BuildingFixedPosition(pPos->z);
        // TODO(#1452) the index steps ahead of the padding's store: the game increments it before the vertex pointer's
        // last step (0x004CE560), which a for-loop increment after the body doesn't give
        pIndex++;
        *pVertex++ = 0;
    }

    if (flags & rpGEOMETRYTEXTURED)
    {
        const RwTexCoords *pUVs = pGeometry->texCoords[0];
        const RwImVertexIndex *pUVIndex = pMesh->indices;
        RwInt32 numUVs = pMesh->numIndices;
        for (RwInt32 i = 0; i < numUVs; i++)
        {
            const RwTexCoords *pUV = &pUVs[*pUVIndex++];
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->u);
            *pTexCoords++ = (RwInt16)(4096.0f * pUV->v);
        }
    }

    const RwRGBA *pNight = (const RwRGBA *)CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeometry);
    const RwRGBA *pPrelit = pGeometry->preLitLum;
    const RwImVertexIndex *pColourIndex = pMesh->indices;
    RwInt32 numColours = pMesh->numIndices;
    if (flags & rpGEOMETRYPRELIT)
    {
        for (RwInt32 i = 0; i < numColours; i++, pColourIndex++)
        {
            const RwRGBA *pDay = &pPrelit[*pColourIndex];
            const RwRGBA *pNightColour = &pNight[*pColourIndex];
            RwInt32 dayRed = pDay->red > 230 ? 230 : pDay->red;
            RwInt32 nightRed = pNightColour->red > 230 ? 230 : pNightColour->red;
            *pColours++ = ((RwUInt8)nightRed << 8) | (RwUInt8)dayRed;
            RwInt32 dayGreen = pDay->green > 230 ? 230 : pDay->green;
            RwInt32 nightGreen = pNightColour->green > 230 ? 230 : pNightColour->green;
            *pColours++ = ((RwUInt8)nightGreen << 8) | (RwUInt8)dayGreen;
            RwInt32 dayBlue = pDay->blue > 230 ? 230 : pDay->blue;
            RwInt32 nightBlue = pNightColour->blue > 230 ? 230 : pNightColour->blue;
            *pColours++ = ((RwUInt8)nightBlue << 8) | (RwUInt8)dayBlue;
            *pColours++ = (pNightColour->alpha << 8) | pDay->alpha;
        }
    }
    else
    {
        for (RwInt32 i = 0; i < numColours; i++)
        {
            *pColours++ = 0xFFFF;
            *pColours++ = 0xFFFF;
            *pColours++ = 0xFFFF;
            *pColours++ = 0xFFFF;
        }
    }

    const RwInt8 *pADC = (const RwInt8 *)ADCGeometryGetFlags(pGeometry);
    if (pADC)
        SetBuildingDayNightVertexADC(pData, pADC, pGeometry->mesh, pPositions);
    return TRUE;
}

// The day/night building material pipeline's bridge callback (the fourth callback of the template at 0x008A3020):
// VU1 gets the day/night balance, how dry the roads are and the ambient colour. Name invented
RwBool BuildingDayNightBridgeCallBack(RxPS2AllPipeData *pData)
{
    BuildingBridgeTexture(pData);

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 18;
        RwUInt32 numExtraQW = 1;
        _rwDMAOpenVIFPkt(0, numInitialQW + 2 + numExtraQW);
        if (numInitialQW)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = (1 << 28) | (RwUInt64)numInitialQW;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the day/night balance, how dry the roads are and the ambient colour
    {
        RwUInt128 *pDma;
        BuildingDmaPacket packet;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C0203CE;
        *pDma++ = packet.qword;

        packet.real[0] = CCustomBuildingDNPipeline::GetDNBalanceParam();
        packet.real[1] = 1.0f - CWeather::WetRoads;
        *pDma++ = packet.qword;

        packet.real[0] = gBuildingDNAmbientColour.red / 255.1f;
        packet.real[1] = gBuildingDNAmbientColour.green / 255.1f;
        packet.real[2] = gBuildingDNAmbientColour.blue / 255.1f;
        *pDma++ = packet.qword;
        _rwDMAPktPtr = pDma;
    }

    BuildingBridgeMaterial(pData);
    BuildingBridgeCameraSwitch();
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = 0;
    BuildingBridgeCode(pData);
    return BuildingBridgeEnd(pData);
}

RwBool BuildingDayNightMeshInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingDayNightPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)
// Registered by the INIT pipeline definition at 0x008A30B8. Name inferred.
RwBool BuildingDayNightAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop

// The PS2's (0x4CF790, 0x4CF840): PC's set the materials' env map passes up and the atomic's Direct3D pipeline
// a tristripped geometry gets its ADC flags first
RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    if (pAtomic && ObjPipeline)
    {
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
        if (!(RpGeometryGetFlags(pGeometry) & rpGEOMETRYNATIVE) &&
            (RpGeometryGetFlags(pGeometry) & rpGEOMETRYTRISTRIP))
        {
            if (ADCGeometryGetFlags(pGeometry) == NULL)
            {
                if (!ADCGeometryConvertStrips(pGeometry))
                    return NULL;
                ADCGeometryGetFlags(pGeometry);
            }
        }

        pAtomic->pipeline = ObjPipeline;
        return pAtomic;
    }

    return NULL;
}

RpMaterial *CCustomBuildingDNPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial)
{
    if (pMaterial && MatPipeline)
    {
        pMaterial->pipeline = MatPipeline;
        return pMaterial;
    }

    return NULL;
}

// 0x5D7200: not in Android's source, so it keeps the asm's name. Takes a share of the atomics each frame, chosen by their
// address, or them all at once when the balance moved further
void nvc(RpAtomic *pAtomic, RwBool bForce)
{
    if (pAtomic == NULL || CCustomBuildingDNPipeline::ObjPipeline != pAtomic->pipeline)
        return;

    // a named single-use float is a paren node (#615 in the scheduler's log), which puts the fsub a cycle later and
    // bForce's load ahead of it, as the original has them (PC #800)
    float fCurrent = DNGEOMEXTENSION(RpAtomicGetGeometry(pAtomic))->m_fCurrentDNValue;
    float fDifference = fabs(fCurrent - CCustomBuildingDNPipeline::m_fDNBalanceParam);

    if (fDifference > 0.01f || bForce)
    {
        if ((((uint32)pAtomic / sizeof(RpAtomic)) & 0xF) == CCustomBuildingDNPipeline::m_bCameraChange ||
            CCustomBuildingDNPipeline::m_AtmDNWorkingIndex || bForce || fDifference > 0.3f)
            UpdateAtomicPrelitColours(pAtomic, CCustomBuildingDNPipeline::m_fDNBalanceParam);
    }
}

// 0x5D72A0: not in Android's source, so its name is invented
// real name unknown: named after nvc, which it calls for each atomic (was sub_5d72a0)
static RpAtomic *nvcCB(RpAtomic *pAtomic, void *pData)
{
    nvc(pAtomic, *(RwBool *)pData);
    return pAtomic;
}

// 0x5D72C0: not in Android's source, so its name is invented
// real name unknown: named after nvc: the clump's version (was sub_5d72c0)
void nvcClump(RpClump *pClump, RwBool bForce)
{
    RpClumpForAllAtomics(pClump, nvcCB, &bForce);
}

// the night table's pointer alone on the PS2 (4cf870), and no -1 stored first
RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset =
        RpGeometryRegisterPlugin(sizeof(RwRGBA *), rwID_EXTRAVERTCOLOURPLUGIN,
                                 pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset != -1)
    {
        if (RpGeometryRegisterPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB,
                                           pluginExtraVertColourStreamWriteCB, pluginExtraVertColourStreamGetSizeCB) < 0)
            ms_extraVertColourPluginOffset = -1;
    }

    return ms_extraVertColourPluginOffset != -1;
}

// The PS2's extension is the night colour table's pointer alone (its plugin is 4 bytes, 4cf870), read and written with
// the vertices' colours after it, and the stream's size counts the one table (4cf900-4cfa30)
void *CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    if (ms_extraVertColourPluginOffset > 0)
        memset((uint8 *)pGeom + ms_extraVertColourPluginOffset, 0, sizeof(RwRGBA *));

    return object;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    RwRGBA *pTable = DNGEOMNIGHTCOLTABLE(pGeom);
    if (pTable)
        CMemoryMgr::Free(pTable);

    return object;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len,
                                                                        const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    RwRGBA **ppTable = &DNGEOMNIGHTCOLTABLE(pGeom);

    RwStreamWrite(pStream, ppTable, sizeof(uint32));

    if (!*ppTable)
        return pStream;

    RwStreamWrite(pStream, *ppTable, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

RwInt32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;

    if (pGeom)
        return sizeof(uint32) + pGeom->numVertices * sizeof(RwRGBA);
    return 0;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                                       RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    RwRGBA **ppTable = &DNGEOMNIGHTCOLTABLE(pGeom);

    RwStreamRead(pStream, ppTable, sizeof(uint32));

    if (!*ppTable)
        return pStream;

    *ppTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
    RwStreamRead(pStream, *ppTable, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

// NULL without the plugin on the PS2 (4cfac0)
uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom)
{
    if (ms_extraVertColourPluginOffset == -1)
        return NULL;
    return (uint8 *)DNGEOMNIGHTCOLTABLE(pGeom);
}

// the PS2's (4cfaf0): the geometry's night colour table, made for its vertices when it has none. Name invented
RwRGBA *CCustomBuildingDNPipeline::CreateExtraVertColourPtr(RpGeometry *pGeom)
{
    if (ms_extraVertColourPluginOffset == -1)
        return NULL;
    RwRGBA **ppTable = &DNGEOMNIGHTCOLTABLE(pGeom);
    if (*ppTable)
        return *ppTable;
    *ppTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
    return *ppTable;
}

// Android's returns the night table: PC's returns the address of what follows the tables. Nothing refers to it
RwRGBA *GetExtraColorPtr(RpGeometry *pGeom)
{
    return (RwRGBA *)&DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue;
}

// the material's MatFX environment map texture (its second pass's). cl gives the out-of-line copy (0x5D6EB0) its argument
// in eax
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    // PC's is shaped like Android's CCustomCarEnvMapPipeline::SetFxEnvTexture (the texture read back from pData) and sets
    // the addressing before the filter mode
    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomBuildingDNPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingDNPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingDNPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingDNPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingDNPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}
