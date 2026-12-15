#include <rpworld.h>

#include <string.h>

enum { ADCPluginID = 0x134 };

typedef struct ADCPluginData
{
    RwBool enabled;
    RwInt8 *flags;
    RwUInt32 count;
} ADCPluginData;

extern RwInt32 D_00668060;
extern RwInt32 D_00668064;

static inline ADCPluginData *GetADCPluginData(void *object, RwInt32 offset)
{
    return (ADCPluginData *)((char *)object + offset);
}

RwInt8 *func_0048D6A0(RpGeometry *geometry)
{
    ADCPluginData *data = GetADCPluginData(geometry, D_00668060);
    if (data->enabled)
        return data->flags;
    return NULL;
}

RwInt8 *ADCWorldSectorGetFlags(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, D_00668064);
    if (data->enabled)
        return data->flags;
    return NULL;
}

static void *ADCEngineOpen(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static void *ADCEngineClose(void *object, RwInt32 offset, RwInt32 size)
{
    D_00668060 = 0;
    D_00668064 = 0;
    return object;
}

static void *ADCGeometryConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, D_00668060);
    data->enabled = FALSE;
    data->flags = NULL;
    data->count = 0;
    return object;
}

static void *ADCWorldSectorConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, D_00668064);
    data->enabled = FALSE;
    data->flags = NULL;
    data->count = 0;
    return object;
}

static void *ADCGeometryDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, D_00668060);
    void *flags = data->flags;
    if (flags && ((RpGeometry *)object)->refCount == 1)
    {
        RwFree(flags);
        data = GetADCPluginData(object, D_00668060);
        data->flags = NULL;
        data->enabled = FALSE;
        data->count = 0;
    }
    return object;
}

static void *ADCWorldSectorDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, D_00668064);
    void *flags = data->flags;
    if (flags)
    {
        RwFree(flags);
        data = GetADCPluginData(object, D_00668064);
        data->flags = NULL;
        data->enabled = FALSE;
        data->count = 0;
    }
    return object;
}

static void *ADCGeometryCopy(void *destination, const void *source, RwInt32 offset, RwInt32 size)
{
    return destination;
}

static void *ADCWorldSectorCopy(void *destination, const void *source, RwInt32 offset, RwInt32 size)
{
    return destination;
}

static RwInt32 ADCGeometryStreamGetSize(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpGeometry *geometry = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)geometry + D_00668060);
    RwInt32 length = 0;
    if (data->enabled)
    {
        length = 16;
        if (!(geometry->flags & rpGEOMETRYNATIVE))
            length += (data->count + 3) & ~3u;
    }
    return length;
}

extern RwStream *func_00332E50(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
extern RwStream *func_00332F40(RwStream *stream, const RwUInt32 *words, RwUInt32 bytes);
extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 bytes);
extern RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);

static inline RwUInt32 ADCStreamAlignedSize(RwUInt32 count)
{
    return (count + 3) & ~3u;
}

static inline RwStream *ADCStreamRead(RwStream *stream, ADCPluginData *data)
{
    RwUInt32 length, version;
    RwUInt32 count;
    RwInt8 *flags;
    if (!RwStreamFindChunk(stream, ADCPluginID, &length, &version))
        return NULL;

    stream = func_00332FE0(stream, &count, sizeof(count));
    if (count)
    {
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        flags = RwMalloc(bytes, ADCPluginID | 0x30000);
        stream = func_00332FE0(stream, flags, bytes);
    }
    else
    {
        flags = NULL;
    }
    data->flags = flags;
    data->enabled = TRUE;
    data->count = count;
    return stream;
}

static RwStream *ADCGeometryStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size)
{
    return ADCStreamRead(stream, GetADCPluginData(object, D_00668060));
}

static RwStream *ADCWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size)
{
    return ADCStreamRead(stream, GetADCPluginData(object, D_00668064));
}

static RwStream *ADCGeometryStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size)
{
    const RpGeometry *obj = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)obj + D_00668060);
    const RwBool streamFlags = !(obj->flags & rpGEOMETRYNATIVE);
    if (!func_00332E50(stream, ADCPluginID, binaryLength - 12, 0x36003, 0xFFFF))
        return NULL;

    if (streamFlags)
    {
        RwUInt32 count = data->count;
        const RwInt8 *flags = data->flags;
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        stream = func_00332F40(stream, &count, sizeof(count));
        stream = RwStreamWrite(stream, flags, bytes);
    }
    else
    {
        const RwUInt32 count = 0;
        stream = func_00332F40(stream, &count, sizeof(count));
    }
    return stream;
}

static RwStream *ADCWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *obj = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)obj + D_00668064);
    const RpWorld *world = RpWorldSectorGetWorld(obj);
    RwInt32 payloadLength = binaryLength - 12;
    RwStream *result = stream;
    const RwBool streamFlags = !(world->flags & rpGEOMETRYNATIVE);
    if (!func_00332E50(result, ADCPluginID, payloadLength, 0x36003, 0xFFFF))
        return NULL;

    if (streamFlags)
    {
        RwUInt32 count = data->count;
        const RwInt8 *flags = data->flags;
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        result = func_00332F40(result, &count, sizeof(count));
        result = RwStreamWrite(result, flags, bytes);
    }
    else
    {
        const RwUInt32 count = 0;
        result = func_00332F40(result, &count, sizeof(count));
    }
    return result;
}

static RwInt32 ADCWorldSectorStreamGetSize(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *sector = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)sector + D_00668064);
    RwInt32 length = 0;
    if (data->enabled)
    {
        length = 16;
        if (!(RpWorldSectorGetWorld(sector)->flags & rpGEOMETRYNATIVE))
            length += ADCStreamAlignedSize(data->count);
    }
    return length;
}

extern RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 id, RwPluginObjectConstructor constructor,
    RwPluginObjectDestructor destructor, RwPluginObjectCopy copy);
extern RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 id, RwPluginDataChunkReadCallBack read,
    RwPluginDataChunkWriteCallBack write, RwPluginDataChunkGetSizeCallBack getSize);

RwBool RpADCPluginAttach(void)
{
    RwEngineRegisterPlugin(0, ADCPluginID, ADCEngineOpen, ADCEngineClose);
    D_00668060 = RpGeometryRegisterPlugin(sizeof(ADCPluginData), ADCPluginID, ADCGeometryConstruct,
        ADCGeometryDestruct, ADCGeometryCopy);
    D_00668064 = RpWorldSectorRegisterPlugin(sizeof(ADCPluginData), ADCPluginID, ADCWorldSectorConstruct,
        ADCWorldSectorDestruct, ADCWorldSectorCopy);
    RpGeometryRegisterPluginStream(ADCPluginID, ADCGeometryStreamRead, ADCGeometryStreamWrite, ADCGeometryStreamGetSize);
    RpWorldSectorRegisterPluginStream(ADCPluginID, ADCWorldSectorStreamRead, ADCWorldSectorStreamWrite, ADCWorldSectorStreamGetSize);
    return TRUE;
}

typedef struct ADCMeshData
{
    RwUInt32 flagCount;
    RwUInt32 indexCount;
    RwBool checkStripNeighbors;
    RwInt8 *flags;
} ADCMeshData;

typedef RpMesh *(*ADCMeshCallback)(RpMesh *mesh, RpMeshHeader *header, void *data);
extern RpGeometry *func_0037C9A8(RpGeometry *geometry, ADCMeshCallback callback, void *data);
extern const RpWorldSector *RpWorldSectorForAllMeshes(const RpWorldSector *sector, ADCMeshCallback callback, void *data);
/* First pass over a mesh: counts the indices the conversion keeps (a strip's repeated index is dropped where it only
   joins two strips, its ADC flag set instead) */
RpMesh *func_0048CC40(RpMesh *mesh, RpMeshHeader *header, void *pData)
{
    ADCMeshData *data = (ADCMeshData *)pData;
    RwUInt32 i;

    data->indexCount += mesh->numIndices;

    if (data->checkStripNeighbors)
    {
        for (i = 0; i < mesh->numIndices; i++)
        {
            if (i < 2 || mesh->indices[i] != mesh->indices[i - 1] || mesh->indices[i] == mesh->indices[i - 2] ||
                (mesh->indices[i - 2] != mesh->indices[i - 3] && mesh->indices[i + 2] != mesh->indices[i + 1]))
                data->flagCount++;
        }
    }
    else
    {
        for (i = 0; i < mesh->numIndices; i++)
        {
            if (i == 0 || mesh->indices[i] != mesh->indices[i - 1])
                data->flagCount++;
        }
    }

    return mesh;
}

/* Second pass: drops the repeated indices the first pass counted out, setting the ADC flag of the index before each,
   then flags every index that closes a degenerate triangle */
RpMesh *func_0048CD48(RpMesh *mesh, RpMeshHeader *header, void *pData)
{
    ADCMeshData *data = (ADCMeshData *)pData;
    RwUInt32 numIndices = 0;
    RwImVertexIndex *source;
    RwImVertexIndex *indices;
    RwImVertexIndex *dest;
    RwInt8 *flags;
    RwUInt32 i;

    source = RwMalloc(mesh->numIndices * sizeof(RwImVertexIndex), ADCPluginID | 0x10000);
    memcpy(source, mesh->indices, mesh->numIndices * sizeof(RwImVertexIndex));

    indices = mesh->indices;
    flags = data->flags;
    dest = indices;

    if (data->checkStripNeighbors)
    {
        for (i = 0; i < mesh->numIndices; i++)
        {
            if (i >= 2 && source[i] == source[i - 1])
            {
                if (source[i] == source[i - 2] ||
                    (source[i - 2] != source[i - 3] && source[i + 2] != source[i + 1]))
                {
                    numIndices++;
                    *dest++ = source[i];
                    *data->flags = 0;
                    data->flags++;
                }
                else
                    *data->flags = 1;
            }
            else
            {
                numIndices++;
                *dest++ = source[i];
                data->flags++;
            }
        }

        for (i = 0; i < numIndices; i++)
        {
            if (i >= 2 && (indices[i] == indices[i - 1] || indices[i] == indices[i - 2] ||
                           indices[i - 1] == indices[i - 2]))
                flags[i] = 1;
        }
    }
    else
    {
        for (i = 0; i < mesh->numIndices; i++)
        {
            if (i != 0 && source[i] == source[i - 1])
                *data->flags = 1;
            else
            {
                numIndices++;
                *dest++ = source[i];
                data->flags++;
            }
        }

        for (i = 0; i < numIndices; i++)
        {
            if (i >= 2 && (indices[i] == indices[i - 1] || indices[i] == indices[i - 2] ||
                           indices[i - 1] == indices[i - 2]))
                flags[i] = 1;
        }
    }

    header->totalIndicesInMesh -= mesh->numIndices - numIndices;
    mesh->numIndices = numIndices;

    RwFree(source);

    return mesh;
}

RwBool ADCGeometryConvert(RpGeometry *geometry)
{
    ADCPluginData *data = GetADCPluginData(geometry, D_00668060);
    if (data->enabled == TRUE)
        return TRUE;
    else
    {
        ADCMeshData meshData;
        RwInt8 *flags;
        RwUInt32 numFlags;
        meshData.flagCount = 0;
        meshData.indexCount = 0;
        meshData.checkStripNeighbors = FALSE;
        func_0037C9A8(geometry, func_0048CC40, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        func_0037C9A8(geometry, func_0048CD48, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

RwBool func_0048D520(RpGeometry *geometry)
{
    ADCPluginData *data = GetADCPluginData(geometry, D_00668060);
    if (data->enabled == TRUE)
        return TRUE;
    else
    {
        ADCMeshData meshData;
        RwInt8 *flags;
        RwUInt32 numFlags;
        meshData.flagCount = 0;
        meshData.indexCount = 0;
        meshData.checkStripNeighbors = TRUE;
        func_0037C9A8(geometry, func_0048CC40, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        func_0037C9A8(geometry, func_0048CD48, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

RwBool ADCWorldSectorConvert(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, D_00668064);
    if (data->enabled == TRUE)
        return TRUE;
    else
    {
        ADCMeshData meshData;
        RwInt8 *flags;
        RwUInt32 numFlags;
        meshData.flagCount = 0;
        meshData.indexCount = 0;
        meshData.checkStripNeighbors = FALSE;
        RpWorldSectorForAllMeshes(sector, func_0048CC40, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpWorldSectorForAllMeshes(sector, func_0048CD48, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

RwBool ADCWorldSectorConvertStrips(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, D_00668064);
    if (data->enabled == TRUE)
        return TRUE;
    else
    {
        ADCMeshData meshData;
        RwInt8 *flags;
        RwUInt32 numFlags;
        meshData.flagCount = 0;
        meshData.indexCount = 0;
        meshData.checkStripNeighbors = TRUE;
        RpWorldSectorForAllMeshes(sector, func_0048CC40, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpWorldSectorForAllMeshes(sector, func_0048CD48, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}
