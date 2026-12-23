#include "CustomBuildingDNPipeline.h"
#include "../../Renderer/weather.h"

#include <rpworld.h>
#include <eekernel.h>
// eekernel.h maps DI and EI onto the kernel's DIntr and EIntr calls, but the bridges inline DI's loop and EI, as
// BuildingEnvMapPipelinePS2.cpp has them
#undef DI
#undef EI
#define EI()                    __asm__ volatile("ei")
// TODO(#1424) DI() keeps the Status mask in a local, as Sony's own interrupt-disable code does (see
// BuildingEnvMapPipelinePS2.cpp)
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

// the UV-animated pipelines BuildingPipelines_overlay.cpp creates: each material pipeline with its atomic one after it
RxPipeline *gBuildingDNUVAMatPipeline;
RxPipeline *gBuildingDNUVAObjPipeline;
RxPipeline *gBuildingUVAMatPipeline;
RxPipeline *gBuildingUVAObjPipeline;

extern const RwUInt32 vu_005D8120[];

// the material pipelines' VU program tables (32 slots, the first 16 the default program to begin with), in main's
// .data: BuildingPipelines_overlay.cpp's material pipeline functions set the programs they draw with
const RwUInt32 *gBuildingDNUVAVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

// the material pipelines' clusters (BuildingPipelines_overlay.cpp sets them up)
PS2MaterialCluster gBuildingDNUVAPositionCluster;
PS2MaterialCluster gBuildingDNUVATexCoordCluster;
PS2MaterialCluster gBuildingDNUVAColourCluster;
PS2MaterialCluster gBuildingUVAPositionCluster;
PS2MaterialCluster gBuildingUVATexCoordCluster;
PS2MaterialCluster gBuildingUVAColourCluster;

// what follows a mesh's RwResEntry: the counts of the DMA chains that reference its instance data
struct PS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
};

// a DMA quadword written a word or a float at a time
union BuildingUVADmaPacket
{
    RwUInt128 qword;
    RwUInt32 word[4];
    RwReal real[4];
};

// MatFX's UV transform effect data, first in a material's MatFX data: the matrices the UV animation sets
struct BuildingMatFXUVAnimData
{
    RwMatrix *baseTransform;
    RwMatrix *dualTransform;
};

extern RwInt32 MatFXMaterialDataOffset;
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
extern "C" RwRGBA gBuildingAmbientColour;
extern "C" RwRGBA gBuildingDNAmbientColour;

static inline RwRGBA GetBuildingUVAAmbientColour(RwBool dayNight)
{
    if (dayNight)
        return gBuildingDNAmbientColour;
    return gBuildingAmbientColour;
}

#define ADD_TO_PKT(q) (*_rwDMAPktPtr = (q), _rwDMAPktPtr++)

// The two UV-animated material pipelines' bridge callbacks: VU1 gets the ambient colour and the UV transform's 2D
// part (the day/night pipeline also its balance and how dry the roads are). The rest is RenderWare's default bridge,
// each of its upload macros a block with its own tmp/tmp1/ltmp. Name invented.
static inline RwBool BuildingUVABridge(RxPS2AllPipeData *pData, RwBool dayNight)
{
    RwMatrix *pUVMatrix = (*RWPLUGINOFFSET(BuildingMatFXUVAnimData *, pData->mesh->material, MatFXMaterialDataOffset))
                              ->baseTransform;
    RwMatrix identity;
    if (!pUVMatrix)
    {
        RwMatrixSetIdentity(&identity);
        pUVMatrix = &identity;
    }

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
        RwUInt32 numInitialQW = 19;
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

    // the UV transform's constants
    {
        RwUInt128 *pDma;
        BuildingUVADmaPacket packet;

        pDma = _rwDMAPktPtr;
        // STCYCL 4/4 and an UNPACK V4-32 of the constants to VU1 memory
        packet.word[0] = 0;
        packet.word[1] = 0;
        packet.word[2] = 0x01000404;
        packet.word[3] = 0x6C0303CD;
        *pDma++ = packet.qword;

        // the day/night balance and how dry the roads are, with the UV translation
        if (dayNight)
        {
            packet.real[0] = CCustomBuildingDNPipeline::GetDNBalanceParam();
            packet.real[1] = 1.0f - CWeather::WetRoads;
            packet.real[2] = pUVMatrix->pos.x;
            packet.real[3] = pUVMatrix->pos.y;
            *pDma++ = packet.qword;
        }

        // the ambient colour
        RwRGBA ambient = GetBuildingUVAAmbientColour(dayNight);
        packet.real[0] = ambient.red / 255.1f;
        packet.real[1] = ambient.green / 255.1f;
        packet.real[2] = ambient.blue / 255.1f;
        *pDma++ = packet.qword;

        // the UV transform's rows
        packet.real[0] = pUVMatrix->right.x;
        packet.real[1] = pUVMatrix->right.y;
        packet.real[2] = pUVMatrix->up.x;
        packet.real[3] = pUVMatrix->up.y;
        *pDma++ = packet.qword;
        if (!dayNight)
        {
            packet.real[0] = pUVMatrix->pos.x;
            packet.real[1] = pUVMatrix->pos.y;
            *pDma++ = packet.qword;
        }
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

#pragma push
#pragma auto_inline on
// The atomic setups embed the shared mesh-cache and clip-mode helpers.
#pragma inline_depth(3)
#include "PS2BuildingAtomicSetup.h"
#pragma pop

// The callback and material setup names in this file are invented.
RwBool BuildingDNUVAInstance(RxPS2AllPipeData *pData)
{
    DebugPipelineMeshInstance(pData, "CVBuildingDNUVAPipe");
    return FALSE;
}

// Registered by the day/night UV-animated pipeline definition at 0x008A335C. Name invented.
RwBool BuildingDNUVABridgeCallBack(RxPS2AllPipeData *pData)
{
    return BuildingUVABridge(pData, TRUE);
}

// The day/night UV pipeline registers these callbacks at 0x8A3350, 0x8A3358 and 0x8A3360.
RwBool BuildingDNUVAInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingDNUVAPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)
// Registered by the INIT pipeline definition at 0x008A3378. Name inferred.
RwBool BuildingDayNightUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop

// This material setup is used for UV animation with extra vertex colours (0x4BFDE4).
RpMaterial *BuildingDNUVAMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && gBuildingDNUVAMatPipeline)
    {
        pMaterial->pipeline = gBuildingDNUVAMatPipeline;
        return pMaterial;
    }

    return NULL;
}

// the UVA pipeline's VU program table, after the day-night pipeline's functions: the original's .data has it after
// their literal (CVBuildingDNUVAPipe), as Metrowerks writes a file's data in definition order
const RwUInt32 *gBuildingUVAVUPrograms[32] = {
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120,
    vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120, vu_005D8120
};

RwBool BuildingUVAInstance(RxPS2AllPipeData *pData)
{
    DebugPipelineMeshInstance(pData, "CVBuildingUVAPipe");
    return FALSE;
}

// Registered by the UV-animated pipeline definition at 0x008A32AC. Name invented.
RwBool BuildingUVABridgeCallBack(RxPS2AllPipeData *pData)
{
    return BuildingUVABridge(pData, FALSE);
}

// The UV pipeline registers the corresponding callbacks at 0x8A32A0, 0x8A32A8 and 0x8A32B0.
RwBool BuildingUVAInstanceTest(RxPS2AllPipeData *pData)
{
    return RpMeshPS2AllMeshInstanceTestCallBack(pData);
}

RwBool BuildingUVAPostMesh(RxPS2AllPipeData *)
{
    return TRUE;
}

#pragma push
#pragma auto_inline on
#pragma inline_depth(3)
// Registered by the INIT pipeline definition at 0x008A32C8. Name inferred.
RwBool BuildingUVAtomicPipelineSetup(rwPS2AllPipeData *pData, RwMatrix **matrix)
{
    return SetupBuildingAtomic(pData, matrix);
}
#pragma pop

// CustomBuildingMaterialSetupCB uses this for UV-animated materials without extra vertex colours
// (0x4BFDF8). The pipeline identifies itself as CVBuildingUVAPipe (0x58AEC0).
RpMaterial *BuildingUVAMaterialSetPipeline(RpMaterial *pMaterial)
{
    if (pMaterial && gBuildingUVAMatPipeline)
    {
        pMaterial->pipeline = gBuildingUVAMatPipeline;
        return pMaterial;
    }

    return NULL;
}
