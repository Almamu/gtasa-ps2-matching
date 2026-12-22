#pragma once

// The building material pipelines' bridge callbacks (CustomBuildingPipeline.cpp's and CustomBuildingDNPipeline.cpp's):
// RenderWare's default bridge with VU1's constants (the ambient colour, and the day/night balance) after the VIF
// uploads start. Each of RenderWare's upload macros is a block with its own tmp/tmp1/ltmp, as in
// BuildingUVAPipelinePS2.cpp's bridges. The car pipelines' bridges and the sprite pipelines' (SpritePipelinePS2.cpp)
// use the same pieces
#include "../PS2VertexADC.h"
#include "../../RwStuff/PS2GSState.h"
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

// what follows a mesh's RwResEntry: the counts of the DMA chains that reference its instance data
struct PS2AllResEntryHeader
{
    RwInt32 refCnt;
    RwInt32 clrCnt;
    RwUInt128 *data;
};

// a DMA quadword written a word or a float at a time
union BuildingDmaPacket
{
    RwUInt128 qword;
    RwUInt32 word[4];
    RwReal real[4];
};

// the morph targets the instance data was made from, after the signature (BuildingMeshInstance in
// PS2BuildingAtomicSetup.h), which the instance callbacks record (the building ones and CarFXRenderer.cpp's). Name
// invented
struct BuildingInstanceMorphTargets
{
    RwUInt32 reserved0[9];
    RwInt32 startMorphTarget;
    RwInt32 endMorphTarget;
    RwInt32 numMorphTargets;
};

// a position in the building pipeline's fixed point (1/128), rounded to the nearest. Name invented
static inline RwInt16 BuildingFixedPosition(RwReal value)
{
    RwInt16 fixed = (RwInt16)(128.0f * value + 0.5f);
    if (fixed < 0)
        fixed--;
    return fixed;
}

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

// the texture's uploads
static inline void BuildingBridgeTexture(RxPS2AllPipeData *pData)
{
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
}

// RenderWare's default bridge from the GIF tag to the surface properties
static inline void BuildingBridgeMaterial(RxPS2AllPipeData *pData)
{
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
}

// the camera's switch for VU1, which the building bridges set ahead of the clipping information (the car pipelines'
// bridges, CarFXRenderer.cpp's and VehiclePipelinePS2.cpp's, leave it as it is)
static inline void BuildingBridgeCameraSwitch()
{
    if (skyCullMode == 1)
        skyUserSwitch2 = 0;
    else
        skyUserSwitch2 = 1;
}

// RenderWare's default bridge's clipping information and texture state
static inline void BuildingBridgeClipping(RxPS2AllPipeData *pData)
{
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
}

// RenderWare's default bridge's VU1 code upload, for the code the caller chose in pData->vu1CodeIndex
static inline void BuildingBridgeCode(RxPS2AllPipeData *pData)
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

// RenderWare's default bridge's end of the VIF uploads
static inline RwBool BuildingBridgeEnd(RxPS2AllPipeData *pData)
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
    return TRUE;
}
