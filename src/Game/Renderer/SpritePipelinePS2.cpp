#include <rpworld.h>

// The PS2All instancing callbacks read the mesh pointer at offset 0x2C.
struct PS2SpriteMeshData
{
    RwUInt32 privateData[11];
    RpMesh *mesh;
};

// Sprite-buffer mode 2 uses this 40-byte record (0x3C4350, 0x3C4F50).
struct PS2SpriteVertex
{
    RwV3d position;
    RwV2d halfSize;
    RwInt16 u1, v1, u2, v2;
    RwRGBA colour;
    RwReal sine, cosine;
};

extern const PS2SpriteVertex *D_0066CB98;

// The init overlay assigns the sprite instance callbacks at 0x896FA8 and 0x897A30.
// The two instance and two render function names are invented.
RwBool PS2SpriteInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RpMesh *pMesh = pData->mesh;
    RwReal *pPosition = (RwReal *)clusters[0];
    RwUInt8 *pColour = (RwUInt8 *)clusters[1];
    RwReal *pShape = (RwReal *)clusters[2];
    RwInt16 *pTexCoords = (RwInt16 *)clusters[3];
    const PS2SpriteVertex *pVertex = D_0066CB98;

    for (RwUInt32 i = 0; i < pMesh->numIndices; i++, pVertex++)
    {
        *pPosition++ = pVertex->position.x;
        *pPosition++ = pVertex->position.y;
        *pPosition++ = pVertex->position.z;
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pShape++ = pVertex->halfSize.x;
        *pShape++ = pVertex->halfSize.y;
        *pShape++ = pVertex->sine;
        *pShape++ = pVertex->cosine;
        *pTexCoords++ = pVertex->u1;
        *pTexCoords++ = pVertex->v1;
        *pTexCoords++ = pVertex->u2;
        *pTexCoords++ = pVertex->v2;
    }
    D_0066CB98 = pVertex;
    return TRUE;
}

// Mode 5 fills these fields in each 96-byte record (0x3C4880, 0x3C4FAC).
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

extern const PS2SpriteCorners *D_0066CB84;

RwBool PS2SpriteCornersInstance(PS2SpriteMeshData *pData, void **clusters)
{
    RwReal *pPosition = (RwReal *)clusters[0];
    RwReal *pRectangle = (RwReal *)clusters[1];
    RwUInt8 *pColour = (RwUInt8 *)clusters[2];
    RwReal *pSecondPosition = (RwReal *)clusters[3];
    RwReal *pThirdPosition = (RwReal *)clusters[4];
    RwInt16 *pTopUV = (RwInt16 *)clusters[5];
    RwInt16 *pBottomUV = (RwInt16 *)clusters[6];
    const PS2SpriteCorners *pVertex = D_0066CB84;
    RwInt32 count = pData->mesh->numIndices;

    for (RwInt32 i = 0; i < count; i++, pVertex++)
    {
        *pPosition++ = pVertex->position[0].x;
        *pPosition++ = pVertex->position[0].y;
        *pPosition++ = pVertex->position[0].z;
        *pRectangle++ = pVertex->rectangle[0];
        *pRectangle++ = pVertex->rectangle[1];
        *pRectangle++ = pVertex->rectangle[2];
        *pRectangle++ = pVertex->rectangle[3];
        *pColour++ = pVertex->colour.red;
        *pColour++ = pVertex->colour.green;
        *pColour++ = pVertex->colour.blue;
        *pColour++ = pVertex->colour.alpha;
        *pSecondPosition++ = pVertex->position[1].x;
        *pSecondPosition++ = pVertex->position[1].y;
        *pSecondPosition++ = pVertex->position[1].z;
        *pThirdPosition++ = pVertex->position[2].x;
        *pThirdPosition++ = pVertex->position[2].y;
        *pThirdPosition++ = pVertex->position[2].z;
        *pTopUV++ = pVertex->topUV[0];
        *pTopUV++ = pVertex->topUV[1];
        *pTopUV++ = pVertex->topUV[2];
        *pTopUV++ = pVertex->topUV[3];
        *pBottomUV++ = pVertex->bottomUV[0];
        *pBottomUV++ = pVertex->bottomUV[1];
        *pBottomUV++ = pVertex->bottomUV[2];
        *pBottomUV++ = pVertex->bottomUV[3];
    }
    D_0066CB84 = pVertex;
    return TRUE;
}

struct RxCamSpace3DVertex;
struct RxScrSpace2DVertex;
struct RxMeshStateVector;
struct RxRenderStateVector;

// The PS2 Im3D pool holds its pipeline execution data after the vertex stride.
struct PS2SpriteIm3DStash
{
    RwUInt32 flags;
    RwMatrix *ltm;
    RwUInt32 numVerts;
    RxObjSpace3DVertex *objVerts;
    RxCamSpace3DVertex *camVerts;
    RxScrSpace2DVertex *devVerts;
    RxMeshStateVector *meshState;
    RxRenderStateVector *renderState;
    RxPipeline *pipeline;
    RwPrimitiveType primType;
    RwImVertexIndex *indices;
    RwUInt32 numIndices;
};

struct PS2SpriteIm3DPool
{
    RwUInt16 numElements;
    void *elements;
    RwInt32 stride;
    PS2SpriteIm3DStash stash;
};

extern "C" RwBool func_0035AF60();
extern "C" RwBool SetPipelineClippingEnabled(RwBool clip);
extern "C" PS2SpriteIm3DPool *func_0036A358();
extern "C" RxPipeline *func_0036B7D8(RxPipeline *pipe, void *data, RwBool heapReset);

extern RxPipeline *D_0066CB94;
extern RxPipeline *D_0066CB80;
extern RwUInt8 D_0066CB88;
extern RwUInt8 D_0066CB8C;
extern RwUInt64 D_00667A68;

RwBool PS2SpriteRender(PS2SpriteVertex *pVerts, RwUInt32 count, RwMatrix *matrix)
{
    if (pVerts)
    {
        RwBool clip = func_0035AF60();
        D_0066CB98 = pVerts;
        PS2SpriteIm3DPool *pPool = func_0036A358();
        pPool->elements = (void *)D_0066CB98;
        pPool->stride = sizeof(PS2SpriteVertex);
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = D_0066CB94;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        SetPipelineClippingEnabled(TRUE);
        func_0036B7D8(D_0066CB94, &pPool->stash, TRUE);
        SetPipelineClippingEnabled(clip);
        return TRUE;
    }
    return FALSE;
}

RwBool PS2SpriteCornersRender(PS2SpriteCorners *pVerts, RwUInt32 count, RwMatrix *matrix, RwBool alternateState)
{
    if (pVerts)
    {
        RwBool clip = func_0035AF60();
        D_0066CB84 = pVerts;
        D_0066CB88 = (D_00667A68 & 0x20) != 0;
        PS2SpriteIm3DPool *pPool = func_0036A358();
        pPool->elements = (void *)D_0066CB84;
        // The RenderWare pool uses an 80-byte stride (0x58D874).
        pPool->stride = 0x50;
        pPool->stash.ltm = matrix;
        pPool->stash.flags = 0;
        pPool->stash.pipeline = D_0066CB80;
        pPool->stash.primType = rwPRIMTYPETRILIST;
        pPool->stash.indices = NULL;
        pPool->numElements = count;
        pPool->stash.numIndices = count;
        pPool->stash.numVerts = count;
        if (alternateState)
            D_0066CB8C = TRUE;
        else
            D_0066CB8C = FALSE;
        SetPipelineClippingEnabled(TRUE);
        func_0036B7D8(D_0066CB80, &pPool->stash, TRUE);
        SetPipelineClippingEnabled(clip);
        return TRUE;
    }
    return FALSE;
}
