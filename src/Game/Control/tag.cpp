// the PS2's file inlines the functions it has already defined (found by trying it: more of its functions match)
#pragma auto_inline on
#include "tag.h"
#include <eekernel.h>
// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls, but the original inlines DI's loop (di, sync.p,
// mfc0 of Status until its EIE bit reads clear) and EI: the header's own inline forms, below its mapping for when DI and
// EI aren't defined
#undef DI
#undef EI
#define EI()                    __asm__ volatile("ei")
// TODO(#1424) DI() keeps the Status mask in a local, as Sony's own interrupt-disable code does (the _DIntr inline in
// the SDK's libpfont sample misc_inl.c), rather than the header's literal 0x00010000: Metrowerks folds a literal (or a
// const local) into the loop test and hoists its lui out of the loop at the very end of the block before it, where a
// plain local is set where it's declared, so its lui is scheduled with that block's other constants, as the game's
// PS2All bridges all have it (0x4AC904, 0x4BF6F0, 0x52A760, ...)
#define DI() \
{ \
      u_int stat; \
      u_int mask = 0x00010000; \
      do { \
        __asm__ volatile (".p2align 3"); \
        __asm__ volatile ("di"); \
        __asm__ volatile ("sync.p"); \
        __asm__ volatile ("mfc0 %0, $12" : "=r"(stat):); \
      } while (stat & mask); \
}
#include <float.h>
#include "garages.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Maths/Rect.h"
// PC-only stub with no name or use in any source (was FAKEMATCH PC #2906; closed as unimprovable, maintainer
// 2026-11-19) EmptyTagFunction is written as a free function with an invented name: nothing in the
// exe refers to it, so its class, name and parameters are unknown, and only its address puts it here. The original's
// layout places it among the include lines: it's tag.obj's first function (49cc10), ahead of AtomicModelInfo.h's
// GetIsTag/GetIsUpgrade copies (49cc20, 49cc40), and cl writes a function where its body is parsed (untagged:
// maintainer's ruling 2026-11-28 12:43Z, PC #3750)
void EmptyTagFunction() // real name unknown: an empty function nothing calls (was sub_49CC10)
{
}
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/PS2DefaultMaterialPipeline.h"
#include "../RwStuff/PS2GSState.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84b390-84b430, PC #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (PC #4452): the percentages' 100 and the alpha bytes' 255, as Android has them

// libGTASA's DWARF has it as the file's static (tag.cpp:28, `_ZL17gpTagMaterialPipe`, the file's only RxPipeline *, with
// no location: nothing sets it, so clang folded it to the NULL Android's SetupAtomic stores). Only SetupAtomic reads it
// here too (was CTagManager::ms_pPipeline_a9ad78). After the tag counts, as the PS2 original's .sbss has it
uint32 CTagManager::ms_numTags;
uint32 CTagManager::ms_numTagged;
static RxPipeline *gpTagMaterialPipe;
CTagManager::TagDesc CTagManager::ms_tagDesc[MAX_NUM_TAGS];

void CTagManager::Init()
{
    ms_numTags = 0;
    ms_numTagged = 0;
}

// Equivalent: rewritten after compiling, with three nops where cl pads with lea ecx, [ecx]. Nothing else differs
void CTagManager::ShutdownForRestart()
{
    int32 i = ms_numTags;
    while (i--)
    {
        ms_tagDesc[i].m_alpha = 0;
    }
    ms_numTagged = 0;
}

CVector &CTagManager::GetTagPos(int32 i)
{
    return ms_tagDesc[i].m_pEntity->GetPosition();
}

void CTagManager::AddTag(CEntity *pEntity)
{
    ms_tagDesc[ms_numTags].m_pEntity = pEntity;
    ms_tagDesc[ms_numTags].m_alpha = 0;
    ms_numTags++;
}

CTagManager::TagDesc *CTagManager::FindTagDesc(CEntity *pEntity)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_pEntity == pEntity)
            return &ms_tagDesc[i];
    }

    return NULL;
}

bool CTagManager::IsTag(const CEntity *pEntity)
{
    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    if (pModelInfo->GetRwModelType() == rpATOMIC)
        return pModelInfo->GetIsTag() && !pModelInfo->AsAtomicModelInfoPtr()->GetIsUpgrade();

    return false;
}

void CTagManager::SetAlpha(CEntity *pEntity, uint8 alpha)
{
    bool bJustSprayed = false;

    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), alpha);

    TagDesc *pTag = FindTagDesc(pEntity);

    if (alpha > TAG_SPRAYED_ALPHA && pTag->m_alpha <= TAG_SPRAYED_ALPHA)
        bJustSprayed = true;

    pTag->m_alpha = alpha;
    UpdateNumTagged();

    if (bJustSprayed && !TheCamera.m_WideScreenOn)
    {
        if (ms_numTagged == ms_numTags)
            CGarages::TriggerMessage((char *)"TAG_ALL", -1, TAG_MESSAGE_TIME, -1);
        else
            CGarages::TriggerMessage((char *)"TAG_ONE", ms_numTagged, TAG_MESSAGE_TIME, ms_numTags);
    }
}

void CTagManager::SetAlpha(RpAtomic *pAtomic, uint8 alpha)
{
    CVisibilityPlugins::SetUserValue(pAtomic, alpha);
}

uint8 CTagManager::GetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        return GetAlpha((RpAtomic *)pEntity->GetRwObject());
    else
    {
        TagDesc *pTag = FindTagDesc(pEntity);
        return pTag->m_alpha;
    }
}

uint8 CTagManager::GetAlpha(RpAtomic *pAtomic)
{
    return CVisibilityPlugins::GetUserValue(pAtomic);
}

void CTagManager::ResetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), FindTagDesc(pEntity)->m_alpha);
}

void CTagManager::SetAlphaInArea(CRect &area, uint8 alpha)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            if (ms_tagDesc[i].m_pEntity->GetRwObject())
                SetAlpha((RpAtomic *)ms_tagDesc[i].m_pEntity->GetRwObject(), alpha);
            ms_tagDesc[i].m_alpha = alpha;
        }
    }
    UpdateNumTagged();
}

int CTagManager::GetPercentageTaggedInArea(CRect &area)
{
    int32 numTagsInside = 0;
    int32 numTaggedInside = 0;

    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            numTagsInside++;
            if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
                numTaggedInside++;
        }
    }

    return (float)numTaggedInside / (float)numTagsInside * 100.0f;
}

int CTagManager::GetPercentageTagged()
{
    return (float)ms_numTagged / (float)ms_numTags * 100.0f;
}

// Equivalent (SetAlpha and SetAlphaInArea inline it too). Rewritten after compiling: the original's own
// copy has cmp bl, dl encoded as 38 d3, where cl and both inlined copies have 3a da. Nothing else differs
void CTagManager::UpdateNumTagged()
{
    ms_numTagged = 0;
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
            ms_numTagged++;
    }
}

CEntity *CTagManager::GetNearestTag(const CVector &posn)
{
    float nearestDist = FLT_MAX;
    int32 nearestTag = -1;
    int32 i = ms_numTags;

    while (i--)
    {
        const CVector &tagPosn = ms_tagDesc[i].m_pEntity->GetPosition();
        float dx = posn.x - tagPosn.x;
        float dy = posn.y - tagPosn.y;
        float dist = dx * dx + dy * dy;
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearestTag = i;
        }
    }

    return ms_tagDesc[nearestTag].m_pEntity;
}

// the tag material pipeline's clusters, VU programs and callbacks: main's (RenderWare's sky2 driver's, and the tag
// bridge below)
struct RxPS2AllPipeData;
extern const PS2MaterialCluster RxClPS2xyz;
extern const PS2MaterialCluster RxClPS2uv;
extern const PS2MaterialCluster RxClPS2rgba;
extern const PS2MaterialCluster RxClPS2normal;
extern const RwUInt32 gPDSGenericVU1Code[];
extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);
extern "C" RwBool RpMeshPS2AllResEntryAllocCallBack();
extern "C" RwBool RpMeshPS2AllInstanceCallBack();
RwBool TagBridgeCallBack(RxPS2AllPipeData *pData);
void CreateTagMaterialPipe();

// The PS2 lazily creates the tag pipeline. No geometry flags are changed (0x4C1D80).
void CTagManager::SetupAtomic(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeom, TAG_MATERIAL_INDEX);

    if (!gpTagMaterialPipe)
        CreateTagMaterialPipe();

    pMaterial->pipeline = gpTagMaterialPipe;

    SetAlpha(pAtomic, 0);
}

// RenderWare's PS2 all-in-one material pipeline data (RxPS2AllPipeData), as the bridge callbacks read it
struct RxPS2AllMatPvtData
{
    void *callbacks[5];
    RwInt32 vifOffset;
    void **vu1CodeArray;
};

struct RxPS2AllPipeData
{
    void *objPvtData;
    RxPS2AllMatPvtData *matPvtData;
    void *sourceObject;
    const RpMeshHeader *meshHeader;
    void *meshCache;
    RwUInt32 objInstance;
    RwUInt32 objIdentifier;
    RwReal spExtra;
    RwInt32 numMorphTargets;
    RwUInt32 fastMorphing;
    RwUInt8 transType;
    RwUInt8 primType;
    RwUInt8 matModulate;
    RwUInt8 vu1CodeIndex;
    const RpMesh *mesh;
    RwResEntry **cacheEntryRef;
    RwUInt32 meshInstance;
    RwUInt32 meshIdentifier;
    const RwSurfaceProperties *surfProps;
    RwTexture *texture;
    RwRGBA matCol;
};

// what follows a mesh's RwResEntry: the counts of the DMA chains that reference its instance data
struct PS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
};

extern "C" RwBool GetSkyRenderState(int32 state, void *value);
extern "C" RwBool SetSkyRenderState(int32 state, void *value);
extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern "C" void _rwDMAAddPURef(PS2AllResEntryHeader *header);
extern "C" void skyTexCachePrefetchRaster(RwRaster *raster);
extern "C" RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern "C" void _rpMeshPS2AllTex1FilterSetup(RwTextureFilterMode mode);
extern "C" void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
extern "C" void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);
extern RwUInt128 *_rwDMAPktPtr;
extern RwRaster *skyTextureRaster;
extern RwBool skyVertexAlpha;
extern RwInt32 skyCullMode;
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern long skyTex1_1;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;


#define ADD_TO_PKT(q) (*_rwDMAPktPtr = (q), _rwDMAPktPtr++)

// The tag material pipeline's bridge callback (0x4C1DE0, named in the definition at 0x626280): the tag is drawn
// opaque, with the GS alpha test rejecting the texels below a reference worked out from the atomic's alpha, so a
// tag appears as it's sprayed. The rest is RenderWare's default bridge, each of its upload macros a block with its own
// tmp/tmp1/ltmp. Name invented.
RwBool TagBridgeCallBack(RxPS2AllPipeData *pData)
{
    RpAtomic *pAtomic = (RpAtomic *)pData->sourceObject;
    RwUInt32 savedTest;

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDZERO);
    GetSkyRenderState(3, &savedTest);
    RwUInt32 alpha = CTagManager::GetAlpha(pAtomic);
    // TEST_1: alpha test on (ATE), passing texels at or above (ATST GEQUAL) the reference (AREF), which falls from
    // 127 to 7 as the tag's alpha rises
    RwUInt32 ref = (RwUInt32)(240.0f * alpha / 255.0f);
    ref = (255 - ref) / 2;
    RwUInt32 test = 0xD;
    test |= ref << 4;
    SetSkyRenderState(3, (void *)test);

    // asynchronous texture upload
    if (pData->texture)
        skyTexCachePrefetchRaster(pData->texture->raster);

    // synchronous texture upload
    RwTexture *pTexture = pData->texture;
    RwRaster *pRaster = NULL;
    if (pTexture)
        pRaster = pTexture->raster;
    skyAlphaTex = FALSE;
    if (pRaster)
    {
        RwUInt32 format = pRaster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8);
        skyAlphaTex |= (format == (rwRASTERFORMAT1555 >> 8)) | (format == (rwRASTERFORMAT8888 >> 8));
    }
    if (pRaster != skyTextureRaster)
    {
        if (pRaster)
        {
            skyPrim_State |= 0x10;
            skyTexCacheAccessRaster(pRaster, FALSE);
        }
        else
            skyPrim_State &= ~0x10;
        skyTextureRaster = pRaster;
        if (pTexture)
        {
            _rpMeshPS2AllTex1FilterSetup(RwTextureGetFilterMode(pTexture));
            skyClamp_1 = 0;
            if (RwTextureGetAddressingU(pTexture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 |= 1;
            if (RwTextureGetAddressingV(pTexture) == rwTEXTUREADDRESSCLAMP)
                skyClamp_1 |= 4;
        }
    }
    if (skyAlphaTex)
        skyTest_1 |= 1;
    else
        skyTest_1 &= ~1;

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = 15;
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

    // the GIF tag
    {
        RwUInt64 tmp;
        RwUInt128 ltmp;
        RwInt32 prim;
        tmp = ((RwUInt64)0x6C0103FA << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        skyVertexAlpha = pData->matCol.alpha != 255;
        if (skyVertexAlpha | skyAlphaTex)
            skyPrim_State |= 0x40;
        else
            skyPrim_State &= ~0x40;
        prim = skyPrim_State | pData->primType;
        tmp = ((RwUInt64 *)&gifTag128)[0] & ~((RwUInt64)0x7FF << 47);
        tmp |= ((RwUInt64)prim & 0x7FF) << 47;
        MAKE128(ltmp, ((RwUInt64 *)&gifTag128)[1], tmp);
        gifTag128 = ltmp;
        ADD_TO_PKT(ltmp);
    }

    // the material colour
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FB << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    RwReal colScale;
    if (skyPrim_State & 0x10)
        colScale = 128.1f / (255.0f * 255.0f);
    else
        colScale = 1.0f / 255.0f;
    _rpMeshPS2AllMatColourUpload(&pData->matCol, colScale);

    // the surface properties
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)0x6C0103FC << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
    }
    _rpMeshPS2AllSurfacePropertiesUpload(pData->surfProps, pData->spExtra);

    // the clipping information
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        RwUInt32 transType = pData->transType & 7;
        tmp = ((RwUInt64)0x6C0303FD << 32) | 0x01000404;
        MAKE128(ltmp, tmp, 0L);
        ADD_TO_PKT(ltmp);
        if ((skyTSClipperMode && !(transType & 4)) || (skyTLClipperMode && (transType & 4)))
        {
            transType |= 8;
            ADD_TO_PKT(skyCClipVect1);
            ADD_TO_PKT(skyCClipVect2);
        }
        else
        {
            ADD_TO_PKT(skyClipVect1);
            ADD_TO_PKT(skyClipVect2);
        }
        skyUserSwitch1 = 0;
        if (skyCullMode == 3)
            skyUserSwitch1 = 0x20;
        tmp = ((RwUInt64)skyUserSwitch2 << 32) | skyUserSwitch1;
        tmp1 = transType;
        MAKE128(ltmp, tmp, tmp1);
        ADD_TO_PKT(ltmp);
    }

    // the texture state
    {
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp = 0;
        if (pData->texture)
        {
            tmp1 = (RwUInt64)0x50000004 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x14;
            tmp = skyTex1_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x8;
            tmp = skyClamp_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
        else
        {
            ADD_TO_PKT(ltmp);
            ADD_TO_PKT(ltmp);
            tmp1 = (RwUInt64)0x50000002 << 32;
            MAKE128(ltmp, tmp1, 0L);
            ADD_TO_PKT(ltmp);
            tmp = ((RwUInt64)0x10000000 << 32) | 0x8001;
            tmp1 = 0xE;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
            tmp1 = 0x47;
            tmp = skyTest_1;
            MAKE128(ltmp, tmp1, tmp);
            ADD_TO_PKT(ltmp);
        }
    }

    // the VU1 code
    pData->vu1CodeIndex = ((pData->transType & 0x20) >> 5) | ((pData->transType & 0x18) >> 2);
    {
        void *code = pData->matPvtData->vu1CodeArray[pData->vu1CodeIndex];
        if (skyUploadedCode != code)
        {
            RwUInt128 ltmp;
            RwUInt64 tmp = ((RwUInt64)(RwUInt32)code << 32) | 0x50000000;
            MAKE128(ltmp, 0L, tmp);
            ADD_TO_PKT(ltmp);
            skyUploadedCode = code;
        }
    }

    // end the VIF uploads
    PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
    {
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)(RwUInt32)pHeader->data << 32) | 0x50000000;
        RwUInt64 tmp1 = (((RwUInt64)pData->matPvtData->vifOffset | 0x02000000) << 32) | 0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);
    }

    // the instance data is referenced by one more DMA chain: counted with interrupts off
    DI();
    pHeader->refCnt++;
    EI();
    pHeader->clrCnt++;
    if (pHeader->clrCnt == 1)
        _rwDMAAddPURef(pHeader);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    SetSkyRenderState(3, (void *)savedTest);
    return TRUE;
}

void CreateTagMaterialPipe()
{
    // (its initial values: 0x626280) The tag render callback is at 0x4C1DE0.
    PS2DefaultMaterialPipelineDefinition materialDefinition = {
        0x253F2, 0x5004,
        {{&RxClPS2xyz, 0}, {&RxClPS2uv, 2}, {&RxClPS2rgba, 4}, {&RxClPS2normal, 5}, {NULL, 10}, {NULL, 10}, {NULL, 10},
         {NULL, 10}, {NULL, 10}, {NULL, 10}},
        {4, 4, 0x45, 0x17, 0x114},
        gPDSGenericVU1Code,
        {(void (*)())RpMeshPS2AllMeshInstanceTestCallBack, (void (*)())RpMeshPS2AllResEntryAllocCallBack, (void (*)())RpMeshPS2AllInstanceCallBack,
         (void (*)())TagBridgeCallBack, NULL}
    };
    gpTagMaterialPipe = RpPDSSkyMatPipeCreate(&materialDefinition);
}
