#include "Game/Maths/Vector.h"
#include "PS2Im3D.h"
#include "../Pipes/MBR/PS2BuildingBridge.h"
#include <libgraph.h>

union PS2WaterDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

extern RwUInt128 *_rwDMAPktPtr;
extern "C" RwBool _rwDMAOpenVIFPkt(RwUInt32 flags, RwInt32 count);
RwReal gWaterWavesFadeStartSq;  // (CWaterLevel::RenderWater sets it)
// the setup packet's wave parameters (CWaterLevel::RenderWater sets them), 1.0 to begin with (0x667D40-0x667D64)
RwReal gWaterBigWavesFreq = 1.0f, gWaterBigWavesPhase = 1.0f, gWaterSmallWaves1Freq = 1.0f, gWaterSmallWaves1Phase = 1.0f;
RwReal gWaterSmallWaves2Freq = 1.0f, gWaterSmallWaves2Phase = 1.0f, gWaterBigWavesAmpl = 1.0f, gWaterSmallWaves1Ampl = 1.0f, gWaterSmallWaves2Ampl = 1.0f, gWaterWavesFadeEndSq = 1.0f;
// The setup packet reads the camera position saved by CWaterLevel::RenderWater.
CVector gWaterCameraPos(0.0f, 0.0f, 0.0f);

// 0x003C5D70, name invented
RwBool8 PS2WaterWriteSetupPacket()
{
    const RwBool8 available = _rwDMAOpenVIFPkt(0, 7);
    if (available)
    {
        PS2WaterDmaPacket packet;
        const RwUInt32 dmaTagCnt = 1u << 28;
        const RwUInt32 vifStCycl4 = (1u << 24) | (4u << 8) | 4;
        const RwUInt32 vifUnpackV4_32 = 0x6Cu << 24;
        const RwUInt32 vuConstantsAddress = 0x3C5;
        packet.word[0] = dmaTagCnt | 5;
        packet.word[1] = 0;
        packet.word[2] = vifStCycl4;
        packet.word[3] = vifUnpackV4_32 | (5u << 16) | vuConstantsAddress;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.real[0] = gWaterBigWavesFreq;
        packet.real[1] = gWaterBigWavesPhase;
        packet.real[2] = gWaterSmallWaves1Freq;
        packet.real[3] = gWaterSmallWaves1Phase;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        const RwReal blendEndSq = gWaterWavesFadeEndSq;
        const RwReal blendRangeSq = blendEndSq - gWaterWavesFadeStartSq;
        packet.real[0] = blendEndSq / blendRangeSq;
        packet.real[1] = -1.0f / blendRangeSq;
        packet.real[2] = gWaterSmallWaves2Freq;
        packet.real[3] = gWaterSmallWaves2Phase;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.real[0] = gWaterBigWavesAmpl;
        packet.real[1] = gWaterSmallWaves1Ampl;
        packet.real[2] = gWaterSmallWaves2Ampl;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        packet.real[0] = gWaterCameraPos.x;
        packet.real[1] = gWaterCameraPos.y;
        packet.real[2] = gWaterCameraPos.z;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;

        // The packed GIFtag lists ST, RGBAQ and XYZF2 for each of the triangle's three vertices.
        const RwUInt32 gsST = 2;
        const RwUInt32 gsRGBAQ = 1;
        const RwUInt32 gsXYZF2 = 4;
        const RwUInt32 vertexRegisters = gsST | (gsRGBAQ << 4) | (gsXYZF2 << 8);
        const RwUInt32 packedRegistersLow = vertexRegisters | (vertexRegisters << 12) | (vertexRegisters << 24);
        const RwUInt64 prim = 3 | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 6);
        const RwUInt64 packedRegisterCount = 9;
        const RwUInt64 pre = 1;
        // TODO(#692) Recover the original quadword GIFtag type and low-half assignment.
        const RwUInt128 gifTag = (packedRegisterCount << 60) | (prim << 47) | (pre << 46);
        packet.dword[1] = packedRegistersLow | (static_cast<RwUInt64>(gsXYZF2) << 32);
        packet.dword[0] = gifTag;
        *_rwDMAPktPtr = packet.qword;
        _rwDMAPktPtr++;
    }
    return available;
}

extern RwInt32 gPS2WaterProgram; // the VU1 program, PS2WaterPacketBuffer.cpp's PS2WaterProgram

// 0x003C5F20, name invented: the water material pipeline's bridge (ImmediateModePipelines_overlay.cpp's), the sprite
// bridges' (SpritePipelinePS2.cpp) without a texture of its own
RwBool PS2WaterBridgeCallBack(RxPS2AllPipeData *pData)
{
    PS2WaterWriteSetupPacket();
    // alpha test: pass from 0x40 up, the rest only writes the frame buffer
    RwUInt32 alphaTest = SCE_GS_SET_TEST(1, SCE_GS_ALPHA_GEQUAL, 0x40, SCE_GS_AFAIL_FB_ONLY, 0, 0, 0, 0);
    skyTest_1 = (skyTest_1 & ~0xFFFF) | alphaTest;
    // start the VIF uploads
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
    BuildingBridgeMaterial(pData);
    BuildingBridgeClipping(pData);
    pData->vu1CodeIndex = gPS2WaterProgram;
    BuildingBridgeCode(pData);
    RwResEntry *pEntry = *pData->cacheEntryRef;
    ((PS2AllResEntryHeader *)(pEntry + 1))->clrCnt = 1;
    return BuildingBridgeEnd(pData);
}
