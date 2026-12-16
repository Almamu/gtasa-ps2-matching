#include <rpworld.h>

#include <string.h>
#include <math.h>

#include "../src/plcore/baresour.h"
#include "../src/plcore/batkreg.h"

extern RwBool _rpMeshDestroy(RpMeshHeader *mesh);
typedef RpMesh *(*RpMeshCallBack)(RpMesh *mesh, RpMeshHeader *header, void *data);
extern RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *mesh, RpMeshCallBack callback, void *data);

extern RwPluginRegistry geometryTKList;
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

/* RpGeometryForAllMeshes retains the symbol already used by the ADC plugin. */
RpGeometry *func_0037C9A8(RpGeometry *geometry, RpMeshCallBack callback, void *data)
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
