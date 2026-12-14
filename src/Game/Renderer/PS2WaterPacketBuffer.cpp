#include <rpworld.h>

#include "Game/Maths/Vector.h"
#include "Game/Maths/Vector2D.h"
#include "color.h"
#include "PS2Im3D.h"

enum
{
    WATER_PACKET_FLAT_TRIANGLE = 0,
    WATER_PACKET_DETAILED_TRIANGLE = 1,
    WATER_PACKET_FLAT_RECTANGLE = 2,
    WATER_PACKET_DETAILED_RECTANGLE = 3,
};

// The water packet slots start at 0x10 and are 0x60 bytes each (0x003C5950).
// The type, buffer, and function names are inferred from the PS2 callers.
struct PS2WaterPacketBuffer
{
    Int32 count;
    UInt32 headerPadding[3];
    UInt32 packets[24][24];
    Int32 mode;

    PS2WaterPacketBuffer() : count(0), mode(WATER_PACKET_FLAT_RECTANGLE) {}

    void SetMode(Int32 requestedMode);
    void *Reserve(Int32 requested);
    void Commit(Int32 expectedMode, Int32 written);
    void Flush();
};

struct PS2FlatWaterTrianglePacket
{
    CVector2D origin;
    CVector2D extents;
    CVector2D textureOrigin;
    CVector2D textureExtents;
    CRGBA colour;
    UInt32 padding[3];
    CVector heights;
    UInt32 heightPadding;
};

struct PS2DetailedWaterTrianglePacket
{
    CVector2D origin;
    CVector2D extents;
    CVector2D textureOrigin;
    CVector2D textureStep;
    CRGBA colour;
    UInt32 padding[3];
    CVector heights;
    float heightPadding;
    CVector smallWaves;
    float smallWavePadding;
    CVector bigWaves;
    float bigWavePadding;
};

struct PS2FlatWaterRectanglePacket
{
    CVector2D origin;
    CVector2D extents;
    CVector2D textureOrigin;
    CVector2D textureExtents;
    CRGBA colour;
    UInt32 padding[3];
    CVector2D firstHeights;
    CVector2D lastHeights;
};

struct PS2DetailedWaterRectanglePacket
{
    CVector2D origin;
    CVector2D extents;
    CVector2D textureOrigin;
    CVector2D textureStep;
    CRGBA colour;
    UInt32 padding[3];
    CVector2D firstHeights;
    CVector2D lastHeights;
    CVector2D firstSmallWaves;
    CVector2D lastSmallWaves;
    CVector2D firstBigWaves;
    CVector2D lastBigWaves;
};

PS2WaterPacketBuffer gPS2WaterPacketBuffer;

void AddPS2FlatWaterTriangle(const CVector2D &origin, const CVector2D &extents, const CVector2D &textureOrigin,
                             const CVector2D &textureExtents, const CRGBA &colour, const CVector &heights)
{
    gPS2WaterPacketBuffer.SetMode(WATER_PACKET_FLAT_TRIANGLE);
    PS2FlatWaterTrianglePacket *packet = static_cast<PS2FlatWaterTrianglePacket *>(gPS2WaterPacketBuffer.Reserve(1));
    packet->origin = origin;
    packet->extents = extents;
    packet->textureOrigin = textureOrigin;
    packet->textureExtents = textureExtents;
    packet->colour = colour;
    packet->heights = heights;
    packet->heightPadding = 0;
    gPS2WaterPacketBuffer.Commit(WATER_PACKET_FLAT_TRIANGLE, 1);
}

// Detailed triangles use the absolute half-extents for the texture step (0x003C56CC).
void AddPS2DetailedWaterTriangle(const CVector2D &origin, const CVector2D &extents, const CVector2D &textureOrigin,
                                const CVector2D &textureExtents, const CRGBA &colour, const CVector &heights,
                                const CVector &smallWaves, const CVector &bigWaves)
{
    gPS2WaterPacketBuffer.SetMode(WATER_PACKET_DETAILED_TRIANGLE);
    PS2DetailedWaterTrianglePacket *packet = static_cast<PS2DetailedWaterTrianglePacket *>(gPS2WaterPacketBuffer.Reserve(1));
    packet->origin = origin;
    const float halfWidth = 0.5f * static_cast<Int32>(extents.x);
    const float halfHeight = 0.5f * static_cast<Int32>(extents.y);
    const float width = CMaths::Abs(halfWidth);
    const float height = CMaths::Abs(halfHeight);
    packet->extents.Set(halfWidth, halfHeight);
    packet->textureOrigin = textureOrigin;
    packet->textureStep.x = textureExtents.x / width;
    packet->textureStep.y = textureExtents.y / height;
    packet->colour = colour;
    packet->heights = heights;
    packet->heightPadding = 0.0f;
    packet->smallWaves = smallWaves;
    packet->smallWavePadding = 0.0f;
    packet->bigWaves = bigWaves;
    packet->bigWavePadding = 0.0f;
    gPS2WaterPacketBuffer.Commit(WATER_PACKET_DETAILED_TRIANGLE, 1);
}

void AddPS2FlatWaterRectangle(const CVector2D &origin, const CVector2D &extents, const CVector2D &textureOrigin,
                             const CVector2D &textureExtents, const CRGBA &colour, const CVector2D &firstHeights,
                             const CVector2D &lastHeights)
{
    gPS2WaterPacketBuffer.SetMode(WATER_PACKET_FLAT_RECTANGLE);
    PS2FlatWaterRectanglePacket *packet = static_cast<PS2FlatWaterRectanglePacket *>(gPS2WaterPacketBuffer.Reserve(1));
    packet->origin = origin;
    packet->extents = extents;
    packet->textureOrigin = textureOrigin;
    packet->textureExtents = textureExtents;
    packet->colour = colour;
    packet->firstHeights = firstHeights;
    packet->lastHeights = lastHeights;
    gPS2WaterPacketBuffer.Commit(WATER_PACKET_FLAT_RECTANGLE, 1);
}

// The PS2 truncates extents to whole units before halving them for the detailed packet.
void AddPS2DetailedWaterRectangle(const CVector2D &origin, const CVector2D &extents, const CVector2D &textureOrigin,
                                 const CVector2D &textureExtents, const CRGBA &colour, const CVector2D &firstHeights,
                                 const CVector2D &lastHeights, const CVector2D &firstSmallWaves,
                                 const CVector2D &lastSmallWaves, const CVector2D &firstBigWaves,
                                 const CVector2D &lastBigWaves)
{
    gPS2WaterPacketBuffer.SetMode(WATER_PACKET_DETAILED_RECTANGLE);
    PS2DetailedWaterRectanglePacket *packet = static_cast<PS2DetailedWaterRectanglePacket*>(gPS2WaterPacketBuffer.Reserve(1));
    packet->origin = origin;
    packet->extents.x = 0.5f * static_cast<Int32>(extents.x);
    packet->extents.y = 0.5f * static_cast<Int32>(extents.y);
    packet->textureOrigin = textureOrigin;
    const float width = packet->extents.x;
    const float u = textureExtents.x;
    packet->textureStep.x = u / width;
    const float height = packet->extents.y;
    const float v = textureExtents.y;
    packet->textureStep.y = v / height;
    packet->colour = colour;
    packet->firstHeights = firstHeights;
    packet->lastHeights = lastHeights;
    packet->firstSmallWaves = firstSmallWaves;
    packet->lastSmallWaves = lastSmallWaves;
    packet->firstBigWaves = firstBigWaves;
    packet->lastBigWaves = lastBigWaves;
    gPS2WaterPacketBuffer.Commit(WATER_PACKET_DETAILED_RECTANGLE, 1);
}

// Water rendering flushes the global buffer after submitting the frame's queued surfaces (0x00183980).
void FlushPS2WaterPackets()
{
    gPS2WaterPacketBuffer.Flush();
}

struct PS2WaterInstanceData
{
    RwUInt32 privateData[11];
    RpMesh *mesh;
};

// The instancing callback consumes the same 96-byte packet for every water shape (0x003C5B40).
struct PS2WaterInstancePacket
{
    RwReal positionAndExtents[4];
    RwReal textureOriginAndStep[4];
    RwRGBA colour;
    RwUInt32 pad[3];
    RwReal baseHeights[4];
    RwReal smallWaveAmplitudes[4];
    RwReal largeWaveAmplitudes[4];
};

extern const PS2WaterInstancePacket *D_0066C49C;

union PS2PackedWaterWaves
{
    RwReal packed;
    RwUInt32 bits;
};

static const RwUInt32 WATER_WAVE_BITS = 11;
static const RwUInt32 WATER_WAVE_MASK = (1 << WATER_WAVE_BITS) - 1;

static inline RwUInt16 QuantizeWaterWaveAmplitude(RwReal amplitude)
{
    return (RwInt32)(amplitude * 1024.0f) & WATER_WAVE_MASK;
}

static inline RwReal PackWaterWaves(RwReal smallWave, RwReal largeWave)
{
    PS2PackedWaterWaves waves;
    const RwUInt16 smallBits = QuantizeWaterWaveAmplitude(smallWave);
    const RwUInt16 largeBits = QuantizeWaterWaveAmplitude(largeWave);
    // TODO(#662) Recover the original types that emit both masks for each 11-bit field.
    waves.bits = ((smallBits & WATER_WAVE_MASK) << WATER_WAVE_BITS) | (largeBits & WATER_WAVE_MASK);
    return waves.packed;
}

// 0x003C5B40, name invented
RwBool PS2WaterInstance(PS2WaterInstanceData *pData, void **clusters)
{
    RpMesh *pMesh = pData->mesh;
    RwReal *pPositionAndExtents = (RwReal *)clusters[0];
    RwUInt8 *pColour = (RwUInt8 *)clusters[1];
    RwReal *pBaseHeights = (RwReal *)clusters[2];
    RwReal *pPackedWaves = (RwReal *)clusters[3];
    RwReal *pTextureOriginAndStep = (RwReal *)clusters[4];
    const PS2WaterInstancePacket *packet = D_0066C49C;

    for (RwUInt32 i = 0; i < pMesh->numIndices; i++, packet++)
    {
        *pPositionAndExtents++ = packet->positionAndExtents[0];
        *pPositionAndExtents++ = packet->positionAndExtents[1];
        *pPositionAndExtents++ = packet->positionAndExtents[2];
        *pPositionAndExtents++ = packet->positionAndExtents[3];
        *pColour++ = packet->colour.red;
        *pColour++ = packet->colour.green;
        *pColour++ = packet->colour.blue;
        *pColour++ = packet->colour.alpha;
        *pBaseHeights++ = packet->baseHeights[0];
        *pBaseHeights++ = packet->baseHeights[1];
        *pBaseHeights++ = packet->baseHeights[2];
        *pBaseHeights++ = packet->baseHeights[3];
        const RwReal packedWavesX = PackWaterWaves(packet->smallWaveAmplitudes[0], packet->largeWaveAmplitudes[0]);
        const RwReal packedWavesY = PackWaterWaves(packet->smallWaveAmplitudes[1], packet->largeWaveAmplitudes[1]);
        const RwReal packedWavesZ = PackWaterWaves(packet->smallWaveAmplitudes[2], packet->largeWaveAmplitudes[2]);
        const RwReal packedWavesW = PackWaterWaves(packet->smallWaveAmplitudes[3], packet->largeWaveAmplitudes[3]);
        *pPackedWaves++ = packedWavesX;
        *pPackedWaves++ = packedWavesY;
        *pPackedWaves++ = packedWavesZ;
        *pPackedWaves++ = packedWavesW;
        *pTextureOriginAndStep++ = packet->textureOriginAndStep[0];
        *pTextureOriginAndStep++ = packet->textureOriginAndStep[1];
        *pTextureOriginAndStep++ = packet->textureOriginAndStep[2];
        *pTextureOriginAndStep++ = packet->textureOriginAndStep[3];
    }
    D_0066C49C = packet;
    return TRUE;
}

union PS2WaterDmaPacket
{
    RwUInt128 qword;
    RwUInt64 dword[2];
    RwUInt32 word[4];
    RwReal real[4];
};

extern RwUInt128 *D_0066C270;
extern "C" RwBool func_0034E968(RwUInt32 flags, RwInt32 count);
extern RwReal D_0066C488;
extern RwReal D_00667D40, D_00667D44, D_00667D48, D_00667D4C;
extern RwReal D_00667D50, D_00667D54, D_00667D58, D_00667D5C, D_00667D60, D_00667D64;
extern RwV3d D_0083D3B0;

// 0x003C5D70, name invented
RwBool8 PS2WaterWriteSetupPacket()
{
    const RwBool8 available = func_0034E968(0, 7);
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
        *D_0066C270 = packet.qword;
        D_0066C270++;

        packet.real[0] = D_00667D40;
        packet.real[1] = D_00667D44;
        packet.real[2] = D_00667D48;
        packet.real[3] = D_00667D4C;
        *D_0066C270 = packet.qword;
        D_0066C270++;

        const RwReal blendEndSq = D_00667D64;
        const RwReal blendRangeSq = blendEndSq - D_0066C488;
        packet.real[0] = blendEndSq / blendRangeSq;
        packet.real[1] = -1.0f / blendRangeSq;
        packet.real[2] = D_00667D50;
        packet.real[3] = D_00667D54;
        *D_0066C270 = packet.qword;
        D_0066C270++;

        packet.real[0] = D_00667D58;
        packet.real[1] = D_00667D5C;
        packet.real[2] = D_00667D60;
        *D_0066C270 = packet.qword;
        D_0066C270++;

        packet.real[0] = D_0083D3B0.x;
        packet.real[1] = D_0083D3B0.y;
        packet.real[2] = D_0083D3B0.z;
        *D_0066C270 = packet.qword;
        D_0066C270++;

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
        *D_0066C270 = packet.qword;
        D_0066C270++;
    }
    return available;
}

extern RwMatrix *D_0066C490;
extern RxPipeline *gImmediateMode3DAtomicPipeline;

enum PS2WaterShape
{
    WATER_SHAPE_FLAT_TRIANGLE = 1,
    WATER_SHAPE_DETAILED_TRIANGLE,
    WATER_SHAPE_FLAT_RECTANGLE,
    WATER_SHAPE_DETAILED_RECTANGLE
};

enum PS2WaterProgram
{
    WATER_FLAT_TRIANGLE_PROGRAM,
    WATER_DETAILED_TRIANGLE_PROGRAM,
    WATER_FLAT_RECTANGLE_PROGRAM,
    WATER_DETAILED_RECTANGLE_PROGRAM
};
extern PS2WaterProgram D_00667D68;

// 0x003C6720, name invented
RwBool PS2WaterRender(const PS2WaterInstancePacket *packets, RwUInt32 count,
    RwMatrix *pMatrix, PS2WaterShape shape)
{
    if (D_0066C490 == NULL)
    {
        D_0066C490 = RwMatrixCreate();
        RwMatrixSetIdentity(D_0066C490);
    }
    if (pMatrix == NULL)
        pMatrix = D_0066C490;

    if (packets)
    {
        RwBool clip = func_0035AF60();
        D_0066C49C = packets;
        PS2Im3DPool *pPool = _rwIm3DGetPool();
        pPool->elements = (void *)D_0066C49C;
        pPool->stride = sizeof(PS2WaterInstancePacket);
        pPool->stash.ltm = pMatrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = gImmediateMode3DAtomicPipeline;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;

        switch (shape)
        {
        case WATER_SHAPE_DETAILED_TRIANGLE:
            D_00667D68 = WATER_DETAILED_TRIANGLE_PROGRAM;
            break;
        case WATER_SHAPE_FLAT_TRIANGLE:
            D_00667D68 = WATER_FLAT_TRIANGLE_PROGRAM;
            break;
        case WATER_SHAPE_DETAILED_RECTANGLE:
            D_00667D68 = WATER_DETAILED_RECTANGLE_PROGRAM;
            break;
        case WATER_SHAPE_FLAT_RECTANGLE:
            D_00667D68 = WATER_FLAT_RECTANGLE_PROGRAM;
            break;
        }
        SetPipelineClippingEnabled(FALSE);
        func_0036B7D8(gImmediateMode3DAtomicPipeline, &pPool->stash, TRUE);
        SetPipelineClippingEnabled(clip);
        return TRUE;
    }
    return FALSE;
}

inline void PS2WaterPacketBuffer::Flush()
{
    if (count > 0)
    {
        switch (mode)
        {
        case WATER_PACKET_FLAT_RECTANGLE:
            PS2WaterRender(reinterpret_cast<const PS2WaterInstancePacket *>(packets), count, NULL, WATER_SHAPE_FLAT_RECTANGLE);
            break;
        case WATER_PACKET_DETAILED_RECTANGLE:
            PS2WaterRender(reinterpret_cast<const PS2WaterInstancePacket *>(packets), count, NULL, WATER_SHAPE_DETAILED_RECTANGLE);
            break;
        case WATER_PACKET_FLAT_TRIANGLE:
            PS2WaterRender(reinterpret_cast<const PS2WaterInstancePacket *>(packets), count, NULL, WATER_SHAPE_FLAT_TRIANGLE);
            break;
        case WATER_PACKET_DETAILED_TRIANGLE:
            PS2WaterRender(reinterpret_cast<const PS2WaterInstancePacket *>(packets), count, NULL, WATER_SHAPE_DETAILED_TRIANGLE);
            break;
        }
        count = 0;
    }
}

void *PS2WaterPacketBuffer::Reserve(Int32 requested)
{
    if (count + requested > 24)
        Flush();
    return packets[count];
}

void PS2WaterPacketBuffer::SetMode(Int32 requestedMode)
{
    if (requestedMode != mode)
    {
        Flush();
        mode = requestedMode;
    }
}

void PS2WaterPacketBuffer::Commit(Int32 expectedMode, Int32 written)
{
    if (expectedMode == mode)
    {
        count += written;
        if (count >= 24)
            Flush();
    }
}
