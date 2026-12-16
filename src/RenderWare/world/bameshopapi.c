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

/* The tri-stripper's polygons and edges (RenderWare's RpTriStripPolygon and RpTriStripEdge, laid out as the code
 * uses them: an edge's polygons at 0x10/0x14 and its strip flag at 0x1C, a polygon's edge count at 0x18 and edges
 * from 0x1C; the members in between are guessed) */
typedef struct RpTriStripPolygon RpTriStripPolygon;
typedef struct RpTriStripEdge RpTriStripEdge;

struct RpTriStripEdge
{
    RwLLLink inEdgeList;
    RwLLLink inMeshList;
    RpTriStripPolygon *poly1;
    RpTriStripPolygon *poly2;
    RwUInt16 vert1;
    RwUInt16 vert2;
    RwBool strip;
};

struct RpTriStripPolygon
{
    RwLLLink inEndLink;
    RwLLLink inUsedLink;
    RpTriStripPolygon *testing;
    RwUInt32 pad14;
    RwUInt32 numEdges;
    RpTriStripEdge *edges[3];
};

/* RpTriStripPolygonFollowStrip: the polygon after curr in its strip, coming from prev (RenderWare's API name) */
RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev)
{
    RwUInt32 i;
    RpTriStripPolygon *next = NULL;

    for (i = 0; i < curr->numEdges; i++)
    {
        if (curr->edges[i]->strip && prev != curr->edges[i]->poly1 && prev != curr->edges[i]->poly2)
        {
            next = curr == curr->edges[i]->poly1 ? curr->edges[i]->poly2 : curr->edges[i]->poly1;
            break;
        }
    }

    return next;
}

/* The default tri-stripper's triangles (invented names; laid out as the code uses them): each with its three edges,
 * the links of the list of triangles with as many free neighbours (numFree) and its used and strip end flags; an
 * edge holds the triangles on either side at 0x4/0x8 */
typedef struct SkyStripPoly SkyStripPoly;
typedef struct SkyStripEdge
{
    RwUInt32 pad0;
    SkyStripPoly *poly[2];
} SkyStripEdge;

struct SkyStripPoly
{
    RwUInt32 pad0;
    SkyStripEdge *edges[3];
    SkyStripPoly *next;
    SkyStripPoly *prev;
    RwBool used;
    RwBool end;
    RwUInt8 numFree;
};

/* Takes a triangle out of its free-neighbour list */
#define SkyStripPolyUnlinkMacro(_poly, _lists)                                                                        \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        if ((_lists)[(_poly)->numFree] == (_poly))                                                                     \
        {                                                                                                              \
            (_lists)[(_poly)->numFree] = (_poly)->next;                                                                \
            if ((_lists)[(_poly)->numFree])                                                                            \
                (_lists)[(_poly)->numFree]->prev = NULL;                                                               \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            if ((_poly)->next)                                                                                         \
                (_poly)->next->prev = (_poly)->prev;                                                                   \
            if ((_poly)->prev)                                                                                         \
                (_poly)->prev->next = (_poly)->next;                                                                   \
        }                                                                                                              \
    }                                                                                                                  \
    MACRO_STOP

/* Uses a triangle in a strip that is long enough (four or more), or marks a short strip's triangle as an end: each
 * unused neighbour has one free neighbour less and moves to the front of that list. Name invented. Near-miss: the game
 * loads the used flag's TRUE on its own (0x00380630) where this shares the end flag's (0x00380624); the rest is the
 * game's. */
void func_00380618(SkyStripPoly *poly, SkyStripPoly **lists, RwInt32 length)
{
    RwUInt8 i;

    if (length < 4)
    {
        poly->end = TRUE;
        return;
    }

    poly->used = TRUE;
    SkyStripPolyUnlinkMacro(poly, lists);

    for (i = 0; i < 3; i++)
    {
        SkyStripPoly *other = NULL;

        if (poly->edges[i]->poly[0] && poly->edges[i]->poly[0] != poly && !poly->edges[i]->poly[0]->used)
            other = poly->edges[i]->poly[0];
        else if (poly->edges[i]->poly[1] && !poly->edges[i]->poly[1]->used)
            other = poly->edges[i]->poly[1];

        if (other)
        {
            SkyStripPolyUnlinkMacro(other, lists);
            other->numFree--;
            other->next = lists[other->numFree];
            if (other->next)
                other->next->prev = other;
            lists[other->numFree] = other;
            other->prev = NULL;
        }
    }
}

/* The tri-strip mesh's start (RenderWare's RpTriStripMesh: the list of polygons that end a strip at 0x4) and a tunnel,
 * a path of alternately strip and non-strip edges and the polygons along it (invented layout: its length, edges and
 * polygons at 0x0, 0x8 and 0xC) */
typedef struct RpTriStripMesh
{
    RwUInt32 numPolygons;
    RwLinkList polygonEndList;
} RpTriStripMesh;

typedef struct SkyTriStripTunnel
{
    RwUInt32 length;
    RwUInt32 pad4;
    RpTriStripEdge **edges;
    RpTriStripPolygon **polygons;
} SkyTriStripTunnel;

/* Flips a tunnel's edges in and out of the strips, then puts the polygons along it with fewer than two strip edges in
 * the mesh's end list and takes the others out of it. Name invented. Near-miss: registers only, the game counts the
 * first loop in $a3 and walks the edges in $a2, and keeps the polygon index in $v1, setting it again from i + 1 on each
 * path (0x00383554-0x0038359C); the rest is the game's. */
void func_00383410(RpTriStripMesh *mesh, SkyTriStripTunnel *tunnel)
{
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i++)
        tunnel->edges[i]->strip = !tunnel->edges[i]->strip;

    for (i = 0; i <= tunnel->length; i++)
    {
        RpTriStripPolygon *poly = tunnel->polygons[i];
        RwUInt32 j, numStripEdges = 0;

        for (j = 0; j < poly->numEdges; j++)
        {
            if (poly->edges[j]->strip)
                numStripEdges++;
        }

        if (rwLLLinkAttached(&poly->inEndLink))
        {
            if (numStripEdges >= 2)
            {
                rwLinkListRemoveLLLink(&poly->inEndLink);
                rwLLLinkInitialize(&poly->inEndLink);
            }
        }
        else if (numStripEdges < 2)
        {
            rwLinkListAddLLLink(&mesh->polygonEndList, &poly->inEndLink);
        }
    }
}
