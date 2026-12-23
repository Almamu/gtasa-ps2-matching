#include <stdlib.h>
#include <string.h>

#include <rwcore.h>
#include <rpworld.h>

/* The number left in this file is a triangle's 3 vertices (PC #4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/bapipew.c#2 $";

/* Android's (bapipew.cpp, from its DWARF) */
typedef struct RxMatIndexBounds RxMatIndexBounds;

struct RxMatIndexBounds
{
    RwUInt16 minIndex;
    RwUInt16 maxIndex;
};

typedef struct SortVert SortVert;

struct SortVert
{
    RwInt32 faceIndex; /* the triangle's index, with the vertex's number in it (0 to 2) in the top two bits */
    RwInt16 matIndex;
    RwUInt16 origIndex;
};

/* SortVert's faceIndex: where the vertex's number in its triangle goes */
#define SORTVERTCORNERSHIFT 30  /* real name unknown */
#define SORTVERTCORNERMASK 0xC0000000  /* real name unknown */

#include "../../../src/plcore/batkreg.h"

/* defined in bageomet.c (bageomet.h's #pragma once stops ee-gcc's output) */
extern RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void);

enum
{
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwID_WORLDPIPEMODULE = 0x50D
};

#define rpGEOMETRYTEXCOORDSETSSHIFT 16  /* real name unknown */
#define rpGEOMETRYTEXCOORDSETS(_num) ((((RwUInt32)(_num)) & 0xff) << rpGEOMETRYTEXCOORDSETSSHIFT)

typedef void (*RpGeometrySortByMaterialCallBack)(const RpGeometry *oldGeom, RpGeometry *newGeom, RwUInt16 *remapArray,
                                                 RwUInt16 numberOfEntries);

extern RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry);
extern RpMaterialList *_rpMaterialListCopy(RpMaterialList *matListOut, const RpMaterialList *matListIn);

/* the world pipeline module's functions, in the original's order: ee-gcc writes the small ones at the end of the
   file in the order of these first declarations */
RwBool _rpWorldPipeAttach(void);
void _rpWorldPipelineClose(void);
RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);
RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);

/* SortVertsByMaterialCB: inlined into RpGeometrySortByMaterial's loops, and kept out of line (0x38db78) for qsort (Android's
 * name). */
static int SortVertsByMaterialCB(const void *data1, const void *data2)
{
    const SortVert *vert1 = (const SortVert *)data1;
    const SortVert *vert2 = (const SortVert *)data2;

    if (vert1->matIndex > vert2->matIndex)
    {
        return 1;
    }
    if (vert1->matIndex < vert2->matIndex)
    {
        return -1;
    }
    if (vert1->origIndex > vert2->origIndex)
    {
        return 1;
    }
    if (vert1->origIndex < vert2->origIndex)
    {
        return -1;
    }
    return 0;
}

const RpGeometry *RpGeometryIsCorrectlySorted(const RpGeometry *geometry, RwBool *result)
{
    RxMatIndexBounds *matIndexBounds;
    RwInt32 sumOfMeshVertIndexRanges;
    RwUInt16 vertIndex;
    RwInt16 matIndex;
    RwInt32 i, j;
    RwUInt32 bytes;

    sumOfMeshVertIndexRanges = 0;

    if (!(geometry->flags & rpGEOMETRYNATIVE))
    {
        bytes = geometry->matList.numMaterials * sizeof(RxMatIndexBounds);
        matIndexBounds = (RxMatIndexBounds *)RwMalloc(bytes, rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
        if (!matIndexBounds)
        {
            return NULL;
        }

        for (i = 0; i < geometry->matList.numMaterials; i++)
        {
            matIndexBounds[i].minIndex = 0xFFFF;
            matIndexBounds[i].maxIndex = 0;
        }

        for (i = 0; i < geometry->numTriangles; i++)
        {
            matIndex = geometry->triangles[i].matIndex;
            for (j = 0; j < 3; j++)
            {
                vertIndex = geometry->triangles[i].vertIndex[j];
                if (vertIndex > matIndexBounds[matIndex].maxIndex)
                {
                    matIndexBounds[matIndex].maxIndex = vertIndex;
                }
                if (vertIndex < matIndexBounds[matIndex].minIndex)
                {
                    matIndexBounds[matIndex].minIndex = vertIndex;
                }
            }
        }

        for (i = 0; i < geometry->matList.numMaterials; i++)
        {
            sumOfMeshVertIndexRanges += (matIndexBounds[i].maxIndex + 1) - matIndexBounds[i].minIndex;
        }

        RwFree(matIndexBounds);
    }

    if (sumOfMeshVertIndexRanges > geometry->numVertices)
    {
        *result = FALSE;
        return geometry;
    }
    *result = TRUE;

    return geometry;
}

/* The PS2's (0x38ce08), as Android's text but for what the binary shows: the prelit pointers are cleared at the top,
 * the failed unlock shares the first failure's RpGeometryDestroy with the success return written first, and
 * curSortVert is one variable for both loops (gcc's loop optimiser orders the second loop's pointer increments by it) */
RpGeometry *RpGeometrySortByMaterial(const RpGeometry *source, RpGeometrySortByMaterialCallBack callback)
{
    RpGeometry *newGeom;
    RwPluginRegEntry *entry;
    RwUInt32 flags;
    RwUInt32 format;
    RwBool preLit, normals;
    SortVert *sortVerts;
    SortVert *curSortVert;
    RwUInt16 *vertexMap;
    RwInt32 i, j;
    RwInt32 currentIndex;
    RwRGBA *preLitSrc = NULL, *preLitDest = NULL;
    RwTexCoords *uvDest, *uvSrc;
    RwV3d **normalsSrc, **normalsDest;
    RwV3d **posSrc, **posDest;
    RwInt32 numNewVerts;

    flags = source->flags;
    normalsSrc = (RwV3d **)RwMalloc(source->numMorphTargets * sizeof(RwV3d *), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    normalsDest = (RwV3d **)RwMalloc(source->numMorphTargets * sizeof(RwV3d *), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    posSrc = (RwV3d **)RwMalloc(source->numMorphTargets * sizeof(RwV3d *), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    posDest = (RwV3d **)RwMalloc(source->numMorphTargets * sizeof(RwV3d *), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    sortVerts = (SortVert *)RwMalloc(source->numTriangles * 3 * sizeof(SortVert), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    if (((flags & rpGEOMETRYNORMALS) == rpGEOMETRYNORMALS && ((normalsSrc == NULL) || (normalsDest == NULL))) ||
        (posSrc == NULL) || (posDest == NULL) || (sortVerts == NULL))
    {
        if (sortVerts)
        {
            RwFree(sortVerts);
        }
        if (posDest)
        {
            RwFree(posDest);
        }
        if (posSrc)
        {
            RwFree(posSrc);
        }
        if (normalsDest)
        {
            RwFree(normalsDest);
        }
        if (normalsSrc)
        {
            RwFree(normalsSrc);
        }
        return NULL;
    }

    currentIndex = 0;
    for (i = 0; i < source->numTriangles; i++)
    {
        RwInt16 matIndex = source->triangles[i].matIndex;

        for (j = 0; j < 3; j++)
        {
            sortVerts[currentIndex].matIndex = matIndex;
            sortVerts[currentIndex].origIndex = source->triangles[i].vertIndex[j];
            sortVerts[currentIndex].faceIndex = i | (j << SORTVERTCORNERSHIFT);
            currentIndex++;
        }
    }

    qsort(sortVerts, source->numTriangles * 3, sizeof(SortVert), SortVertsByMaterialCB);

    currentIndex = -1;
    for (i = 0; i < source->numTriangles * 3; i++)
    {
        curSortVert = &sortVerts[i];

        if (i == 0 || SortVertsByMaterialCB(curSortVert - 1, curSortVert) != 0)
        {
            currentIndex++;
        }
    }
    numNewVerts = currentIndex + 1;

    vertexMap = (RwUInt16 *)RwMalloc((RwUInt32)(numNewVerts * sizeof(RwUInt16)), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);
    format = flags | rpGEOMETRYTEXCOORDSETS(source->numTexCoordSets);
    newGeom = RpGeometryLock(RpGeometryCreate(numNewVerts, source->numTriangles, format), rpGEOMETRYLOCKALL);

    if ((vertexMap == NULL) || (newGeom == NULL))
    {
        RwFree(sortVerts);
        RwFree(posDest);
        RwFree(posSrc);
        if (vertexMap)
        {
            RwFree(vertexMap);
        }
        if (newGeom)
        {
            RpGeometryDestroy(newGeom);
        }
        return NULL;
    }

    currentIndex = -1;
    for (i = 0; i < source->numTriangles * 3; i++)
    {
        RpTriangle *triangle;
        RwUInt32 faceIndex, triVert;

        curSortVert = &sortVerts[i];

        faceIndex = curSortVert->faceIndex;
        triVert = faceIndex & SORTVERTCORNERMASK;
        faceIndex = faceIndex & ~triVert;
        triVert >>= SORTVERTCORNERSHIFT;

        if (i == 0 || SortVertsByMaterialCB(curSortVert - 1, curSortVert) != 0)
        {
            currentIndex++;
        }

        triangle = &newGeom->triangles[faceIndex];
        triangle->vertIndex[triVert] = (RwUInt16)currentIndex;
        triangle->matIndex = source->triangles[faceIndex].matIndex;
        vertexMap[currentIndex] = curSortVert->origIndex;
    }

    RwFree(sortVerts);

    for (i = 0; i < source->numMorphTargets - 1; i++)
    {
        RpGeometryAddMorphTarget(newGeom);
    }

    if (newGeom->numMorphTargets != source->numMorphTargets)
    {
        RpGeometryDestroy(newGeom);
        RwFree(posDest);
        RwFree(posSrc);
        RwFree(vertexMap);
        return NULL;
    }

    for (i = 0; i < source->numMorphTargets; i++)
    {
        posSrc[i] = source->morphTarget[i].verts;
        posDest[i] = newGeom->morphTarget[i].verts;
    }

    if ((flags & rpGEOMETRYNORMALS) == rpGEOMETRYNORMALS)
    {
        normals = TRUE;
        for (i = 0; i < source->numMorphTargets; i++)
        {
            normalsSrc[i] = source->morphTarget[i].normals;
            normalsDest[i] = newGeom->morphTarget[i].normals;
        }
    }
    else
    {
        normals = FALSE;
    }

    if ((flags & rpGEOMETRYPRELIT) == rpGEOMETRYPRELIT)
    {
        preLit = TRUE;
        preLitSrc = source->preLitLum;
        preLitDest = newGeom->preLitLum;
    }
    else
    {
        preLit = FALSE;
    }

    for (i = 0; i < numNewVerts; i++)
    {
        RwUInt32 origVertex = vertexMap[i];

        if (preLit)
        {
            preLitDest[i] = preLitSrc[origVertex];
        }

        for (j = 0; j < source->numMorphTargets; j++)
        {
            posDest[j][i] = posSrc[j][origVertex];
            if (normals)
            {
                normalsDest[j][i] = normalsSrc[j][origVertex];
            }
        }
    }

    for (i = 0; i < source->numTexCoordSets; i++)
    {
        uvSrc = source->texCoords[i];
        uvDest = newGeom->texCoords[i];
        for (j = 0; j < numNewVerts; j++)
        {
            uvDest[j] = uvSrc[vertexMap[j]];
        }
    }

    for (i = 0; i < newGeom->numMorphTargets; i++)
    {
        RpMorphTarget *curTarget = &newGeom->morphTarget[i];
        RwSphere sphere;

        RpMorphTargetCalcBoundingSphere(curTarget, &sphere);
        RpMorphTargetSetBoundingSphere(curTarget, &sphere);
    }

    RwFree(posDest);
    RwFree(posSrc);
    RwFree(normalsDest);
    RwFree(normalsSrc);

    if (!_rpMaterialListCopy(&newGeom->matList, &source->matList))
    {
        RwFree(vertexMap);
        RpGeometryDestroy(newGeom);
        return NULL;
    }

    entry = _rpGeometryGetTKListFirstRegEntry();
    while (entry)
    {
        if (entry->size > 0)
        {
            memcpy((RwUInt8 *)newGeom + entry->offset, (const RwUInt8 *)source + entry->offset, entry->size);
        }
        entry = entry->nextRegEntry;
    }

    if (callback)
    {
        callback(source, newGeom, vertexMap, (RwUInt16)numNewVerts);
    }

    RwFree(vertexMap);

    if (RpGeometryUnlock(newGeom))
    {
        return newGeom;
    }

    RpGeometryDestroy(newGeom);
    return NULL;
}

#include "../../../src/pipe/p2/pipelineglobals.h"

extern void _rpDestroyPlatformWorldSectorPipelines(void);
extern void _rpDestroyPlatformAtomicPipelines(void);
extern void _rpDestroyPlatformMaterialPipelines(void);
extern RwBool _rpCreatePlatformMaterialPipelines(void);
extern RwBool _rpCreatePlatformAtomicPipelines(void);
extern RwBool _rpCreatePlatformWorldSectorPipelines(void);
/* the platform Im3D pipelines' creation and destruction (the next file's, fastim3d.c in the SDK's sky2 folder) */
extern RwBool _rpCreatePlatformIm3DPipelines(void);
extern void _rpDestroyPlatformIm3DPipelines(void);

/* The world pipelines' setup and defaults (bapipew.h declares them as this file's): in the game they lie between
 * RpGeometrySortByMaterial and the sort callback's deferred copy (0x0038DA00-0x0038DB78), so they are this file's and
 * the copy is its last function. The game's order (_rpWorldPipelineOpen, _rpWorldPipeAttach, _rpWorldPipelineClose,
 * then the three setters) isn't ee-gcc's output order for this one yet. */
RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformWorldSectorPipeline);
    }
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformAtomicPipeline);
    }
    RXPIPELINEGLOBAL(currentAtomicPipeline) = pipeline;
    return pipeline;
}

RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline)
{
    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(platformMaterialPipeline);
    }
    RXPIPELINEGLOBAL(currentMaterialPipeline) = pipeline;
    return pipeline;
}

inline void _rpWorldPipelineClose(void)
{
    _rpDestroyPlatformIm3DPipelines();
    _rpDestroyPlatformWorldSectorPipelines();
    _rpDestroyPlatformAtomicPipelines();
    _rpDestroyPlatformMaterialPipelines();
}


RwBool _rpWorldPipelineOpen(void)
{
    RwBool success;

    RXPIPELINEGLOBAL(currentAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(currentWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(currentMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(genericAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(genericWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(genericMaterialPipeline) = NULL;
    RXPIPELINEGLOBAL(platformAtomicPipeline) = NULL;
    RXPIPELINEGLOBAL(platformWorldSectorPipeline) = NULL;
    RXPIPELINEGLOBAL(platformMaterialPipeline) = NULL;

    success = _rpCreatePlatformMaterialPipelines();
    if (success)
    {
        success = _rpCreatePlatformAtomicPipelines();
    }
    if (success)
    {
        success = _rpCreatePlatformWorldSectorPipelines();
    }
    if (success)
    {
        success = _rpCreatePlatformIm3DPipelines();
    }

    if (success)
    {
        return TRUE;
    }

    _rpWorldPipelineClose();
    return FALSE;
}

RwBool _rpWorldPipeAttach(void)
{
    return TRUE;
}
