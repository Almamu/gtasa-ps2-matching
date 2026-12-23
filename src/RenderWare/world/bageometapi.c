#include <rpworld.h>

#include <string.h>
#include <math.h>

#include "../src/plcore/baresour.h"
#include "../src/plcore/batkreg.h"

extern RwBool _rpMeshDestroy(RpMeshHeader *mesh);
extern RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *mesh, RpMeshCallBack callback, void *data);

RwPluginRegistry geometryTKList = { sizeof(RpGeometry), sizeof(RpGeometry), 0, 0, NULL, NULL };
extern RwInt32 _rwPluginRegistryAddPlugin(RwPluginRegistry *registry, RwInt32 size, RwUInt32 id,
                                          RwPluginObjectConstructor construct, RwPluginObjectDestructor destruct,
                                          RwPluginObjectCopy copy);
extern RwInt32 _rwPluginRegistryAddPluginStream(RwPluginRegistry *registry, RwUInt32 id,
                                                RwPluginDataChunkReadCallBack read,
                                                RwPluginDataChunkWriteCallBack write,
                                                RwPluginDataChunkGetSizeCallBack getSize);

enum { rpTRIANGLENOMATERIAL = 0xFFFF };
typedef struct RpGeometryChunkInfo
{
    RwUInt32 format;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
} RpGeometryChunkInfo;

extern RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *registry, RwUInt32 id,
                                                 RwPluginDataChunkAlwaysCallBack callback);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 id);

extern RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 count);

/* the stream functions' declarations, not in the SDK's public headers */
#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)

enum
{
    rwID_WORLDPLUGIN = 2,
    rwCHUNKHEADERSIZE = 12,
    rwLIBRARYBASEVERSION = 0x34000,
    rwLIBRARYVERSION34001 = 0x34001,
    rwLIBRARYCURRENTVERSION = 0x36003,
    rwLIBRARYBUILD = 0xFFFF,
    rwMEMHINTDUR_FUNCTION = 0x10000,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwID_GEOMETRYMODULE = 0x503,
    rpMESHHEADERTRISTRIP = 0x0001,
    E_RW_BADVERSION = 0x80000004,
    E_RW_NOMEM = 0x80000013,
    E_RP_WORLD_TOOMANYVERTICES = 6
};

/* a geometry's format: its texture coordinate sets' count, where rpGEOMETRYTEXCOORDSETS puts it */
#define rpGEOMETRYTEXCOORDSETSMASK 0xff0000 /* real name unknown */
#define rpGEOMETRYTEXCOORDSETSSHIFT 16      /* real name unknown */
#define rpGEOMETRYTEXCOORDSETS(_num) ((((RwUInt32)(_num)) & 0xff) << rpGEOMETRYTEXCOORDSETSSHIFT)

/* triangles index their vertices with 16 bits, so a geometry has fewer vertices than this */
#define rpGEOMETRYMAXVERTICES 65536 /* real name unknown */

#define RWERROR(ecode)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        RwError _rwErrorCode;                                                                                          \
        _rwErrorCode.pluginID = rwID_WORLDPLUGIN;                                                                      \
        _rwErrorCode.errorCode = _rwerror ecode;                                                                  \
        RwErrorSet(&_rwErrorCode);                                                                                  \
    } while (0)

/* the stream is little-endian, as the PS2 is */
#define RwMemLittleEndian32(_mem, _size) (_mem)
#define RwMemRealToFloat32(_mem, _size) (_mem)

typedef struct RpBuildMesh RpBuildMesh;

extern RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize);
extern RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);
extern RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                            RwInt32 vert3, RwUInt16 matIndex, RwUInt16 textureIndex,
                                            RwUInt16 rasterIndex, RwUInt16 pipelineIndex);
extern RpMeshHeader *_rpMeshOptimise(RpBuildMesh *buildMesh, RwUInt32 flags);
extern RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *matList, RwInt32 matIndex);
extern RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *matList);
extern const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *matList, RwStream *stream);
extern RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList);
extern void _rpMaterialSetDefaultSurfaceProperties(const RwSurfaceProperties *surfaceProps);
extern const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *registry, void *object);
extern RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *registry, const void *object);
extern const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                                const void *object);
extern const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *registry, RwStream *stream,
                                                               void *object);
extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwInt32 _rwerror(RwInt32 code, ...);
extern RwError *RwErrorSet(RwError *error);

/* Defined at the end of the file, after their callers here, which call them rather than inline them */
RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format);
RpGeometry *RpGeometryUnlock(RpGeometry *geometry);

/* how a triangle and a morph target are streamed */
typedef struct _rpTriangle _rpTriangle;
struct _rpTriangle
{
    RwUInt32 vertex01;
    RwUInt32 vertex2Mat;
};

typedef struct _rpMorphTarget _rpMorphTarget;
struct _rpMorphTarget
{
    RwSphere boundingSphere;
    RwBool pointsPresent;
    RwBool normalsPresent;
};

/* a morph target's bounding sphere is made this much larger than its vertices' (real name unknown) */
#define rpGEOMETRYBOUNDINGSPHERESCALE ((RwReal)1.001)

extern RwBBox *RwBBoxCalculate(RwBBox *bbox, const RwV3d *verts, RwInt32 numVerts);

const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere)
{
    RwSphere sphere;
    RwBBox bbox;
    const RwV3d *verts;
    RwInt32 numVerts;
    RwReal maxRadSq = (RwReal)0;

    numVerts = morphTarget->parentGeom->numVertices;
    RwBBoxCalculate(&bbox, morphTarget->verts, numVerts);

    RwV3dAdd(&sphere.center, &bbox.inf, &bbox.sup);
    RwV3dScale(&sphere.center, &sphere.center, (RwReal)0.5);

    verts = morphTarget->verts;

    while (numVerts--)
    {
        RwV3d delta;
        RwReal radSq;

        RwV3dSub(&delta, verts, &sphere.center);
        radSq = RwV3dDotProduct(&delta, &delta);

        if (radSq > maxRadSq)
        {
            maxRadSq = radSq;
        }

        verts++;
    }

    if (maxRadSq > (RwReal)0)
    {
        rwSqrtMacro(&maxRadSq, maxRadSq);
    }

    sphere.radius = maxRadSq * rpGEOMETRYBOUNDINGSPHERESCALE;
    *boundingSphere = sphere;

    return morphTarget;
}


RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry)
{
    return RpGeometryAddMorphTargets(geometry, 1);
}

const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 first,
                                                     RwUInt16 second, RwUInt16 third)
{
    triangle->vertIndex[0] = first;
    triangle->vertIndex[1] = second;
    triangle->vertIndex[2] = third;
    return geometry;
}

RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material)
{
    if (material)
    {
        RwInt32 index;

        index = _rpMaterialListFindMaterialIndex(&geometry->matList, material);
        if (index < 0)
        {
            index = _rpMaterialListAppendMaterial(&geometry->matList, material);
            if (index < 0)
            {
                return NULL;
            }
        }

        triangle->matIndex = (RwUInt16)index;
    }
    else
    {
        triangle->matIndex = rpTRIANGLENOMATERIAL;
    }

    return geometry;
}

const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle, RwUInt16 *vert1,
                                                     RwUInt16 *vert2, RwUInt16 *vert3)
{
    if (vert1)
    {
        *vert1 = triangle->vertIndex[0];
    }

    if (vert2)
    {
        *vert2 = triangle->vertIndex[1];
    }

    if (vert3)
    {
        *vert3 = triangle->vertIndex[2];
    }

    return geometry;
}

RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle)
{
    if (triangle->matIndex == rpTRIANGLENOMATERIAL)
    {
        return NULL;
    }

    return geometry->matList.materials[triangle->matIndex];
}

RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials;
    RwInt32 i;

    numMaterials = geometry->matList.numMaterials;

    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = geometry->matList.materials[i];

        if (!fpCallBack(material, pData))
        {
            /* early out */
            return geometry;
        }
    }

    return geometry;
}

/* RpGeometryForAllMeshes (the ADC plugin calls it) */
RpGeometry *RpGeometryForAllMeshes(RpGeometry *geometry, RpMeshCallBack callback, void *data)
{
    if (geometry->mesh && _rpMeshHeaderForAllMeshes(geometry->mesh, callback, data))
        return geometry;
    return NULL;
}

RpGeometry *RpGeometryAddRef(RpGeometry *geometry)
{
    geometry->refCount++;
    return geometry;
}

RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor construct,
                                 RwPluginObjectDestructor destruct, RwPluginObjectCopy copy)
{
    return _rwPluginRegistryAddPlugin(&geometryTKList, size, id, construct, destruct, copy);
}

RwInt32 RpGeometryRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
                                       RwPluginDataChunkWriteCallBack write, RwPluginDataChunkGetSizeCallBack getSize)
{
    return _rwPluginRegistryAddPluginStream(&geometryTKList, id, read, write, getSize);
}

RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&geometryTKList, pluginID, alwaysCB);
}

RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&geometryTKList, pluginID);
}

RwBool RpGeometryValidatePlugins(const RpGeometry *geometry)
{
    return TRUE;
}

RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    memset(geometryChunkInfo, 0, sizeof(RpGeometryChunkInfo));

    if (RwStreamRead(stream, geometryChunkInfo, sizeof(RpGeometryChunkInfo)) != sizeof(RpGeometryChunkInfo))
    {
        return NULL;
    }

    RwStreamSkip(stream, size - sizeof(RpGeometryChunkInfo));
    *bytesRead = size + 12;

    return geometryChunkInfo;
}

static RwModuleInfo geometryModule;

void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.globalsOffset = offset;
    geometryModule.numInstances++;

    return instance;
}

void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.numInstances--;

    return instance;
}

RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void)
{
    return geometryTKList.firstRegEntry;
}

extern RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in);

RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix)
{
    if (RpGeometryLock(geometry, rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS))
    {
        RwInt32 i;

        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];
            RwV3d *verts = morphTarget->verts;
            RwV3d *normals = morphTarget->normals;

            RwV3dTransformPoints(verts, verts, geometry->numVertices, matrix);

            if (normals)
            {
                RwInt32 n;

                RwV3dTransformVectors(normals, normals, geometry->numVertices, matrix);

                n = geometry->numVertices;
                while (n--)
                {
                    _rwV3dNormalize(normals, normals);
                    normals++;
                }
            }

            RpMorphTargetCalcBoundingSphere(morphTarget, &morphTarget->boundingSphere);
        }

        if (!RpGeometryUnlock(geometry))
        {
            RpGeometryDestroy(geometry);

            return NULL;
        }

        return geometry;
    }

    return NULL;
}

RpGeometry *RpGeometryCreateSpace(RwReal radius)
{
    RpGeometry *geometry;

    geometry = RpGeometryCreate(0, 0, 0);

    if (geometry)
    {
        RpMorphTarget *morphTarget = geometry->morphTarget;

        morphTarget->boundingSphere.center.x = 0.0f;
        morphTarget->boundingSphere.center.y = 0.0f;
        morphTarget->boundingSphere.center.z = 0.0f;
        morphTarget->boundingSphere.radius = radius;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);

        return NULL;
    }

    return geometry;
}

static inline RwBool GeometryAnnihilate(RpGeometry *geometry)
{
    geometry->refCount++;
    RpGeometryLock(geometry, rpGEOMETRYLOCKALL);

    _rwPluginRegistryDeInitObject(&geometryTKList, geometry);

    if (geometry->morphTarget)
    {
        RwFree(geometry->morphTarget);
        geometry->morphTarget = NULL;
    }

    _rpMaterialListDeinitialize(&geometry->matList);
    geometry->refCount--;

    RwFree(geometry);

    return TRUE;
}

RwBool RpGeometryDestroy(RpGeometry *geometry)
{
    if (geometry->refCount - 1 <= 0)
    {
        if (geometry->repEntry)
        {
            RwResourcesFreeResEntry(geometry->repEntry);
        }

        geometry->refCount--;
        GeometryAnnihilate(geometry);
    }
    else
    {
        geometry->refCount--;
    }

    return TRUE;
}

/* after RpGeometryTransform and RpGeometryDestroy, which call it rather than inline it (0x37c56c, 0x37ca2c) */
RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode)
{
    geometry->lockedSinceLastInst |= lockMode;
    if (lockMode & rpGEOMETRYLOCKPOLYGONS)
    {
        if (geometry->mesh)
        {
            _rpMeshDestroy(geometry->mesh);
            geometry->mesh = NULL;
        }
    }
    return geometry;
}

static RwUInt32 GeometryStreamGetSizeActual(const RpGeometry *geometry)
{
    RwInt32 size;
    RwUInt32 flags;
    RwInt32 i;

    size = sizeof(RpGeometryChunkInfo);
    flags = RpGeometryGetFlags(geometry);

    if (!(flags & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (flags & rpGEOMETRYPRELIT)
            {
                size += geometry->numVertices * sizeof(RwRGBA);
            }

            size += sizeof(RwTexCoords) * geometry->numVertices * geometry->numTexCoordSets;
            size += geometry->numTriangles * sizeof(RpTriangle);
        }

        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];

            size += sizeof(RwSphere) + sizeof(RwBool) * 2;

            if (morphTarget->verts)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }

            if (morphTarget->normals)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }
        }
    }
    else
    {
        size += sizeof(RwSphere) + sizeof(RwBool) * 2;
    }

    return size;
}

RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount)
{
    RwInt32 i;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;

    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
    {
        mtsize = sizeof(RpMorphTarget);
    }
    else
    {
        mtsize = sizeof(RpMorphTarget) + sizeof(RwV3d) * geometry->numVertices;
        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
        {
            mtsize += sizeof(RwV3d) * geometry->numVertices;
        }
    }

    bytes = mtsize * (geometry->numMorphTargets + mtcount);

    if (geometry->morphTarget)
    {
        RwUInt8 *src, *dst;
        RwInt32 len;

        morphTarget = (RpMorphTarget *)RwRealloc(geometry->morphTarget, bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }

        src = (RwUInt8 *)morphTarget + (mtsize * geometry->numMorphTargets) - 1;
        dst = src + (sizeof(RpMorphTarget) * mtcount);
        len = (mtsize * geometry->numMorphTargets) - (sizeof(RpMorphTarget) * geometry->numMorphTargets);

        while (len--)
        {
            *dst-- = *src--;
        }
    }
    else
    {
        morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }
    }

    geometry->numMorphTargets += mtcount;
    geometry->morphTarget = morphTarget;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE) && geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    for (i = geometry->numMorphTargets - mtcount; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->boundingSphere.center.x = (RwReal)(0);
        aMorph->boundingSphere.center.y = (RwReal)(0);
        aMorph->boundingSphere.center.z = (RwReal)(0);
        aMorph->boundingSphere.radius = (RwReal)(0);
        aMorph->parentGeom = geometry;
    }

    return geometry->numMorphTargets - mtcount;
}

RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex)
{
    RwInt32 i, numMorphs;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;
    RwUInt8 *srcData, *dstData;

    mtsize = sizeof(RpMorphTarget) + (sizeof(RwV3d) * geometry->numVertices);
    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
    {
        mtsize += sizeof(RwV3d) * geometry->numVertices;
    }

    bytes = mtsize * (geometry->numMorphTargets - 1);

    morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
    if (!morphTarget)
    {
        RWERROR((E_RW_NOMEM, bytes));
        return NULL;
    }

    numMorphs = 0;
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            morphTarget[numMorphs] = geometry->morphTarget[i];
            numMorphs++;
        }
    }

    srcData = (RwUInt8 *)geometry->morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets);
    dstData = (RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * numMorphs);
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            memcpy(dstData, srcData, mtsize - sizeof(RpMorphTarget));
            dstData += mtsize - sizeof(RpMorphTarget);
        }
        srcData += mtsize - sizeof(RpMorphTarget);
    }

    RwFree(geometry->morphTarget);
    geometry->morphTarget = morphTarget;
    geometry->numMorphTargets--;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    return geometry;
}

RpGeometry *RpGeometryUnlock(RpGeometry *geometry)
{
    RwUInt16 numTextures = 0;
    RwUInt16 numRasters = 0;
    RwUInt16 numPipelines = 0;

    if (!geometry->mesh)
    {
        RpBuildMesh *buildMesh;
        RpMeshHeader *newMesh;

        buildMesh = _rpBuildMeshCreate(geometry->numTriangles);
        if (buildMesh)
        {
        if (geometry->matList.numMaterials > 0)
        {
            RwInt32 size = geometry->matList.numMaterials * sizeof(void *);
            RwTexture **textures = (RwTexture **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_TEXTURE);
            RwRaster **rasters = (RwRaster **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_GEOMETRYMODULE);
            RxPipeline **pipelines = (RxPipeline **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_GEOMETRYMODULE);
            RwInt32 i;

            for (i = 0; i < geometry->numTriangles; i++)
            {
                RwRaster *raster = NULL;
                RpTriangle *triangle = &geometry->triangles[i];
                RpMaterial *material = _rpMaterialListGetMaterial(&geometry->matList, triangle->matIndex);
                RwTexture *texture = material->texture;
                RxPipeline *pipeline;
                RwUInt16 textureIndex, rasterIndex, pipelineIndex;

                for (textureIndex = 0; textureIndex < numTextures; textureIndex++)
                {
                    if (textures[textureIndex] == texture)
                    {
                        break;
                    }
                }
                if (textureIndex == numTextures)
                {
                    textures[textureIndex] = texture;
                    numTextures++;
                }

                if (texture)
                {
                    raster = texture->raster;
                }

                for (rasterIndex = 0; rasterIndex < numRasters; rasterIndex++)
                {
                    if (rasters[rasterIndex] == raster)
                    {
                        break;
                    }
                }
                if (rasterIndex == numRasters)
                {
                    rasters[rasterIndex] = raster;
                    numRasters++;
                }

                pipeline = material->pipeline;

                for (pipelineIndex = 0; pipelineIndex < numPipelines; pipelineIndex++)
                {
                    if (pipelines[pipelineIndex] == material->pipeline)
                    {
                        break;
                    }
                }
                if (pipelineIndex == numPipelines)
                {
                    pipelines[pipelineIndex] = pipeline;
                    numPipelines++;
                }

                _rpBuildMeshAddTriangle(buildMesh, material, triangle->vertIndex[0], triangle->vertIndex[1],
                                        triangle->vertIndex[2], triangle->matIndex, textureIndex, rasterIndex,
                                        pipelineIndex);
            }

            RwFree(textures);
            RwFree(rasters);
            RwFree(pipelines);
        }

        /* a call in each arm: the original branches to one of two pushes of the flag (push 1 / jmp / push edi), which a
           ?: makes branchless (2026-11-11-1720) */
        if (RpGeometryGetFlags(geometry) & rpGEOMETRYTRISTRIP)
        {
            newMesh = _rpMeshOptimise(buildMesh, rpMESHHEADERTRISTRIP);
        }
        else
        {
            newMesh = _rpMeshOptimise(buildMesh, 0);
        }
        if (newMesh)
        {
            geometry->mesh = newMesh;

            return geometry;
        }

        _rpBuildMeshDestroy(buildMesh);
        }

        return NULL;
    }

    return geometry;
}

RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format)
{
    RpGeometry *geometry;
    RwUInt8 *goffset;
    RwUInt32 gsize;
    RwUInt32 numTexCoordSets;
    RwInt32 flags;

    if ((numVerts < 0) || (numVerts >= rpGEOMETRYMAXVERTICES) || (numTriangles < 0))
    {
        if (numVerts >= 0)
        {
            if (numVerts >= rpGEOMETRYMAXVERTICES)
            {
                RWERROR((E_RP_WORLD_TOOMANYVERTICES));
            }
        }

        return NULL;
    }

    flags = format & rpGEOMETRYFLAGSMASK;
    gsize = geometryTKList.sizeOfStruct;

    /* the number of sets from the format's bits 16 to 23, or from the flags of older streams */
    numTexCoordSets =
        (format & rpGEOMETRYTEXCOORDSETSMASK)
            ? ((format & rpGEOMETRYTEXCOORDSETSMASK) >> rpGEOMETRYTEXCOORDSETSSHIFT)
            : ((format & rpGEOMETRYTEXTURED2) ? 2 : ((format & rpGEOMETRYTEXTURED) ? 1 : 0));

    flags = (flags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) |
            ((numTexCoordSets == 1) ? rpGEOMETRYTEXTURED : ((numTexCoordSets > 1) ? rpGEOMETRYTEXTURED2 : 0));

    if (!(format & rpGEOMETRYNATIVE))
    {
        if (flags & rpGEOMETRYPRELIT)
        {
            gsize += numVerts * sizeof(RwRGBA);
        }

        if (numTexCoordSets > 0)
        {
            gsize += sizeof(RwTexCoords) * numVerts * numTexCoordSets;
        }

        gsize += numTriangles * sizeof(RpTriangle);
    }

    geometry = (RpGeometry *)RwMalloc(gsize, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
    if (!geometry)
    {
        return NULL;
    }

    if (!_rpMaterialListInitialize(&geometry->matList))
    {
        return NULL;
    }

    geometry->morphTarget = NULL;
    geometry->numMorphTargets = 0;

    rwObjectInitialize(geometry, rpGEOMETRY, 0);
    geometry->repEntry = NULL;
    geometry->lockedSinceLastInst = 0;
    geometry->refCount = 1;

    geometry->mesh = NULL;
    geometry->numTexCoordSets = numTexCoordSets;
    memset(geometry->texCoords, 0, sizeof(geometry->texCoords));
    geometry->preLitLum = NULL;
    geometry->triangles = NULL;
    geometry->numTriangles = numTriangles;
    RpGeometrySetFlags(geometry, flags | (format & rpGEOMETRYNATIVEFLAGSMASK));
    geometry->numVertices = numVerts;

    if (!(format & rpGEOMETRYNATIVE))
    {
        goffset = (RwUInt8 *)geometry + geometryTKList.sizeOfStruct;

        if ((flags & rpGEOMETRYPRELIT) && numVerts)
        {
            geometry->preLitLum = (RwRGBA *)goffset;
            goffset += numVerts * sizeof(RwRGBA);
        }

        if ((numTexCoordSets > 0) && numVerts)
        {
            RwUInt32 i;

            for (i = 0; i < numTexCoordSets; i++)
            {
                geometry->texCoords[i] = (RwTexCoords *)goffset;
                goffset += numVerts * sizeof(RwTexCoords);
            }
        }

        if (numTriangles)
        {
            RwInt32 i;

            geometry->triangles = (RpTriangle *)goffset;
            goffset += numTriangles * sizeof(RpTriangle);

            for (i = 0; i < numTriangles; i++)
            {
                geometry->triangles[i].matIndex = rpTRIANGLENOMATERIAL;
            }
        }
    }

    if (RpGeometryAddMorphTarget(geometry) < 0)
    {
        _rpMaterialListDeinitialize(&geometry->matList);
        RwFree(geometry);
        return NULL;
    }

    _rwPluginRegistryInitObject(&geometryTKList, geometry);

    return geometry;
}

const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream)
{
    RpGeometryChunkInfo geom;
    RwInt32 i;
    RwInt32 flags;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRY, RpGeometryStreamGetSize(geometry)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, GeometryStreamGetSizeActual(geometry)))
    {
        return NULL;
    }

    flags = RpGeometryGetFlags(geometry);
    geom.format = flags | rpGEOMETRYTEXCOORDSETS(geometry->numTexCoordSets);
    geom.numTriangles = geometry->numTriangles;
    geom.numVertices = geometry->numVertices;
    geom.numMorphTargets = geometry->numMorphTargets;

    RwMemLittleEndian32(&geom, sizeof(geom));
    if (!RwStreamWrite(stream, &geom, sizeof(geom)))
    {
        return NULL;
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (RpGeometryGetFlags(geometry) & rpGEOMETRYPRELIT)
            {
                if (!RwStreamWrite(stream, geometry->preLitLum, sizeof(RwRGBA) * geometry->numVertices))
                {
                    return NULL;
                }
            }

            if (geometry->numTexCoordSets > 0)
            {
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (const RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                _rpTriangle tri;
                RwInt32 numTris = geometry->numTriangles;
                RpTriangle *srceTri = geometry->triangles;

                /* streamed as two 32-bit words, vertices 0 and 1, then vertex 2 and the material */
                while (numTris--)
                {
                    tri.vertex01 = ((RwUInt32)srceTri->vertIndex[0] << 16) | (RwUInt32)srceTri->vertIndex[1];
                    tri.vertex2Mat = ((RwUInt32)srceTri->vertIndex[2] << 16) | (RwUInt16)srceTri->matIndex;
                    srceTri++;

                    RwMemLittleEndian32(&tri, sizeof(tri));
                    if (!RwStreamWrite(stream, &tri, sizeof(tri)))
                    {
                        return NULL;
                    }
                }
            }
        }
    }

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        _rpMorphTarget kf;

        kf.boundingSphere = geometry->morphTarget[i].boundingSphere;

        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
        {
            kf.pointsPresent = FALSE;
            kf.normalsPresent = FALSE;
        }
        else
        {
            kf.pointsPresent = geometry->morphTarget[i].verts ? TRUE : FALSE;
            kf.normalsPresent = geometry->morphTarget[i].normals ? TRUE : FALSE;
        }

        RwMemRealToFloat32(&kf.boundingSphere, sizeof(kf.boundingSphere));
        RwMemLittleEndian32(&kf, sizeof(kf));
        if (!RwStreamWrite(stream, &kf, sizeof(kf)))
        {
            return NULL;
        }

        if (kf.pointsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].verts,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }

        if (kf.normalsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].normals,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }
    }

    if (!_rpMaterialListStreamWrite(&geometry->matList, stream))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&geometryTKList, stream, geometry))
    {
        return NULL;
    }

    return geometry;
}

/* Before RpGeometryLock, which it calls from each failure's expanded RpGeometryDestroy (0x37BB68), and before
   RpGeometryCreate, RpGeometryAddMorphTargets and RpGeometryUnlock, which it calls */
RpGeometry *RpGeometryStreamRead(RwStream *stream)
{
    RpGeometry *geometry;
    RpGeometryChunkInfo geom;
    RwSurfaceProperties surfProps;
    RwUInt32 version;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    /* streams before 3.4.0.1 keep the surface properties in the geometry, for its materials' defaults */
    if (version < rwLIBRARYVERSION34001)
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }

        if (RwStreamRead(stream, &surfProps, sizeof(surfProps)) != sizeof(surfProps))
        {
            return NULL;
        }
    }
    else
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }
    }

    geometry = RpGeometryCreate(geom.numVertices, geom.numTriangles, geom.format);
    if (!geometry)
    {
        return NULL;
    }

    if (geom.numMorphTargets > 1)
    {
        if (RpGeometryAddMorphTargets(geometry, geom.numMorphTargets - 1) < 0)
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (geom.format & rpGEOMETRYPRELIT)
            {
                RwUInt32 sizeLum = sizeof(RwRGBA) * geometry->numVertices;

                if (RwStreamRead(stream, geometry->preLitLum, sizeLum) != sizeLum)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }

            if (geometry->numTexCoordSets > 0)
            {
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamReadReal(stream, (RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        RpGeometryDestroy(geometry);
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                RpTriangle *destTri = geometry->triangles;
                RwInt32 numTris = geometry->numTriangles;
                RwUInt32 size = sizeof(_rpTriangle) * numTris;

                if (RwStreamRead(stream, destTri, size) != size)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }

                while (numTris--)
                {
                    RwUInt16 hi, lo;
                    _rpTriangle *srceTri = (_rpTriangle *)destTri;

                    hi = (RwUInt16)(srceTri->vertex01 >> 16);
                    lo = (RwUInt16)(srceTri->vertex01 & 0xffff);
                    destTri->vertIndex[0] = hi;
                    destTri->vertIndex[1] = lo;

                    hi = (RwUInt16)(srceTri->vertex2Mat >> 16);
                    lo = (RwUInt16)(srceTri->vertex2Mat & 0xffff);
                    destTri->vertIndex[2] = hi;
                    destTri->matIndex = lo;

                    destTri++;
                }
            }
        }
    }

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        _rpMorphTarget kf;
        RpMorphTarget *morphTarget = &geometry->morphTarget[i];

        if (RwStreamRead(stream, &kf, sizeof(kf)) != sizeof(kf))
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }

        RpMorphTargetSetBoundingSphere(morphTarget, &kf.boundingSphere);

        if (kf.pointsPresent && kf.normalsPresent)
        {
            if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices * 2))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
        }
        else
        {
            if (kf.pointsPresent)
            {
                if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices))
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }

            if (kf.normalsPresent)
            {
                if (!RwStreamReadReal(stream, (RwReal *)morphTarget->normals, sizeof(RwV3d) * geometry->numVertices))
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }
        }
    }

    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RpGeometryDestroy(geometry);
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (version < rwLIBRARYVERSION34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(&surfProps);
    }

    if (!_rpMaterialListStreamRead(stream, &geometry->matList))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (version < rwLIBRARYVERSION34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(NULL);
    }

    if (!_rwPluginRegistryReadDataChunks(&geometryTKList, stream, geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    return geometry;
}

/* The original has this between RpGeometryCreate and RpGeometryStreamWrite (0x37B3B0), written where it's defined:
   its source was presumably just too big for ee-gcc to hold back for inlining (RpGeometryStreamWrite calls it). This
   one is an instruction under the limit, so it's defined after RpGeometryStreamWrite to keep the call, and comes out
   with the held-back functions instead (first of them: rpworld.h declares it ahead of the others). */
RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry)
{
    RwUInt32 size;

    size = GeometryStreamGetSizeActual(geometry) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&geometry->matList) + rwCHUNKHEADERSIZE;
    size += _rwPluginRegistryGetSize(&geometryTKList, geometry) + rwCHUNKHEADERSIZE;

    return size;
}
