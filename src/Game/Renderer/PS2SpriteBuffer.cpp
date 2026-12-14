#include "rwcore.h"
#include "Game/Core/TimeCycle.h"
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

VertexBuffer *TempVertexBuffer;
PS2SpriteBuffer gPS2SpriteBuffer;
RwImVertexIndex *TempBufferRenderIndexList = gPS2SpriteBuffer.immediateMode.indices;

// The PS2 sprite buffer caches the near and far screen depths at 0x003C4EB0.
extern RwReal D_0066C480;
extern RwReal D_0066C47C;
extern "C" float sinf(float angle);
extern "C" float cosf(float angle);


void AddPS2SpriteTriangle(RwV3d *positions, RwTexCoords *uv, RwRGBA *colors, RwUInt8 alpha,
                         RwUInt8 translucent)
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
    // The caller supplies one opacity for all three vertices.
    triangle->colors[2].alpha = alpha;
    triangle->colors[1].alpha = alpha;
    triangle->colors[0].alpha = alpha;
    gPS2SpriteBuffer.Commit(mode, 1);
}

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

RwBool PS2Sprite2dRender(PS2SpriteVertex *sprites, RwInt32 count, RwMatrix *matrix, RwBool alternate);
RwBool PS2SpriteRender(PS2SpriteVertex *sprites, RwUInt32 count, RwMatrix *matrix);
RwBool PS2SpriteQuadsRender(PS2SpriteQuad *quads, RwInt32 count, RwMatrix *matrix, RwBool fog);
RwBool PS2SpriteCornersRender(PS2SpriteCorners *corners, RwUInt32 count, RwMatrix *matrix, RwBool alternate);
RwBool PS2SpriteQuadsAlternateRender(PS2SpriteCorners *corners, RwInt32 count, RwMatrix *matrix);
RwBool PS2TexturedTrianglesRender(PS2TexturedTriangle *triangles, RwInt32 count, RwMatrix *matrix);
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
            PS2SpriteQuadsAlternateRender(corners, flushed, NULL);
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

void FlushPS2SpriteBuffer()
{
    gPS2SpriteBuffer.Flush();
}

void InitPS2SpriteBuffer()
{
    D_0066C480 = RwIm2DGetNearScreenZ();
    D_0066C47C = RwIm2DGetFarScreenZ();
}

// These five submitter names are inferred from the data written to the sprite buffer.
void AddPS2Sprite(const RwV3d &position, RwReal halfWidth, RwReal halfHeight, RwUInt8 red, RwUInt8 green,
                  RwUInt8 blue, RwUInt16 intensity, RwUInt8 alpha, RwBool alternate)
{
    const int mode = alternate ? 2 : 1;
    gPS2SpriteBuffer.SetMode(mode);
    PS2SpriteVertex *pVertex = gPS2SpriteBuffer.ReserveSprites(1);
    pVertex->position = position;
    pVertex->halfSize.x = halfWidth;
    pVertex->halfSize.y = halfHeight;
    pVertex->u1 = 0;
    pVertex->v1 = 0;
    pVertex->u2 = 4096;
    pVertex->v2 = 4096;
    pVertex->colour.red = (red * intensity) >> 8;
    pVertex->colour.green = (green * intensity) >> 8;
    pVertex->colour.blue = (blue * intensity) >> 8;
    pVertex->colour.alpha = alpha;
    pVertex->sine = 0.0f;
    pVertex->cosine = 1.0f;
    gPS2SpriteBuffer.Commit(mode, 1);
}

void AddPS2SpriteRotated(const RwV3d &position, RwReal halfWidth, RwReal halfHeight, RwReal angle, RwUInt32 red,
                         RwUInt32 green, RwUInt32 blue, RwUInt16 intensity, RwUInt8 alpha, RwBool alternate)
{
    const int mode = alternate ? 2 : 1;
    gPS2SpriteBuffer.SetMode(mode);
    PS2SpriteVertex *pVertex = gPS2SpriteBuffer.ReserveSprites(1);
    pVertex->position = position;
    pVertex->halfSize.x = halfWidth;
    pVertex->halfSize.y = halfHeight;
    pVertex->u1 = 0;
    pVertex->v1 = 0;
    pVertex->u2 = 4096;
    pVertex->v2 = 4096;
    // The packet uses the low byte of each RGB argument (0x003C4490).
    pVertex->colour.red = ((RwUInt8)red * intensity) >> 8;
    pVertex->colour.green = ((RwUInt8)green * intensity) >> 8;
    pVertex->colour.blue = ((RwUInt8)blue * intensity) >> 8;
    pVertex->colour.alpha = alpha;
    pVertex->sine = sinf(angle);
    pVertex->cosine = cosf(angle);
    gPS2SpriteBuffer.Commit(mode, 1);
}

// Name inferred from the fog and corona submissions at 0x002A4BE0 and 0x00297818.
void RenderPS2BufferedRotatedSprite(const RwV3d &position, RwReal halfWidth, RwReal halfHeight, RwReal angle,
                                   RwUInt32 red, RwUInt32 green, RwUInt32 blue, RwUInt16 intensity, RwUInt8 alpha,
                                   RwBool alternate)
{
    AddPS2SpriteRotated(position, halfWidth, halfHeight, angle, red, green, blue, intensity, alpha, alternate);
}

void AddPS2ScreenSprite(RwReal x, RwReal y, RwReal halfWidth, RwReal halfHeight, const RwRGBA &colour,
                           RwUInt16 intensity, RwUInt8 alpha)
{
    const int mode = 0;
    gPS2SpriteBuffer.SetMode(mode);
    PS2SpriteVertex *pVertex = gPS2SpriteBuffer.ReserveSprites(1);
    const RwReal depth = D_0066C480;
    pVertex->position.x = x;
    pVertex->position.y = y;
    pVertex->position.z = depth;
    pVertex->halfSize.x = halfWidth;
    pVertex->halfSize.y = halfHeight;
    pVertex->u1 = 0;
    pVertex->v1 = 0;
    pVertex->u2 = 4096;
    pVertex->v2 = 4096;
    const RwUInt8 red = (colour.red * intensity) >> 8;
    const RwUInt8 green = (colour.green * intensity) >> 8;
    const RwUInt8 blue = (colour.blue * intensity) >> 8;
    pVertex->colour.red = red;
    pVertex->colour.green = green;
    pVertex->colour.blue = blue;
    pVertex->colour.alpha = alpha;
    pVertex->sine = 0.0f;
    pVertex->cosine = 1.0f;
    gPS2SpriteBuffer.Commit(mode, 1);
}

void AddPS2ScreenSpriteUV(RwReal x, RwReal y, RwReal halfWidth, RwReal halfHeight, const RwRGBA &colour,
                          RwUInt16 intensity, const RwTexCoords &topLeft, const RwTexCoords &bottomRight,
                          RwUInt8 alpha)
{
    const int mode = 0;
    gPS2SpriteBuffer.SetMode(mode);
    PS2SpriteVertex *pVertex = gPS2SpriteBuffer.ReserveSprites(1);
    const RwReal depth = D_0066C480;
    pVertex->position.x = x;
    pVertex->position.y = y;
    pVertex->position.z = depth;
    pVertex->halfSize.x = halfWidth;
    pVertex->halfSize.y = halfHeight;
    pVertex->u1 = (RwInt16)(4096.0f * topLeft.u);
    pVertex->v1 = (RwInt16)(4096.0f * topLeft.v);
    pVertex->u2 = (RwInt16)(4096.0f * bottomRight.u);
    pVertex->v2 = (RwInt16)(4096.0f * bottomRight.v);
    const RwUInt8 red = (colour.red * intensity) >> 8;
    const RwUInt8 green = (colour.green * intensity) >> 8;
    const RwUInt8 blue = (colour.blue * intensity) >> 8;
    pVertex->colour.red = red;
    pVertex->colour.green = green;
    pVertex->colour.blue = blue;
    pVertex->colour.alpha = alpha;
    pVertex->sine = 0.0f;
    pVertex->cosine = 1.0f;
    gPS2SpriteBuffer.Commit(mode, 1);
}

void AddPS2SpriteCorners(const RwV3d &first, const RwV3d &second, const RwV3d &third,
                            const RwV2d &dimensions, const RwReal *scales, const RwRGBA &colour,
                            RwBool alternate, RwBool useFog)
{
    const RwReal left = dimensions.y * scales[0];
    const RwReal right = dimensions.y * scales[1];
    const RwReal top = dimensions.x * scales[2];
    const RwReal bottom = dimensions.x * scales[3];

    if (alternate)
    {
        gPS2SpriteBuffer.SetMode(5);
        PS2SpriteCorners *pVertex = gPS2SpriteBuffer.ReserveCorners(1);
        pVertex->position[0] = first;
        pVertex->position[1] = second;
        pVertex->position[2] = third;
        pVertex->rectangle[0] = left;
        pVertex->rectangle[1] = right;
        pVertex->rectangle[2] = top;
        pVertex->rectangle[3] = bottom;
        pVertex->colour = colour;
        gPS2SpriteBuffer.Commit(5, 1);
    }
    else
    {
        int mode = 3;
        // A negative fog start selects mode 4 for this quad (0x3C49A0).
        if (useFog)
        {
            RwBool fog = TRUE;
            if (!(CTimeCycle::GetFogStart() < 0.0f))
                fog = FALSE;
            if (fog)
                mode = 4;
        }
        gPS2SpriteBuffer.SetMode(mode);
        PS2SpriteQuad *pVertex = gPS2SpriteBuffer.ReserveQuads(1);
        pVertex->position[0] = first;
        pVertex->position[1] = second;
        pVertex->position[2] = third;
        pVertex->rectangle[0] = left;
        pVertex->rectangle[1] = right;
        pVertex->rectangle[2] = top;
        pVertex->rectangle[3] = bottom;
        pVertex->colour = colour;
        gPS2SpriteBuffer.Commit(mode, 1);
    }
}
