#include "Game/Maths/Vector.h"
#include "Game/Maths/Vector2D.h"
#include "color.h"

// The water packet slots start at 0x10 and are 0x60 bytes each (0x003C5950).
// The type, buffer, and function names are inferred from the PS2 callers.
struct PS2WaterPacketBuffer
{
    Int32 count;
    UInt32 headerPadding[3];
    UInt32 packets[24][24];
    Int32 mode;

    void SetMode(Int32 requestedMode);
    void *Reserve(Int32 requested);
    void Commit(Int32 expectedMode, Int32 written);
};

enum
{
    WATER_PACKET_FLAT_TRIANGLE = 0,
    WATER_PACKET_FLAT_RECTANGLE = 2,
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

extern PS2WaterPacketBuffer gPS2WaterPacketBuffer;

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
