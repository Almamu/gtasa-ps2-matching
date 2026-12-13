#include <rwcore.h>
#include "plcore/batkreg.h"

enum
{
    rwFRAMEPRIVATEHIERARCHYSYNCLTM = 1,
    rwFRAMEPRIVATEHIERARCHYSYNCOBJ = 2,
    rwFRAMEPRIVATESUBTREESYNCLTM = 4,
    rwFRAMEPRIVATESUBTREESYNCOBJ = 8,
    rwFRAMEPRIVATESTATIC = 16,
    rwMEMHINTDUR_EVENT = 0x30000,
    rwMEMHINTDUR_GLOBAL = 0x40000
};

extern RwPluginRegistry frameTKList;
extern RwModuleInfo frameModule;
extern RwInt32 _rwFrameFreeListBlockSize;
extern RwInt32 _rwFrameFreeListPreallocBlocks;
extern RwFreeList frameFreeList;
extern RwFreeList *func_00335D38(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment,
                               RwInt32 numBlocks, RwFreeList *freeList, RwUInt32 hint);
extern void func_0033F030(RwFrame *frame);
extern RwFrame *func_0033EEE0(RwFrame *frame, RwFrame *root);
extern void func_003441E8(RwFrame *frame);
extern RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *registry, RwUInt32 pluginID);
extern RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *registry, RwInt32 size);

#define RWFRAMEFREELIST (*RWPLUGINOFFSET(RwFreeList *, RwEngineInstance, frameModule.globalsOffset))
#define RwFrameGetRootMacro(frame) ((frame)->root)
#define rwObjectTestPrivateFlags(object, flags) (rwObjectGetPrivateFlags(object) & (flags))

void *_rwFrameOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    frameModule.globalsOffset = offset;

    RWFRAMEFREELIST =
        func_00335D38(frameTKList.sizeOfStruct, _rwFrameFreeListBlockSize, 16,
                                            _rwFrameFreeListPreallocBlocks, &frameFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_FRAMELIST);
    if (!RWFRAMEFREELIST)
    {
        return NULL;
    }

    rwLinkListInitialize(&RWSRCGLOBAL(dirtyFrameList));

    frameModule.numInstances++;

    return instance;
}

void *_rwFrameClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWFRAMEFREELIST)
    {
        RwFreeListDestroy(RWFRAMEFREELIST);
        RWFRAMEFREELIST = NULL;
    }

    frameModule.numInstances--;

    return instance;
}

void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwFrameFreeListBlockSize = blockSize;
    _rwFrameFreeListPreallocBlocks = numBlocksToPrealloc;
}

static inline void rwSetHierarchyRoot(RwFrame *frame, RwFrame *root)
{
    frame->root = root;

    frame = frame->child;
    while (frame)
    {
        rwSetHierarchyRoot(frame, root);
        frame = frame->next;
    }
}

RwBool RwFrameDirty(const RwFrame *frame)
{
    RwBool ret;

    ret = rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame),
                                   rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ);

    return ret;
}

RwFrame *RwFrameCreate(void)
{
    RwFrame *frame;

    frame = (RwFrame *)RWSRCGLOBAL(memoryAlloc)(RWFRAMEFREELIST, rwMEMHINTDUR_EVENT | rwID_FRAMELIST);
    if (!frame)
    {
        return NULL;
    }

    func_0033F030(frame);

    return frame;
}

RwBool RwFrameInit(RwFrame *frame)
{
    func_0033F030(frame);
    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) | rwFRAMEPRIVATESTATIC);

    return TRUE;
}

RwMatrix *RwFrameGetLTM(RwFrame *frame)
{
    if (rwObjectTestPrivateFlags(RwFrameGetRootMacro(frame), rwFRAMEPRIVATEHIERARCHYSYNCLTM))
    {
        func_003441E8(RwFrameGetRootMacro(frame));
    }

    return &frame->ltm;
}

inline void _rwFrameInternalDeInit(RwFrame *frame)
{
    RwFrame *child;

    _rwPluginRegistryDeInitObject(&frameTKList, frame);

    if (RwFrameGetParent(frame))
    {
        RwFrameRemoveChild(frame);
    }

    if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&frame->inDirtyListLink);
    }

    child = frame->child;
    while (child)
    {
        rwObjectSetParent(child, NULL);
        child = child->next;
    }
}

RwBool RwFrameDestroy(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    RWSRCGLOBAL(memoryFree)(RWFRAMEFREELIST, frame);

    return TRUE;
}

RwBool RwFrameDeInit(RwFrame *frame)
{
    _rwFrameInternalDeInit(frame);

    return TRUE;
}

static inline void rwFrameDestroyRecurse(RwFrame *frame)
{
    if (frame)
    {
        RwFrame *child;

        child = frame->child;
        while (child)
        {
            RwFrame *next = child->next;

            rwFrameDestroyRecurse(child);
            child = next;
        }

        _rwPluginRegistryDeInitObject(&frameTKList, frame);

        if (rwObjectTestPrivateFlags(frame, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
        {
            rwLinkListRemoveLLLink(&frame->inDirtyListLink);
        }

        RWSRCGLOBAL(memoryFree)(RWFRAMEFREELIST, frame);
    }
}

RwBool RwFrameDestroyHierarchy(RwFrame *frame)
{
    rwFrameDestroyRecurse(frame);

    return TRUE;
}

RwFrame *(RwFrameGetRoot)(const RwFrame *frame)
{
    return RwFrameGetRootMacro(frame);
}

RwFrame *RwFrameAddChildNoUpdate(RwFrame *parent, RwFrame *child)
{
    RwFrame *next;

    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    next = parent->child;
    rwObjectSetParent(child, parent);
    child->next = next;
    parent->child = child;

    rwSetHierarchyRoot(child, parent->root);

    return parent;
}

RwInt32 RwFrameCount(RwFrame *frame)
{
    RwInt32 count = 1;
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        count += RwFrameCount(child);
        child = child->next;
    }

    return count;
}

RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data)
{
    RwLLLink *cur, *end, *next;

    end = rwLinkListGetTerminator(&frame->objectList);

    for (cur = rwLinkListGetFirstLLLink(&frame->objectList); cur != end; cur = next)
    {
        RwObjectHasFrame *object = rwLLLinkGetData(cur, RwObjectHasFrame, lFrame);

        next = rwLLLinkGetNext(cur);

        if (!callBack((RwObject *)object, data))
        {
            return frame;
        }
    }

    return frame;
}

RwInt32 _rwFrameSetStaticPluginsSize(RwInt32 size)
{
    const RwUInt32 alignedSize = ((RwUInt32)size + 15U) & ~15U;

    return _rwPluginRegistrySetStaticPluginsSize(&frameTKList, alignedSize);
}

RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&frameTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&frameTKList, pluginID);
}

RwBool RwFrameValidatePlugins(const RwFrame *frame)
{
    return TRUE;
}

static inline RwFrame *FrameUpdateObjects(RwFrame *frame)
{
    RwFrame *root = RwFrameGetRootMacro(frame);
    RwUInt32 oldFlags = rwObjectGetPrivateFlags(root);
    if (!(oldFlags & (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ)))
    {
        rwLinkListAddLLLink(&RWSRCGLOBAL(dirtyFrameList), &root->inDirtyListLink);
    }

    rwObjectSetPrivateFlags(RwFrameGetRootMacro(frame),
                            oldFlags | (rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));

    rwObjectSetPrivateFlags(frame, rwObjectGetPrivateFlags(frame) |
                                       (rwFRAMEPRIVATESUBTREESYNCLTM | rwFRAMEPRIVATESUBTREESYNCOBJ));

    return frame;
}

RwFrame *RwFrameUpdateObjects(RwFrame *frame)
{
    return FrameUpdateObjects(frame);
}

RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixTranslate(&frame->modelling, v, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine)
{
    RwMatrixScale(&frame->modelling, v, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine)
{
    RwMatrixTransform(&frame->modelling, m, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine)
{
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    FrameUpdateObjects(frame);

    return frame;
}

RwFrame *RwFrameOrthoNormalize(RwFrame *frame)
{
    RwMatrixOrthoNormalize(&frame->modelling, &frame->modelling);
    FrameUpdateObjects(frame);

    return frame;
}

inline RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = func_0033EEE0(root, NULL);

    if (newFrame)
    {
        rwObjectSetPrivateFlags(newFrame, rwObjectGetPrivateFlags(newFrame) &
                                              ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
        RwFrameUpdateObjects(newFrame);
    }

    return newFrame;
}

inline RwFrame *_rwFramePurgeClone(RwFrame *root)
{
    RwFrame *parent;

    parent = RwFrameGetParent(root);
    if (parent)
    {
        rwSetHierarchyRoot(root, parent->root);
    }
    else
    {
        rwSetHierarchyRoot(root, root);
    }

    return root;
}

RwFrame *RwFrameCloneHierarchy(RwFrame *root)
{
    RwFrame *newFrame;

    newFrame = _rwFrameCloneAndLinkClones(root);

    _rwFramePurgeClone(root);

    return newFrame;
}

RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data)
{
    RwFrame *child;

    child = frame->child;
    while (child)
    {
        RwFrame *next = child->next;

        if (!callBack(child, data))
        {
            return frame;
        }

        child = next;
    }

    return frame;
}

RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child)
{
    RwFrame *next;

    if (RwFrameGetParent(child))
    {
        RwFrameRemoveChild(child);
    }

    next = parent->child;
    rwObjectSetParent(child, parent);
    child->next = next;
    parent->child = child;

    rwSetHierarchyRoot(child, parent->root);

    if (rwObjectTestPrivateFlags(child, rwFRAMEPRIVATEHIERARCHYSYNCLTM | rwFRAMEPRIVATEHIERARCHYSYNCOBJ))
    {
        rwLinkListRemoveLLLink(&child->inDirtyListLink);
        rwObjectSetPrivateFlags(child, rwObjectGetPrivateFlags(child) & ~(rwFRAMEPRIVATEHIERARCHYSYNCLTM |
                                                                          rwFRAMEPRIVATEHIERARCHYSYNCOBJ));
    }

    FrameUpdateObjects(child);

    return parent;
}

RwFrame *RwFrameRemoveChild(RwFrame *child)
{
    RwFrame *curFrame;

    curFrame = RwFrameGetParent(child)->child;

    if (curFrame == child)
    {
        RwFrameGetParent(child)->child = child->next;
    }
    else
    {
        while (curFrame->next != child)
        {
            curFrame = curFrame->next;
        }

        curFrame->next = child->next;
    }

    rwObjectSetParent(child, NULL);
    child->next = NULL;

    rwSetHierarchyRoot(child, child);

    FrameUpdateObjects(child);

    return child;
}
