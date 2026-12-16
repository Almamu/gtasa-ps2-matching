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

/* The order of two triangles for the mesh builder's sort: translucent materials last, then by raster, pipeline,
   texture and material index (0x37fde8; bameshop.c's SortPolygons, qsort's comparator). The triangles are read
   through the sort's pointers again for their indices (0x37feb8) */
int SortPolygons(const void *pA, const void *pB)
{
    const RwUInt32 transBIT = 16;
    const RwUInt32 rastBIT = 8;
    const RwUInt32 pipeBIT = 4;
    const RwUInt32 texBIT = 2;
    const RwUInt32 matBIT = 1;
    const RpBuildMeshTriangle *const *mtpA = (const RpBuildMeshTriangle *const *)pA;
    const RpBuildMeshTriangle *const *mtpB = (const RpBuildMeshTriangle *const *)pB;
    RpMaterial *materialA = (*mtpA)->material;
    RpMaterial *materialB = (*mtpB)->material;
    RwRaster *rasterA;
    RwRaster *rasterB;
    RwUInt32 orderA = 0;
    RwUInt32 orderB = 0;

    if (materialA == materialB)
    {
        return 0;
    }

    if (materialA)
    {
        if (materialA->texture)
        {
            rasterA = materialA->texture->raster;
            if ((RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555 ||
                (RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT4444 ||
                (RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
            {
                orderA |= transBIT;
            }
        }

        if (materialA->color.alpha != 0xFF)
        {
            orderA |= transBIT;
        }
    }

    if (materialB)
    {
        if (materialB->texture)
        {
            rasterB = materialB->texture->raster;
            if ((RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555 ||
                (RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT4444 ||
                (RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
            {
                orderB |= transBIT;
            }
        }

        if (materialB->color.alpha != 0xFF)
        {
            orderB |= transBIT;
        }
    }

    orderA |= ((*mtpA)->rasterIndex > (*mtpB)->rasterIndex) ? rastBIT : 0;
    orderB |= ((*mtpA)->rasterIndex < (*mtpB)->rasterIndex) ? rastBIT : 0;
    orderA |= ((*mtpA)->pipelineIndex > (*mtpB)->pipelineIndex) ? pipeBIT : 0;
    orderB |= ((*mtpA)->pipelineIndex < (*mtpB)->pipelineIndex) ? pipeBIT : 0;
    orderA |= ((*mtpA)->textureIndex > (*mtpB)->textureIndex) ? texBIT : 0;
    orderB |= ((*mtpA)->textureIndex < (*mtpB)->textureIndex) ? texBIT : 0;
    orderA |= ((*mtpA)->matIndex > (*mtpB)->matIndex) ? matBIT : 0;
    orderB |= ((*mtpA)->matIndex < (*mtpB)->matIndex) ? matBIT : 0;

    return orderA - orderB;
}

/* A taken triangle's indices in SortPolygonsInTriListMesh (real name unknown) */
#define TRISTRIPTAKENINDEX 0xFFFF /* real name unknown */

enum
{
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwID_MESHMODULE = 0x502
};

/* Reorders a trilist mesh's triangles so that each run shares no vertex (0x37ff40; bameshop.c's
   SortPolygonsInTriListMesh, _rpTriListMeshGenerate's callback). Draft, near-miss: the code is the game's but for its
   registers (the game keeps the tag buffer's size in s5 and the old indices in s6, the clear byte in t8) */
RpMesh *SortPolygonsInTriListMesh(RpMesh *mesh, RpMeshHeader *meshHeader, void *pData)
{
    RwUInt32 *vertexTagBuffer;
    RwUInt32 maxVertex, i, numTriangles;
    RwImVertexIndex *indices;

    indices = mesh->indices;
    numTriangles = mesh->numIndices / 3;

    maxVertex = 0;
    for (i = 0; i < mesh->numIndices; i++)
    {
        maxVertex |= indices[i];
    }

    vertexTagBuffer = (RwUInt32 *)RwMalloc((maxVertex + 31) / 8, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (vertexTagBuffer)
    {
        RwImVertexIndex *oldIndices;
        RwUInt32 arraySize;

        arraySize = mesh->numIndices * sizeof(RwImVertexIndex);
        oldIndices = (RwImVertexIndex *)RwMalloc(arraySize, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        if (oldIndices)
        {
            RwUInt32 outIndex;

            memcpy(oldIndices, indices, arraySize);

            outIndex = 0;
            while (outIndex < numTriangles)
            {
                RwUInt32 inIndex;

                {
                    RwUInt32 count = (maxVertex + 31) / 8;
                    char *cs = (char *)vertexTagBuffer;
                    char c = 0;

                    while (count--)
                    {
                        *cs++ = c;
                    }
                }

                for (inIndex = 0; inIndex < numTriangles; inIndex++)
                {
                    RwImVertexIndex *testInds = &oldIndices[inIndex * 3];

                    if ((testInds[0] & testInds[1] & testInds[2]) != TRISTRIPTAKENINDEX &&
                        !(vertexTagBuffer[testInds[0] >> 5] & (1 << (testInds[0] & 31))) &&
                        !(vertexTagBuffer[testInds[1] >> 5] & (1 << (testInds[1] & 31))) &&
                        !(vertexTagBuffer[testInds[2] >> 5] & (1 << (testInds[2] & 31))))
                    {
                        vertexTagBuffer[testInds[0] >> 5] |= 1 << (testInds[0] & 31);
                        vertexTagBuffer[testInds[1] >> 5] |= 1 << (testInds[1] & 31);
                        vertexTagBuffer[testInds[2] >> 5] |= 1 << (testInds[2] & 31);

                        *indices++ = testInds[0];
                        *indices++ = testInds[1];
                        *indices++ = testInds[2];

                        testInds[0] = testInds[1] = testInds[2] = TRISTRIPTAKENINDEX;

                        outIndex++;
                    }
                }
            }

            RwFree(oldIndices);
        }

        RwFree(vertexTagBuffer);
    }

    return mesh;
}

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
