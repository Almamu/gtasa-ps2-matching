#include "rwcore.h"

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
    };
    RwUInt8 mode;  // 0x6810, used by the render dispatch at 0x003C4EDC.

    RwInt32 Flush();
    PS2SpriteVertex *ReserveSprites(RwInt32 requested);
    PS2SpriteQuad *ReserveQuads(RwInt32 requested);
    PS2SpriteCorners *ReserveCorners(RwInt32 requested);
    PS2TexturedTriangle *ReserveTexturedTriangles(RwInt32 requested);
    void SetMode(RwInt32 requestedMode);
    void Commit(RwInt32 expectedMode, RwInt32 written);
};

PS2TexturedTriangle *PS2SpriteBuffer::ReserveTexturedTriangles(RwInt32 requested)
{
    if (count + requested >= 256)
        Flush();
    return &texturedTriangles[count];
}

void PS2SpriteBuffer::SetMode(RwInt32 requestedMode)
{
    if (requestedMode != mode)
    {
        Flush();
        mode = requestedMode;
    }
}

void PS2SpriteBuffer::Commit(RwInt32 expectedMode, RwInt32 written)
{
    if (expectedMode == mode)
    {
        count += written;
        if (count >= 256)
            Flush();
    }
}

PS2SpriteVertex *PS2SpriteBuffer::ReserveSprites(RwInt32 requested)
{
    if (count + requested >= 256)
        Flush();
    return &sprites[count];
}

PS2SpriteQuad *PS2SpriteBuffer::ReserveQuads(RwInt32 requested)
{
    if (count + requested >= 256)
        Flush();
    return &quads[count];
}

PS2SpriteCorners *PS2SpriteBuffer::ReserveCorners(RwInt32 requested)
{
    if (count + requested >= 256)
        Flush();
    return &corners[count];
}

extern PS2SpriteBuffer gPS2SpriteBuffer;

void AddPS2SpriteTriangleWithVertexColors(const RwV3d *positions, const RwTexCoords *uv, const RwRGBA *colors,
                                        bool translucent)
{
    const RwInt32 mode = translucent ? 9 : 8;
    gPS2SpriteBuffer.SetMode(mode);
    PS2TexturedTriangle *triangle = gPS2SpriteBuffer.ReserveTexturedTriangles(1);
    triangle->positions[0] = *positions++;
    triangle->positions[1] = *positions++;
    triangle->positions[2] = *positions;
    triangle->uv[0][0] = uv->u * 4096.0f;
    triangle->uv[0][1] = uv->v * 4096.0f;
    ++uv;
    triangle->uv[1][0] = uv->u * 4096.0f;
    triangle->uv[1][1] = uv->v * 4096.0f;
    ++uv;
    triangle->uv[2][0] = uv->u * 4096.0f;
    triangle->uv[2][1] = uv->v * 4096.0f;
    triangle->colors[0] = *colors++;
    triangle->colors[1] = *colors++;
    triangle->colors[2] = *colors;
    gPS2SpriteBuffer.Commit(mode, 1);
}

void PS2Sprite2dRender(PS2SpriteVertex *sprites, RwInt32 count, RwMatrix *matrix, RwBool alternate);
RwBool PS2SpriteRender(PS2SpriteVertex *sprites, RwUInt32 count, RwMatrix *matrix);
void PS2SpriteQuadsRender(PS2SpriteQuad *quads, RwInt32 count, RwMatrix *matrix, RwBool fog);
RwBool PS2SpriteCornersRender(PS2SpriteCorners *corners, RwUInt32 count, RwMatrix *matrix, RwBool alternate);
void PS2SpriteQuadsAlternateRender(PS2SpriteQuad *quads, RwInt32 count, RwMatrix *matrix);
void PS2TexturedTrianglesRender(PS2TexturedTriangle *triangles, RwInt32 count, RwMatrix *matrix);
RwBool PS2TexturedTrianglesAlternateRender(PS2TexturedTriangle *triangles, RwInt32 count, RwMatrix *matrix);

RwInt32 PS2SpriteBuffer::Flush()
{
    const RwInt32 flushed = count;
    if (flushed > 0)
    {
        switch (mode)
        {
        case 0:
            PS2Sprite2dRender(sprites, flushed, NULL, TRUE);
            break;
        case 1:
            PS2Sprite2dRender(sprites, flushed, NULL, FALSE);
            break;
        case 2:
            PS2SpriteRender(sprites, flushed, NULL);
            break;
        case 3:
            PS2SpriteQuadsRender(quads, flushed, NULL, FALSE);
            break;
        case 4:
            PS2SpriteQuadsRender(quads, flushed, NULL, TRUE);
            break;
        case 5:
            PS2SpriteCornersRender(corners, flushed, NULL, FALSE);
            break;
        case 6:
            PS2SpriteQuadsAlternateRender(quads, flushed, NULL);
            break;
        case 7:
            PS2SpriteCornersRender(corners, flushed, NULL, TRUE);
            break;
        case 8:
            PS2TexturedTrianglesRender(texturedTriangles, flushed, NULL);
            break;
        case 9:
            PS2TexturedTrianglesAlternateRender(texturedTriangles, flushed, NULL);
            break;
        }
        count = 0;
    }
    return flushed;
}
