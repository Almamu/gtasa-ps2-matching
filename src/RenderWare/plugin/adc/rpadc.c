#include <rpworld.h>

#include <string.h>

enum { ADCPluginID = 0x134 };

typedef struct ADCPluginData
{
    RwBool enabled;
    RwInt8 *flags;
    RwUInt32 count;
} ADCPluginData;

/* the geometry and world sector plugin offsets (names invented) */
/* two words ahead of the plugin offsets in the original's .sdata that nothing refers to: unreferenced small static
 * consts, which ee-gcc keeps (names invented) */
static const RwInt32 adcUnused0 = 0;
static const RwInt32 adcUnused1 = 0;

RwInt32 ADCGeometryOffset = 0;
RwInt32 ADCWorldSectorOffset = 0;

static inline ADCPluginData *GetADCPluginData(void *object, RwInt32 offset)
{
    return (ADCPluginData *)((char *)object + offset);
}

static void *ADCEngineOpen(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static void *ADCEngineClose(void *object, RwInt32 offset, RwInt32 size)
{
    ADCGeometryOffset = 0;
    ADCWorldSectorOffset = 0;
    return object;
}

static void *ADCGeometryConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, ADCGeometryOffset);
    data->enabled = FALSE;
    data->flags = NULL;
    data->count = 0;
    return object;
}

static void *ADCGeometryDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, ADCGeometryOffset);
    void *flags = data->flags;
    if (flags && ((RpGeometry *)object)->refCount == 1)
    {
        RwFree(flags);
        data = GetADCPluginData(object, ADCGeometryOffset);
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

static void *ADCWorldSectorConstruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, ADCWorldSectorOffset);
    data->enabled = FALSE;
    data->flags = NULL;
    data->count = 0;
    return object;
}

static void *ADCWorldSectorDestruct(void *object, RwInt32 offset, RwInt32 size)
{
    ADCPluginData *data = GetADCPluginData(object, ADCWorldSectorOffset);
    void *flags = data->flags;
    if (flags)
    {
        RwFree(flags);
        data = GetADCPluginData(object, ADCWorldSectorOffset);
        data->flags = NULL;
        data->enabled = FALSE;
        data->count = 0;
    }
    return object;
}

static void *ADCWorldSectorCopy(void *destination, const void *source, RwInt32 offset, RwInt32 size)
{
    return destination;
}

extern RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 length, RwUInt32 version, RwUInt32 build);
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

    stream = RwStreamReadInt32(stream, &count, sizeof(count));
    if (count)
    {
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        flags = RwMalloc(bytes, ADCPluginID | 0x30000);
        stream = RwStreamReadInt32(stream, (RwInt32 *)flags, bytes);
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

static RwStream *ADCGeometryStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size)
{
    const RpGeometry *obj = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)obj + ADCGeometryOffset);
    const RwBool streamFlags = !(obj->flags & rpGEOMETRYNATIVE);
    if (!_rwStreamWriteVersionedChunkHeader(stream, ADCPluginID, binaryLength - 12, 0x36003, 0xFFFF))
        return NULL;

    if (streamFlags)
    {
        RwUInt32 count = data->count;
        const RwInt8 *flags = data->flags;
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        stream = RwStreamWriteInt32(stream, &count, sizeof(count));
        stream = RwStreamWrite(stream, flags, bytes);
    }
    else
    {
        const RwUInt32 count = 0;
        stream = RwStreamWriteInt32(stream, &count, sizeof(count));
    }
    return stream;
}

static RwStream *ADCGeometryStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size)
{
    return ADCStreamRead(stream, GetADCPluginData(object, ADCGeometryOffset));
}

static RwInt32 ADCGeometryStreamGetSize(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpGeometry *geometry = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)geometry + ADCGeometryOffset);
    RwInt32 length = 0;
    if (data->enabled)
    {
        length = 16;
        if (!(geometry->flags & rpGEOMETRYNATIVE))
            length += (data->count + 3) & ~3u;
    }
    return length;
}

static RwStream *ADCWorldSectorStreamWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *obj = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)obj + ADCWorldSectorOffset);
    const RpWorld *world = RpWorldSectorGetWorld(obj);
    RwInt32 payloadLength = binaryLength - 12;
    RwStream *result = stream;
    const RwBool streamFlags = !(world->flags & rpGEOMETRYNATIVE);
    if (!_rwStreamWriteVersionedChunkHeader(result, ADCPluginID, payloadLength, 0x36003, 0xFFFF))
        return NULL;

    if (streamFlags)
    {
        RwUInt32 count = data->count;
        const RwInt8 *flags = data->flags;
        RwUInt32 bytes = ADCStreamAlignedSize(count);
        result = RwStreamWriteInt32(result, &count, sizeof(count));
        result = RwStreamWrite(result, flags, bytes);
    }
    else
    {
        const RwUInt32 count = 0;
        result = RwStreamWriteInt32(result, &count, sizeof(count));
    }
    return result;
}

static RwStream *ADCWorldSectorStreamRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offset, RwInt32 size)
{
    return ADCStreamRead(stream, GetADCPluginData(object, ADCWorldSectorOffset));
}

static RwInt32 ADCWorldSectorStreamGetSize(const void *object, RwInt32 offset, RwInt32 size)
{
    const RpWorldSector *sector = object;
    const ADCPluginData *data = (const ADCPluginData *)((const char *)sector + ADCWorldSectorOffset);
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
    ADCGeometryOffset = RpGeometryRegisterPlugin(sizeof(ADCPluginData), ADCPluginID, ADCGeometryConstruct,
        ADCGeometryDestruct, ADCGeometryCopy);
    ADCWorldSectorOffset = RpWorldSectorRegisterPlugin(sizeof(ADCPluginData), ADCPluginID, ADCWorldSectorConstruct,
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
extern RpGeometry *RpGeometryForAllMeshes(RpGeometry *geometry, ADCMeshCallback callback, void *data);
extern const RpWorldSector *RpWorldSectorForAllMeshes(const RpWorldSector *sector, ADCMeshCallback callback, void *data);
/* First pass over a mesh: counts the indices the conversion keeps (a strip's repeated index is dropped where it only
   joins two strips, its ADC flag set instead; name invented) */
RpMesh *ADCMeshCountFlags(RpMesh *mesh, RpMeshHeader *header, void *pData)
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
   then flags every index that closes a degenerate triangle (name invented) */
RpMesh *ADCMeshConvert(RpMesh *mesh, RpMeshHeader *header, void *pData)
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
    ADCPluginData *data = GetADCPluginData(geometry, ADCGeometryOffset);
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
        RpGeometryForAllMeshes(geometry, ADCMeshCountFlags, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpGeometryForAllMeshes(geometry, ADCMeshConvert, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

RwBool ADCWorldSectorConvert(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, ADCWorldSectorOffset);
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
        RpWorldSectorForAllMeshes(sector, ADCMeshCountFlags, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpWorldSectorForAllMeshes(sector, ADCMeshConvert, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

/* ADCGeometryConvert for tristrip geometry: the first pass also keeps the repeated index that joins two strips (name
   invented) */
RwBool ADCGeometryConvertStrips(RpGeometry *geometry)
{
    ADCPluginData *data = GetADCPluginData(geometry, ADCGeometryOffset);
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
        RpGeometryForAllMeshes(geometry, ADCMeshCountFlags, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpGeometryForAllMeshes(geometry, ADCMeshConvert, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

RwBool ADCWorldSectorConvertStrips(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, ADCWorldSectorOffset);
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
        RpWorldSectorForAllMeshes(sector, ADCMeshCountFlags, &meshData);

        flags = RwMalloc(meshData.flagCount, ADCPluginID | 0x30000);
        numFlags = meshData.flagCount;
        data->flags = flags;
        memset(flags, 0, numFlags);
        meshData.flags = data->flags;
        RpWorldSectorForAllMeshes(sector, ADCMeshConvert, &meshData);
        data->enabled = TRUE;
        data->count = meshData.flagCount;
    }
    return TRUE;
}

/* A geometry's ADC flags, NULL until it is converted (name invented, after ADCWorldSectorGetFlags) */
RwInt8 *ADCGeometryGetFlags(RpGeometry *geometry)
{
    ADCPluginData *data = GetADCPluginData(geometry, ADCGeometryOffset);
    if (data->enabled)
        return data->flags;
    return NULL;
}

RwInt8 *ADCWorldSectorGetFlags(RpWorldSector *sector)
{
    ADCPluginData *data = GetADCPluginData(sector, ADCWorldSectorOffset);
    if (data->enabled)
        return data->flags;
    return NULL;
}
