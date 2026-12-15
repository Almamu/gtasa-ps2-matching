#include <rtanim.h>

extern RwInt32 _rtAnimAnimationFreeListBlockSize;
extern RwInt32 _rtAnimAnimationFreeListPreallocBlocks;
extern RwFreeList *RtAnimAnimationFreeList;
extern RwFreeList RtAnimAnimationFreeListSpace;
extern RwInt32 RtAnimInterpolatorInfoBlockNumEntries;

extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
    RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);

enum { rwMEMHINTDUR_GLOBAL = 0x40000, rwMEMHINTDUR_EVENT = 0x30000, rwID_ANIMTOOLKIT = 0x1B7 };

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

/* The interpolation schemes live in the toolkit's static table at 0x00835F28. */
extern RtAnimInterpolatorInfo D_00835F28[];
extern RwInt32 func_003331D8(RwInt32 code, ...);
extern RwError *func_003332A0(RwError *error);

enum
{
    rtANIMMAXINTERPOLATORS = 16,
    E_RT_ANIM_INTERP_IDINUSE = 0,
    E_RT_ANIM_INTERP_BLOCKFULL = 1,
    E_RT_ANIM_INTERP_IDUNKNOWN = 2
};

#define SetAnimError(code) \
    do \
    { \
        RwError error; \
        error.pluginID = rwID_ANIMTOOLKIT; \
        error.errorCode = func_003331D8(code); \
        func_003332A0(&error); \
    } while (0)

RwBool RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *interpInfo)
{
    if (RtAnimInterpolatorInfoBlockNumEntries < rtANIMMAXINTERPOLATORS)
    {
        RwInt32 i;

        for (i = 0; i < RtAnimInterpolatorInfoBlockNumEntries; i++)
        {
            if (D_00835F28[i].typeID == interpInfo->typeID)
            {
                SetAnimError(E_RT_ANIM_INTERP_IDINUSE);
                return FALSE;
            }
        }

        D_00835F28[RtAnimInterpolatorInfoBlockNumEntries] = *interpInfo;
        RtAnimInterpolatorInfoBlockNumEntries++;

        return TRUE;
    }

    SetAnimError(E_RT_ANIM_INTERP_BLOCKFULL);
    return FALSE;
}

RtAnimInterpolatorInfo *RtAnimGetInterpolatorInfo(RwInt32 typeID)
{
    RwInt32 i;

    for (i = 0; i < RtAnimInterpolatorInfoBlockNumEntries; i++)
    {
        if (D_00835F28[i].typeID == typeID)
        {
            return &D_00835F28[i];
        }
    }

    SetAnimError(E_RT_ANIM_INTERP_IDUNKNOWN);
    return NULL;
}

RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration)
{
    RtAnimAnimation *pAnimation;
    RtAnimInterpolatorInfo *interpInfo;

    interpInfo = RtAnimGetInterpolatorInfo(typeID);
    if (!interpInfo)
    {
        return NULL;
    }

    pAnimation = (RtAnimAnimation *)RwMalloc(sizeof(RtAnimAnimation) + numFrames * interpInfo->animKeyFrameSize +
                                                 interpInfo->customDataSize,
                                             rwMEMHINTDUR_EVENT | rwID_ANIMANIMATION);

    pAnimation->numFrames = numFrames;
    pAnimation->duration = duration;
    pAnimation->flags = flags;
    pAnimation->interpInfo = interpInfo;
    pAnimation->pFrames = pAnimation + 1;

    if (interpInfo->customDataSize > 0)
    {
        pAnimation->customData = (RwUInt8 *)pAnimation->pFrames + numFrames * interpInfo->animKeyFrameSize;
    }
    else
    {
        pAnimation->customData = NULL;
    }

    return pAnimation;
}

RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation)
{
    RwFree(animation);

    return TRUE;
}

