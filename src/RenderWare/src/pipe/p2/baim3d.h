#ifndef RW_BAIM3D_H
#define RW_BAIM3D_H

#include <rwplcore.h>

typedef struct PS2Im3DPool PS2Im3DPool;

/* Declared ahead of rwcore.h's Im3D API: ee-gcc writes the file's inlinable functions in their first declaration's
 * order, and the original has the module functions first (0x0036A238) */
#ifdef __cplusplus
extern "C" {
#endif

void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size);
void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size);
PS2Im3DPool *_rwIm3DGetPool(void);

#ifdef __cplusplus
}
#endif

#include <rwcore.h>

typedef struct PS2Im3DStash PS2Im3DStash;
typedef struct RxCamSpace3DVertex RxCamSpace3DVertex;
typedef struct RxScrSpace2DVertex RxScrSpace2DVertex;
typedef struct RxMeshStateVector RxMeshStateVector;
struct RxRenderStateVector;

/* The PS2 Im3D pool holds its pipeline execution data after the vertex stride. */
struct PS2Im3DStash
{
    RwUInt32 flags;
    RwMatrix *ltm;
    RwUInt32 numVerts;
    RxObjSpace3DVertex *objVerts;
    RxCamSpace3DVertex *camVerts;
    RxScrSpace2DVertex *devVerts;
    RxMeshStateVector *meshState;
    struct RxRenderStateVector *renderState;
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

typedef struct rwIm3DRenderPipelines
{
    RxPipeline *triList;
    RxPipeline *triFan;
    RxPipeline *triStrip;
    RxPipeline *lineList;
    RxPipeline *polyLine;
    RxPipeline *pointList;
} rwIm3DRenderPipelines;

typedef struct rwImmediGlobals
{
    RxPipeline *im3DTransformPipeline;
    rwIm3DRenderPipelines im3DRenderPipelines;
    RxPipeline *platformIm3DTransformPipeline;
    rwIm3DRenderPipelines platformIm3DRenderPipelines;
    RwUInt32 reserved[2]; /* The current pool starts at 0x40. */
    PS2Im3DPool curPool;
} rwImmediGlobals;

extern RwModuleInfo _rwIm3DModule;
extern rwImmediGlobals *_rwIm3DGlobals;

#define RWIM3DGLOBAL(name) (RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, _rwIm3DModule.globalsOffset)->name)

#ifdef __cplusplus
extern "C" {
#endif

RxPipeline *RwIm3DGetTransformPipeline(void);
RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType);
RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline);

#ifdef __cplusplus
}
#endif

#endif /* RW_BAIM3D_H */
