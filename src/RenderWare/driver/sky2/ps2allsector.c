#include "ps2allmat.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/ps2allsector.c#2 $";

/* How the world sector instance callback walks a mesh's vertices: the same table as the Im3D instance callback's
 * (SkyIm3DIndexTable), the sector code's own copy. Name invented. */
static const struct
{
    RwImVertexIndex zero;
    RwUInt8 listNext, listFirst, listA[1], listB[1], listStep[1];
    RwUInt8 fanNext, fanFirst, fanA[3], fanB[3], fanStep[3];
} SkySectorIndexTable = {0, 0x00, 0, {0xFF}, {0x00}, {1}, 0x09, 1, {0xFF, 0xFF, 0xFF}, {0xFF, 0x00, 0x00}, {0, 1, 0}};

RwBool RpWorldSectorPS2AllObjectSetupCallBack(RxPS2AllPipeData *ps2AllPipeData, RwMatrix **transform)
{
    RpWorldSector *sector = (RpWorldSector *)ps2AllPipeData->sourceObject;
    SkyFrustumTestResult inFrustum;

    RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(sector, ps2AllPipeData);
    RpWorldSectorPS2AllObjInstanceTestMacro(ps2AllPipeData);
    RpWorldSectorPS2AllTransformSetupMacro(transform);
    SkyWorldSectorPS2AllFrustumTest(sector, &inFrustum);
    RpAtomicPS2AllPrimTypeTransTypeSetupMacro(ps2AllPipeData, inFrustum);
    RpWorldSectorPS2AllMatModulateSetupMacro(ps2AllPipeData);
    RpWorldSectorPS2AllLightingSetupMacro(ps2AllPipeData);

    return TRUE;
}

/* The world sector material pipelines' instance callback (RpMeshPS2AllInstanceCallBack's for sectors): expands the mesh's
 * vertices into the batches of each cluster the node uploads. Name invented.
 * The walk's state, vertex, count left and batch count are the function's variables, which the cluster macro sets
 * (as the Im3D callback's): the game keeps state in $t5 and the `state * 2` temporary in $a0 (0x003961A0) and runs
 * out of registers for numVerts, spilled next to the world (0x00396064) and reloaded in each cluster. The cluster
 * macro is plain braces, not a statement macro: a do-while's loop depth doubles the weight of each cluster's
 * `left = numVerts` (13 references to the sector's 8, global.c's allocno priority), which keeps numVerts in a
 * register and spills the sector instead. One count for all the clusters merges the preferences of its copies, so the
 * colour cluster's keeps the others' $a1 (0x00396674). The copies read the vertex through a pointer to it (the
 * array's base the first operand of the sum, 0x00396470). */
RwBool RpWorldSectorPS2AllInstanceCallBack(RxPS2AllPipeData *ps2AllPipeData)
{
    const RpWorld *world = (const RpWorld *)RWSRCGLOBAL(curWorld);
    RpWorldSector *sector = (RpWorldSector *)ps2AllPipeData->sourceObject;
    SkyPS2AllResEntryHeader *header = (SkyPS2AllResEntryHeader *)(*ps2AllPipeData->cacheEntryRef + 1);
    RwInt32 numVerts = header->numVerts;
    const RwUInt8 *a, *b, *step;
    RwUInt32 next;
    RwInt32 first;
    RwInt32 overlap;
    const RwImVertexIndex *indices;
    RwUInt32 state;
    RwInt32 vertex;
    RwInt32 left;
    RwInt32 count;

    SkyInstanceWalkSetup(ps2AllPipeData, SkySectorIndexTable);

    if ((ps2AllPipeData->meshInstance & 0x10) && (SkySectorClusterAttrib(ps2AllPipeData, CL_XYZ) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_XYZ) & CL_ATTRIB_DONT_FILL))
    {
        const RwV3d *vertices;

        SkySectorInstanceCluster(CL_XYZ, dst, RwReal, vertices = sector->vertices, SkySectorForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x10) && (SkySectorClusterAttrib(ps2AllPipeData, CL_XYZUV) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_XYZUV) & CL_ATTRIB_DONT_FILL))
    {
        const RwV3d *vertices;

        SkySectorInstanceCluster(CL_XYZUV, dst, RwReal, vertices = sector->vertices, SkySectorForBatchVertices(RwUInt16, {
            *dst++ = vertices[index].x;
            *dst++ = vertices[index].y;
            *dst++ = vertices[index].z;
            *dst++ = 0.0f;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && (SkySectorClusterAttrib(ps2AllPipeData, CL_UV) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_UV) & CL_ATTRIB_DONT_FILL) && (world->flags & 0x84))
    {
        const RwTexCoords *texCoords;

        SkySectorInstanceCluster(CL_UV, dst, RwReal, texCoords = sector->texCoords[0], SkySectorForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x180) && (SkySectorClusterAttrib(ps2AllPipeData, CL_UV2) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_UV2) & CL_ATTRIB_DONT_FILL) && (world->flags & 0x84))
    {
        const RwTexCoords *texCoords1;
        const RwTexCoords *texCoords2;

        SkySectorInstanceCluster(CL_UV2, dst, RwReal, {
            texCoords1 = sector->texCoords[0];
            texCoords2 = (world->flags & 0x80) ? sector->texCoords[1] : texCoords1;
        }, SkySectorForBatchVertices(RwUInt16, {
            const RwTexCoords *uv = &texCoords1[index];

            *dst++ = uv->u;
            *dst++ = uv->v;
            uv = &texCoords2[index];
            *dst++ = uv->u;
            *dst++ = uv->v;
        }));
    }

    if ((ps2AllPipeData->meshInstance & 0x40) && (SkySectorClusterAttrib(ps2AllPipeData, CL_RGBA) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_RGBA) & CL_ATTRIB_DONT_FILL))
    {
        const RwRGBA *preLitLum;

        SkySectorInstanceCluster(CL_RGBA, dst, RwUInt32, preLitLum = sector->preLitLum, {
            if (world->flags & 0x08)
            {
                SkySectorForBatchVertices(RwUInt16, {
                    const RwRGBA *colour = &preLitLum[index];

                    *dst++ = colour->red | (colour->green << 8) | (colour->blue << 16) | (colour->alpha << 24);
                });
            }
            else
            {
                while (count--)
                    *dst++ = 0xFF000000;
            }
        });
    }

    if ((ps2AllPipeData->meshInstance & 0x20) && (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_REQUIRED) &&
        !(SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_DONT_FILL))
    {
        const RpVertexNormal *normals;

        SkySectorInstanceCluster(CL_NORMAL, dst, RwInt8, normals = sector->normals, {
            if (world->flags & 0x10)
            {
                if (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_OPAQUE)
                {
                    SkySectorForBatchVertices(RwInt32, {
                        const RpVertexNormal *normal = &normals[index];

                        *dst++ = normal->x;
                        *dst++ = normal->y;
                        *dst++ = normal->z;
                    });
                }
                else
                {
                    SkySectorForBatchVertices(RwInt32, {
                        const RpVertexNormal *normal = &normals[index];

                        *dst++ = normal->x;
                        *dst++ = normal->y;
                        *dst++ = normal->z;
                        *dst++ = 0;
                    });
                }
            }
            else
            {
                if (SkySectorClusterAttrib(ps2AllPipeData, CL_NORMAL) & CL_ATTRIB_OPAQUE)
                {
                    while (count--)
                    {
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                    }
                }
                else
                {
                    while (count--)
                    {
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                        *dst++ = 0;
                    }
                }
            }
        });
    }

    return TRUE;
}

RpLight *SkyAddWorldLight(RpLight *light, void *data)
{
    if (rwObjectGetFlags(light) & rpLIGHTLIGHTWORLD)
        SkyLightsPacketAddLight(light, NULL, 1.0f, 1.0f);
    return light;
}

void RpWorldSectorPS2AllGetMeshHeaderMeshCache(RpWorldSector *sector, RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllGetMeshHeaderMeshCacheMacro(sector, ps2AllPipeData);
}

void RpWorldSectorPS2AllGatherObjMetrics(RpWorldSector *sector)
{
}

void RpWorldSectorPS2AllObjInstanceTest(RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllObjInstanceTestMacro(ps2AllPipeData);
}

void SkySetSectorViewMatrix(RwMatrix **viewMatrix)
{
    RpWorldSectorPS2AllTransformSetupMacro(viewMatrix);
}

void RpWorldSectorPS2AllFrustumTest(RpWorldSector *sector, SkyFrustumTestResult *inFrustum)
{
    RpWorldSectorPS2AllFrustumTestMacro(sector, inFrustum);
}

/* nodePS2All.h's RpWorldSectorPS2AllMatModulateSetup, as a function. */
void SkySetSectorColourModulation(SkyMaterialPipeData *data)
{
    RpWorldSectorPS2AllMatModulateSetupMacro(data);
}

/* 0x00396D58 */
void RpWorldSectorPS2AllLightingSetup(RxPS2AllPipeData *ps2AllPipeData)
{
    RpWorldSectorPS2AllLightingSetupMacro(ps2AllPipeData);
}

/* 0x00396DC0. Name invented after RpAtomicPS2AllResEntryAlloc. */
RwResEntry *RpWorldSectorPS2AllResEntryAlloc(RxPS2AllPipeData *ps2AllPipeData, RwResEntry **repEntry, RwUInt32 size,
                                             RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *resEntry;

    RpWorldSectorPS2AllResEntryAllocMacro(ps2AllPipeData, repEntry, size, destroyNotify, resEntry);

    return resEntry;
}
