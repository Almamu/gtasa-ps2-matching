#include <rwcore.h>

typedef struct RxPipelineCluster RxPipelineCluster;
typedef struct RxClusterDefinition RxClusterDefinition;

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

typedef struct RxHeap RxHeap;

typedef struct RxCluster
{
    RwUInt16 flags;
    RwUInt16 stride;
    void *data;
    void *currentData;
    RwUInt32 numAlloced;
    RwUInt32 numUsed;
    RxPipelineCluster *clusterRef;
    RwUInt32 attributes;
} RxCluster;

enum { rxCLFLAGS_NULL = 0, rxCLFLAGS_CLUSTERVALID = 1, rxCLFLAGS_EXTERNAL = 2 };

extern RxHeap *_rxHeapGlobal;
extern void RxHeapFree(RxHeap *heap, void *memory);
extern void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
extern void *RxHeapRealloc(RxHeap *heap, void *memory, RwUInt32 size, RwBool canCopy);

RxCluster *RxClusterSetStride(RxCluster *cluster, RwInt32 stride)
{
    cluster->stride = (RwUInt16)stride;

    return cluster;
}

RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements)
{
    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data)
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
        cluster->data = NULL;
    }

    cluster->data = data;
    cluster->currentData = data;

    cluster->stride = (RwUInt16)stride;

    cluster->flags |= (rxCLFLAGS_CLUSTERVALID | rxCLFLAGS_EXTERNAL);
    cluster->numAlloced = numElements;
    cluster->numUsed = numElements;

    return cluster;
}

RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements)
{
    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data)
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
        cluster->data = NULL;
    }

    cluster->data = data;
    cluster->currentData = data;

    cluster->stride = (RwUInt16)stride;
    cluster->flags |= rxCLFLAGS_CLUSTERVALID;
    cluster->numAlloced = numElements;
    cluster->numUsed = numElements;

    return cluster;
}

RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 numElements, RwUInt16 stride)
{
    void *allocResult;
    RwUInt32 size = numElements * stride;

    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL))
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
    }

    allocResult = RxHeapAlloc(_rxHeapGlobal, size);

    cluster->data = allocResult;
    cluster->currentData = allocResult;

    cluster->numAlloced = numElements;
    cluster->numUsed = 0;

    cluster->flags |= rxCLFLAGS_CLUSTERVALID;
    cluster->stride = stride;

    return cluster;
}

RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 numElements)
{
    RwUInt32 newSize = numElements * cluster->stride;
    void *allocresult;

    allocresult = RxHeapRealloc(_rxHeapGlobal, cluster->data, newSize, TRUE);

    cluster->data = allocresult;
    cluster->currentData = allocresult;

    cluster->flags |= rxCLFLAGS_CLUSTERVALID;

    if (cluster->numUsed > numElements)
    {
        cluster->numUsed = numElements;
    }

    cluster->numAlloced = numElements;

    return cluster;
}

RxCluster *RxClusterDestroyData(RxCluster *cluster)
{
    if (!(cluster->flags & rxCLFLAGS_EXTERNAL))
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
    }

    cluster->data = NULL;

    cluster->numAlloced = 0;
    cluster->numUsed = 0;

    cluster->flags = rxCLFLAGS_NULL;

    return NULL;
}

void RxClusterUnlock(RxCluster *cluster)
{
    /* The release build needs no unlock work. */
}

RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster)
{
    RwUInt32 result = (RwUInt32)-1;

    if (cluster != NULL)
    {
        result = cluster->creationAttributes;
    }

    return result;
}

RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 creationAttributes)
{
    RxPipelineCluster *result = NULL;

    if (cluster != NULL)
    {
        cluster->creationAttributes = creationAttributes;
        result = cluster;
    }

    return result;
}

RwUInt32 RxClusterGetAttributes(RxCluster *cluster)
{
    RwUInt32 result = (RwUInt32)-1;

    if (cluster != NULL)
    {
        result = cluster->attributes;
    }

    return result;
}

RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes)
{
    RxCluster *result = NULL;

    if (cluster != NULL)
    {
        cluster->attributes = attributes;
        result = cluster;
    }

    return result;
}
