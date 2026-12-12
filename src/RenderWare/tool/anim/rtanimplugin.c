#include <rtanim.h>

extern RwInt32 _rtAnimAnimationFreeListBlockSize;
extern RwInt32 _rtAnimAnimationFreeListPreallocBlocks;
extern RwFreeList *RtAnimAnimationFreeList;
extern RwFreeList RtAnimAnimationFreeListSpace;
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;

extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
    RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);

enum { rwMEMHINTDUR_GLOBAL = 0x40000, rwID_ANIMTOOLKIT = 0x1B7 };

void RtAnimAnimationFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rtAnimAnimationFreeListBlockSize = blockSize;
    _rtAnimAnimationFreeListPreallocBlocks = numBlocksToPrealloc;
}

static void *AnimOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RtAnimAnimationFreeList = func_00335D38(sizeof(RtAnimAnimation),
                                                                  _rtAnimAnimationFreeListBlockSize, sizeof(RwInt32),
                                                                  _rtAnimAnimationFreeListPreallocBlocks,
                                                                  &RtAnimAnimationFreeListSpace,
                                                                  rwMEMHINTDUR_GLOBAL | rwID_ANIMANIMATION);
    if (!RtAnimAnimationFreeList)
        instance = NULL;

    return instance;
}

static void *AnimClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RtAnimInterpolatorInfoBlockNumEntries = 0;

    if (RtAnimAnimationFreeList)
    {
        RwFreeListDestroy(RtAnimAnimationFreeList);
        RtAnimAnimationFreeList = NULL;
    }

    return instance;
}

RwBool RtAnimInitialize(void)
{
    RwBool result;

    result = RwEngineRegisterPlugin(0, rwID_ANIMTOOLKIT, AnimOpen, AnimClose) > 0;

    return result;
}

RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation)
{
    RwFree(animation);

    return TRUE;
}
