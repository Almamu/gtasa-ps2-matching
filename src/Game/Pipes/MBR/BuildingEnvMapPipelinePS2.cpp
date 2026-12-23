#include "CustomCarEnvMapPipeline.h"
#include "CustomBuildingDNPipeline.h"
#include "../../Renderer/weather.h"

#include <rpworld.h>
#include <eekernel.h>
// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls, but the bridges inline DI's loop (di, sync.p,
// mfc0 of Status until its EIE bit reads clear) and EI: the header's own inline forms, below its mapping for when DI
// and EI aren't defined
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
#include "../../RwStuff/PS2GSState.h"
#include "../../RwStuff/PS2MaterialPipeline.h"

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

extern "C" RwBool RpMeshPS2AllMeshInstanceTestCallBack(RxPS2AllPipeData *pData);
extern "C" void DebugPipelineMeshInstance(RxPS2AllPipeData *pData, const RwChar *pPipelineName);
void RestoreEnvMapGSState();

extern const RwUInt32 vu_005D8120[];

// The day/night environment-map material pipeline's VU programs (0x00629340, 32 slots, its VU code block's
// gBuildingDNEnvMapVU1CodeArray gives): BuildingPipelines_overlay.cpp sets the ones it draws with. Name invented
const RwUInt32 *gBuildingDNEnvMapVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

struct BuildingPipelineObjectData
{
    RwUInt8 reserved[8];
    RwObject *object;
};

// Name invented. The material bridge uses this matrix to transform environment-map normals. Each pipeline's instance
// keeps its own cache: the day/night one's at 0x66C910 (its matrix at 0x86BE00), the other's at 0x66C930 (0x86BE80).
// The template's parameter is invented
template <RwBool dayNight>
static inline void GetBuildingEnvMapViewMatrixCached(const BuildingPipelineObjectData *pData, RwFrame *&pViewFrame, RwMatrix &outMatrix)
{
    static RwFrame *cachedFrame;
    static RwObject *cachedObject;
    static RwUInt32 cachedFrameId;
    static RwMatrix cachedMatrix;
    RwObject *pObject;
    RwUInt32 renderFrame;
    RpClump *pClump;

    const RwUInt8 worldSectorType = 0xff;
    pClump = NULL;
    if (!pViewFrame)
        pViewFrame = RwCameraGetFrame(RWSRCGLOBAL(curCamera));
    pObject = pData->object;
    renderFrame = RWSRCGLOBAL(renderFrame);

    if (RwObjectGetType(pObject) != worldSectorType && (pClump = RpAtomicGetClump(reinterpret_cast<RpAtomic *>(pObject))))
        pObject = reinterpret_cast<RwObject *>(pClump);

    if (pObject != cachedObject || pViewFrame != cachedFrame || renderFrame != cachedFrameId)
    {
        const RwMatrix *pViewLTM = RwFrameGetLTM(pViewFrame);
        if (RwObjectGetType(pObject) != worldSectorType)
        {
            RwMatrix inverse;
            RwMatrixInvert(&inverse, pViewLTM);
            RwMatrix *pObjectLTM;
            if (pClump)
                pObjectLTM = RwFrameGetLTM(RpClumpGetFrame(pClump));
            else
                pObjectLTM = RwFrameGetLTM(RpAtomicGetFrame(pObject));
            RwMatrixMultiply(&cachedMatrix, pObjectLTM, &inverse);
        }
        else
        {
            RwMatrixInvert(&cachedMatrix, pViewLTM);
        }

        if ((cachedMatrix.flags & rwMATRIXTYPEMASK) != rwMATRIXTYPEORTHONORMAL)
            RwMatrixOrthoNormalize(&cachedMatrix, &cachedMatrix);

        if (pClump)
            cachedObject = reinterpret_cast<RwObject *>(pClump);
        else
            cachedObject = pObject;
        cachedFrameId = renderFrame;
        cachedFrame = pViewFrame;
    }

    outMatrix = cachedMatrix;
}

// The environment-map material pipeline registers the callbacks at 0x008A3140,
// 0x008A3148 and 0x008A3150. The callback names are invented.

// the environment-map pipelines BuildingPipelines_overlay.cpp creates: the day/night material and atomic ones, and
// the other material and atomic ones (CustomBuildingRenderer.cpp sets that material pipeline)
RxPipeline *gBuildingDNEnvMapMatPipeline;
RxPipeline *gBuildingDNEnvMapObjPipeline;
// the material pipelines' clusters (BuildingPipelines_overlay.cpp sets them up)
PS2MaterialCluster gBuildingDNEnvMapPositionCluster;
PS2MaterialCluster gBuildingDNEnvMapTexCoordCluster;
PS2MaterialCluster gBuildingDNEnvMapColourCluster;
PS2MaterialCluster gBuildingDNEnvMapNormalCluster;

struct BuildingMatFXEnvMapData
{
    RwFrame *frame;
    RwTexture *texture;
};

extern RwInt32 MatFXMaterialDataOffset;

static inline void SetBuildingEnvMapTextureForMaterial(RpMaterial *pMaterial, RwTexture *pTexture)
{
    CustomEnvMapPipeMaterialData *pData = CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
    {
        if (!pTexture)
            pData->pEnvTexture = pMaterial
                ? (*RWPLUGINOFFSET(BuildingMatFXEnvMapData *, pMaterial, MatFXMaterialDataOffset))->texture : NULL;
        else
            pData->pEnvTexture = pTexture;
        RwTexture *pEnvTexture = pData->pEnvTexture;
        if (pEnvTexture)
        {
            RwTextureSetAddressing(pEnvTexture, rwTEXTUREADDRESSWRAP);
            RwTextureSetFilterMode(pEnvTexture, rwFILTERLINEAR);
        }
    }
}

#pragma push
#pragma auto_inline on
// These callbacks embed the shared mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "PS2BuildingAtomicSetup.h"

#pragma pop

// what follows a mesh's RwResEntry: the counts of the DMA chains that reference its instance data
struct PS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
};

// a DMA quadword written a word or a float at a time
union BuildingEnvMapDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
extern "C" void _rwDMAAddPURef(PS2AllResEntryHeader *header);
extern "C" void skyTexCachePrefetchRaster(RwRaster *raster);
extern "C" RwBool skyTexCacheAccessRaster(RwRaster *raster, RwBool wait);
extern "C" void _rpMeshPS2AllMatColourUpload(const RwRGBA *colour, RwReal scale);
extern "C" void _rpMeshPS2AllSurfacePropertiesUpload(const RwSurfaceProperties *surfProps, RwReal extra);
#include <sky2.h>
extern void SetVehiclePipelineTextureState(RwTexture *texture);
extern RwUInt128 *_rwDMAPktPtr;
extern RwRaster *skyTextureRaster;
extern RwBool skyVertexAlpha;
extern RwInt32 skyCullMode;
extern RwBool skyTSClipperMode;
extern RwBool skyTLClipperMode;
extern RwUInt32 skyUserSwitch1;
extern RwUInt32 skyUserSwitch2;
extern void *skyUploadedCode;
extern long skyFogcol;
extern long skyTex1_1;
extern long skyAlpha_1;
extern long gEnvMapSavedTest1;
extern long gEnvMapSavedAlpha1;
extern long gEnvMapSavedFogCol;
extern RwUInt128 gifTag128;
extern RwUInt128 skyClipVect1;
extern RwUInt128 skyClipVect2;
extern RwUInt128 skyCClipVect1;
extern RwUInt128 skyCClipVect2;
// the environment map's intensity, the day/night pipeline's and the other's (0x668830, 0x668834)
RwReal gBuildingDNEnvMapIntensity = 1.0f;
RwReal gBuildingEnvMapIntensity = 1.0f;
extern "C" RwRGBA gBuildingAmbientColour;
extern "C" RwRGBA gBuildingDNAmbientColour;

static inline RwRGBA GetBuildingAmbientColour(RwBool dayNight)
{
    if (dayNight)
        return gBuildingDNAmbientColour;
    return gBuildingAmbientColour;
}

#define ADD_TO_PKT(q) (*_rwDMAPktPtr = (q), _rwDMAPktPtr++)

RwTexture *GetBuildingDNEnvMapTexture(RpMaterial *pMaterial);
RwFrame *GetBuildingDNEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix);
RwFrame *GetBuildingEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix);
RwTexture *GetBuildingEnvMapTexture(RpMaterial *pMaterial);
// The two environment-map material pipelines' bridge callbacks: the base texture goes to GS context 1 and the
// environment map to context 2, and VU1 gets the camera-space matrix with the map's intensity and shininess and its
// scale. The rest is RenderWare's default bridge, each of its upload macros a block with its own tmp/tmp1/ltmp. Name
// invented.
static inline RwBool BuildingEnvMapBridge(RxPS2AllPipeData *pData, RwBool dayNight)
{
    RpMaterial *pMaterial = pData->mesh->material;
    CustomEnvMapPipeMaterialData *pEnvData = ENVMAPPIPEDATAPTR(pMaterial);
    RwUInt64 tex0 = 0;
    RwUInt64 envTex0 = 0;
    uint32 tex0High, tex0Low;
    RwReal shininess, intensity;

    // the GS state the post-mesh callback puts back
    gEnvMapSavedTest1 = skyTest_1;
    gEnvMapSavedAlpha1 = skyAlpha_1;
    gEnvMapSavedFogCol = skyFogcol;

    // the base texture in context 1, the environment map in context 2
    RwTexture *pTexture = pData->texture;
    if (pTexture)
    {
        skyTexCachePrefetchRaster(pTexture->raster);
        skyTexCacheAccessRaster(pTexture->raster, FALSE);
        skyTexGetTex0(pTexture->raster, &tex0High, &tex0Low);
        tex0 = ((RwUInt64)tex0High << 32) | tex0Low;
    }
    RwTexture *pEnvTexture = dayNight ? GetBuildingDNEnvMapTexture(pMaterial) : GetBuildingEnvMapTexture(pMaterial);
    if (pEnvTexture)
    {
        skyTexCachePrefetchRaster(pEnvTexture->raster);
        skyTexCacheAccessRaster(pEnvTexture->raster, TRUE);
        skyTexGetTex0(pEnvTexture->raster, &tex0High, &tex0Low);
        envTex0 = ((RwUInt64)tex0High << 32) | tex0Low;
    }
    SetVehiclePipelineTextureState(pTexture);
    if (pTexture || pEnvTexture)
        skyTextureRaster = (RwRaster *)-1;

    // start the VIF uploads
    {
        RwUInt32 numInitialQW = dayNight ? 34 : 33;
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

    // the environment map's constants
    {
        RwUInt128 *pDma;
        RwUInt64 tmp, tmp1;
        RwUInt128 ltmp;
        RwReal scale[4];
        RwMatrix matrix;
        BuildingEnvMapDmaPacket packet;

        shininess = pEnvData->GetfShininess();
        intensity = dayNight ? gBuildingDNEnvMapIntensity : gBuildingEnvMapIntensity;
        if (dayNight)
            GetBuildingDNEnvMapViewMatrix((const BuildingPipelineObjectData *)pData, NULL, &matrix);
        else
            GetBuildingEnvMapViewMatrix((const BuildingPipelineObjectData *)pData, NULL, &matrix);
        scale[0] = 0.0f;
        scale[1] = 0.0f;
        scale[2] = pEnvData->GetfEnvScaleX();
        scale[3] = pEnvData->GetfEnvScaleY();
        RwUInt32 primType = pData->primType;
        RwUInt32 fog = pData->transType & 1;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = dayNight ? 0x6C0D03C3 : 0x6C0C03C4;
        *pDma++ = packet.qword;

        // the day/night balance and how dry the roads are
        if (dayNight)
        {
            packet.real[0] = CCustomBuildingDNPipeline::GetDNBalanceParam();
            packet.real[1] = 1.0f - CWeather::WetRoads;
            *pDma++ = packet.qword;
        }

        // the ambient colour
        RwRGBA ambient = GetBuildingAmbientColour(dayNight);
        packet.real[0] = ambient.red / 255.1f;
        packet.real[1] = ambient.green / 255.1f;
        packet.real[2] = ambient.blue / 255.1f;
        packet.word[3] = 0;
        *pDma++ = packet.qword;

        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        // A+D: FOGCOL, then the environment map's TEX0_2
        MAKE128(ltmp, 0x3DL, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x7L, envTex0);
        *pDma++ = ltmp;

        tmp = ((RwUInt64)0x10000000 << 32) | 0x8002;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        // A+D: FOGCOL back, then the base texture's TEX0_1
        MAKE128(ltmp, 0x3DL, skyFogcol);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x6L, tex0);
        *pDma++ = ltmp;

        // the vertices' GIF tag: PRE, 3 registers (ST, RGBAQ, XYZF2) and the PRIM's IIP, TME, ABE and CTXT (context 2),
        // with FGE from the transform type. The PRIM is worked out in 64 bits and shifted as a 32-bit word (0x0052A0D0)
        tmp = ((RwUInt64)((RwUInt32)((RwUInt64)(fog << 5) | 0x258 | (RwUInt64)primType) << 15) | 0x30004000) << 32;
        tmp1 = 0x412;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        // the matrix's rows with the map's intensity and shininess in their w, then the map's scale
        ltmp = *(RwUInt128 *)&matrix.right;
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&matrix.up;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&intensity << 32) | *(RwUInt32 *)&matrix.up.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp = *(RwUInt64 *)&matrix.at;
        tmp1 = ((RwUInt64)*(RwUInt32 *)&shininess << 32) | *(RwUInt32 *)&matrix.at.z;
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;
        tmp1 = *(RwUInt64 *)&scale[2];
        tmp = *(RwUInt64 *)&scale[0];
        MAKE128(ltmp, tmp1, tmp);
        *pDma++ = ltmp;

        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0;
        packet.word[3] = 0x50000004;
        *pDma++ = packet.qword;
        // A+D: context 2's ALPHA_2 (Cs * 127 / 128 + Cd), CLAMP_2 and TEST_2
        tmp = ((RwUInt64)0x10000000 << 32) | 0x8003;
        MAKE128(ltmp, 0xEL, tmp);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x43L, ((RwUInt64)0x7F << 32) | 0x68);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x9L, 0L);
        *pDma++ = ltmp;
        MAKE128(ltmp, 0x48L, 0x50002L);
        *pDma++ = ltmp;
        _rwDMAPktPtr = pDma;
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

    if (skyCullMode == 1)
        skyUserSwitch2 = 0;
    else
        skyUserSwitch2 = 1;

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
    pData->vu1CodeIndex = 0;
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
    {
        PS2AllResEntryHeader *pHeader = (PS2AllResEntryHeader *)(*pData->cacheEntryRef + 1);
        RwUInt128 ltmp;
        RwUInt64 tmp = ((RwUInt64)(RwUInt32)pHeader->data << 32) | 0x50000000;
        RwUInt64 tmp1 = (((RwUInt64)pData->matPvtData->vifOffset | 0x02000000) << 32) | 0x03000000;
        MAKE128(ltmp, tmp1, tmp);
        ADD_TO_PKT(ltmp);

        // the instance data is referenced by one more DMA chain: counted with interrupts off
        DI();
        pHeader->refCnt++;
        EI();
        pHeader->clrCnt++;
        if (pHeader->clrCnt == 1)
            _rwDMAAddPURef(pHeader);
    }
    return TRUE;
}

RwFrame *GetBuildingDNEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix)
{
    GetBuildingEnvMapViewMatrixCached<TRUE>(pData, pViewFrame, *pMatrix);
    return pViewFrame;
}

// The day/night environment-map material pipeline registers these callbacks at 0x008A31F0, 0x008A31F8 and 0x008A3200.
// Callback names are invented.
RwBool BuildingDNEnvMapInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingDNEnvMapPostMesh(RxPS2AllPipeData *)
{
    RestoreEnvMapGSState();
    return TRUE;
}

RwBool BuildingDNEnvMapInstance(RxPS2AllPipeData *pData)
{
    DebugPipelineMeshInstance(pData, "CVBuildingDNEnvMapPipe");
    return FALSE;
}

// Registered by the day/night environment-map pipeline definition at 0x008A31FC. Name invented.
RwBool BuildingDNEnvMapBridgeCallBack(RxPS2AllPipeData *pData)
{
    return BuildingEnvMapBridge(pData, TRUE);
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)
// Registered by the INIT pipeline definition at 0x008A3218. Name inferred.
RwBool BuildingDayNightEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop

void SetBuildingDNEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    SetBuildingEnvMapTextureForMaterial(pMaterial, pTexture);
}

RwTexture *GetBuildingDNEnvMapTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;
    return NULL;
}

RpMaterial *BuildingDNEnvMapMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && gBuildingDNEnvMapMatPipeline)
    {
        pMaterial->pipeline = gBuildingDNEnvMapMatPipeline;
        return pMaterial;
    }
    return NULL;
}

// the other pair: after GetBuildingDNEnvMapViewMatrix's cached view, as the original's .sbss has them (66c91c)
RxPipeline *gBuildingEnvMapMatPipeline;
RxPipeline *gBuildingEnvMapObjPipeline;
// and its clusters, after GetBuildingDNEnvMapViewMatrix's cached matrix in the original's .bss
PS2MaterialCluster gBuildingEnvMapPositionCluster;
PS2MaterialCluster gBuildingEnvMapTexCoordCluster;
PS2MaterialCluster gBuildingEnvMapColourCluster;
PS2MaterialCluster gBuildingEnvMapNormalCluster;

// The environment-map material pipeline's VU programs (the one that isn't day/night's, 0x53F2008D), one a sky
// transform (0x006293E0, the program table its VU code block at 0x0066A608 gives with 32 slots):
// BuildingPipelines_overlay.cpp sets the ones it draws with. Name invented. Defined after the day-night
// pipeline's functions: the original's .data has it after their literal (CVBuildingDNEnvMapPipe)
const RwUInt32 *gBuildingEnvMapVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

RwFrame *GetBuildingEnvMapViewMatrix(const BuildingPipelineObjectData *pData, RwFrame *pViewFrame, RwMatrix *pMatrix)
{
    GetBuildingEnvMapViewMatrixCached<FALSE>(pData, pViewFrame, *pMatrix);
    return pViewFrame;
}

RwBool BuildingEnvMapInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingEnvMapPostMesh(RxPS2AllPipeData *)
{
    RestoreEnvMapGSState();
    return TRUE;
}

RwBool BuildingEnvMapInstance(RxPS2AllPipeData *pData)
{
    DebugPipelineMeshInstance(pData, "CVBuildingEnvMapPipe");
    return FALSE;
}

// Registered by the environment-map pipeline definition at 0x008A314C. Name invented.
RwBool BuildingEnvMapBridgeCallBack(RxPS2AllPipeData *pData)
{
    return BuildingEnvMapBridge(pData, FALSE);
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)
// Registered by the INIT pipeline definition at 0x008A3168. Name inferred.
RwBool BuildingEnvMapAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop

void SetBuildingEnvMapTexture(RpMaterial *pMaterial, RwTexture *pTexture)
{
    SetBuildingEnvMapTextureForMaterial(pMaterial, pTexture);
}

RwTexture *GetBuildingEnvMapTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (pData)
        return pData->pEnvTexture;
    return NULL;
}

// The environment-map material pipeline is used when the geometry supplies normals (CustomBuildingRenderer.cpp's
// SetupPipelines calls it); the original has it last in this file (0x52BFE0)
RpMaterial *BuildingEnvMapMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && gBuildingEnvMapMatPipeline)
    {
        pMaterial->pipeline = gBuildingEnvMapMatPipeline;
        return pMaterial;
    }

    return NULL;
}
