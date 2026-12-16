#include <rpworld.h>

#include <string.h>

typedef struct RpBuildMeshTriangle RpBuildMeshTriangle;
typedef struct RpBuildMesh RpBuildMesh;

struct RpBuildMeshTriangle
{
    RwUInt16 vertIndex[3];
    RpMaterial *material;
    RwUInt16 matIndex;
    RwUInt16 textureIndex;
    RwUInt16 rasterIndex;
    RwUInt16 pipelineIndex;
};

struct RpBuildMesh
{
    RwUInt32 triangleBufferSize;
    RwUInt32 numTriangles;
    RpBuildMeshTriangle *meshTriangles;
};

enum
{
    rpMESHHEADERTRISTRIP = 0x1
};
typedef RpMeshHeader *(*RpTriStripMeshCallBack)(RpBuildMesh *buildMesh, void *data);

typedef struct RpMeshopStatic
{
    RpMeshHeader nullMeshHeader;
    RpTriStripMeshCallBack meshTristripMethod;
    void *data;
} RpMeshopStatic;

extern RpMeshopStatic D_00601278;
extern RpMeshHeader *func_00382A30(RpBuildMesh *buildMesh, RwBool preprocess, RwBool maintainWinding);
extern RpMeshHeader *func_00385348(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding);

/* in bamesh.c */
extern RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size);

/* a new tristrip mesh header's fill, before it's written (real name unknown) */
#define TRISTRIPMESHFILL 0xCD /* real name unknown */

RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle *meshTriangles;
    RwUInt32 numIndices;
    RwUInt32 numTriangles;
    RwInt32 numStrips;
    RwUInt32 meshSize;
    RwImVertexIndex *FillStripInds;
    RpMesh *FillStripEl;

    numTriangles = buildMesh->numTriangles;
    meshTriangles = buildMesh->meshTriangles;
    numStrips = numTriangles;
    numIndices = numTriangles * 3;

    meshSize = sizeof(RpMeshHeader) + numStrips * sizeof(RpMesh) + numIndices * sizeof(RwImVertexIndex);
    result = _rpMeshHeaderCreate(meshSize);
    memset(result, TRISTRIPMESHFILL, meshSize);

    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = (RwUInt16)numStrips;
    result->serialNum = 0;
    result->totalIndicesInMesh = numIndices;
    result->firstMeshOffset = 0;

    FillStripEl = (RpMesh *)(result + 1);
    FillStripInds = (RwImVertexIndex *)(FillStripEl + numStrips);
    while (--numStrips >= 0)
    {
        FillStripEl->indices = FillStripInds;
        FillStripEl->numIndices = 3;
        FillStripEl->material = meshTriangles->material;
        *FillStripInds++ = meshTriangles->vertIndex[0];
        *FillStripInds++ = meshTriangles->vertIndex[1];
        *FillStripInds++ = meshTriangles->vertIndex[2];
        meshTriangles++;
        FillStripEl++;
    }

    return result;
}

RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, FALSE, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, FALSE, FALSE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, TRUE, TRUE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00382A30(buildMesh, TRUE, FALSE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00385348(buildMesh, data, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return func_00385348(buildMesh, data, FALSE);
}

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (callback)
    {
        D_00601278.meshTristripMethod = callback;
        D_00601278.data = data;
    }
    else
    {
        D_00601278.meshTristripMethod = RpBuildMeshGenerateDefaultTriStrip;
        D_00601278.data = NULL;
    }

    return TRUE;
}

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
    {
        *callback = D_00601278.meshTristripMethod;
    }
    if (data)
    {
        *data = D_00601278.data;
    }

    return TRUE;
}

/* in bamesh.c */
extern RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);

extern RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data);

RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags)
{
    RpTriStripMeshCallBack func;
    void *data = NULL;

    if (mesh)
    {
        RpMeshHeader *newMesh;

        if (!mesh->numTriangles)
        {
            _rpBuildMeshDestroy(mesh);
            return &D_00601278.nullMeshHeader;
        }

        if (flags & rpMESHHEADERTRISTRIP)
        {
            func = D_00601278.meshTristripMethod;
            data = D_00601278.data;
        }
        else
        {
            func = _rpTriListMeshGenerate;
        }

        newMesh = func(mesh, data);
        if (newMesh)
        {
            _rpBuildMeshDestroy(mesh);
            return newMesh;
        }
    }

    return NULL;
}
