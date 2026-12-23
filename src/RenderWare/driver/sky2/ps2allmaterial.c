#include "ps2allmat.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/sky2/ps2allmat.c#1 $";

static RwChar _PS2AllMat_csl[] = "PS2AllMat.csl";

/* The node definition (RenderWare's static nodePS2AllMatCSL) */
RxNodeDefinition nodePS2AllMatCSL = {
    _PS2AllMat_csl,
    { SkyMaterialNodeBody, NULL, NULL, SkyMaterialPipelineNodeInit, NULL, NULL, NULL },
    { 0, NULL, NULL, 0, NULL },
    sizeof(SkyMaterialNodeData),
    rxNODEDEFCONST,
    0
};

/* The PS2 clusters (RenderWare's RxClPS2DMASessionRecord, RxClPS2Mesh, RxClPS2xyz ... RxClPS2user4) */
static RwChar _PS2DMAChain_csl[] = "PS2DMAChain.csl";
static RwChar _PS2LightsBlock_csl[] = "PS2LightsBlock.csl";
static RwChar _PS2DMASessionRecord_csl[] = "PS2DMASessionRecord.csl";
static RwChar _PS2Mesh_csl[] = "PS2Mesh.csl";
static RwChar _PS2xyz_csl[] = "PS2xyz.csl";
static RwChar _PS2xyzw_csl[] = "PS2xyzw.csl";
static RwChar _PS2uv_csl[] = "PS2uv.csl";
static RwChar _PS2uv2_csl[] = "PS2uv2.csl";
static RwChar _PS2rgba_csl[] = "PS2rgba.csl";
static RwChar _PS2normal_csl[] = "PS2normal.csl";
static RwChar _PS2user1_csl[] = "PS2user1.csl";
static RwChar _PS2user2_csl[] = "PS2user2.csl";
static RwChar _PS2user3_csl[] = "PS2user3.csl";
static RwChar _PS2user4_csl[] = "PS2user4.csl";

/* PS2AllMatProcessInitData (its error messages name it): takes the clusters, batch sizes and primitive types the
 * node's init data (RxPipelineNodePS2AllMatGenerateCluster and the batch size setters) asked for. The errors are
 * formatted for RWERROR, which release builds leave out. */
RwBool PS2AllMatProcessInitData(RxPipelineNode *self)
{
    SkyMaterialNodeData *data = (SkyMaterialNodeData *)self->privateData;
    SkyMaterialInitData *initData;
    RwUInt32 numClusters = 0;
    RwUInt32 i;

    initData = RxPipelineNodeGetInitData(self);
    if (initData)
    {
        data->numBatches = (RwUInt8)initData->batchCount;
        if (!data->numBatches)
            return FALSE;

        data->stripVertexCount = initData->stripVertexCount;
        data->primTypes = initData->flags;
        data->listVertexCount = initData->listVertexCount;
        if (!data->primTypes)
            data->primTypes = SKY_MATERIAL_TRIANGLE_BATCHES;
        data->numBreakOuts = 0;

        for (i = 0; i < CL_MAXCL; i++)
        {
            const RxClusterDefinition *cluster = (const RxClusterDefinition *)initData->clusters[i];

            if (cluster)
            {
                RwUInt32 attrib = cluster->defaultAttributes;

                numClusters++;
                if (attrib & CL_ATTRIB_REQUIRED)
                {
                    data->clinfo[i].attrib = attrib;
                    if (cluster->defaultAttributes & CL_ATTRIB_PLACEHOLDER)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; cluster %s has both CL_ATTRIB_REQUIRED and "
                                           "CL_ATTRIB_PLACEHOLDER set in its attributes - illegal!"),
                                  cluster->name);
                        return FALSE;
                    }
                    switch (attrib & CL_TYPE_MASK)
                    {
                    case CL_S32:
                    case CL_V2_16:
                    case CL_V4_8:
                        data->clinfo[i].stride = 1;
                        break;
                    case CL_V2_32:
                    case CL_V4_16:
                        data->clinfo[i].stride = 2;
                        break;
                    case CL_V3_32:
                        data->clinfo[i].stride = 3;
                        break;
                    case CL_V4_32: /* a case of its own: the compare tree splits at CL_V3_32 (0x00395128) */
                    default:
                        data->clinfo[i].stride = 4;
                        break;
                    }

                    if (cluster->defaultAttributes & (CL_ATTRIB_READ | CL_ATTRIB_WRITE))
                    {
                        if (cluster->defaultAttributes & CL_ATTRIB_OPAQUE)
                        {
                            RwChar errorString[256];

                            rwsprintf(errorString,
                                      RWSTRING("PS2AllMatProcessInitData; cluster %s has both (CL_ATTRIB_READ or "
                                               "CL_ATTRIB_WRITE) and CL_ATTRIB_OPAQUE set, these are mutually "
                                               "incompatible"),
                                      cluster->name);
                            return FALSE;
                        }
                        data->breakOuts[data->numBreakOuts] = 0;
                        data->numBreakOuts++;
                    }
                    else if (i >= CL_USER1)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; user clusters must have attributes set to "
                                           "CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE or they will have no effect!"),
                                  cluster->name);
                        return FALSE;
                    }
                    else if (cluster->defaultAttributes & CL_ATTRIB_DONT_FILL)
                    {
                        RwChar errorString[256];

                        rwsprintf(errorString,
                                  RWSTRING("PS2AllMatProcessInitData; non-user clusters with CL_ATTRIB_DONTFILL "
                                           "attributes must also have either CL_ATTRIB_PLACEHOLDER or CL_ATTRIB_WRITE "
                                           "attributes, or uninitialised junk will be uploaded to VU1"),
                                  cluster->name);
                        return FALSE;
                    }
                }
                else if (attrib & CL_ATTRIB_PLACEHOLDER)
                {
                    data->clinfo[i].attrib = attrib;
                    switch (attrib & CL_TYPE_MASK)
                    {
                    case CL_S32:
                    case CL_V2_16:
                    case CL_V4_8:
                        data->clinfo[i].stride = 1;
                        break;
                    case CL_V2_32:
                    case CL_V4_16:
                        data->clinfo[i].stride = 2;
                        break;
                    case CL_V3_32:
                        data->clinfo[i].stride = 3;
                        break;
                    case CL_V4_32:
                    default:
                        data->clinfo[i].stride = 4;
                        break;
                    }
                }
                else
                {
                    RwChar errorString[256];
                    RwChar clusterName[32]; /* the frame is 0x550 bytes (0x00395070) */

                    switch (i)
                    {
                    case CL_XYZ:
                        strcpy(clusterName, "XYZ");
                        break;
                    case CL_XYZUV:
                        strcpy(clusterName, "XYZW");
                        break;
                    case CL_UV:
                        strcpy(clusterName, "UV");
                        break;
                    case CL_UV2:
                        strcpy(clusterName, "UV2");
                        break;
                    case CL_RGBA:
                        strcpy(clusterName, "RGBA");
                        break;
                    case CL_NORMAL:
                        strcpy(clusterName, "Normal");
                        break;
                    case CL_USER1:
                        strcpy(clusterName, "User1");
                        break;
                    case CL_USER2:
                        strcpy(clusterName, "User2");
                        break;
                    case CL_USER3:
                        strcpy(clusterName, "User3");
                        break;
                    case CL_USER4:
                        strcpy(clusterName, "User4");
                        break;
                    default:
                        strcpy(clusterName, "!UNKNOWN!");
                        break;
                    }
                    rwsprintf(errorString, RWSTRING("PS2AllMatProcessInitData; %s cluster has unrecognised attributes"),
                              clusterName);
                    return FALSE;
                }
            }
            else
            {
                data->clinfo[i].attrib = 0;
            }
        }
    }
    else
    {
        data->numBatches = 4;
        data->stripVertexCount = 0x100;
        data->listVertexCount = 0x40;
        data->primTypes = SKY_MATERIAL_TRIANGLE_BATCHES;
    }

    if (!initData || !numClusters)
        return FALSE;

    return _rxPS2AllMatSetupVULayout(data);
}

/* two words between PS2AllMatProcessInitData's cluster names and "PS2" in the original's .sdata that nothing refers
 * to: unreferenced small static consts, which ee-gcc keeps (names invented) */
static const RwInt32 ps2AllMatUnused0 = 0;
static const RwInt32 ps2AllMatUnused1 = 0;

/* the cluster definitions, after PS2AllMatProcessInitData: the original's .sdata has their "PS2" after its strings */
RxClusterDefinition RxClPS2DMAChain = {_PS2DMAChain_csl, 0, 0, NULL};
RxClusterDefinition RxClPS2LightsBlock = {_PS2LightsBlock_csl, 0, 0, NULL};
RxClusterDefinition RxClPS2DMASessionRecord = {_PS2DMASessionRecord_csl, 0, 0, "PS2"};
RxClusterDefinition RxClPS2Mesh = {_PS2Mesh_csl, 0, 0, "PS2"};
RxClusterDefinition RxClPS2xyz = {_PS2xyz_csl, 0, CL_V3_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2xyzw = {_PS2xyzw_csl, 0, CL_V4_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2uv = {_PS2uv_csl, 0, CL_V2_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2uv2 = {_PS2uv2_csl, 0, CL_V4_32 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2rgba = {_PS2rgba_csl, 0, CL_V4_8 | CL_USN | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2normal = {_PS2normal_csl, 0, CL_V4_8 | CL_ATTRIB_OPAQUE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user1 = {_PS2user1_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user2 = {_PS2user2_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user3 = {_PS2user3_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};
RxClusterDefinition RxClPS2user4 = {_PS2user4_csl, 0, CL_V4_32 | CL_ATTRIB_READ | CL_ATTRIB_WRITE | CL_ATTRIB_REQUIRED, "PS2"};

/* RxPipelineNodePS2AllMatGenerateCluster: has the node instance a cluster of the given type. */
RxPipelineNode *RxPipelineNodePS2AllMatGenerateCluster(RxPipelineNode *node, RxClusterDefinition *clusterDef, RwUInt32 type)
{
    SkyMaterialInitData *data;

    if (!node)
        return NULL;
    if (!clusterDef)
        return NULL;
    if (type >= CL_MAXCL)
        return NULL;

    switch (type)
    {
    case CL_XYZ:
        if (!(clusterDef->defaultAttributes & CL_V3_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_XYZUV:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_UV:
        if (!(clusterDef->defaultAttributes & CL_V2_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_UV2:
        if (!(clusterDef->defaultAttributes & CL_V4_32) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_RGBA:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || !(clusterDef->defaultAttributes & CL_USN) ||
            rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    case CL_NORMAL:
        if (!(clusterDef->defaultAttributes & CL_V4_8) || rwstrcmp(clusterDef->attributeSet, "PS2"))
            return NULL;
        break;
    }

    if (!rwstrcmp(clusterDef->attributeSet, "PS2"))
    {
        data = RxPipelineNodeGetInitData(node);
        if (!data)
        {
            if (!CreateSkyMaterialInitData(node))
                return NULL;
            data = RxPipelineNodeGetInitData(node);
        }

        data->clusters[type] = (const SkyMaterialCluster *)clusterDef;
    }

    return node;
}

RxNodeDefinition *RxNodeDefinitionGetPS2AllMat(void)
{
    return &nodePS2AllMatCSL;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetTriangleVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
                             RwInt32 primitivesPerBatch)
{
    SkyMaterialInitData *data;
    RwInt32 listVerts;
    if (!node)
        return NULL;
    if (batchCount <= 0)
        return NULL;
    if (verticesPerBatch < 3)
        return NULL;
    if (primitivesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_LINE_BATCHES | SKY_MATERIAL_POINT_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    listVerts = (2 * batchCount) + batchCount;
    data->flags = SKY_MATERIAL_TRIANGLE_BATCHES;
    data->batchCount = batchCount;
    data->stripVertexCount = verticesPerBatch * batchCount;
    data->listVertexCount = primitivesPerBatch * listVerts;
    return node;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetLineVUBufferSizes(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch,
                             RwInt32 primitivesPerBatch)
{
    SkyMaterialInitData *data;
    RwInt32 listVerts;
    if (!node)
        return NULL;
    if (batchCount <= 0)
        return NULL;
    if (verticesPerBatch < 2)
        return NULL;
    if (primitivesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_TRIANGLE_BATCHES | SKY_MATERIAL_POINT_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    listVerts = 2 * batchCount;
    data->flags = SKY_MATERIAL_LINE_BATCHES;
    data->batchCount = batchCount;
    data->stripVertexCount = verticesPerBatch * batchCount;
    data->listVertexCount = primitivesPerBatch * listVerts;
    return node;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetPointListVUBufferSize(RxPipelineNode *node, RwInt32 batchCount, RwInt32 verticesPerBatch)
{
    SkyMaterialInitData *data;
    if (!node || batchCount <= 0 || verticesPerBatch <= 0)
        return NULL;

    data = RxPipelineNodeGetInitData(node);
    if (data)
    {
        if (data->flags & (SKY_MATERIAL_TRIANGLE_BATCHES | SKY_MATERIAL_LINE_BATCHES))
            return NULL;
    }
    else
    {
        if (!CreateSkyMaterialInitData(node))
            return NULL;
        data = RxPipelineNodeGetInitData(node);
    }

    data->flags = SKY_MATERIAL_POINT_BATCHES;
    data->batchCount = batchCount;
    data->listVertexCount = verticesPerBatch * batchCount;
    return node;
}

/* Name inferred from the strip and list batch sizes used during instancing (0x003939D4 and 0x003950B4). */
RwInt32 RxPipelineNodePS2AllMatGetVUBatchSize(const RxPipelineNode *node, RwUInt32 flags)
{
    const SkyMaterialNodeData *data = node->privateData;
    if ((flags & SKY_MATERIAL_STRIP_BATCHES) == 0)
        return data->listVerticesPerBatch;
    return data->stripVerticesPerBatch;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetVIFOffset(RxPipelineNode *node, RwUInt32 vuDataSize)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    data->vuDataSize = vuDataSize;
    return node;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetVU1CodeArray(RxPipelineNode *node, const SkyVifProgram *programs, RwUInt32 numPrograms)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (programs)
    {
        if (!numPrograms)
            return NULL;
        data->vifPrograms = programs;
        data->numVifPrograms = numPrograms;
    }
    else
    {
        data->numVifPrograms = sizeof(skyDefaultVifPrograms) / sizeof(skyDefaultVifPrograms[0]);
        data->vifPrograms = skyDefaultVifPrograms;
    }

    return node;
}

const SkyVifProgram *RxPipelineNodePS2AllMatGetVU1CodeArray(RxPipelineNode *node, RwUInt32 *numPrograms)
{
    const SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    if (numPrograms)
        *numPrograms = data->numVifPrograms;
    return data->vifPrograms;
}

RxPipelineNode *RxPipelineNodePS2AllMatSetCallBack(RxPipelineNode *node, RwUInt32 callbackType, void *callback)
{
    SkyMaterialNodeData *data;
    if (!node)
        return NULL;

    data = node->privateData;
    if (!data)
        return NULL;

    switch (callbackType)
    {
        case SKY_MATERIAL_PRE_INSTANCE:
            data->preInstance = callback;
            return node;
        case SKY_MATERIAL_ALLOCATE:
            if (!callback)
                return NULL;
            data->allocate = callback;
            return node;
        case SKY_MATERIAL_INSTANCE:
            if (!callback)
                return NULL;
            data->instance = callback;
            return node;
        case SKY_MATERIAL_BRIDGE:
            if (!callback)
                return NULL;
            data->bridge = callback;
            return node;
        case SKY_MATERIAL_POST_MESH:
            data->postMesh = callback;
            return node;
        default:
            return NULL;
    }
}

/* PS2AllMat.csl's pipelineNodeInit (0x006013D0). Name invented. */
RwBool SkyMaterialPipelineNodeInit(RxPipelineNode *self)
{
    SkyMaterialNodeData *data = self->privateData;
    RwBool result = PS2AllMatProcessInitData(self);

    if (!result)
        return FALSE;

    data->preInstance = NULL;
    data->allocate = NULL;
    data->instance = NULL;
    data->bridge = NULL;
    data->postMesh = NULL;
    data->vifPrograms = skyDefaultVifPrograms;
    data->numVifPrograms = sizeof(skyDefaultVifPrograms) / sizeof(skyDefaultVifPrograms[0]);
    data->vuDataSize = 0x114;
    data->magicValue = 0x34F9;

    return result;
}

/* The PS2AllMat.csl node stores this body in its definition at 0x006013C0. Name inferred. */
RwBool SkyMaterialNodeBody(RxPipelineNode *node, const RxPipelineNodeParam *params)
{
    return FALSE;
}
