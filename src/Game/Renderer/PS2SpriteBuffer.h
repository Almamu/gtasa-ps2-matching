// The PS2's sprite packet buffer (0x00836270), whose storage the immediate-mode index and vertex pools share.
#pragma once

#include <rwcore.h>
#include "Sprite.h"

// The packet writer at 0x003C4CB0 stores the positions, fixed-point UVs and colors in that order.
struct PS2TexturedTriangle
{
    RwV3d positions[3];
    RwInt16 uv[3][2];
    RwRGBA colors[3];
};

struct PS2SpriteVertex
{
    RwV3d position;
    RwV2d halfSize;
    RwInt16 u1, v1, u2, v2;
    RwRGBA colour;
    RwReal sine, cosine;
};

struct PS2SpriteCorners
{
    RwV3d position[3];
    RwUInt8 pad24[12];
    RwReal rectangle[4];
    RwInt16 topUV[4];
    RwInt16 bottomUV[4];
    RwRGBA colour;
    RwUInt8 pad54[12];
};

struct PS2SpriteQuad
{
    RwV3d position[3];
    RwUInt8 pad24[12];
    RwReal rectangle[4];
    RwRGBA colour;
    RwUInt8 pad44[12];
};

// The immediate-mode index and vertex pools share the sprite packet storage (0x0065A170).
struct PS2ImmediateModeBuffers
{
    RwImVertexIndex indices[TEMPBUFFERINDEXSIZE];
    RwUInt8 vertexStorage[0x6000];
};

struct PS2SpriteBuffer
{
    RwInt32 count;
    RwUInt8 headerPadding[12];  // Packet payload begins at 0x10 (0x003C516C).
    union
    {
        PS2TexturedTriangle texturedTriangles[256];
        PS2SpriteVertex sprites[256];
        PS2SpriteQuad quads[256];
        PS2SpriteCorners corners[256];
        RwUInt8 packets[0x6800];
        PS2ImmediateModeBuffers immediateMode;
    };
    RwUInt8 mode;  // 0x6810, used by the render dispatch at 0x003C4EDC.

    PS2SpriteBuffer() : count(0), mode(1)
    {
        TempVertexBuffer = reinterpret_cast<VertexBuffer *>(immediateMode.vertexStorage);
    }

    RwInt32 Flush();
    PS2SpriteVertex *ReserveSprites(RwInt32 requested);
    PS2SpriteQuad *ReserveQuads(RwInt32 requested);
    PS2SpriteCorners *ReserveCorners(RwInt32 requested);
    PS2TexturedTriangle *ReserveTexturedTriangles(RwInt32 requested);
    void SetMode(RwInt32 requestedMode);
    void Commit(RwInt32 expectedMode, RwInt32 written);
};

extern PS2SpriteBuffer gPS2SpriteBuffer;
