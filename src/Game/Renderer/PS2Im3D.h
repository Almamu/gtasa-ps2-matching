#pragma once

#include <rpworld.h>

struct RxCamSpace3DVertex;
struct RxScrSpace2DVertex;
struct RxMeshStateVector;
struct RxRenderStateVector;

// The PS2 Im3D pool holds its pipeline execution data after the vertex stride.
struct PS2Im3DStash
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

struct PS2Im3DPool
{
    RwUInt16 numElements;
    void *elements;
    RwInt32 stride;
    PS2Im3DStash stash;
};

extern "C" RwBool func_0035AF60();
extern "C" RwBool SetPipelineClippingEnabled(RwBool clip);
extern "C" PS2Im3DPool *func_0036A358();
extern "C" RxPipeline *func_0036B7D8(RxPipeline *pipe, void *data, RwBool heapReset);
