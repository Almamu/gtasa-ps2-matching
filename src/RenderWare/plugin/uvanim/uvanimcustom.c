#include "uvanimprivate.h"

extern RwStream *func_00332FE0(RwStream *stream, void *data, RwUInt32 numBytes);
extern RwStream *func_00332F40(RwStream *stream, const RwInt32 *values, RwUInt32 numBytes);

enum { rwMEMHINTDUR_EVENT = 0x30000 };

_rpUVAnimCustomData *_rpUVAnimCustomDataStreamRead(RwStream *stream)
{
    _rpUVAnimCustomData *customData =
        (_rpUVAnimCustomData *)RWSRCGLOBAL(memoryAlloc)(_rpUVAnimCustomDataFreeList, rwMEMHINTDUR_EVENT | rwID_UVANIMPLUGIN);
    if (!customData)
        return NULL;

    if (!RwStreamRead(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!func_00332FE0(stream, customData->nodeToUVChannelMap, sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    customData->refCount = 1;

    return customData;
}

const _rpUVAnimCustomData *_rpUVAnimCustomDataStreamWrite(const _rpUVAnimCustomData *customData, RwStream *stream)
{
    if (!RwStreamWrite(stream, customData->name, sizeof(customData->name)))
        return NULL;

    if (!func_00332F40(stream, (const RwInt32 *)customData->nodeToUVChannelMap,
                       sizeof(customData->nodeToUVChannelMap)))
        return NULL;

    return customData;
}

RwUInt32 _rpUVAnimCustomDataStreamGetSize(const _rpUVAnimCustomData *customData)
{
    RwUInt32 size = sizeof(customData->name) + sizeof(customData->nodeToUVChannelMap);
    return size;
}

void RpUVAnimSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpUVAnimCustomDataFreeListBlockSize = blockSize;
    _rpUVAnimCustomDataFreeListPreallocBlocks = numBlocksToPrealloc;
}

static inline RwBool _rpUVAnimDestruct(RpUVAnim *anim)
{
    _rpUVAnimCustomData *data = (_rpUVAnimCustomData *)anim->customData;
    if (--data->refCount != 0)
        return FALSE;

    RWSRCGLOBAL(memoryFree)(_rpUVAnimCustomDataFreeList, data);
    return TRUE;
}

RwBool RpUVAnimDestroy(RpUVAnim *anim)
{
    if (_rpUVAnimDestruct(anim))
    {
        RtAnimAnimationDestroy(anim);
    }

    return TRUE;
}
