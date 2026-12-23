#include <rpworld.h>

#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef RwUInt16 RxVertexIndex;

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

typedef struct RpTriStripPolygon RpTriStripPolygon;

/* The tristripping API (bameshop.h's): ee-gcc writes these small functions at the end of the file in the order of
   their first declarations, here */
RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev);
RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data);
RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data);
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags);

static RpMeshopStatic MeshopStatic = { { 0 }, RpBuildMeshGenerateDefaultTriStrip, NULL };
extern RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *buildMesh, RwBool preprocess, RwBool maintainWinding);
extern RpMeshHeader *BuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding);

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
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_MESHMODULE = 0x502,
    rwID_WORLDPLUGIN = 2,
    rwMEMHINTFLAG_RESIZABLE = 0x1000000,
    E_RW_NOMEM = 0x80000013
};

/* The mesh module's globals (bameshapi.c's): the tristrippers' strip free list at 0x4 */
extern RwModuleInfo meshModule;

typedef struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
    RwFreeList *triStripListEntryFreeList;
} rpMeshGlobals;

#define RPMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, meshModule.globalsOffset)->var)

/* RenderWare's release free list macros: the engine's free list allocator */
#define RwFreeListAlloc(_f, _h) (RWSRCGLOBAL(memoryAlloc)((_f), (_h)))
#define RwFreeListFree(_f, _p) (RWSRCGLOBAL(memoryFree)((_f), (_p)))

extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

/* rpdbgerr.h's release RWERROR, with the world plugin's ID */
#define RWERROR(ecode)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        RwError _rwErrorCode;                                                                                          \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN;                                                                      \
        _rwErrorCode.errorCode = _rwerror ecode;                                                                  \
        RwErrorSet(&_rwErrorCode);                                                                                  \
    } while (0)

/* Reorders a trilist mesh's triangles so that each run shares no vertex (0x37ff40; bameshop.c's
   SortPolygonsInTriListMesh, _rpTriListMeshGenerate's callback) */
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

                /* the tag buffer's clear is a statement macro's do-while(0): its loop notes count the clear byte's
                   uses deeper, so global-alloc takes it ahead of the taken-index constant and the inner index (t8,
                   s1 and t9, 0x380094). TODO(#1510): the RenderWare macro (an inline memset) this came from */
                do
                {
                    RwUInt32 count = (maxVertex + 31) / 8;
                    char *cs = (char *)vertexTagBuffer;
                    char c = 0;

                    while (count--)
                    {
                        *cs++ = c;
                    }
                } while (0);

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
    return TriStripMeshGenerate(buildMesh, FALSE, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, FALSE, FALSE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, TRUE, TRUE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, TRUE, FALSE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, FALSE);
}

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (callback)
    {
        MeshopStatic.meshTristripMethod = callback;
        MeshopStatic.data = data;
    }
    else
    {
        MeshopStatic.meshTristripMethod = RpBuildMeshGenerateDefaultTriStrip;
        MeshopStatic.data = NULL;
    }

    return TRUE;
}

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
    {
        *callback = MeshopStatic.meshTristripMethod;
    }
    if (data)
    {
        *data = MeshopStatic.data;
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
            return &MeshopStatic.nullMeshHeader;
        }

        if (flags & rpMESHHEADERTRISTRIP)
        {
            func = MeshopStatic.meshTristripMethod;
            data = MeshopStatic.data;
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

/* The tri-stripper's polygons, edges and meshes (RenderWare's RpTriStripPolygon, RpTriStripEdge, RpTriStripMesh and
 * RpTriStripData, laid out as the code uses them) */
typedef struct RpTriStripEdge RpTriStripEdge;

struct RpTriStripEdge
{
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RpTriStripPolygon *poly1;
    RpTriStripPolygon *poly2;
    RxVertexIndex vert1;
    RxVertexIndex vert2;
    RwBool strip;
};

struct RpTriStripPolygon
{
    RwLLLink inEndLink;
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RwUInt32 numEdges;
    RpTriStripEdge *edges[3];
    RxVertexIndex vertIndex[3];
    RwUInt32 testFrame;
};

typedef struct RpTriStripMesh
{
    RwUInt32 numPolygons;
    RwLinkList polygonEndList;
    RwLinkList polygonUsedList;
    RwLinkList polygonFreeList;
    RwLinkList edgeUsedList;
    RwLinkList edgeFreeList;
} RpTriStripMesh;

/* _rpTriStripMeshCreate's vertices and the edges in their lists (bameshop.c's) */
typedef struct _rpTriStripVertex
{
    RwUInt32 numEdges;
    RwLinkList triangleList;
} _rpTriStripVertex;

typedef struct _rpTriStripEdge
{
    RpTriStripEdge *edge;
    RwLLLink inVertexLink;
} _rpTriStripEdge;

/* _rpTriStripPolygonWindingCorrect's windings are 1 and 2, and a strip's turn swaps them (real name unknown) */
#define TRISTRIPWINDINGSWAP 3 /* real name unknown */

typedef RpTriStripMesh *(*RpTriStripMeshStripCallBack)(RpTriStripMesh *mesh, void *data);

typedef struct RpTriStripData
{
    RwBool ignoreWinding;
    RpTriStripMeshStripCallBack stripCB;
    void *data;
} RpTriStripData;

/* The default and exhaustive tristrippers' strips, edges and triangles (bameshop.c's, from Android's DWARF): each
 * triangle with its three edges, the links of the bin of triangles with as many free neighbours (adjCount), and its
 * used flags, for real and for a trial; an edge holds the triangles on either side */
typedef struct TriStripListEntry TriStripListEntry;

struct TriStripListEntry
{
    RwUInt16 *strip;
    RwUInt32 stripLen;
    RwUInt32 stripSize;
    TriStripListEntry *next;
};

typedef struct TriStripList TriStripList;

struct TriStripList
{
    TriStripListEntry *head;
};

typedef struct TriBinEntry TriBinEntry;

typedef struct Edge Edge;

struct Edge
{
    RwUInt16 v1;
    RwUInt16 v2;
    TriBinEntry *tri1;
    TriBinEntry *tri2;
    Edge *next;
};

struct TriBinEntry
{
    RwUInt32 tri;
    Edge *edge[3];
    TriBinEntry *next;
    TriBinEntry *prev;
    RwBool used;
    RwBool used2;
    RwUInt8 adjCount;
};

typedef struct TriBinList TriBinList;

struct TriBinList
{
    TriBinEntry *head;
};

typedef struct MeshOpFreeLists MeshOpFreeLists;

struct MeshOpFreeLists
{
    RwFreeList *binEntryFreeList;
    RwFreeList *edgeFreeList;
};

/* Android's (not in its DWARF): how many of an edge's triangles are free for a trial (currentAttempt up to 3) and for
 * real */
#define EDGEFREE2(edge) (((edge)->tri1 && !(edge)->tri1->used2) + ((edge)->tri2 && !(edge)->tri2->used2))
#define EDGEFREE(edge) (((edge)->tri1 && !(edge)->tri1->used) + ((edge)->tri2 && !(edge)->tri2->used))
#define EDGEAVAIL(e) (((e)->tri1 && !(e)->tri1->used) + ((e)->tri2 && !(e)->tri2->used))

/* the passes before the real one (currentAttempt 0 to 3), which only try strips out (real name unknown) */
#define TRISTRIPNUMTRIALS 4 /* real name unknown */
/* the triangles' bins, by how many free neighbours they have (0 to 3) (real name unknown) */
#define TRISTRIPNUMBINS 4 /* real name unknown */
#define RwInt32MINVAL ((RwInt32)0x80000000)

/* TriStripAddEdge (bameshop.c's, inlined): the edge v1-v2 of a triangle, the other triangle's edge v2-v1 if it has
 * one side free */
static Edge *TriStripAddEdge(RwFreeList *edgeFreeList, Edge **edgelist, RwUInt16 v1, RwUInt16 v2, RwUInt32 tri,
                             TriBinEntry **binEntryArray)
{
    Edge *temp;
    Edge *newEdge;

    temp = *edgelist;
    while (temp)
    {
        if (v1 == temp->v2 && v2 == temp->v1 && !temp->tri2)
        {
            temp->tri1->adjCount++;
            binEntryArray[tri]->adjCount++;
            temp->tri2 = binEntryArray[tri];
            return temp;
        }
        temp = temp->next;
    }

    newEdge = (Edge *)RwFreeListAlloc(edgeFreeList, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    newEdge->v1 = v1;
    newEdge->v2 = v2;
    newEdge->tri1 = binEntryArray[tri];
    newEdge->tri2 = NULL;
    newEdge->next = *edgelist;
    *edgelist = newEdge;

    return newEdge;
}

/* TriStripBinEntryArrayCreate (bameshop.c's): a bin entry for each triangle, with its edges */
TriBinEntry **TriStripBinEntryArrayCreate(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge **edgelist,
                                                 RpBuildMeshTriangle *triList)
{
    TriBinEntry **binEntryArray;
    RwUInt32 i;

    binEntryArray = (TriBinEntry **)RwMalloc(numTris * sizeof(TriBinEntry *), rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    meshOpFreeLists->binEntryFreeList =
        RwFreeListCreate(sizeof(TriBinEntry), numTris, 4, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    meshOpFreeLists->edgeFreeList =
        RwFreeListCreate(sizeof(Edge), numTris / 2 + 1, 4, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i] = (TriBinEntry *)RwFreeListAlloc(meshOpFreeLists->binEntryFreeList,
                                                          rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
        binEntryArray[i]->adjCount = 0;
        binEntryArray[i]->tri = i;
        binEntryArray[i]->prev = NULL;
        binEntryArray[i]->next = NULL;
        binEntryArray[i]->used = FALSE;

        binEntryArray[i]->edge[0] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[0],
                                                    triList[i].vertIndex[1], i, binEntryArray);
        binEntryArray[i]->edge[1] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[1],
                                                    triList[i].vertIndex[2], i, binEntryArray);
        binEntryArray[i]->edge[2] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[2],
                                                    triList[i].vertIndex[0], i, binEntryArray);
    }

    return binEntryArray;
}

/* TriStripGetTriEdge (bameshop.c's, inlined): the triangle's edge between v1 and v2 */
static Edge *TriStripGetTriEdge(TriBinEntry *binEntry, RwUInt16 v1, RwUInt16 v2)
{
    if ((binEntry->edge[0]->v1 == v1 && binEntry->edge[0]->v2 == v2) ||
        (binEntry->edge[0]->v1 == v2 && binEntry->edge[0]->v2 == v1))
    {
        return binEntry->edge[0];
    }

    if ((binEntry->edge[1]->v1 == v1 && binEntry->edge[1]->v2 == v2) ||
        (binEntry->edge[1]->v1 == v2 && binEntry->edge[1]->v2 == v1))
    {
        return binEntry->edge[1];
    }

    if ((binEntry->edge[2]->v1 == v1 && binEntry->edge[2]->v2 == v2) ||
        (binEntry->edge[2]->v1 == v2 && binEntry->edge[2]->v2 == v1))
    {
        return binEntry->edge[2];
    }

    return NULL;
}

void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt);

/* TriStripMarkTriUsed (bameshop.c's): uses a triangle, or marks it used for a trial; each unused neighbour of a used
 * triangle has one free neighbour less and moves to the front of that bin */
void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt)
{
    RwUInt8 i;
    TriBinEntry *newTri;

    if (currentAttempt < TRISTRIPNUMTRIALS)
    {
        tri->used2 = TRUE;
        return;
    }

    tri->used = TRUE;

    if (binListArray[tri->adjCount].head == tri)
    {
        binListArray[tri->adjCount].head = binListArray[tri->adjCount].head->next;
        if (binListArray[tri->adjCount].head)
        {
            binListArray[tri->adjCount].head->prev = NULL;
        }
    }
    else
    {
        if (tri->next)
        {
            tri->next->prev = tri->prev;
        }
        if (tri->prev)
        {
            tri->prev->next = tri->next;
        }
    }

    for (i = 0; i < 3; i++)
    {
        newTri = NULL;
        if (tri->edge[i]->tri1 && tri->edge[i]->tri1 != tri && !tri->edge[i]->tri1->used)
        {
            newTri = tri->edge[i]->tri1;
        }
        else if (tri->edge[i]->tri2 && !tri->edge[i]->tri2->used)
        {
            newTri = tri->edge[i]->tri2;
        }

        if (!newTri)
        {
            continue;
        }

        if (binListArray[newTri->adjCount].head == newTri)
        {
            binListArray[newTri->adjCount].head = binListArray[newTri->adjCount].head->next;
            if (binListArray[newTri->adjCount].head)
            {
                binListArray[newTri->adjCount].head->prev = NULL;
            }
        }
        else
        {
            if (newTri->next)
            {
                newTri->next->prev = newTri->prev;
            }
            if (newTri->prev)
            {
                newTri->prev->next = newTri->next;
            }
        }

        newTri->adjCount--;
        newTri->next = binListArray[newTri->adjCount].head;
        if (newTri->next)
        {
            newTri->next->prev = newTri;
        }
        binListArray[newTri->adjCount].head = newTri;
        newTri->prev = NULL;
    }
}

/* TriStripJoin's room for the stitching, a strip: the repeated vertices it writes between two strips */
#define TRISTRIPJOINEXTRA 6 /* real name unknown */

/* TriStripFollow (bameshop.c's): follows a strip from an edge, using its triangles; how many it added. The edge tests
 * set turnResult, one variable for both (the game's code after the call lines up only so). The third vertex's edge is
 * indexed three times, each % 3 with its own divide-by-zero check (0x3808d4-0x380910). Each pass starts with the
 * strip's last two vertices (v1, v2, as Android's), which this version no longer uses: their loads die, but their
 * if/else is still there when loop.c runs, so the edge tests' compare (gcse's PRE insertion at the loop's top, $s6 at
 * 0x0038081C) comes after a label and stays in the loop, while the choice's, used in its own block, is hoisted (kept
 * on the stack, 0x003807F8). The missing triangle returns from the loop, as Android's (both returns share the move
 * at 0x00380B8C, ahead of the restores). */
RwUInt32 TriStripFollow(TriStripListEntry *strip, Edge *nextEdge, TriBinList *binListArray,
                               RpBuildMeshTriangle *triList, RwInt32 currentAttempt)
{
    RwUInt32 addedTris;
    Edge *prevEdge;
    Edge *otherEdge;
    RwBool turnResult;

    addedTris = 0;
    otherEdge = NULL;

    while (nextEdge)
    {
        TriBinEntry *bestTri;
        RwInt32 edgeIndex;
        RwUInt16 v1;
        RwUInt16 v2;
        RwUInt16 v3;

        if (strip->stripLen & 1)
        {
            v1 = strip->strip[strip->stripLen - 1];
            v2 = strip->strip[strip->stripLen - 2];
        }
        else
        {
            v1 = strip->strip[strip->stripLen - 2];
            v2 = strip->strip[strip->stripLen - 1];
        }

        bestTri = NULL;
        edgeIndex = -1;
        if (currentAttempt < TRISTRIPNUMTRIALS)
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used2)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used2)
            {
                bestTri = nextEdge->tri2;
            }
        }
        else
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used)
            {
                bestTri = nextEdge->tri2;
            }
        }

        if (!bestTri)
        {
            return addedTris;
        }

        addedTris++;

        TriStripMarkTriUsed(bestTri, binListArray, currentAttempt);

        /* As the PC SDK's (not Android's): the new triangle's third vertex is the one its edge after nextEdge doesn't
         * share with nextEdge, found from the edges rather than from triList */
        if (nextEdge == bestTri->edge[0])
        {
            edgeIndex = 0;
        }
        else if (nextEdge == bestTri->edge[1])
        {
            edgeIndex = 1;
        }
        else if (nextEdge == bestTri->edge[2])
        {
            edgeIndex = 2;
        }

        if (bestTri->edge[(edgeIndex + 1) % 3]->tri1 == bestTri)
        {
            v3 = bestTri->edge[(edgeIndex + 1) % 3]->v2;
        }
        else
        {
            v3 = bestTri->edge[(edgeIndex + 1) % 3]->v1;
        }

        prevEdge = nextEdge;
        nextEdge = TriStripGetTriEdge(bestTri, strip->strip[strip->stripLen - 1], v3);

        if (currentAttempt < TRISTRIPNUMTRIALS)
            turnResult = !nextEdge || !EDGEFREE2(nextEdge);
        else
            turnResult = !nextEdge || !EDGEFREE(nextEdge);
        if (turnResult)
        {
            if (bestTri->edge[0] != prevEdge && bestTri->edge[0] != nextEdge)
            {
                otherEdge = bestTri->edge[0];
            }
            else if (bestTri->edge[1] != prevEdge && bestTri->edge[1] != nextEdge)
            {
                otherEdge = bestTri->edge[1];
            }
            else if (bestTri->edge[2] != prevEdge && bestTri->edge[2] != nextEdge)
            {
                otherEdge = bestTri->edge[2];
            }

            if (currentAttempt < TRISTRIPNUMTRIALS)
                turnResult = otherEdge && EDGEFREE2(otherEdge);
            else
                turnResult = otherEdge && EDGEFREE(otherEdge);

            if (turnResult)
            {
                if (strip->stripLen & 1)
                {
                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = NULL;
                }
                else
                {
                    strip->strip[strip->stripLen] = strip->strip[strip->stripLen - 2];
                    strip->stripLen++;

                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = otherEdge;
                }
            }
            else
            {
                strip->strip[strip->stripLen] = v3;
                strip->stripLen++;
                nextEdge = NULL;
            }
        }
        else
        {
            strip->strip[strip->stripLen] = v3;
            strip->stripLen++;
        }
    }

    return addedTris;
}

/* TriStripBinEntryArrayDestroy (bameshop.c's, inlined) */
static TriBinEntry **TriStripBinEntryArrayDestroy(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge *edge,
                                                  TriBinEntry **binEntryArray)
{
    RwUInt32 i;

    while (edge)
    {
        Edge *next = edge->next;

        RwFreeListFree(meshOpFreeLists->edgeFreeList, edge);
        edge = next;
    }
    RwFreeListDestroy(meshOpFreeLists->edgeFreeList);
    meshOpFreeLists->edgeFreeList = NULL;

    for (i = 0; i < numTris; i++)
    {
        RwFreeListFree(meshOpFreeLists->binEntryFreeList, binEntryArray[i]);
        binEntryArray[i] = NULL;
    }
    RwFreeListDestroy(meshOpFreeLists->binEntryFreeList);
    meshOpFreeLists->binEntryFreeList = NULL;
    RwFree(binEntryArray);

    return NULL;
}

/* TriStripStripTris (bameshop.c's): the default tristripper's strips */
RwBool TriStripStripTris(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList,
                                RwBool preprocess)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i, j;
    RwUInt32 trisUsed = 0;
    RwUInt32 trisUsedTemp = 0;
    TriBinList binListArray[TRISTRIPNUMBINS];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset, cacheOffset;
    MeshOpFreeLists meshOpFreeLists;
    RwInt32 bestOffset, currentAttempt;
    RwUInt32 bestSize = 0;
    RwBool testResult;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                      rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize,
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize,
                                                rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    while (trisUsed < numTris)
    {
        bestOffset = 0;
        bestSize = 0;
        if (preprocess)
        {
            currentAttempt = 0;
        }
        else
        {
            currentAttempt = TRISTRIPNUMTRIALS - 1;
        }
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                            rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head->used2 = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;

            i = 1;
            while (!binListArray[i].head)
            {
                i++;
            }

            if (EDGEAVAIL(binListArray[i].head->edge[2]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[1]) >= 2)
            {
                offset = 1;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[0]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[2]) >= 2)
            {
                offset = 2;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[1]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[0]) >= 2)
            {
                offset = 0;
            }
            else
            {
                if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[1]))
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        offset = 2;
                    }
                    else
                    {
                        offset = 1;
                    }
                }
                else
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[1]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        offset = 0;
                    }
                    else
                    {
                        offset = 1;
                    }
                }
            }

            /* trisUsedTemp is saved first: of the six orders of these three copies, only this one gives the SDK
               object's code (the others are 4 to 9 bytes off, fm8), and libGTASA has trisUsedTemp as a constant with
               no row, so nothing contradicts it. */
            trisUsedTemp = trisUsed;
            cacheOffset = offset;
            bestOffset = offset;
        nextAttempt:
            trisUsed = trisUsedTemp;
            for (j = 0; j < numTris; j++)
            {
                binEntryArray[j]->used2 = binEntryArray[j]->used;
            }

            switch (currentAttempt++)
            {
            case 0:
                offset = cacheOffset % 3;
                break;
            case 1:
                offset = (cacheOffset + 1) % 3;
                break;
            case 2:
                offset = (cacheOffset + 2) % 3;
                break;
            default:
                offset = bestOffset;
                break;
            }

            switch (offset)
            {
            case 0:
                nextEdge = binListArray[i].head->edge[1];
                firstEdge = binListArray[i].head->edge[0];
                break;
            case 1:
                nextEdge = binListArray[i].head->edge[2];
                firstEdge = binListArray[i].head->edge[1];
                break;
            case 2:
                nextEdge = binListArray[i].head->edge[0];
                firstEdge = binListArray[i].head->edge[2];
                break;
            }

            source = &triList[binListArray[i].head->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(binListArray[i].head, binListArray, currentAttempt);
            trisUsed++;

            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, currentAttempt);

            if (currentAttempt < TRISTRIPNUMTRIALS)
            {
                testResult = EDGEFREE2(firstEdge) > 0;
            }
            else
            {
                testResult = EDGEFREE(firstEdge) > 0;
            }
            if (testResult)
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, currentAttempt);

                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < TRISTRIPNUMTRIALS)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < TRISTRIPNUMTRIALS)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), buildStrip);

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

/* TriStripStripTrisExhaustive (bameshop.c's): the exhaustive tristripper's strips */
RwBool TriStripStripTrisExhaustive(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i;
    RwUInt32 trisUsed = 0;
    TriBinList binListArray[TRISTRIPNUMBINS];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset = 0;
    MeshOpFreeLists meshOpFreeLists;
    TriBinEntry *bestTri;
    RwInt32 bestLength = 0;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                      rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize,
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize,
                                                rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    while (trisUsed < numTris)
    {
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                            rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;
            RwInt32 startTrisUsed = trisUsed;

            bestTri = NULL;
            bestLength = RwInt32MINVAL;
            for (i = 1; i < TRISTRIPNUMBINS; i++)
            {
                TriBinEntry *entry = binListArray[i].head;

                while (entry)
                {
                    RwUInt32 j;
                    RwInt32 length;

                    for (j = 0; j < 3; j++)
                    {
                        if (EDGEAVAIL(entry->edge[(1 + j) % 3]))
                        {
                            RwUInt32 k;

                            for (k = 0; k < numTris; k++)
                            {
                                binEntryArray[k]->used2 = binEntryArray[k]->used;
                            }

                            switch (j)
                            {
                            case 0:
                                nextEdge = entry->edge[1];
                                firstEdge = entry->edge[0];
                                break;
                            case 1:
                                nextEdge = entry->edge[2];
                                firstEdge = entry->edge[1];
                                break;
                            case 2:
                                nextEdge = entry->edge[0];
                                firstEdge = entry->edge[2];
                                break;
                            }

                            source = &triList[entry->tri];

                            buildStrip->strip[0] = source->vertIndex[(0 + j) % 3];
                            buildStrip->strip[1] = source->vertIndex[(1 + j) % 3];
                            buildStrip->strip[2] = source->vertIndex[(2 + j) % 3];
                            buildStrip->stripLen = 3;

                            TriStripMarkTriUsed(entry, binListArray, 1);
                            trisUsed = startTrisUsed + 1;
                            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, 1);
                            length =
                                (trisUsed - startTrisUsed) -
                                (buildStrip->stripLen - (trisUsed - startTrisUsed));

                            if (length > bestLength)
                            {
                                bestLength = length;
                                bestTri = entry;
                                offset = j;
                            }
                        }
                    }

                    entry = entry->next;
                }
            }

            switch (offset)
            {
            case 0:
                nextEdge = bestTri->edge[1];
                firstEdge = bestTri->edge[0];
                break;
            case 1:
                nextEdge = bestTri->edge[2];
                firstEdge = bestTri->edge[1];
                break;
            case 2:
                nextEdge = bestTri->edge[0];
                firstEdge = bestTri->edge[2];
                break;
            }

            source = &triList[bestTri->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(bestTri, binListArray, TRISTRIPNUMTRIALS);
            trisUsed = startTrisUsed + 1;
            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, TRISTRIPNUMTRIALS);

            if (EDGEAVAIL(firstEdge))
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, TRISTRIPNUMTRIALS);

                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), buildStrip);

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

/* TriStripJoin (bameshop.c's): joins the strips into one, starting each on the vertex the last ended on where it can,
 * else stitching them with repeated vertices. The stitch without a shared vertex tests for the two-vertex case first
 * (0x38289c: its code first, the three-vertex one after) */
RwBool TriStripJoin(TriStripList *stripList, RwBool maintainWinding)
{
    RwUInt32 i;
    TriStripListEntry *newStrip;
    TriStripListEntry *stripPtr;
    TriStripListEntry *next;

    if (!stripList->head)
    {
        return FALSE;
    }

    newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                    rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    newStrip->stripLen = 0;
    newStrip->stripSize = 0;
    for (stripPtr = stripList->head; stripPtr; stripPtr = stripPtr->next)
    {
        newStrip->stripSize += stripPtr->stripLen + TRISTRIPJOINEXTRA;
    }
    newStrip->strip =
        (RwUInt16 *)RwMalloc(newStrip->stripSize * sizeof(RwUInt32), rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    stripPtr = stripList->head;
    for (i = 0; i < stripPtr->stripLen; i++)
    {
        newStrip->strip[newStrip->stripLen] = stripPtr->strip[i];
        newStrip->stripLen++;
    }
    RwFree(stripPtr->strip);
    stripPtr->strip = NULL;
    next = stripPtr->next;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
    stripPtr = next;

    while (stripPtr)
    {
        TriStripListEntry *tempStrip;

        /* As the PC SDK's (not Android's): the next strip starts on the joined strip's last vertex, else on its
         * second-to-last, else it's the first left, and the repeated vertices are written straight in */
        tempStrip = stripPtr;
        while (tempStrip)
        {
            if (newStrip->strip[newStrip->stripLen - 1] == tempStrip->strip[0])
            {
                if ((newStrip->stripLen & 1) && maintainWinding)
                {
                    newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                    newStrip->stripLen++;
                }
                else
                {
                    /* TODO(#1497): empty, but its jump keeps the break past the 30 instructions gcc's expand_end_loop
                     * looks through for the loop's exit test: without it the whole found case is rolled to the end
                     * with the test, and the search isn't rotated or its invariant loads hoisted as in the game
                     * (0x382808-0x382838), as the second search is */
                }
                break;
            }
            tempStrip = tempStrip->next;
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            while (tempStrip)
            {
                if (newStrip->strip[newStrip->stripLen - 2] == tempStrip->strip[0])
                {
                    if (!(newStrip->stripLen & 1) && maintainWinding)
                    {
                        newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                        newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                        newStrip->stripLen += 2;
                    }
                    else
                    {
                        newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                        newStrip->stripLen++;
                    }
                    break;
                }
                tempStrip = tempStrip->next;
            }
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            if (!(newStrip->stripLen & 1) || !maintainWinding)
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                newStrip->stripLen += 2;
            }
            else
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                newStrip->strip[newStrip->stripLen + 2] = tempStrip->strip[0];
                newStrip->stripLen += 3;
            }
        }

        for (i = 0; i < tempStrip->stripLen; i++)
        {
            newStrip->strip[newStrip->stripLen] = tempStrip->strip[i];
            newStrip->stripLen++;
        }
        RwFree(tempStrip->strip);
        tempStrip->strip = NULL;

        if (stripPtr == tempStrip)
        {
            stripPtr = stripPtr->next;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), tempStrip);
        }
        else
        {
            TriStripListEntry *tempStrip2;

            for (tempStrip2 = stripPtr; tempStrip2->next != tempStrip; tempStrip2 = tempStrip2->next)
            {
            }
            tempStrip2->next = tempStrip->next;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), tempStrip);
        }
    }

    stripList->head = newStrip;
    newStrip->next = NULL;

    return TRUE;
}

/* The tri-strip mesh's start (RenderWare's RpTriStripMesh: the list of polygons that end a strip at 0x4) and a tunnel,
 * a path of alternately strip and non-strip edges and the polygons along it (invented layout: its length, the longest
 * one searched for, edges and polygons at 0x0, 0x4, 0x8 and 0xC) */

typedef struct _rpTriStripTunnel
{
    RwUInt32 length;
    RwUInt32 maxLength;
    RpTriStripEdge **edges;
    RpTriStripPolygon **polygons;
} _rpTriStripTunnel;

RwBool TriStripStripTris(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList,
                         RwBool maintainWinding);
RwBool TriStripStripTrisExhaustive(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList);
RwBool TriStripJoin(TriStripList *stripList, RwBool maintainWinding);
TriBinEntry **TriStripBinEntryArrayCreate(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge **edgelist,
                                          RpBuildMeshTriangle *triList);
RwUInt32 TriStripFollow(TriStripListEntry *strip, Edge *nextEdge, TriBinList *binListArray,
                        RpBuildMeshTriangle *triList, RwInt32 currentAttempt);
void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt);

/* TriStripMeshGenerate (bameshop.c's): the default tristripper, material by material */
RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *mesh, RwBool preprocess, RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * mesh->numTriangles,
                                                   rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < mesh->numTriangles; i++)
    {
        triPointers[i] = &(mesh->meshTriangles[i]);
    }

    qsort(triPointers, mesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (mesh->numTriangles >= 2)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < mesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                lastMat = triPointers[i]->material;
                numMats++;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats,
                                    rwMEMHINTDUR_FUNCTION | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (mesh->numTriangles >= 2)
    {
        for (i = 0; i < mesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = mesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RPMESHGLOBAL(triStripListEntryFreeList) = RwFreeListCreate(sizeof(TriStripListEntry), (mesh->numTriangles / 10) + 5,
                                                               4, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    tempTriPtr = triPointers;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices,
                                                  rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTris(triList, outMeshInfo[i].numIndices, &stripList, preprocess);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
        }

        RwFree(triList);
    }

    RwFreeListDestroy(RPMESHGLOBAL(triStripListEntryFreeList));
    RPMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RPMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RPMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        meshEl++;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
    }

    RwFree(triPointers);
    RwFree(outMeshes);
    RwFree(outMeshInfo);

    return result;
}

/* RpTriStripMeshTunnel's data (RenderWare's RpTriStripTunnelData) */
typedef RwUInt32 (*RpTriStripCostCallBack)(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data);

typedef struct RpTriStripTunnelData
{
    RwReal quality;
    RwUInt32 lengthLimit;
    RpTriStripCostCallBack costCB;
    void *data;
} RpTriStripTunnelData;

/* The tunnel search's stack: an edge to cross, the polygon past it and the tunnel's length there (invented layout) */
typedef struct _rpTriStripTunnelStack
{
    RpTriStripEdge *edge;
    RpTriStripPolygon *polygon;
    RwUInt32 length;
} _rpTriStripTunnelStack;

/* bameshop.c's _rpTriStripTunnelEdges: flips a tunnel's edges in or out of the strips */
static void _rpTriStripTunnelEdges(_rpTriStripTunnel *tunnel)
{
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i++)
        tunnel->edges[i]->strip = !tunnel->edges[i]->strip;
}

/* bameshop.c's _rpTriStripTunnelCheckStrips: whether no strip through the tunnel's polygons loops back on itself */
static RwBool _rpTriStripTunnelCheckStrips(_rpTriStripTunnel *tunnel)
{
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i += 2)
    {
        RpTriStripPolygon *prev = tunnel->polygons[i];
        RpTriStripPolygon *curr = tunnel->polygons[i + 1];
        RpTriStripPolygon *next = RpTriStripPolygonFollowStrip(curr, prev);

        while (next && prev != next)
        {
            RpTriStripPolygon *temp = RpTriStripPolygonFollowStrip(next, curr);

            curr = next;
            next = temp;
        }

        if (next)
            return FALSE;
    }

    return TRUE;
}

/* bameshop.c's _rpTriStripTunnelCost: the cost of the strips through the tunnel's polygons, each costed once from its
 * start */
static RwUInt32 _rpTriStripTunnelCost(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData)
{
    /* the frame number it marks the polygons it has costed with (0x667b94) */
    static RwUInt32 testFrame = 1;
    RwUInt32 i, cost = 0;

    for (i = 0; i <= tunnel->length; i++)
    {
        RpTriStripPolygon *start = tunnel->polygons[i];

        if (testFrame != start->testFrame)
        {
            RpTriStripPolygon *next = RpTriStripPolygonFollowStrip(start, NULL);

            while (next)
            {
                RpTriStripPolygon *temp = RpTriStripPolygonFollowStrip(next, start);

                start = next;
                next = temp;
            }

            cost += tunnelData->costCB(start, testFrame, tunnelData->data);
        }
    }
    testFrame++;

    return cost;
}

/* _rpTriStripTunnelValid (bameshop.c's): whether flipping a tunnel's edges makes the strips cheaper: an odd tunnel
 * must end at a strip end, the flipped strips must not loop back on themselves, and the strips through the tunnel's
 * polygons must cost less flipped than as they are. The edges are as they were on return */
RwBool _rpTriStripTunnelValid(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *data)
{
    RwBool valid;
    RwUInt32 newCost;

    if ((tunnel->length & 1) && !tunnel->polygons[tunnel->length]->inEndLink.next)
        return FALSE;

    _rpTriStripTunnelEdges(tunnel);
    valid = _rpTriStripTunnelCheckStrips(tunnel);
    if (!valid || tunnel->length < 2)
    {
        _rpTriStripTunnelEdges(tunnel);
    }
    else
    {
        newCost = _rpTriStripTunnelCost(tunnel, data);
        _rpTriStripTunnelEdges(tunnel);
        valid = newCost < _rpTriStripTunnelCost(tunnel, data);
    }

    return valid;
}

/* _rpTriStripTunnelFind (bameshop.c's): looks for a tunnel from the polygon at its start, depth first: from each
 * polygon reached, the edges that alternate with the last one crossed lead to polygons not already on it, up to the
 * length searched for; TRUE when _rpTriStripTunnelValid takes the tunnel found. Defined before it: the game calls it */
RwBool _rpTriStripTunnelValid(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *data);

RwBool _rpTriStripTunnelFind(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *data, _rpTriStripTunnelStack *steps)
{
    _rpTriStripTunnelStack *top;
    RpTriStripPolygon *polygon;
    RpTriStripEdge *edge;
    RwBool strip;
    RwUInt32 i, j;

    top = steps;
    for (i = 0; i < tunnel->polygons[0]->numEdges; i++)
    {
        edge = tunnel->polygons[0]->edges[i];

        if (!edge->strip)
        {
            polygon = tunnel->polygons[0] == edge->poly1 ? edge->poly2 : edge->poly1;

            if (polygon)
            {
                top->edge = edge;
                top->polygon = polygon;
                top->length = 1;
                top++;
            }
        }
    }

    while (steps < top)
    {
        top--;

        tunnel->length = top->length;
        tunnel->edges[tunnel->length - 1] = top->edge;
        tunnel->polygons[tunnel->length] = top->polygon;
        strip = tunnel->length & 1;

        if (_rpTriStripTunnelValid(tunnel, data))
        {
            return TRUE;
        }

        if (tunnel->length < tunnel->maxLength)
        {
            polygon = tunnel->polygons[tunnel->length];
            for (i = 0; i < polygon->numEdges; i++)
            {
                edge = polygon->edges[i];

                if (strip == edge->strip && edge != tunnel->edges[tunnel->length - 1])
                {
                    top->polygon = polygon == edge->poly1 ? edge->poly2 : edge->poly1;

                    if (top->polygon)
                    {
                        for (j = 0; j <= tunnel->length; j++)
                        {
                            if (top->polygon == tunnel->polygons[j])
                            {
                                break;
                            }
                        }

                        if (j > tunnel->length)
                        {
                            top->length = tunnel->length + 1;
                            top->edge = edge;
                            top++;
                        }
                    }
                }
            }
        }
    }

    return FALSE;
}

/* The tri-stripper's polygon tests (bameshop.c's, inlined) */
static RxVertexIndex _rpTriStripPolygonSharedVertex3(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                     RpTriStripPolygon *polygon3)
{
    RwUInt32 i, j, k;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                for (k = 0; k < polygon3->numEdges; k++)
                {
                    if (polygon1->vertIndex[i] == polygon3->vertIndex[k])
                    {
                        goto found;
                    }
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}


static RxVertexIndex _rpTriStripPolygonSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                goto found;
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}


static RxVertexIndex _rpTriStripPolygonOtherSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                          RxVertexIndex index)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        if (index != polygon1->vertIndex[i])
        {
            for (j = 0; j < polygon2->numEdges; j++)
            {
                if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
                {
                    goto found;
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}


static RxVertexIndex _rpTriStripPolygonOtherVertex(RpTriStripPolygon *polygon, RxVertexIndex index1,
                                                   RxVertexIndex index2)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 != polygon->vertIndex[i] && index2 != polygon->vertIndex[i])
        {
            break;
        }
    }

    return polygon->vertIndex[i];
}


static RwBool _rpTriStripPolygonWindingCorrect(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                               RwUInt32 winding)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 == polygon->vertIndex[i])
        {
            break;
        }
    }

    if (index2 == polygon->vertIndex[(i + 1) % polygon->numEdges])
    {
        return (winding == 1);
    }

    return (winding == 2);
}


/* _rpTriStripPolygonStripIndex (bameshop.c's, inlined), with its test the other way round: the game has the store of
 * a vertex that is none of the three on the fall-through of the third compare (0x00384720-0x00384738) */
static RwBool _rpTriStripPolygonStripIndex(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                           RxVertexIndex index3, RxVertexIndex *index)
{
    RwUInt32 i;
    RwBool tristrip = FALSE;

    *index = index1;
    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 != polygon->vertIndex[i] && index2 != polygon->vertIndex[i] && index3 != polygon->vertIndex[i])
        {
            *index = polygon->vertIndex[i];
        }
        else if (index2 == polygon->vertIndex[i])
        {
            tristrip = TRUE;
        }
    }

    return tristrip;
}


static RwUInt32 _rpTriStripPolygonSharedVertices(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 numShared = 0;
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                numShared++;
                break;
            }
        }
    }

    return numShared;
}


static RwUInt32 _rpTriStripPolygonAdjCount(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 adj = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        RpTriStripEdge *edge = polygon->edges[i];

        if ((edge->poly1 && polygon != edge->poly1 && edge->poly1->inFreeLink.next) ||
            (edge->poly2 && polygon != edge->poly2 && edge->poly2->inFreeLink.next))
        {
            adj++;
        }
    }

    return adj;
}

/* bameshop.c's _rpTriStripEdgeFindNext, which RpTriStripMeshQuick inlines: the polygon's next edge along the strip,
 * one away from otherIndex first, else any. The game tries the second search only when the first found nothing and
 * tests i == 3 again after both (0x386518: the first search's exit there, i ^ 3 in its delay slot), with testEdge
 * cleared first */
static RpTriStripEdge *_rpTriStripEdgeFindNext(RpTriStripEdge *edge, RpTriStripPolygon *polygon,
                                               RxVertexIndex otherIndex, RwUInt32 testFrame)
{
    RwUInt32 i;
    RpTriStripEdge *testEdge = NULL;
    RpTriStripPolygon *testPolygon;

    for (i = 0; i < 3; i++)
    {
        testEdge = polygon->edges[i];
        if (edge != testEdge && otherIndex != testEdge->vert1 && otherIndex != testEdge->vert2)
        {
            testPolygon = polygon == testEdge->poly1 ? testEdge->poly2 : testEdge->poly1;
            if (testPolygon && testFrame != testPolygon->testFrame && testPolygon->inFreeLink.next)
            {
                break;
            }
        }
    }

    if (i == 3)
    {
        for (i = 0; i < 3; i++)
        {
            testEdge = polygon->edges[i];
            if (edge != testEdge)
            {
                testPolygon = polygon == testEdge->poly1 ? testEdge->poly2 : testEdge->poly1;
                if (testPolygon && testFrame != testPolygon->testFrame && testPolygon->inFreeLink.next)
                {
                    break;
                }
            }
        }
    }

    if (i == 3)
    {
        testEdge = NULL;
    }

    return testEdge;
}

/* _rpTriStripMeshCreate (bameshop.c's): a tri-strip mesh of the triangles, with an edge between each two that share
 * two vertices */
RpTriStripMesh *_rpTriStripMeshCreate(RpBuildMeshTriangle **triangles, RwUInt32 numTriangles)
{
    RwUInt32 i, j;
    RpTriStripMesh *mesh;
    RpTriStripEdge *edge, *testEdge;
    RpTriStripPolygon *poly;
    _rpTriStripVertex *vertices;
    _rpTriStripEdge *edges, *nextEdge;
    RwUInt32 numVertices;

    numVertices = 0;
    for (i = 0; i < numTriangles; i++)
    {
        for (j = 0; j < 3; j++)
        {
            if (triangles[i]->vertIndex[j] > numVertices)
            {
                numVertices = triangles[i]->vertIndex[j];
            }
        }
    }

    vertices = (_rpTriStripVertex *)RwMalloc(numVertices * sizeof(_rpTriStripVertex),
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    for (i = 0; i < numVertices; i++)
    {
        rwLinkListInitialize(&vertices[i].triangleList);
    }

    edges = (_rpTriStripEdge *)RwMalloc(numTriangles * 3 * sizeof(_rpTriStripEdge),
                                        rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    nextEdge = edges;

    mesh = (RpTriStripMesh *)RwMalloc(
        sizeof(RpTriStripMesh) + numTriangles * (sizeof(RpTriStripPolygon) + 3 * sizeof(RpTriStripEdge)),
        rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    mesh->numPolygons = numTriangles;
    rwLinkListInitialize(&mesh->polygonEndList);
    rwLinkListInitialize(&mesh->polygonFreeList);
    rwLinkListInitialize(&mesh->polygonUsedList);
    rwLinkListInitialize(&mesh->edgeFreeList);
    rwLinkListInitialize(&mesh->edgeUsedList);

    poly = (RpTriStripPolygon *)(mesh + 1);
    edge = (RpTriStripEdge *)(poly + numTriangles);

    for (i = 0; i < numTriangles; i++)
    {
        poly->vertIndex[0] = triangles[i]->vertIndex[0];
        poly->vertIndex[1] = triangles[i]->vertIndex[1];
        poly->vertIndex[2] = triangles[i]->vertIndex[2];

        rwLinkListAddLLLink(&mesh->polygonUsedList, &poly->inUsedLink);
        rwLinkListAddLLLink(&mesh->polygonEndList, &poly->inEndLink);
        poly->numEdges = 3;
        poly->testFrame = 0;

        for (j = 0; j < 3; j++)
        {
            RxVertexIndex index1, index2;
            _rpTriStripVertex *vertex;
            RwLLLink *curr, *end;

            index1 = poly->vertIndex[j];
            index2 = poly->vertIndex[(j + 1) % 3];
            if (index1 > index2)
            {
                RxVertexIndex temp = index1;

                index1 = index2;
                index2 = temp;
            }
            vertex = &vertices[index1];

            curr = rwLinkListGetFirstLLLink(&vertex->triangleList);
            end = rwLinkListGetTerminator(&vertex->triangleList);
            while (curr != end)
            {
                testEdge = rwLLLinkGetData(curr, _rpTriStripEdge, inVertexLink)->edge;
                if (index2 == testEdge->vert2 && NULL == testEdge->poly2 &&
                    2 == _rpTriStripPolygonSharedVertices(poly, testEdge->poly1))
                {
                    break;
                }
                curr = rwLLLinkGetNext(curr);
            }

            if (curr != end)
            {
                poly->edges[j] = testEdge;
                testEdge->poly2 = poly;
            }
            else
            {
                rwLinkListAddLLLink(&mesh->edgeUsedList, &edge->inUsedLink);
                poly->edges[j] = edge;
                edge->poly1 = poly;
                edge->poly2 = NULL;
                edge->vert1 = index1;
                edge->vert2 = index2;
                edge->strip = FALSE;

                nextEdge->edge = edge;
                rwLinkListAddLLLink(&vertex->triangleList, &nextEdge->inVertexLink);
                nextEdge++;
                edge++;
            }
        }

        poly++;
    }

    RwFree(edges);
    RwFree(vertices);

    return mesh;
}

/* _rpTriStripGetStrip (bameshop.c's): a strip's first three polygons and vertices from its end */
void _rpTriStripGetStrip(RwLLLink *link, RpTriStripPolygon **polygon1, RpTriStripPolygon **polygon2,
                                RpTriStripPolygon **polygon3, RxVertexIndex *index1, RxVertexIndex *index2,
                                RxVertexIndex *index3)
{
    *polygon1 = rwLLLinkGetData(link, RpTriStripPolygon, inEndLink);
    *polygon2 = RpTriStripPolygonFollowStrip(*polygon1, NULL);
    if (!*polygon2)
    {
        *index1 = (*polygon1)->vertIndex[0];
        *index2 = (*polygon1)->vertIndex[1];
        *index3 = (*polygon1)->vertIndex[2];
        *polygon3 = NULL;
    }
    else
    {
        *polygon3 = RpTriStripPolygonFollowStrip(*polygon2, *polygon1);
        if (!*polygon3)
        {
            *index3 = _rpTriStripPolygonSharedVertex2(*polygon1, *polygon2);
        }
        else
        {
            *index3 = _rpTriStripPolygonSharedVertex3(*polygon1, *polygon2, *polygon3);
        }

        *index2 = _rpTriStripPolygonOtherSharedVertex2(*polygon1, *polygon2, *index3);

        *index1 = _rpTriStripPolygonOtherVertex(*polygon1, *index2, *index3);
    }
}

/* _rpTriStripMeshCreateOutput (bameshop.c's): writes the mesh's strips as one, with repeated vertices between them
 * and swaps where the winding needs one */
void _rpTriStripMeshCreateOutput(RpTriStripMesh *inMesh, RpMesh *outMesh, RpTriStripData *data)
{
    RwLLLink *curr, *end;
    RpTriStripPolygon *polygon1, *polygon2, *polygon3;
    RwUInt32 winding;
    RxVertexIndex *indices;
    RxVertexIndex index1, index2, index3;
    RxVertexIndex index, testIndex;

    winding = data->ignoreWinding ? 0 : 1;
    indices = outMesh->indices;
    curr = end = rwLinkListGetTerminator(&inMesh->polygonEndList);

    for (;;)
    {
        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }

                    if (indices != outMesh->indices)
                    {
                        indices[0] = indices[-1];
                        indices[1] = index1;
                        indices += 2;
                    }

                    break;
                }
            }
        }

        if (curr == end)
        {
            curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList);
            if (curr == end)
            {
                break;
            }

            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (indices != outMesh->indices)
            {
                indices[0] = indices[-1];
                indices[1] = index1;
                indices += 2;
            }
            *indices++ = index1;
        }

        *indices++ = index1;
        *indices++ = index2;
        *indices++ = index3;

        while (NULL != polygon2)
        {
            polygon1 = polygon2;
            polygon2 = polygon3;
            polygon3 = polygon2 ? RpTriStripPolygonFollowStrip(polygon2, polygon1) : NULL;

            if (polygon1->inEndLink.next)
            {
                rwLinkListRemoveLLLink(&polygon1->inEndLink);
                rwLLLinkInitialize(&polygon1->inEndLink);
            }

            if (_rpTriStripPolygonStripIndex(polygon1, indices[-3], indices[-2], indices[-1], &index))
            {
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1], winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        indices[0] = indices[-2];
                        indices[1] = indices[-2];
                        indices[2] = indices[-1];
                        indices += 3;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon2 ||
                     _rpTriStripPolygonStripIndex(polygon2, indices[-3], indices[-1], index, &testIndex))
            {
                indices[0] = indices[-1];
                indices[-1] = indices[-3];
                indices++;
                if (winding)
                {
                    if (!_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1],
                                                          winding ^ TRISTRIPWINDINGSWAP))
                    {
                        indices[1] = indices[-2];
                        indices[2] = indices[-1];
                        indices[0] = indices[-1];
                        indices[-2] = indices[-1];
                        indices += 3;
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon3 ||
                     _rpTriStripPolygonStripIndex(polygon3, indices[-3], index, testIndex, &testIndex))
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index1, winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index1;
                *indices++ = index;
            }
            else
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index, winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index;
                *indices++ = index1;
            }
        }

        rwLinkListRemoveLLLink(curr);
        rwLLLinkInitialize(curr);

        for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
        {
            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (index1 == indices[-1])
            {
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }

                    break;
                }
            }
        }

        if (winding && curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-1])
                {
                    *indices++ = index1;
                    break;
                }
            }
        }

        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    if (!winding ||
                        _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ TRISTRIPWINDINGSWAP))
                    {
                        *indices++ = index1;
                        break;
                    }
                }

                if (index2 == indices[-1])
                {
                    if (!winding ||
                        _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ TRISTRIPWINDINGSWAP))
                    {
                        *indices++ = index2;
                        break;
                    }
                }
            }
        }

        if (winding && curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    winding ^= TRISTRIPWINDINGSWAP;
                    *indices++ = index1;
                    *indices++ = index1;
                    break;
                }

                if (index2 == indices[-1])
                {
                    winding ^= TRISTRIPWINDINGSWAP;
                    *indices++ = index2;
                    *indices++ = index2;
                    break;
                }
            }
        }
    }

    outMesh->numIndices = (RwUInt32)(indices - outMesh->indices);
}

/* BuildMeshGenerateExhaustiveTriStrip (bameshop.c's): the exhaustive tristripper, material by material */
RpMeshHeader *BuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                   rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        triPointers[i] = &(buildMesh->meshTriangles[i]);
    }

    qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (buildMesh->numTriangles >= 2)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < buildMesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                lastMat = triPointers[i]->material;
                numMats++;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats,
                                    rwMEMHINTDUR_FUNCTION | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (buildMesh->numTriangles >= 2)
    {
        for (i = 0; i < buildMesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = buildMesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RPMESHGLOBAL(triStripListEntryFreeList) =
        RwFreeListCreate(sizeof(TriStripListEntry), (buildMesh->numTriangles / 10) + 5, 4,
                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    tempTriPtr = triPointers;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices,
                                                  rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTrisExhaustive(triList, outMeshInfo[i].numIndices, &stripList);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
        }

        RwFree(triList);
    }

    RwFreeListDestroy(RPMESHGLOBAL(triStripListEntryFreeList));
    RPMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RPMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RPMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        meshEl++;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
    }

    RwFree(triPointers);
    RwFree(outMeshes);
    RwFree(outMeshInfo);

    return result;
}

/* Whether a vertex of p0 is in all three polygons after it, so that the strip needs a swap there (bameshop.c's, which
 * RpTriStripDefaultCost inlines). The last search is bounded by p2's vertex count (0x00385ec4), as in bameshop.c */
static RwBool _rpTriStripPolygonSharedVertex4(RpTriStripPolygon *p0, RpTriStripPolygon *p1, RpTriStripPolygon *p2,
                                              RpTriStripPolygon *p3)
{
    RwUInt32 i, j;

    for (i = 0; i < p0->numEdges; i++)
    {
        for (j = 0; j < p1->numEdges && p0->vertIndex[i] != p1->vertIndex[j]; j++)
            ;
        if (j < p1->numEdges)
        {
            for (j = 0; j < p2->numEdges && p0->vertIndex[i] != p2->vertIndex[j]; j++)
                ;
            if (j < p2->numEdges)
            {
                for (j = 0; j < p3->numEdges && p0->vertIndex[i] != p3->vertIndex[j]; j++)
                    ;
                if (j < p2->numEdges)
                    return TRUE;
            }
        }
    }

    return FALSE;
}

/* RpTriStripDefaultCost: the cost of the strip from startPolygon, marking its polygons with testFrame: 40000, 10000 per
 * swap and the shorter of the runs before the first swap and after the last (RenderWare's API name) */
RwUInt32 RpTriStripDefaultCost(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data)
{
    RpTriStripPolygon *p0, *p1, *p2, *p3;
    RwUInt32 cost = 40000;
    RwUInt32 firstRun = 1;
    RwUInt32 lastRun = 0;

    p0 = startPolygon;
    p0->testFrame = testFrame;
    p1 = RpTriStripPolygonFollowStrip(p0, NULL);
    if (p1)
    {
        p1->testFrame = testFrame;
        p2 = RpTriStripPolygonFollowStrip(p1, p0);
        if (p2)
        {
            p2->testFrame = testFrame;
            p3 = RpTriStripPolygonFollowStrip(p2, p1);
        }
        else
        {
            p3 = NULL;
        }
    }
    else
    {
        p2 = NULL;
        p3 = NULL;
    }

    while (p3)
    {
        p3->testFrame = testFrame;

        if (_rpTriStripPolygonSharedVertex4(p0, p1, p2, p3))
        {
            lastRun = 1;
            cost += 10000;
        }
        else if (lastRun)
        {
            lastRun++;
        }
        else
        {
            firstRun++;
        }

        p0 = p1;
        p1 = p2;
        p2 = p3;
        p3 = RpTriStripPolygonFollowStrip(p2, p1);
    }

    if (firstRun < lastRun)
        return cost + firstRun;
    return cost + lastRun;
}

/* The tunnelling strip improver (RenderWare's RpTriStripMeshTunnel): from each strip end, looks for a tunnel
 * no longer than the current limit and flips it, starting again after each; the limit grows until the moving average
 * of tunnels found per polygon falls under 0.001 to the power of the quality or the length limit is reached */
void _rpTriStripMeshComplementTunnel(RpTriStripMesh *mesh, _rpTriStripTunnel *tunnel);

RpTriStripMesh *RpTriStripMeshTunnel(RpTriStripMesh *mesh, void *data)
{
    RpTriStripTunnelData *tunnelData = (RpTriStripTunnelData *)data;

    if (tunnelData->lengthLimit)
    {
        _rpTriStripTunnel *tunnel;
        _rpTriStripTunnelStack *steps;
        RwReal average = 0.0f, limit;
        RwUInt32 numTunnels = 0;
        RwLLLink *link;

        tunnel = (_rpTriStripTunnel *)RwMalloc(sizeof(_rpTriStripTunnel) +
                                                   sizeof(RpTriStripEdge *) * tunnelData->lengthLimit +
                                                   sizeof(RpTriStripPolygon *) * (tunnelData->lengthLimit + 1),
                                               rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        tunnel->edges = (RpTriStripEdge **)(tunnel + 1);
        tunnel->polygons = (RpTriStripPolygon **)(tunnel->edges + tunnelData->lengthLimit);
        tunnel->length = 0;
        tunnel->maxLength = 1;
        steps = (_rpTriStripTunnelStack *)RwMalloc(sizeof(_rpTriStripTunnelStack) * 3 * tunnelData->lengthLimit,
                                                  rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        limit = powf(0.001f, tunnelData->quality);

        for (;;)
        {
            for (link = rwLinkListGetFirstLLLink(&mesh->polygonEndList);
                 link != rwLinkListGetTerminator(&mesh->polygonEndList); link = rwLLLinkGetNext(link))
            {
                tunnel->polygons[0] = rwLLLinkGetData(link, RpTriStripPolygon, inEndLink);
                if (_rpTriStripTunnelFind(tunnel, tunnelData, steps))
                    break;
            }

            if (link == rwLinkListGetTerminator(&mesh->polygonEndList))
            {
                average = average * 0.5f + (RwReal)numTunnels / (RwReal)mesh->numPolygons;
                numTunnels = 0;
                tunnel->maxLength++;
                if (average < limit || tunnel->maxLength >= tunnelData->lengthLimit)
                    break;
            }
            else
            {
                _rpTriStripMeshComplementTunnel(mesh, tunnel);
                numTunnels++;
                tunnel->length = 0;
            }
        }

        RwFree(steps);
        RwFree(tunnel);
    }

    return mesh;
}

/* Flips a tunnel's edges in and out of the strips, then puts the polygons along it with fewer than two strip edges in
 * the mesh's end list and takes the others out of it. The two loops count in different variables (the game has them in
 * $a3 and $v1). bameshop.c's _rpTriStripMeshComplementTunnel. The original has it between TriStripMeshGenerate and
 * _rpTriStripTunnelValid (0x383410), written where it's defined: its source was presumably too big for ee-gcc to hold back for
 * inlining (RpTriStripMeshTunnel calls it, 0x38611C). This one is small enough to inline, so it's defined after
 * RpTriStripMeshTunnel to keep the call, and comes out at the end of the file. */
void _rpTriStripMeshComplementTunnel(RpTriStripMesh *mesh, _rpTriStripTunnel *tunnel)
{
    RwUInt32 i, k;

    for (i = 0; i < tunnel->length; i++)
        tunnel->edges[i]->strip = !tunnel->edges[i]->strip;

    for (k = 0; k <= tunnel->length; k++)
    {
        RpTriStripPolygon *poly = tunnel->polygons[k];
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

/* RpTriStripMeshQuick (bameshop.c's): the quick stripper, from the polygons with fewest neighbours */
RpTriStripMesh *RpTriStripMeshQuick(RpTriStripMesh *mesh, void *data)
{
    RwLLLink *end, *curr;
    RwLinkList adjList[TRISTRIPNUMBINS];
    RwUInt32 i, j;
    RpTriStripPolygon *polygon;
    RwUInt32 bestLength, bestDir;
    RwUInt32 testFrame;

    rwLinkListInitialize(&adjList[0]);
    rwLinkListInitialize(&adjList[1]);
    rwLinkListInitialize(&adjList[2]);
    rwLinkListInitialize(&adjList[3]);

    curr = rwLinkListGetFirstLLLink(&mesh->polygonUsedList);
    end = rwLinkListGetTerminator(&mesh->polygonUsedList);
    while (curr != end)
    {
        RwUInt32 adj;
        RpTriStripEdge *edge;

        polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inUsedLink);
        adj = 0;
        for (i = 0; i < polygon->numEdges; i++)
        {
            edge = polygon->edges[i];

            if ((NULL != edge->poly1 && polygon != edge->poly1) || (NULL != edge->poly2 && polygon != edge->poly2))
            {
                adj++;
            }
        }

        rwLinkListAddLLLink(&adjList[adj], &polygon->inFreeLink);
        curr = rwLLLinkGetNext(curr);
    }

    testFrame = 0;

    i = 0;
    while (i < TRISTRIPNUMBINS)
    {
        curr = rwLinkListGetFirstLLLink(&adjList[i]);
        end = rwLinkListGetTerminator(&adjList[i]);

        if (curr != end)
        {
            RpTriStripEdge *edge, *next;
            RpTriStripPolygon *test;
            RxVertexIndex oldIndex;

            bestLength = 0;
            bestDir = 0;
            polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inFreeLink);

            for (j = 0; j < 6; j++)
            {
                RwUInt32 length;

                length = 1;
                edge = polygon->edges[j % 3];
                test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
                if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
                {
                    oldIndex = j < 3 ? edge->vert1 : edge->vert2;
                    testFrame++;
                    if (!testFrame)
                    {
                        testFrame = 1;
                    }
                    polygon->testFrame = testFrame;

                    while (test != NULL && testFrame != test->testFrame)
                    {
                        test->testFrame = testFrame;
                        length++;

                        next = _rpTriStripEdgeFindNext(edge, test, oldIndex, testFrame);

                        if (next)
                        {
                            if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                            {
                                oldIndex = edge->vert1;
                            }
                            else
                            {
                                oldIndex = edge->vert2;
                            }

                            edge = next;
                            test = test == edge->poly1 ? edge->poly2 : edge->poly1;
                        }
                        else
                        {
                            test = NULL;
                        }
                    }
                }

                if (length > bestLength)
                {
                    bestDir = j;
                    bestLength = length;
                }
            }

            rwLinkListRemoveLLLink(&polygon->inFreeLink);
            rwLLLinkInitialize(&polygon->inFreeLink);

            edge = polygon->edges[bestDir % 3];
            test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
            if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
            {
                oldIndex = bestDir < 3 ? edge->vert1 : edge->vert2;

                while (test != NULL && 0 != test->testFrame)
                {
                    edge->strip = TRUE;
                    test->testFrame = 0;

                    rwLinkListRemoveLLLink(&test->inFreeLink);
                    rwLLLinkInitialize(&test->inFreeLink);

                    next = _rpTriStripEdgeFindNext(edge, test, oldIndex, 0);

                    if (next)
                    {
                        if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                        {
                            oldIndex = edge->vert1;
                        }
                        else
                        {
                            oldIndex = edge->vert2;
                        }

                        edge = next;
                        rwLinkListRemoveLLLink(&test->inEndLink);
                        rwLLLinkInitialize(&test->inEndLink);
                        test = test == edge->poly1 ? edge->poly2 : edge->poly1;
                    }
                    else
                    {
                        test = NULL;
                    }
                }
            }

            {
                RpTriStripPolygon *prev, *curr, *next;

                curr = polygon;
                prev = NULL;
                next = RpTriStripPolygonFollowStrip(curr, prev);
                while (next)
                {
                    prev = curr;
                    curr = next;
                    next = RpTriStripPolygonFollowStrip(curr, prev);
                }

                while (curr)
                {
                    for (j = 0; j < 3; j++)
                    {
                        RpTriStripPolygon *temp;

                        temp = curr == curr->edges[j]->poly1 ? curr->edges[j]->poly2 : curr->edges[j]->poly1;
                        if (temp != NULL && rwLLLinkAttached(&temp->inFreeLink))
                        {
                            rwLinkListRemoveLLLink(&temp->inFreeLink);
                            rwLLLinkInitialize(&temp->inFreeLink);
                            rwLinkListAddLLLink(&adjList[_rpTriStripPolygonAdjCount(temp)], &temp->inFreeLink);
                        }
                    }

                    next = curr;
                    curr = prev;
                    prev = curr ? RpTriStripPolygonFollowStrip(curr, next) : NULL;
                }
            }

            i = 0;
        }
        else
        {
            i++;
        }
    }

    return mesh;
}

/* RpTriStripPolygonFollowStrip: the polygon after curr in its strip, coming from prev (RenderWare's API name).
 * Defined last: the game calls it, where gcc would inline it into the functions after it */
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

/* in bamesh.c */

RpTriStripMesh *_rpTriStripMeshCreate(RpBuildMeshTriangle **triangles, RwUInt32 numTriangles);
void _rpTriStripMeshCreateOutput(RpTriStripMesh *inMesh, RpMesh *outMesh, RpTriStripData *data);
void _rpTriStripGetStrip(RwLLLink *link, RpTriStripPolygon **polygon1, RpTriStripPolygon **polygon2,
                         RpTriStripPolygon **polygon3, RxVertexIndex *index1, RxVertexIndex *index2,
                         RxVertexIndex *index3);

/* RpBuildMeshGenerateTriStrip (bameshop.c's): the triangles by material, each material's stripped with the data's
 * callback into a tristrip mesh */
RpMeshHeader *RpBuildMeshGenerateTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpBuildMeshTriangle **triangles;
    RpTriStripMesh **meshes;
    RwUInt32 i;
    RwUInt32 numTriangles;
    RwUInt32 numMaterials;
    RwUInt32 materialNum;
    RwUInt32 materialStart;
    RpTriStripData *triStripData;
    RpMeshHeader *header;
    RpMesh *mesh;
    RxVertexIndex *indices;

    triStripData = (RpTriStripData *)data;

    /* As the PC SDK's (not Android's): degenerate triangles are left out here */
    numTriangles = 0;
    triangles = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                 rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        RpBuildMeshTriangle *triangle = &buildMesh->meshTriangles[i];

        if (triangle->vertIndex[0] != triangle->vertIndex[1] && triangle->vertIndex[1] != triangle->vertIndex[2] &&
            triangle->vertIndex[2] != triangle->vertIndex[0])
        {
            triangles[numTriangles++] = triangle;
        }
    }

    qsort(triangles, numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMaterials = 1;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            numMaterials++;
        }
    }

    meshes = (RpTriStripMesh **)RwMalloc(sizeof(RpTriStripMesh *) * numMaterials,
                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    materialNum = 0;
    materialStart = 0;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
            triStripData->stripCB(meshes[materialNum], triStripData->data);
            materialNum++;
            materialStart = i;
        }
    }
    meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
    triStripData->stripCB(meshes[materialNum], triStripData->data);

    header = (RpMeshHeader *)RwMalloc(
        sizeof(RpMeshHeader) + numMaterials * sizeof(RpMesh) + numTriangles * 6 * sizeof(RxVertexIndex),
        rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    header->flags = rpMESHHEADERTRISTRIP;
    header->numMeshes = (RwUInt16)numMaterials;
    header->serialNum = 0;
    header->totalIndicesInMesh = 0;
    header->firstMeshOffset = 0;

    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    materialNum = 0;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            mesh->indices = indices;
            mesh->material = triangles[i - 1]->material;
            _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
            indices += mesh->numIndices;
            header->totalIndicesInMesh += mesh->numIndices;
            mesh++;
            materialNum++;
        }
    }
    mesh->indices = indices;
    mesh->material = triangles[i - 1]->material;
    _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
    indices += mesh->numIndices;
    header->totalIndicesInMesh += mesh->numIndices;

    header = (RpMeshHeader *)RwRealloc(header, (RwUInt8 *)indices - (RwUInt8 *)header,
                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    for (i = 0; i < numMaterials; i++)
    {
        mesh->indices = indices;
        indices += mesh->numIndices;
        mesh++;
    }

    for (i = 0; i < numMaterials; i++)
    {
        RwFree(meshes[i]);
    }
    RwFree(meshes);
    RwFree(triangles);

    return header;
}

extern RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData);

/* _rpTriListMeshGenerate (bameshop.c's): the triangles sorted by material into a trilist mesh per material, each
 * reordered by SortPolygonsInTriListMesh */
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data)
{
    RpBuildMeshTriangle **triPointers;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                   rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (triPointers)
    {
        RpMeshHeader *result;
        RwUInt32 i;
        RwUInt32 numMats;
        RwUInt32 meshSize;
        RpMesh *meshEl;
        RxVertexIndex *meshTriInds;

        for (i = 0; i < buildMesh->numTriangles; i++)
        {
            triPointers[i] = &buildMesh->meshTriangles[i];
        }

        qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

        numMats = 1;
        if (buildMesh->numTriangles >= 2)
        {
            RpMaterial *lastMat = triPointers[0]->material;

            for (i = 1; i < buildMesh->numTriangles; i++)
            {
                if (triPointers[i]->material != lastMat)
                {
                    lastMat = triPointers[i]->material;
                    numMats++;
                }
            }
        }

        meshSize =
            sizeof(RpMeshHeader) + sizeof(RpMesh) * numMats + sizeof(RxVertexIndex) * buildMesh->numTriangles * 3;
        result = _rpMeshHeaderCreate(meshSize);
        if (!result)
        {
            RwFree(triPointers);
            RWERROR((E_RW_NOMEM, meshSize));
            return NULL;
        }

        result->flags = 0;
        result->numMeshes = 1;
        result->serialNum = RPMESHGLOBAL(nextSerialNum);
        result->firstMeshOffset = 0;

        result->totalIndicesInMesh = buildMesh->numTriangles * 3;
        RPMESHGLOBAL(nextSerialNum)++;

        meshEl = (RpMesh *)(result + 1);
        meshTriInds = (RxVertexIndex *)(meshEl + numMats);

        meshEl->numIndices = 0;
        meshEl->material = triPointers[0]->material;
        meshEl->indices = meshTriInds;

        i = 0;
        do
        {
            if (triPointers[i]->material != meshEl->material)
            {
                meshEl++;
                meshEl->numIndices = 0;
                meshEl->material = triPointers[i]->material;
                meshEl->indices = meshTriInds;

                result->numMeshes++;
            }

            *meshTriInds++ = triPointers[i]->vertIndex[0];
            *meshTriInds++ = triPointers[i]->vertIndex[1];
            *meshTriInds++ = triPointers[i]->vertIndex[2];

            meshEl->numIndices += 3;

            i++;
        } while (i < buildMesh->numTriangles);

        _rpMeshHeaderForAllMeshes(result, SortPolygonsInTriListMesh, NULL);

        RwFree(triPointers);

        return result;
    }

    RWERROR((E_RW_NOMEM, sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles));
    return NULL;
}

/* two words at the end of the file's .sdata that nothing refers to: unreferenced small static consts, which ee-gcc
 * keeps (names invented) */
static const RwInt32 meshOpUnused0 = 0;
static const RwInt32 meshOpUnused1 = 0;
